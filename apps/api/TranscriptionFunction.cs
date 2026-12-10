using System.Collections.Concurrent;
using System.Net;
using System.Text.Json;
using Google.Cloud.Functions.Framework;
using Google.Cloud.Functions.Hosting;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;

namespace KnowledgeIngest.Api;

public sealed class Startup : FunctionsStartup
{
    public override void ConfigureAppConfiguration(WebHostBuilderContext context, IConfigurationBuilder configuration)
    {
        if (context.HostingEnvironment.IsDevelopment())
        {
            var userSecrets = new ConfigurationBuilder().AddUserSecrets<Startup>(optional: true);
            foreach (var source in userSecrets.Sources)
            {
                configuration.Sources.Insert(0, source);
            }
        }
    }

    public override void ConfigureServices(WebHostBuilderContext context, IServiceCollection services)
    {
        services.AddSingleton<ConcurrentDictionary<Guid, TranscriptionJob>>();
        services.AddHttpClient<GeminiClient>(client => client.Timeout = TimeSpan.FromSeconds(30))
            .ConfigurePrimaryHttpMessageHandler(() => new HttpClientHandler { AllowAutoRedirect = false });
    }
}

[FunctionsStartup(typeof(Startup))]
public sealed class TranscriptionFunction(
    GeminiClient gemini, ConcurrentDictionary<Guid, TranscriptionJob> jobs) : IHttpFunction
{
    private static readonly JsonSerializerOptions JsonOptions = new(JsonSerializerDefaults.Web);
    private const string TranscriptionsPath = "/transcriptions";

    public async Task HandleAsync(HttpContext context)
    {
        var request = context.Request;
        if (request.Path == TranscriptionsPath)
        {
            if (HttpMethods.IsPost(request.Method))
            {
                await SubmitAsync(context);
                return;
            }

            context.Response.Headers.Allow = "POST";
            await ErrorAsync(context, StatusCodes.Status405MethodNotAllowed, "Use POST to submit a transcription.");
            return;
        }

        if (request.Path.StartsWithSegments(TranscriptionsPath, out var remainingPath)
            && remainingPath.Value is { Length: 33 } jobPath
            && Guid.TryParseExact(jobPath.AsSpan(1), "N", out var jobId))
        {
            if (HttpMethods.IsGet(request.Method))
            {
                await GetAsync(context, jobId);
                return;
            }

            context.Response.Headers.Allow = "GET";
            await ErrorAsync(context, StatusCodes.Status405MethodNotAllowed, "Use GET to retrieve a transcription.");
            return;
        }

        await ErrorAsync(context, StatusCodes.Status404NotFound, "Transcription not found.");
    }

    private async Task SubmitAsync(HttpContext context)
    {
        if (!context.Request.HasJsonContentType())
        {
            await ErrorAsync(context, StatusCodes.Status415UnsupportedMediaType, "Send an application/json body.");
            return;
        }

        SubmitRequest? submission;
        try
        {
            submission = await context.Request.ReadFromJsonAsync<SubmitRequest>(context.RequestAborted);
        }
        catch (JsonException)
        {
            await ErrorAsync(context, StatusCodes.Status400BadRequest, "The request body is not valid JSON.");
            return;
        }

        var source = submission?.Source?.Type == "youtube" ? YouTubeSource.Parse(submission.Source.Url) : null;
        if (source is null)
        {
            await ErrorAsync(context, StatusCodes.Status400BadRequest,
                "Provide a YouTube watch, share, or Shorts URL in source.url and set source.type to youtube.");
            return;
        }

        await WithGeminiAsync(context, async () =>
        {
            var interaction = await gemini.SubmitAsync(source.Url, context.RequestAborted);
            var id = Guid.NewGuid();
            var job = new TranscriptionJob(source, interaction.Id!);
            var result = Describe(id, job, interaction);
            jobs[id] = job;

            context.Response.StatusCode = StatusCodes.Status202Accepted;
            context.Response.Headers.Location = $"{TranscriptionsPath}/{result.Id}";
            await context.Response.WriteAsJsonAsync(result, context.RequestAborted);
        });
    }

    private async Task GetAsync(HttpContext context, Guid id)
    {
        if (!jobs.TryGetValue(id, out var job))
        {
            await ErrorAsync(context, StatusCodes.Status404NotFound, "Transcription not found.");
            return;
        }

        await WithGeminiAsync(context, async () =>
        {
            var interaction = await gemini.GetAsync(job.InteractionId, context.RequestAborted);
            await context.Response.WriteAsJsonAsync(Describe(id, job, interaction), context.RequestAborted);
        });
    }

    private async Task WithGeminiAsync(HttpContext context, Func<Task> action)
    {
        if (!gemini.IsConfigured)
        {
            await ErrorAsync(context, StatusCodes.Status503ServiceUnavailable, "Set GEMINI_API_KEY to use Gemini.");
            return;
        }

        try
        {
            await action();
        }
        catch (OperationCanceledException) when (!context.RequestAborted.IsCancellationRequested)
        {
            await ErrorAsync(context, StatusCodes.Status504GatewayTimeout, "Gemini did not respond in time.");
        }
        catch (HttpRequestException exception) when (exception.StatusCode == HttpStatusCode.TooManyRequests)
        {
            await ErrorAsync(context, StatusCodes.Status429TooManyRequests, "Gemini rate limit reached.");
        }
        catch (HttpRequestException exception) when (exception.StatusCode == HttpStatusCode.NotFound
            && HttpMethods.IsGet(context.Request.Method))
        {
            await ErrorAsync(context, StatusCodes.Status404NotFound, "Gemini no longer has this transcription job.");
        }
        catch (HttpRequestException)
        {
            await ErrorAsync(context, StatusCodes.Status502BadGateway, "The Gemini request failed. Check the API key, model, and video.");
        }
        catch (JsonException)
        {
            await ErrorAsync(context, StatusCodes.Status502BadGateway, "Gemini returned an invalid response.");
        }
    }

    private static TranscriptionResponse Describe(Guid id, TranscriptionJob job, GeminiClient.Interaction interaction)
    {
        var jobId = id.ToString("N");
        var source = job.Source;
        TranscriptionResponse result = interaction.Status switch
        {
            "in_progress" => new(jobId, "processing", source),
            "completed" => DescribeCompleted(jobId, source, interaction.Steps),
            "cancelled" => new(jobId, "cancelled", source, Error: "Gemini cancelled transcription."),
            "incomplete" or "requires_continuation" => new(jobId, "failed", source, Error: "Gemini returned an incomplete transcript."),
            "failed" or "requires_action" => new(jobId, "failed", source, Error: "Gemini could not transcribe this video."),
            _ => throw new HttpRequestException("Gemini returned an unknown interaction status.")
        };

        return result with
        {
            Model = interaction.Model,
            ServiceTier = interaction.ServiceTier,
            Usage = interaction.Usage is { } usage
                ? new TokenUsage(usage.InputTokens, usage.OutputTokens, usage.ThinkingTokens, usage.CachedInputTokens)
                : null
        };
    }

    private static TranscriptionResponse DescribeCompleted(string jobId, YouTubeSource source, GeminiClient.Step[]? steps)
    {
        var content = steps?.LastOrDefault(step => step.Type == "model_output")?.Content;
        var output = string.Concat(content?.Where(part => part.Type == "text").Select(part => part.Text) ?? []);
        var transcript = string.IsNullOrWhiteSpace(output)
            ? null
            : JsonSerializer.Deserialize<Transcript>(output, JsonOptions);
        return string.IsNullOrWhiteSpace(transcript?.Text)
            ? new(jobId, "failed", source, Error: "Gemini returned no transcript.")
            : new(jobId, "completed", source, transcript);
    }

    private static Task ErrorAsync(HttpContext context, int statusCode, string message)
    {
        context.Response.StatusCode = statusCode;
        return context.Response.WriteAsJsonAsync(new { error = message }, context.RequestAborted);
    }

    private sealed record SubmitRequest(SourceRequest? Source);
    private sealed record SourceRequest(string? Type, string? Url);
    private sealed record Transcript(string? Text, string? Language);
    private sealed record TokenUsage(long? InputTokens, long? OutputTokens, long? ThinkingTokens, long? CachedInputTokens);
    private sealed record TranscriptionResponse(
        string Id, string Status, YouTubeSource Source, Transcript? Transcript = null, string? Error = null,
        string? Model = null, string? ServiceTier = null, TokenUsage? Usage = null);
}

public sealed record TranscriptionJob(YouTubeSource Source, string InteractionId);

using System.Collections.Concurrent;
using System.Globalization;
using System.Net;
using System.Text.Json;
using Google.Cloud.Functions.Framework;
using Google.Cloud.Functions.Hosting;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.AspNetCore.Http.Features;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;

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
        services.AddHttpClient<GeminiFilesClient>(client => client.Timeout = Timeout.InfiniteTimeSpan)
            .RemoveAllLoggers()
            .ConfigurePrimaryHttpMessageHandler(() => new HttpClientHandler { AllowAutoRedirect = false });
    }
}

[FunctionsStartup(typeof(Startup))]
public sealed class TranscriptionFunction(
    GeminiClient gemini, GeminiFilesClient files, ConcurrentDictionary<Guid, TranscriptionJob> jobs,
    ILogger<TranscriptionFunction> logger) : IHttpFunction
{
    private const string TranscriptionsPath = "/transcriptions";
    private const long MaxMediaBytes = 2_000_000_000;
    private const long MaxUploadBodyBytes = MaxMediaBytes + 64 * 1024;
    private static readonly JsonSerializerOptions JsonOptions = new(JsonSerializerDefaults.Web);
    private static readonly Failure NotFound = new("transcription_not_found", "Transcription not found.");
    private static readonly Failure BillingRequired = new("gemini_billing_required", "Check the Gemini project's billing status and prepaid balance.");
    private static readonly Failure AccessDenied = new("gemini_access_denied", "Check the Gemini API key and the project's model permissions.");
    private static readonly Failure RateLimited = new("gemini_rate_limited", "Gemini's rate limit or usage quota was reached.");
    private static readonly Failure Timeout = new("gemini_timeout", "Gemini did not respond in time.");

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
            await ErrorAsync(context, StatusCodes.Status405MethodNotAllowed,
                new("method_not_allowed", "Use POST to submit a transcription."));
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
            await ErrorAsync(context, StatusCodes.Status405MethodNotAllowed,
                new("method_not_allowed", "Use GET to retrieve a transcription."));
            return;
        }

        await ErrorAsync(context, StatusCodes.Status404NotFound, NotFound);
    }

    private async Task SubmitAsync(HttpContext context)
    {
        if (context.Request.HasFormContentType
            && context.Request.ContentType!.StartsWith("multipart/form-data", StringComparison.OrdinalIgnoreCase))
        {
            await SubmitFileAsync(context);
            return;
        }

        if (!context.Request.HasJsonContentType())
        {
            await ErrorAsync(context, StatusCodes.Status415UnsupportedMediaType,
                new("unsupported_media_type", "Send JSON for a link or multipart/form-data with a media file."));
            return;
        }

        SubmitRequest? submission;
        try
        {
            submission = await context.Request.ReadFromJsonAsync<SubmitRequest>(context.RequestAborted);
        }
        catch (JsonException)
        {
            await ErrorAsync(context, StatusCodes.Status400BadRequest,
                new("invalid_json", "The request body is not valid JSON."));
            return;
        }

        var input = submission?.Source;
        if (input?.Type == "youtube" && YouTubeSource.Parse(input.Url) is { } youtube)
        {
            await WithGeminiAsync(context, () => StartJobAsync(context, youtube, new("video", youtube.Url!)));
            return;
        }
        if (input?.Type == "url" && MediaFormat.ParseMediaUrl(input.Url) is { } url)
        {
            var format = MediaFormat.FromPath(url.AbsolutePath);
            if (format is null)
            {
                await UnsupportedFormatAsync(context);
                return;
            }
            var link = new TranscriptionSource("url", Url: url.AbsoluteUri);
            await WithGeminiAsync(context, () => StartJobAsync(context, link, new(format.Type, url.AbsoluteUri, format.MimeType)));
            return;
        }

        await ErrorAsync(context, StatusCodes.Status400BadRequest,
            new("invalid_source", "Provide a public YouTube URL or a direct HTTPS link to a media file."));
    }

    private async Task SubmitFileAsync(HttpContext context)
    {
        var request = context.Request;
        if (request.ContentLength > MaxUploadBodyBytes)
        {
            await UploadTooLargeAsync(context);
            return;
        }
        if (context.Features.Get<IHttpMaxRequestBodySizeFeature>() is { IsReadOnly: false } requestLimit)
            requestLimit.MaxRequestBodySize = MaxUploadBodyBytes;
        context.Features.Set<IFormFeature>(new FormFeature(request, new FormOptions
        {
            MultipartBodyLengthLimit = MaxUploadBodyBytes,
            ValueCountLimit = 2
        }));

        IFormCollection form;
        try
        {
            form = await request.ReadFormAsync(context.RequestAborted);
        }
        catch (BadHttpRequestException exception) when (exception.StatusCode == StatusCodes.Status413PayloadTooLarge)
        {
            await UploadTooLargeAsync(context);
            return;
        }
        catch (InvalidDataException)
        {
            await InvalidUploadAsync(context);
            return;
        }
        var hasOutputLimit = form.TryGetValue("maxOutputTokens", out var outputLimit);
        if (form.Files.Count != 1 || form.Files[0] is not { Name: "file", Length: > 0 } file
            || form.Count != (hasOutputLimit ? 1 : 0))
        {
            await InvalidUploadAsync(context);
            return;
        }
        int? maxOutputTokens = null;
        if (hasOutputLimit)
        {
            if (outputLimit.Count != 1
                || !int.TryParse(outputLimit[0], NumberStyles.None, CultureInfo.InvariantCulture, out var limit)
                || limit == 0)
            {
                await ErrorAsync(context, StatusCodes.Status400BadRequest,
                    new("invalid_output_limit", "Use a positive integer for maxOutputTokens."));
                return;
            }
            maxOutputTokens = limit;
        }
        if (file.Length > MaxMediaBytes)
        {
            await UploadTooLargeAsync(context);
            return;
        }

        var fileName = Path.GetFileName(file.FileName.Replace('\\', '/'));
        var format = MediaFormat.FromPath(fileName);
        if (format is null)
        {
            await UnsupportedFormatAsync(context);
            return;
        }

        await WithGeminiAsync(context, async () =>
        {
            await using var stream = file.OpenReadStream();
            var uploaded = await files.UploadAsync(stream, file.Length, format.MimeType, context.RequestAborted);
            await StartJobAsync(context, new("file", FileName: fileName), new(format.Type, uploaded, format.MimeType), maxOutputTokens);
        });
    }

    private async Task StartJobAsync(HttpContext context, TranscriptionSource source, GeminiMedia media, int? maxOutputTokens = null)
    {
        var interaction = await gemini.SubmitAsync(media, context.RequestAborted, maxOutputTokens);
        var id = Guid.NewGuid();
        var job = new TranscriptionJob(source, interaction.Id!);
        var result = Describe(id, job, interaction);
        jobs[id] = job;

        context.Response.StatusCode = StatusCodes.Status202Accepted;
        context.Response.Headers.Location = $"{TranscriptionsPath}/{result.Id}";
        await context.Response.WriteAsJsonAsync(result, context.RequestAborted);
    }

    private static Task InvalidUploadAsync(HttpContext context) =>
        ErrorAsync(context, StatusCodes.Status400BadRequest, new("invalid_upload", "Choose one non-empty media file."));

    private static Task UnsupportedFormatAsync(HttpContext context) =>
        ErrorAsync(context, StatusCodes.Status415UnsupportedMediaType,
            new("unsupported_media_format", "Choose an MP3, M4A, WAV, FLAC, MP4, MOV, or WebM file."));

    private static Task UploadTooLargeAsync(HttpContext context) =>
        ErrorAsync(context, StatusCodes.Status413PayloadTooLarge, new("media_too_large", "The file exceeds the 2 GB upload limit."));

    private async Task GetAsync(HttpContext context, Guid id)
    {
        if (!jobs.TryGetValue(id, out var job))
        {
            await ErrorAsync(context, StatusCodes.Status404NotFound, NotFound);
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
            await ErrorAsync(context, StatusCodes.Status503ServiceUnavailable,
                new("gemini_not_configured", "Set GEMINI_API_KEY to use Gemini."));
            return;
        }

        try
        {
            await action();
        }
        catch (OperationCanceledException) when (!context.RequestAborted.IsCancellationRequested)
        {
            await ProviderErrorAsync(context, StatusCodes.Status504GatewayTimeout, Timeout);
        }
        catch (GeminiFileProcessingException)
        {
            await ProviderErrorAsync(context, StatusCodes.Status422UnprocessableEntity,
                new("media_processing_failed", "Gemini could not prepare the uploaded recording."));
        }
        catch (GeminiHttpException exception)
        {
            (int status, Failure failure) = exception.StatusCode switch
            {
                HttpStatusCode.PaymentRequired => (StatusCodes.Status402PaymentRequired, BillingRequired),
                HttpStatusCode.Unauthorized or HttpStatusCode.Forbidden => (StatusCodes.Status502BadGateway, AccessDenied),
                HttpStatusCode.TooManyRequests => (StatusCodes.Status429TooManyRequests, RateLimited),
                HttpStatusCode.RequestTimeout or HttpStatusCode.GatewayTimeout => (StatusCodes.Status504GatewayTimeout, Timeout),
                HttpStatusCode.NotFound when HttpMethods.IsGet(context.Request.Method) => (StatusCodes.Status404NotFound,
                    new("gemini_job_not_found", "Gemini no longer has this transcription job.")),
                HttpStatusCode.BadRequest or HttpStatusCode.NotFound => (StatusCodes.Status502BadGateway,
                    new("gemini_request_rejected", "Gemini declined the request. Check the recording and the configured model.")),
                _ => (StatusCodes.Status502BadGateway, new("gemini_upstream_error", "Gemini returned an unexpected HTTP status."))
            };

            if (status == StatusCodes.Status429TooManyRequests && exception.RetryAfter is { } retryAfter)
            {
                context.Response.Headers.RetryAfter = retryAfter;
            }

            await ProviderErrorAsync(context, status, failure, exception.StatusCode);
        }
        catch (HttpRequestException)
        {
            await ProviderErrorAsync(context, StatusCodes.Status502BadGateway,
                new("gemini_connection_failed", "The API could not connect to Gemini."));
        }
        catch (JsonException)
        {
            await ProviderErrorAsync(context, StatusCodes.Status502BadGateway,
                new("gemini_invalid_response", "Gemini returned a response the API could not read."));
        }
    }

    private TranscriptionResponse Describe(Guid id, TranscriptionJob job, GeminiClient.Interaction interaction)
    {
        var jobId = id.ToString("N");
        var source = job.Source;
        TranscriptionResponse result = interaction.Status switch
        {
            "in_progress" => new(jobId, "processing", source),
            "completed" => DescribeCompleted(jobId, source, interaction.Steps),
            "cancelled" => new(jobId, "cancelled", source,
                Error: "Gemini cancelled transcription.", ErrorCode: "gemini_cancelled"),
            "incomplete" or "requires_continuation" => Failed(jobId, source,
                new("gemini_incomplete_transcript", "Gemini returned an incomplete transcript.")),
            "requires_action" => Failed(jobId, source,
                new("gemini_action_required", "Gemini requires an action this API does not handle.")),
            "failed" => Failed(jobId, source, DescribeJobFailure(interaction.Errors)),
            _ => throw new JsonException("Gemini returned an unknown interaction status.")
        };

        if (result.ErrorCode is { } errorCode)
        {
            logger.LogWarning("Transcription {JobId} ended with {ErrorCode}.", jobId, errorCode);
        }

        return result with
        {
            Model = interaction.Model,
            ServiceTier = interaction.ServiceTier,
            Usage = interaction.Usage is { } usage
                ? new TokenUsage(usage.InputTokens, usage.OutputTokens, usage.ThinkingTokens, usage.CachedInputTokens)
                : null
        };
    }

    private static TranscriptionResponse DescribeCompleted(string jobId, TranscriptionSource source, GeminiClient.Step[]? steps)
    {
        var content = steps?.LastOrDefault(step => step.Type == "model_output")?.Content;
        var output = string.Concat(content?.Where(part => part.Type == "text").Select(part => part.Text) ?? []);
        var transcript = string.IsNullOrWhiteSpace(output)
            ? null
            : JsonSerializer.Deserialize<Transcript>(output, JsonOptions);
        return string.IsNullOrWhiteSpace(transcript?.Text)
            ? Failed(jobId, source, new("gemini_empty_transcript", "Gemini returned no transcript."))
            : new(jobId, "completed", source, transcript);
    }

    private static Failure DescribeJobFailure(GeminiClient.InteractionError[]? errors)
    {
        foreach (var error in errors ?? [])
        {
            var rawCode = error.Code ?? "";
            var code = rawCode[(Math.Max(rawCode.LastIndexOf('/'), rawCode.LastIndexOf(':')) + 1)..];
            var failure = code.ToLowerInvariant() switch
            {
                "payment_required" => BillingRequired,
                "authentication" or "unauthenticated" or "permission_denied" => AccessDenied,
                "resource_exhausted" or "rate_limit_exceeded" or "quota_exceeded" or "too_many_requests" => RateLimited,
                "deadline_exceeded" => Timeout,
                _ => null
            };
            if (failure is not null)
            {
                return failure;
            }
        }

        return new("gemini_transcription_failed", "Gemini could not transcribe this recording.");
    }

    private static TranscriptionResponse Failed(string jobId, TranscriptionSource source, Failure failure) =>
        new(jobId, "failed", source, Error: failure.Error, ErrorCode: failure.ErrorCode);

    private Task ProviderErrorAsync(HttpContext context, int statusCode, Failure failure, HttpStatusCode? providerStatus = null)
    {
        logger.LogWarning("Gemini {Method} request {RequestId} failed with {ErrorCode} (provider HTTP {ProviderStatus}).",
            context.Request.Method, context.TraceIdentifier, failure.ErrorCode, (int?)providerStatus);
        return ErrorAsync(context, statusCode, failure);
    }

    private static Task ErrorAsync(HttpContext context, int statusCode, Failure failure)
    {
        context.Response.StatusCode = statusCode;
        return context.Response.WriteAsJsonAsync(
            new { failure.Error, failure.ErrorCode, requestId = context.TraceIdentifier }, context.RequestAborted);
    }

    private sealed record SubmitRequest(SourceRequest? Source);
    private sealed record SourceRequest(string? Type, string? Url);
    private sealed record Transcript(string? Text, string? Language);
    private sealed record Failure(string ErrorCode, string Error);
    private sealed record TokenUsage(long? InputTokens, long? OutputTokens, long? ThinkingTokens, long? CachedInputTokens);
    private sealed record TranscriptionResponse(
        string Id, string Status, TranscriptionSource Source, Transcript? Transcript = null, string? Error = null,
        string? Model = null, string? ServiceTier = null, TokenUsage? Usage = null, string? ErrorCode = null);
}

public sealed record TranscriptionJob(TranscriptionSource Source, string InteractionId);

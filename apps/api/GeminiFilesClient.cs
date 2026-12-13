using System.Net.Http.Headers;
using System.Net.Http.Json;
using System.Text.Json;
using Microsoft.Extensions.Configuration;

namespace KnowledgeIngest.Api;

public sealed class GeminiFilesClient(HttpClient httpClient, IConfiguration configuration)
{
    private const string Host = "generativelanguage.googleapis.com";
    private const string FilesUrl = $"https://{Host}/v1beta/files";
    private const string UploadUrl = $"https://{Host}/upload/v1beta/files";

    internal async Task<string> UploadAsync(Stream stream, long length, string mimeType, CancellationToken cancellationToken)
    {
        using var preparation = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        preparation.CancelAfter(TimeSpan.FromMinutes(10));
        var token = preparation.Token;

        using var start = CreateRequest(HttpMethod.Post, UploadUrl);
        start.Content = JsonContent.Create(new { file = new { display_name = "Knowledge Ingest recording" } });
        start.Headers.Add("X-Goog-Upload-Protocol", "resumable");
        start.Headers.Add("X-Goog-Upload-Command", "start");
        start.Headers.Add("X-Goog-Upload-Header-Content-Length", length.ToString(System.Globalization.CultureInfo.InvariantCulture));
        start.Headers.Add("X-Goog-Upload-Header-Content-Type", mimeType);
        using var started = await httpClient.SendAsync(start, token);
        GeminiHttpException.EnsureSuccess(started);
        if (!started.Headers.TryGetValues("X-Goog-Upload-URL", out var urls)
            || !Uri.TryCreate(urls.FirstOrDefault(), UriKind.Absolute, out var uploadUrl)
            || uploadUrl.Scheme != Uri.UriSchemeHttps || uploadUrl.IdnHost != Host
            || !uploadUrl.IsDefaultPort || uploadUrl.UserInfo.Length != 0
            || !uploadUrl.AbsolutePath.StartsWith("/upload/", StringComparison.Ordinal))
        {
            throw new JsonException("Gemini returned an invalid file upload URL.");
        }

        using var upload = new HttpRequestMessage(HttpMethod.Post, uploadUrl) { Content = new StreamContent(stream) };
        upload.Content.Headers.ContentType = new MediaTypeHeaderValue(mimeType);
        upload.Content.Headers.ContentLength = length;
        upload.Headers.Add("X-Goog-Upload-Offset", "0");
        upload.Headers.Add("X-Goog-Upload-Command", "upload, finalize");
        using var uploaded = await httpClient.SendAsync(upload, token);
        GeminiHttpException.EnsureSuccess(uploaded);
        var file = (await uploaded.Content.ReadFromJsonAsync<UploadResult>(token))?.File
            ?? throw new JsonException("Gemini returned no uploaded file.");

        while (file.State == "PROCESSING")
        {
            if (file.Name is not { } name || !name.StartsWith("files/", StringComparison.Ordinal) || name.Length == 6)
                throw new JsonException("Gemini returned no file name.");
            await Task.Delay(TimeSpan.FromSeconds(2), token);
            using var get = CreateRequest(HttpMethod.Get, $"{FilesUrl}/{Uri.EscapeDataString(name[6..])}");
            using var response = await httpClient.SendAsync(get, token);
            GeminiHttpException.EnsureSuccess(response);
            file = await response.Content.ReadFromJsonAsync<UploadedFile>(token)
                ?? throw new JsonException("Gemini returned no file status.");
        }

        if (file.State == "FAILED")
            throw new GeminiFileProcessingException();
        if (file.State != "ACTIVE" || string.IsNullOrWhiteSpace(file.Uri))
            throw new JsonException("Gemini returned an invalid file status.");
        return file.Uri;
    }

    private HttpRequestMessage CreateRequest(HttpMethod method, string uri)
    {
        var request = new HttpRequestMessage(method, uri);
        request.Headers.Add("x-goog-api-key", configuration["GEMINI_API_KEY"]);
        return request;
    }

    private sealed record UploadResult(UploadedFile? File);
    private sealed record UploadedFile(string? Name, string? Uri, string? State);
}

internal sealed class GeminiFileProcessingException : Exception;

using System.Text.Json.Serialization;

namespace KnowledgeIngest.Api;

public sealed record TranscriptionSource(
    string Type,
    [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] string? VideoId = null,
    [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] string? Url = null,
    [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] string? FileName = null);

internal sealed record MediaFormat(string Type, string MimeType)
{
    private static readonly Dictionary<string, MediaFormat> Formats = new(StringComparer.OrdinalIgnoreCase)
    {
        [".mp3"] = new("audio", "audio/mpeg"),
        [".m4a"] = new("audio", "audio/m4a"),
        [".wav"] = new("audio", "audio/wav"),
        [".flac"] = new("audio", "audio/flac"),
        [".mp4"] = new("video", "video/mp4"),
        [".mov"] = new("video", "video/quicktime"),
        [".webm"] = new("video", "video/webm")
    };

    internal static MediaFormat? FromPath(string path) => Formats.GetValueOrDefault(Path.GetExtension(path));

    internal static Uri? ParseMediaUrl(string? input) =>
        Uri.TryCreate(input, UriKind.Absolute, out var url)
        && url.Scheme == Uri.UriSchemeHttps && url.HostNameType == UriHostNameType.Dns
        && url.IdnHost.TrimEnd('.').Contains('.') && !url.IsLoopback && url.IsDefaultPort && url.UserInfo.Length == 0
        ? url : null;
}

internal sealed record GeminiMedia(string Type, string Uri, string? MimeType = null);

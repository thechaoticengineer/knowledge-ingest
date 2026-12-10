using System.Text.RegularExpressions;
using Microsoft.AspNetCore.WebUtilities;

namespace KnowledgeIngest.Api;

public sealed record YouTubeSource(string VideoId, string Url)
{
    private static readonly Regex VideoIdPattern = new(@"\A[A-Za-z0-9_-]{11}\z");

    public string Type => "youtube";

    internal static YouTubeSource? Parse(string? input)
    {
        if (!Uri.TryCreate(input, UriKind.Absolute, out var url)
            || url.Scheme is not ("http" or "https")
            || !url.IsDefaultPort
            || url.UserInfo.Length != 0)
        {
            return null;
        }

        string? videoId = null;
        var path = url.AbsolutePath.TrimEnd('/');
        if (url.Host == "youtu.be")
        {
            videoId = path.Length > 1 ? path[1..] : null;
        }
        else if (url.Host is "www.youtube.com" or "youtube.com" or "m.youtube.com")
        {
            if (path == "/watch" && QueryHelpers.ParseQuery(url.Query).TryGetValue("v", out var ids) && ids.Count == 1)
            {
                videoId = ids[0];
            }
            else if (path.StartsWith("/shorts/", StringComparison.Ordinal))
            {
                videoId = path["/shorts/".Length..];
            }
        }

        return videoId is not null && VideoIdPattern.IsMatch(videoId)
            ? new(videoId, $"https://www.youtube.com/watch?v={videoId}")
            : null;
    }
}

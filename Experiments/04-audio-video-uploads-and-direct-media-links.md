# Audio and video uploads and direct media links

## What we tested

Whether the API and Qt Quick app could accept recordings from disk and public
HTTPS media links. We used a short public sample with live Gemini and checked
more input formats with a controlled provider.

## Result

**Local WAV and MP4 files and a public WAV link all completed and returned
transcripts through Gemini. The desktop app submitted both a link and a file
chosen through the system file picker.**

| Test | Result |
| --- | --- |
| WAV and MP4 from disk with live Gemini | Both returned non-empty text |
| Direct WAV link with live Gemini | Job accepted and completed |
| Direct MP3 and MP4 links with a controlled provider | Correct media type, with the MP4 audio track selected |
| M4A and MP4 uploads with a controlled provider | Upload bytes matched and Gemini file state advanced from `PROCESSING` to `ACTIVE` |
| Invalid requests | API rejected the invalid input with the corresponding error |

Regression checks covered existing YouTube requests, the file picker, and
`Ctrl+O`. The MP4 used the same audio as the WAV.
[Public Google sample](https://storage.googleapis.com/cloud-samples-data/speech/hello.wav) ·
[API setup](../README.md#run-the-local-prototype)

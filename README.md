# Knowledge Ingest

Knowledge Ingest turns recordings into transcripts for a larger knowledge system.

## Omarchy desktop app

Knowledge Ingest is a native Qt Quick app for transcribing recordings from files,
public YouTube videos, and direct media links.
It follows Omarchy's theme and offers English, Polish, Danish, and Arabic UI text.

![Knowledge Ingest displaying a sample transcript](apps/desktop/preview.png)

Start the [local API](#run-the-local-prototype) and leave it running on
`127.0.0.1:8080`. Then build and install the app from the repository root:

```bash
apps/desktop/bin/build
cmake --install apps/desktop/build --prefix ~/.local
```

On Arch, the app uses `qt6-base`, `qt6-declarative`, `qt6-svg`, and `qt6-wayland`.
Building it also requires CMake and a C++ compiler.

Open **Knowledge Ingest** from the app launcher. Paste a YouTube or direct media
link, or use **Choose file** to select a recording from disk. Choose **Transcribe**.
The app shows file upload and transcription separately. When the result appears,
you can read, select, or copy the text.
The window checks the status even when another app has focus. Checks pause while
the window is hidden or minimized. If a check fails, **Check again** queries the
same job. Closing the window ends access to the current job in the app.

| Shortcut | Action |
| --- | --- |
| `Enter` in the URL field or `Ctrl+Enter` | Start transcription |
| `Ctrl+O` | Choose a file |
| `Ctrl+Shift+C` | Copy the entire transcript |
| `F1` or `Ctrl+?` | Show or hide shortcuts |
| `Ctrl+Q` or `Ctrl+W` | Close the window |

Run the desktop tests with `apps/desktop/bin/test`.

## First milestone

Deploy a transcription API to Google Cloud Run. Submit one public YouTube URL
with `POST /transcriptions`, then check `GET /transcriptions/{id}` for the job
status and completed transcript. The first experiment will check whether the
YouTube provider preserves the spoken words through the end of a full-length
recording.

The local API also accepts media uploads and direct media links through the same
job endpoint. Each result includes the source, transcript text, and language when
known.

## Run the local prototype

Install the .NET 10 SDK and obtain a [Gemini API key](https://aistudio.google.com/apikey).
From the repository root, save the key once in .NET User Secrets. This Bash
example uses `jq` to pass the key as JSON on standard input:

```bash
read -rs -p 'Gemini API key: ' knowledge_ingest_key
printf '\n'
printf '%s' "$knowledge_ingest_key" | jq -Rs '{GEMINI_API_KEY: .}' |
  dotnet user-secrets set --project apps/api
unset knowledge_ingest_key
```

Run the function in the `Development` environment to load the saved key:

```bash
DOTNET_ENVIRONMENT=Development dotnet run --project apps/api
```

The `GEMINI_API_KEY` environment variable also works and takes precedence over
the saved key when both are set.

In another terminal, submit a public video to the listener on `127.0.0.1:8080`:

```bash
curl -i http://127.0.0.1:8080/transcriptions \
  -H 'Content-Type: application/json' \
  -d '{"source":{"type":"youtube","url":"https://www.youtube.com/watch?v=jNQXAC9IVRw"}}'
```

Upload one file with `multipart/form-data` using the `file` field.

```bash
curl -i http://127.0.0.1:8080/transcriptions -F 'file=@recording.m4a'
```

For a public link to a recording, use `source.type` set to `url`.

```bash
curl -i http://127.0.0.1:8080/transcriptions \
  -H 'Content-Type: application/json' \
  -d '{"source":{"type":"url","url":"https://example.com/recording.mp3"}}'
```

Supported audio formats are MP3, M4A, WAV, and FLAC. Supported video formats are
MP4, MOV, and WebM. Give direct HTTPS links a supported extension in the URL path.
The [Gemini limit for direct links](https://aistudio.google.com/docs/file-input-methods#external-urls)
is 15 MB. The local API uploads files from disk through
[Gemini Files API](https://aistudio.google.com/docs/file-input-methods#file-api),
with a 2 GB limit per file. Gemini processes the audio track of videos. Upload
requests return a job ID once Gemini has prepared the recording and accepted
the transcription.

Expect `202 Accepted` and a `Location` header. Use that path to check the job:

```bash
curl http://127.0.0.1:8080/transcriptions/YOUR_JOB_ID
```

Replace `YOUR_JOB_ID` with the response ID before running the command. Poll every
few seconds while `status` is `processing`. A `completed` response includes
`transcript.text` and `transcript.language`. A `failed` or `cancelled` response
includes `error` and `errorCode`. Submitting the same URL again creates a new
Gemini job.

HTTP error responses also include a `requestId` for matching the server log.
Gemini billing failures return `402` and `gemini_billing_required`. A provider
rate limit returns `429` and `gemini_rate_limited`, with `Retry-After` when Gemini
sends it. Credential or model access issues return `502` and `gemini_access_denied`.
An upstream timeout returns `504` and `gemini_timeout`.
When Gemini reports a quota failure during processing, polling returns the failed
job with `gemini_rate_limited` in `errorCode`.

The job response also exposes `model`, `serviceTier` and `usage` when Gemini
reports them. `usage` includes `inputTokens`, `outputTokens`, `thinkingTokens`
and `cachedInputTokens`. Cached tokens are a subset of input and thinking tokens
are counted separately from output text. Missing metrics are `null`.

The function uses `gemini-3.8-flash` by default. Set `GEMINI_MODEL` to try another
Gemini model that supports your input and background execution. Gemini runs the
transcription remotely. The function keeps job IDs in memory, so submit a new
job after restarting it. Compare the output against the recording to check
verbatim accuracy and coverage, especially for longer videos.

## Chunked transcription experiment

With Python, FFmpeg, and the local API running, split an audio or video recording,
submit its parts, and join the transcripts in the original order.

```bash
python3 tools/transcribe_chunks.py split recording.mp4 experiment
python3 tools/transcribe_chunks.py transcribe experiment --parallel 2
python3 tools/transcribe_chunks.py merge experiment --ai
```

The first part covers `00:00–20:10`, the next covers `20:00–40:10`, and the pattern
continues until the recording ends. The `split` command extracts lossless FLAC
audio. `transcribe` saves each job ID and transcript alongside its part. Running
it again resumes jobs on the same API instance and skips finished transcripts.

`merge` writes `experiment/transcript.txt`. It removes exact word matches at
each join. With `--ai`, Gemini 3.5 Flash-Lite confirms close matches using only
the previous part's ending and the next part's beginning. When the overlap is
uncertain, both excerpts stay in the output. The same Gemini API key works for
the API and the merge tool. Use `--output` to save a second merge for comparison.
[Flash-Lite pricing](https://aistudio.google.com/docs/pricing#gemini-3.5-flash-lite)

Run the chunking tests with `python3 -B -m unittest discover -s tools`.

## Repository layout

The monorepo keeps the API in `apps/api/`, the Omarchy app in `apps/desktop/`,
and the chunking experiment in `tools/`.
It will keep a background audio worker in
`apps/worker/` when needed, and Google Cloud deployment configuration in
`infra/`.

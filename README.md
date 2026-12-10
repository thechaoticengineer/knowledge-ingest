# Knowledge Ingest

Knowledge Ingest turns recordings into transcripts for a larger knowledge system.

## First milestone

Deploy a transcription API to Google Cloud Run. Submit one public YouTube URL
with `POST /transcriptions`, then check `GET /transcriptions/{id}` for the job
status and completed transcript. The first experiment will check whether the
YouTube provider preserves the spoken words through the end of a full-length
recording.

MP3 and other audio uploads can use the same job API and transcript response
when they are added. Each result includes the source identifier, transcript text,
and language when known.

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
Gemini model that supports YouTube input, audio-only video processing, and
background execution. Gemini processes the video's audio track and runs the
transcription remotely. The function keeps job IDs in memory, so submit a new
job after restarting it. Compare the output against the recording to check
verbatim accuracy and coverage, especially for longer videos.

## Repository layout

The monorepo will keep the API in `apps/api/`, a background audio worker in
`apps/worker/` when needed, and Google Cloud deployment configuration in
`infra/`.

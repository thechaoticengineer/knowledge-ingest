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
From the repository root, enter the key at the hidden prompt and start the function:

```bash
read -rs -p 'Gemini API key: ' GEMINI_API_KEY
printf '\n'
export GEMINI_API_KEY
dotnet run --project apps/api
```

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
includes an error. Submitting the same URL again creates a new Gemini job.

The function uses `gemini-3.8-flash` by default. Set `GEMINI_MODEL` to try another
Gemini model that supports YouTube input and background execution. Gemini runs the
transcription remotely. The function keeps job IDs in memory, so submit a new job
after restarting it. Compare the output against the recording to check verbatim
accuracy and coverage, especially for longer videos.

## Repository layout

The monorepo will keep the API in `apps/api/`, a background audio worker in
`apps/worker/` when needed, and Google Cloud deployment configuration in
`infra/`.

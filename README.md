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

## Repository layout

The monorepo will keep the API in `apps/api/`, a background audio worker in
`apps/worker/` when needed, and Google Cloud deployment configuration in
`infra/`.

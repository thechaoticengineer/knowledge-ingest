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

An optional `maxOutputTokens` form field sets a positive output token limit for
that transcription.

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

See [Experiments](Experiments/) for individual test records and results.

The experiment uses Python and FFmpeg. To test Flash-Lite, run a separate API
instance with the model set explicitly.

```bash
DOTNET_ENVIRONMENT=Development GEMINI_MODEL=gemini-3.5-flash-lite \
  dotnet run --project apps/api -- --host 127.0.0.1 --port 8081
```

In another terminal, split an audio or video recording, submit its parts, and
join the transcripts in the original order.

```bash
python3 tools/transcribe_chunks.py split recording.mp4 experiment
python3 tools/transcribe_chunks.py transcribe experiment --api http://127.0.0.1:8081 --parallel 2
python3 tools/transcribe_chunks.py merge experiment --ai
```

The first part covers `00:00–20:10`, the next covers `20:00–40:10`, and the pattern
continues until the audio ends. The `split` command extracts the first audio
track to a temporary FLAC so the part times start at the first audio sample.
`transcribe` caps each new part at **10,000 output tokens** and saves each job
ID and finished transcript alongside its part. Running it again resumes jobs
on the same API instance and skips finished transcripts. Run it with
`--retry-failed` to submit saved jobs that are already failed, cancelled,
or missing, including jobs lost after an API restart. For a fresh comparison
with the cap, split into a new directory.

For Gemini models that reason, the output limit must cover both the
transcript and the thinking tokens. A thinking-heavy run can exhaust the
budget and return an incomplete transcript. Gemini reports the two token
counts separately and charges both at the output rate.
[Gemini token accounting](https://aistudio.google.com/docs/tokens) ·
[Gemini pricing](https://aistudio.google.com/docs/pricing)

`merge` writes `experiment/transcript.txt`. It removes exact word matches at
each join. With `--ai`, Gemini 3.5 Flash-Lite confirms close matches using only
the previous part's ending and the next part's beginning. When the overlap is
uncertain, both excerpts stay in the output. The same Gemini API key works for
the API and the merge tool. Use `--output` to save a second merge for comparison.

### Local Whisper prototype

With FFmpeg, [Voxtype](https://github.com/peteonrails/voxtype/blob/dev/docs/USER_MANUAL.md#voxtype-transcribe-file),
and a Whisper model already installed in Voxtype, transcribe a whole recording
or one of the FLAC parts locally. The default `base` model supports multiple
languages. Set `--language pl` when the recording is in Polish.

```bash
python3 tools/transcribe_chunks.py transcribe-local recording.mp4 local.txt --model base --language pl
```

The command converts the first audio track to mono WAV, runs Voxtype's local
Whisper mode with a temporary configuration, and saves the transcript as UTF-8.
Use `--voxtype-bin` to select an installed Voxtype build, for example
`/usr/lib/voxtype/voxtype-avx2` for the CPU build on Arch.
For a fully local merge of parts, save each transcript next to its FLAC using
the same basename and run `merge`.

On the first five minutes of *Pan Tadeusz*, the installed Whisper Base model
took 35 seconds on a Ryzen 7 6800H with four CPU threads. It had a 29.0% word
error rate on 579 reference words. Every eight-word sequence was unique.
For the same reference verses, Gemini 3.8 Flash scored 0.7% and Flash-Lite
scored 22.5% using their existing hour-long and 20-minute results respectively.
On the hour-long input, Voxtype detected a phrase loop and retried with beam
search. The CPU run was stopped after ten minutes while the retry was still
running. Voxtype 1.3.2's Vulkan build on RTX 3060 aborted after decoding the
first 20-minute part, before the prototype could save a successful transcript.

### One-hour benchmark

The test used the first 60 minutes of Wiktor Korzeniewski's reading of
[*Pan Tadeusz*](https://wolnelektury.pl/katalog/lektura/pan-tadeusz/).
Times include upload. Word error rates use 6,772 reference words from Book I.

| Setup | Time | Estimated Gemini cost | Result |
| --- | ---: | ---: | --- |
| Gemini 3.8 Flash, whole file | 2 min 36 s | $0.137 | 1.70% word error rate |
| Gemini 3.8 Flash, three overlapping parts started together | 1 min 45 s | $0.190 | 1.62% word error rate on the merged transcript |
| Gemini 3.8 Flash, three overlapping parts, two at a time | — | $0.188 | 1.76% word error rate on the merged transcript |
| Gemini 3.5 Flash-Lite, three overlapping parts, two at a time | 5 min 55 s | $0.36 | Two incomplete parts and a gap of about 4 min 45 s in the completed part |

The three simultaneous Flash requests reached the local API in the same
millisecond. All completed on the first attempt with a 20,000-token cap per
part. Splitting took 2.36 s, transcription including uploads took 102.07 s,
and merging took 0.62 s. Gemini reported 85,982 of 90,767 input tokens as
cached. The measured time is for that warm-cache run. The table uses uncached
rates, and the estimated cost at observed cache rates was $0.132.

The merge removed 21 exact duplicate words at the first join. A Flash-Lite
overlap check let it remove another 22 words at the second join. The merged
transcript had 110 word errors in Book I, including 91 substitutions,
15 deletions, and 4 insertions. The reference windows around 20:00 and 40:00
matched 62 of 63 and 71 of 71 words respectively.

The Flash estimate for two parts at a time uses the three completed
transcriptions and one Flash-Lite overlap check. It applies the standard
uncached input rate to their reported token usage. The parts added 678 input
tokens and used 13,675 thinking tokens. The whole-file run used 342 thinking
tokens. The merge removed 21 and 23 duplicate words at the two joins. Matching
exact overlaps alone yielded a 2.10% word error rate.

At the 10,000-token cap, parts 2 and 3 stopped after using 7,048 and 8,229
thinking tokens respectively. Both finished when retried in parallel with
a 20,000-token cap. The observed cost for all five transcription requests and
the merge was $0.269 at the reported cache rates. The measured 3 min 48 s
includes the initial run, parallel retries, and merge.

**Repeated text in the model's output can feed further repetition and turn
into a loop.** In the original Flash-Lite run, before the per-part limit was
added, one eight-word sequence appeared 88 times. Both incomplete jobs
generated 65,521 output tokens each. The split audio matched the source samples
and merging never started. The output cap bounds how many tokens a loop can
consume. A completed status can still contain omissions.
[Flash pricing](https://aistudio.google.com/docs/models/gemini-3.8-flash#pricing) ·
[Flash-Lite pricing](https://aistudio.google.com/docs/models/gemini-3.5-flash-lite#pricing)

A rerun of the first part with the cap completed in 36 seconds and used
6,333 output tokens. It had a 59.0% word error rate over the 2,747 reference
words in the fully recorded verses. The response repeated the same
148-word passage five times, despite Gemini reporting the job as complete.

In a separate Flash 3.8 test, the uploaded audio for the middle part
(`20:00–40:10`) was verified by checksum. With `thinking_summaries: "auto"`,
Gemini returned 19 summary blocks and reported 6,797 thinking tokens. The
summary first describes identifying *Pan Tadeusz* and locating the clip's
opening verses in the Judge's speech about manners. Later blocks follow the verses,
characters, and dialogue through the entire part. The token total covers the
whole request, so the cost of locating the opening remains unknown.
[Gemini thought summaries](https://aistudio.google.com/docs/thinking#summaries)

A follow-up sent the same recording from `02:00` to `60:00` as one file and
used the same prompt and default Gemini 3.8 Flash settings as the full-hour
run. Both runs reported zero cached tokens. Removing the first two minutes
reduced input from 90,089 to 87,089 tokens and increased thinking from 342
to 19,223 tokens. The 58-minute transcription completed in 4 min 4 s,
including upload and file verification. This is one observation for each
starting point.

Three ten-minute clips were drawn within `15:00–45:00` and randomly assigned
to the context variants. The overlaps between pairs were 0, 10, and 19
seconds. All three used Gemini 3.8 Flash with its default thinking level and
a 20,000-token output limit.

| Clip | Context added to the transcription prompt | Thinking tokens | Cached tokens |
| --- | --- | ---: | ---: |
| `34:48–44:48` | None | 0 | 0 |
| `15:17–25:17` | Polish-language audiobook in verse | 0 | 0 |
| `24:58–34:58` | Polish-language audiobook in verse, plus *Pan Tadeusz* and Adam Mickiewicz | 0 | 0 |

All three jobs completed on the first attempt. The baseline already used zero
thinking tokens, leaving the effect of the context hints unresolved on these
clips.

The same context variants were tested on 20-minute clips with five minutes
between starts. The model, thinking level, and output limit matched the
ten-minute test. All three transcriptions completed on the first attempt.

| Clip | Context added to the transcription prompt | Thinking tokens | Cached tokens |
| --- | --- | ---: | ---: |
| `15:00–35:00` | None | 0 | 0 |
| `20:00–40:00` | Polish-language audiobook in verse | 53 | 0 |
| `25:00–45:00` | Polish-language audiobook in verse, plus *Pan Tadeusz* and Adam Mickiewicz | 0 | 0 |

The earlier `20:00–40:10` baseline used 7,427 thinking tokens with a warm
cache. The follow-up from the same start changed the context hint, endpoint,
and cache state. The results leave the individual contribution of each
change unresolved.

A paired follow-up extended each clip to 22 minutes while preserving the start,
prompt, and model settings. The first 20 minutes of decoded audio matched the
previous clips sample for sample. All six requests in the paired comparison
reported zero cached tokens and completed on the first attempt.

| Context variant | 22-minute clip | Thinking tokens at 20 minutes | Thinking tokens at 22 minutes |
| --- | --- | ---: | ---: |
| Base prompt | `15:00–37:00` | 0 | 0 |
| Polish-language audiobook in verse | `20:00–42:00` | 53 | 7,518 |
| Polish-language audiobook in verse, plus *Pan Tadeusz* and Adam Mickiewicz | `25:00–47:00` | 0 | 0 |

The earlier parallel run had 391 and 7,427 thinking tokens for the two
20-minute-10-second parts and 6,213 for the exact 20-minute final part.
The paired follow-up changes both the duration and the closing audio, with
one observation per clip. The trigger for the higher thinking usage remains
undetermined.

A tighter sweep kept the `20:00` start and the Polish audiobook-in-verse
hint. The first 21 min 59 s of decoded audio matched sample for sample in
all three clips. Each request completed on the first attempt with zero
cached tokens.

| Clip duration | End of clip | Thinking tokens |
| --- | --- | ---: |
| 21 min 59 s | `41:59` | 0 |
| 22 min 1 s | `42:01` | 0 |
| 22 min 3 s | `42:03` | 7,542 |

The earlier `42:00` cut with the same prompt used 7,518 thinking tokens.
Across the four cut points the measured counts were 0, 7,518, 0, and 7,542.

Three prompts were tested on the byte-identical `20:00–42:03` clip.
All requests completed and reported zero cached tokens.

| Context added to the transcription prompt | Thinking tokens |
| --- | ---: |
| None | 7,417 |
| Polish-language audiobook in verse | 7,542 |
| Polish-language audiobook in verse, plus *Pan Tadeusz* and Adam Mickiewicz | 46 |

This is one observation per prompt on the same audio.

Run the chunking tests with `python3 -B -m unittest discover -s tools`.

## Compare transcripts in Phoenix

Use the local evaluator to compare saved outputs from different models, prompts,
or chunking settings against the same human-checked reference transcript. Each
run becomes a Phoenix experiment. The evaluator reads UTF-8 text files and
stores references, outputs, and scores in the local Phoenix database.

Start a dedicated Phoenix instance from Bash with [uv](https://docs.astral.sh/uv/)
and Python 3.14:

```bash
(
  unset "${!PHOENIX_@}" || exit
  PHOENIX_HOST=127.0.0.1 PHOENIX_PORT=6006 PHOENIX_GRPC_PORT=0 \
    PHOENIX_ALLOW_EXTERNAL_RESOURCES=false \
    PHOENIX_WORKING_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/knowledge-ingest/phoenix" \
    uv run --no-project --no-env-file --python 3.14 --with arize-phoenix==23.0.0 phoenix serve
)
```

Create a manifest alongside your saved text files, for example `eval.json`:

```json
{
  "dataset": "polish-transcription",
  "references": { "clip-01": "reference.txt" },
  "runs": {
    "gemini-flash": { "clip-01": "flash.txt" },
    "whisper-base": { "clip-01": "whisper.txt" }
  }
}
```

Each run needs a saved transcript for every reference clip. The paths are
relative to the manifest. Use an empty transcript file to score a run that
returned no text. Phoenix dataset names include a fingerprint of the reference
set so experiments using identical references appear together. A change to the
clips or reference text creates a separate dataset.

```bash
uv run --no-project --python 3.14 --with-requirements tools/requirements-eval.txt \
  python -B tools/evaluate_transcripts.py /path/to/eval.json
```

Open the printed Phoenix link to compare runs on the same clips. Both scores
are better when lower. `word_error_rate` is word edits divided by reference
words, so `0.05` means 5%. Its details show substitutions, deletions, and
insertions. `ending_word_omissions` counts consecutive reference words deleted
at the end of the alignment. Scoring normalizes case, punctuation, and whitespace
and preserves Polish diacritics. Replay reads the saved text without calling the
speech models.

Run the evaluation and chunking tests together with:

```bash
uv run --no-project --python 3.14 --with-requirements tools/requirements-eval.txt \
  python -B -m unittest discover -s tools
```

## Repository layout

The monorepo keeps the API in `apps/api/`, the Omarchy app in `apps/desktop/`,
and the chunking experiment in `tools/`.
It will keep a background audio worker in
`apps/worker/` when needed, and Google Cloud deployment configuration in
`infra/`.

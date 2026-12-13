# Overlapping chunks, parallel transcription, and merge

## What we tested

Whether the tool creates ten-second overlaps, runs two jobs at a time, and
merges text in recording order when jobs finish out of order.

## Result

**The 40:15 synthetic recording split at the expected points. Parts two and
three finished before part one, and the final text preserved recording order
and removed duplicate words at the joins.**

| Part | Range | Duration |
| --- | --- | --- |
| 1 | `00:00–20:10` | 20 min 10 s |
| 2 | `20:00–40:10` | 20 min 10 s |
| 3 | `40:00–40:15` | 15 s |

FFprobe verified the FLAC durations. A controlled local API waited for two
simultaneous uploads to verify concurrency. A second run reused the saved
job IDs and transcripts.

A separate live Flash-Lite merge test used synthetic Polish excerpts. The
model confirmed a nine-word overlap and the tool preserved the remaining
text verbatim. [Chunking commands](../README.md#chunked-transcription-experiment)

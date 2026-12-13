# Gemini Flash vs Flash-Lite on an 87:05 YouTube recording

## What we tested

Whether both models could transcribe a long Polish recording through the
closing remarks, and the cost of processing only the audio track. The test
used a public [87:05 YouTube recording](https://www.youtube.com/watch?v=XtMrxqaQoQA)
on December 10, 2026.

## Result

**Gemini 3.8 Flash reached the closing remarks with a 9.3% word edit rate
against the automatic captions. Flash-Lite looped and exhausted its output
budget.**

| Model | Input tokens | Cached input tokens | Text tokens | Estimated cost |
| --- | ---: | ---: | ---: | ---: |
| Gemini 3.8 Flash | 130,713 | Unavailable | 25,592 | $0.1940 |
| Gemini 3.5 Flash-Lite | 130,713 | 127,866 | 65,522 | $0.1685 |

The first Flash-Lite request through the local endpoint returned
`INVALID_ARGUMENT` with unavailable usage. The synchronous retry returned
unfinished JSON, mostly repeating material from the first ten minutes. One
six-word phrase appeared 36 times in the response and once in the captions.
Both responses in the table reported zero thinking tokens. The Flash-Lite
estimate includes the cached input rate.

The comparison ignores case and punctuation. [Original benchmark notes](../docs/experiments/2026-12-10-gemini-flash-lite-polish-transcription.md)

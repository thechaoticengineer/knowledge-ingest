# Flash-Lite token cap and transcription loops

## What we tested

Whether a 10,000-token cap could limit the cost of a repeat loop on the first
`00:00–20:10` part of *Pan Tadeusz*. A short trial with a 100-token cap
checked how the API reports a response cut short by the provider.

## Result

**Gemini respected the cap. The 10,000-token rerun completed in 36 seconds
with 6,333 text tokens, and it repeated the same 148-word passage five times.**

| Trial | Text tokens | Outcome |
| --- | ---: | --- |
| Original run, provider's default cap | 65,521 | Incomplete, with repetition |
| Rerun with a 10,000-token cap | 6,333 | Marked complete, 59.0% word error rate over 2,747 reference words |
| Short trial with a 100-token cap | 86 | API reported `gemini_incomplete_transcript` |

Repeated text can feed further repetition. A cap bounds how many tokens a
loop can consume. Transcript coverage and repetition still require checking
after a completed status. [Original one-hour benchmark](06-pan-tadeusz-one-hour-flash-vs-flash-lite.md)

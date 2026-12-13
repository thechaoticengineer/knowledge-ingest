# Gemini thought summary for the middle chunk

## What we tested

What the provider's optional thought summary would reveal about the extra
reasoning on the `20:00–40:10` part of *Pan Tadeusz*. The request reused the
transcription instruction and the 20,000-token cap, with
`thinking_summaries: "auto"`.

## Result

**The verified middle clip completed with 6,797 thinking tokens and 19
summary blocks. The summary describes recognizing the poem and locating
the clip's first verses in the Judge's speech about manners.**

Later blocks follow the verses, speakers, and scene transitions through
the dispute over the hunting dogs. The total thinking count covers the
whole request. The share spent locating the opening verses remains unknown.
The returned transcript aligned with the middle section, with 4.06% word
error rate over 2,835 reference words in that interval.

The first request used a wrong file identifier picked from concurrent logs
and transcribed the start of the book. Its estimated cost was $0.052. The
reported result comes from a fresh upload whose SHA-256 matched the local
middle clip. [Gemini thought summaries](https://aistudio.google.com/docs/thinking#summaries)

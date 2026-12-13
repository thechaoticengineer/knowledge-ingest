# Gemini Flash vs Flash-Lite on a 22:15 YouTube recording

## What we tested

Whether Flash-Lite could cover a shorter Polish recording and how its accuracy
and cost compared with Flash. The test used the audio track of a public
[22:15 YouTube recording](https://www.youtube.com/watch?v=_-D1JpHjAQA) on
December 10, 2026.

## Result

**Both completed transcripts reached the closing remarks and reported `pl`.
The word edit rate against automatic captions was 6.0% for Flash-Lite and
5.2% for Flash.**

| Attempt | Input tokens | Cached input tokens | Text tokens | Thinking tokens | Estimated cost | Result |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Gemini 3.5 Flash-Lite | 33,462 | 0 | 5,604 | 0 | $0.0240 | Complete |
| Gemini 3.8 Flash, 12,000-token cap | 33,462 | 0 | 4,425 | 7,560 | $0.0700 | Incomplete |
| Gemini 3.8 Flash, 32,000-token cap | 33,462 | 31,866 | 5,806 | 53 | $0.0256 | Complete |

The completed transcripts had 95.5% word-sequence similarity. The total
estimated cost was $0.1196. Pricing the completed Flash retry at the regular
input rate gives $0.0471 at the measured token usage.
[Original benchmark notes](../docs/experiments/2026-12-10-gemini-flash-lite-polish-transcription.md)

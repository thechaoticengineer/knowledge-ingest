# Gemini Flash-Lite for audio-only YouTube transcription

## Setup

On 2026-12-10, we compared `gemini-3.5-flash-lite` with `gemini-3.8-flash` on two
Polish YouTube recordings. The goal was to reduce transcription cost while
preserving coverage of the full recording.

- [87:05 recording](https://www.youtube.com/watch?v=XtMrxqaQoQA)
- [22:15 recording](https://www.youtube.com/watch?v=_-D1JpHjAQA)

The requests used the prototype's transcription prompt, a JSON response with
`text` and optional `language`, and static video processing with
`content_layers: ["audio"]`. The Flash-Lite request that returned usage on the
longer recording and all requests on the shorter recording ran synchronously
against the stable Gemini Interactions API. [Video processing documentation](https://aistudio.google.com/docs/video-understanding#content-layers)

## Results

### 87-minute Polish recording

| Model | Input tokens | Cached input tokens | Output tokens | Estimated cost (USD) | Result |
| --- | ---: | ---: | ---: | ---: | --- |
| Gemini 3.8 Flash | 130,713 | Unavailable | 25,592 | $0.1940 | Reached the closing remarks |
| Gemini 3.5 Flash-Lite | 130,713 | 127,866 | 65,522 | $0.1685 | Incomplete, with repeated passages |

Both responses reported zero thinking tokens. The first Flash-Lite attempt
through the local endpoint failed with `INVALID_ARGUMENT` and returned no
usage data. The synchronous retry hit its output limit at 65,522 reported
output tokens and returned an unfinished JSON response.

The estimates use Standard API rates from the experiment date and exclude the
failed attempt with unavailable usage. The 3.8 Flash estimate uses the regular
input rate for all input tokens. The Flash-Lite estimate uses the regular input
rate for 2,847 tokens and the cached-input rate for 127,866 tokens. The $0.0255
difference is between a complete run and an incomplete run. [Flash-Lite pricing](https://aistudio.google.com/docs/pricing#gemini-3.5-flash-lite) · [3.8 Flash pricing](https://aistudio.google.com/docs/pricing#gemini-3.8-flash)

### 22-minute Polish recording

| Model and attempt | Input tokens | Cached input tokens | Output tokens | Thinking tokens | Estimated cost (USD) | Result |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Gemini 3.5 Flash-Lite | 33,462 | 0 | 5,604 | 0 | $0.0240 | Complete |
| Gemini 3.8 Flash, first attempt | 33,462 | 0 | 4,425 | 7,560 | $0.0700 | Incomplete |
| Gemini 3.8 Flash, retry | 33,462 | 31,866 | 5,806 | 53 | $0.0256 | Complete |

The first 3.8 Flash request exhausted the 12,000-token generation budget, which
includes thinking tokens. The retry raised the budget to 32,000 tokens. The
three requests cost an estimated $0.1196 in total.

Flash-Lite cost about 6% less than the completed 3.8 Flash retry. Pricing the
retry's measured tokens at regular input rates gives $0.0471, in which case
Flash-Lite would be about 49% cheaper. The latter estimate holds token usage
fixed to isolate the effect of caching.

## Quality

The evaluation compared word sequences against YouTube's automatic Polish
captions after ignoring case and punctuation. The word edit rate divides the
number of word edits by the caption word count. Individual discrepancies with
this automated reference require checking the audio.

- On the **87-minute recording**, 3.8 Flash covered the introduction through the
  closing remarks with a 9.3% word edit rate. Flash-Lite produced mostly repeated
  material from the first ten minutes, with sparse matches later in the video.
  One six-word sequence appeared 36 times in the response and once in the
  captions. The response ended before the closing remarks.
- On the **22-minute recording**, both models reached the closing remarks and
  reported `pl`. The transcripts had 95.5% word-sequence similarity. The word
  edit rate against the automatic captions was 6.0% for Flash-Lite and 5.2% for
  3.8 Flash. Most differences were local, including misheard words and filler
  words.

## Conclusion

In a single request, Flash-Lite completed the 22:15 recording. It failed on the
87:05 recording because repeated passages exhausted the output budget. The
maximum reliable duration remains unknown. Use 3.8 Flash for a single request
on a recording like the 87:05 sample.

For longer videos, the next test is to split the recording into 5–10-minute
clips and transcribe each one separately with Flash-Lite. Start with clips from
the beginning and middle of the 87:05 recording using YouTube offsets. Check
coverage, repetition, and cost per clip before testing the full recording as a
sequence of clips. [Gemini clipping documentation](https://aistudio.google.com/docs/video-understanding#clipping-intervals)

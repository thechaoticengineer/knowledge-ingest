# Title and author context on identical audio

## What we tested

Whether adding the work's title and author changes thinking usage for the
same `20:00–42:03` fragment. All three requests used byte-identical audio,
Gemini 3.8 Flash, the default thinking level, and a 20,000-token cap.

## Result

**The title-and-author variant used 46 thinking tokens, compared with
7,542 for the format hint alone and 7,417 for the base prompt. All three
completed with zero cached input tokens.**

| Added context | Input tokens | Text tokens | Thinking tokens |
| --- | ---: | ---: | ---: |
| Base prompt only | 33,164 | 6,677 | 7,417 |
| Polish audiobook in verse | 33,179 | 6,669 | 7,542 |
| Polish audiobook in verse, plus *Pan Tadeusz* and Adam Mickiewicz | 33,192 | 6,917 | 46 |

The title-and-author request used 99.4% fewer thinking tokens than the
format-only request in this comparison. The audio checksums matched and
there was one observation per prompt.
[Exact context wording](13-context-hints-on-ten-minute-clips.md) ·
[Format-only result](16-audio-cut-points-around-twenty-two-minutes.md)

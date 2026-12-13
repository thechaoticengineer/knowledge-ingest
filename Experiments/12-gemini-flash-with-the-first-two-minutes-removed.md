# Gemini Flash with the first two minutes removed

## What we tested

Whether Gemini 3.8 Flash would use more thinking tokens on the same
recording after removing its opening two minutes. Both inputs were sent
as single files with the same base prompt and default model settings.

## Result

**Thinking increased from 342 tokens for the full hour to 19,223 for
`02:00–60:00`, about 56 times as many tokens.**

| Input | Input tokens | Thinking tokens | Text tokens | Time |
| --- | ---: | ---: | ---: | --- |
| `00:00–60:00` | 90,089 | 342 | 18,077 | 2 min 36 s |
| `02:00–60:00` | 87,089 | 19,223 | 17,511 | 4 min 4 s |

Both runs reported zero cached tokens and completed. The cut was verified
by SHA-256 after upload. The 58-minute transcript had 2.08% word error rate
over 6,593 reference words from the included part of Book I. This comparison
has one observation for each starting point.

On the same 6,580 reference words after the cut, the full-hour transcript
made 113 word errors (1.72%) and the trimmed transcript made 137 (2.08%).
[Matched quality comparison](18-thinking-tokens-and-word-accuracy.md#common-section-of-the-full-and-trimmed-recordings)

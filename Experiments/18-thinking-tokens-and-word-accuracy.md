# Thinking tokens and transcript accuracy

## What we tested

Whether more thinking tokens were associated with fewer word errors in
the saved *Pan Tadeusz* experiments. The offline review scored 34 saved
transcripts and merge variants against the published text of Book I.
[Wolne Lektury recording and text](https://wolnelektury.pl/katalog/lektura/pan-tadeusz/)

## Result

**The direction differed across comparisons. On identical 22:03 audio, the
two runs with about 7,500 thinking tokens had 3.32–3.48% word error rate
(WER). The title-and-author run used 46 thinking tokens and had 6.02% WER.
On the shared section of the one-hour recording, the 19,223-token run had
2.08% WER compared with 1.72% for the 342-token run.**

[Error locations within each scored clip](19-error-locations-in-transcripts.md)

## Matched comparisons

The first comparison fixes the audio and varies the context. The second
fixes the prompt and starting point while changing the endpoint by up to
four seconds. Each row within a comparison is scored on the same reference
words. Gemini used its default thinking level throughout.

### Identical 22:03 clip

Shared reference size is 3,073 words.

| Run | Thinking tokens | Word errors | WER |
| --- | ---: | ---: | ---: |
| 22:03, base prompt | 7,417 | 107 | 3.48% |
| 22:03, language and verse hint | 7,542 | 102 | 3.32% |
| 22:03, plus title and author | 46 | 185 | 6.02% |

### Same prompt with endpoints around 22 minutes

Shared reference size is 3,067 words.

| Run | Thinking tokens | Word errors | WER |
| --- | ---: | ---: | ---: |
| 21:59, language and verse hint | 0 | 196 | 6.39% |
| 22 min, language and verse hint | 7,518 | 153 | 4.99% |
| 22:01, language and verse hint | 0 | 208 | 6.78% |
| 22:03, language and verse hint | 7,542 | 96 | 3.13% |

### Common section of the full and trimmed recordings

Shared reference size is 6,580 words.

| Run | Thinking tokens | Word errors | WER |
| --- | ---: | ---: | ---: |
| Flash, whole hour | 342 | 113 | 1.72% |
| Flash, whole recording from 02:00 | 19,223 | 137 | 2.08% |

### Whole hour and the two merges

Shared reference size is 6,772 words.

| Run | Thinking tokens | Word errors | WER |
| --- | ---: | ---: | ---: |
| Flash, whole hour | 342 | 115 | 1.70% |
| Flash, two at a time, merged | 13,675 | 119 | 1.76% |
| Flash, three at once, merged | 14,031 | 110 | 1.62% |

On the identical 22:03 clip, the low-thinking run's extra errors were
mostly substitutions. It had 133 substitutions, compared with 49 and 54
in the two high-thinking runs. The whole-file and merged runs differed
by at most five errors from the whole-file baseline.

These are observed associations. Each individual run can vary, and the
prompt, endpoint, or chunking workflow also varies across these comparisons.

## All scored outputs

WER divides substitutions, omissions, and insertions by the number of
reference words. The comparison ignores case and punctuation. Cut excerpts
use complete verses with a five-second margin at the cut boundaries. Book I
contributes 6,772 reference words to the whole-file and merged scores.
The WER denominator varies with each clip in the table below. The historical
YouTube reports use automatic captions as their reference.

| Saved output | Audio range | Thinking tokens | Errors / reference words | WER |
| --- | --- | ---: | ---: | ---: |
| Flash, whole hour | `00:00–60:00` | 342 | 115 / 6,772 | 1.70% |
| Flash-Lite, part 2 | `20:00–40:10` | 0 | 1,458 / 2,810 | 51.89% |
| Flash-Lite, 90 seconds from the gap | `30:00–31:30` | 0 | 68 / 180 | 37.78% |
| Flash-Lite, part 1 with the cap | `00:00–20:10` | 0 | 1,609 / 2,735 | 58.83% |
| Whisper Base, five minutes | `00:00–05:00` | — | 163 / 574 | 28.40% |
| Whisper Base, 90 seconds | `00:00–01:30` | — | 52 / 104 | 50.00% |
| Flash, two at a time, merged | `00:00–60:00` | 13,675 | 119 / 6,772 | 1.76% |
| Flash, two at a time, exact-match merge | `00:00–60:00` | 13,675 | 142 / 6,772 | 2.10% |
| Flash, two at a time, concatenated | `00:00–60:00` | 13,675 | 163 / 6,772 | 2.41% |
| Flash, three at once, merged | `00:00–60:00` | 14,031 | 110 / 6,772 | 1.62% |
| Flash, three at once, exact-match merge | `00:00–60:00` | 14,031 | 132 / 6,772 | 1.95% |
| Flash, three at once, concatenated | `00:00–60:00` | 14,031 | 153 / 6,772 | 2.26% |
| Flash, two at a time, part 1 | `00:00–20:10` | 83 | 74 / 2,735 | 2.71% |
| Flash, two at a time, part 2 | `20:00–40:10` | 6,953 | 110 / 2,810 | 3.91% |
| Flash, two at a time, part 3 | `40:00–60:00` | 6,639 | 26 / 1,215 | 2.14% |
| Flash, three at once, part 1 | `00:00–20:10` | 391 | 78 / 2,735 | 2.85% |
| Flash, three at once, part 2 | `20:00–40:10` | 7,427 | 102 / 2,810 | 3.63% |
| Flash, three at once, part 3 | `40:00–60:00` | 6,213 | 21 / 1,215 | 1.73% |
| Flash, middle part with thought summary | `20:00–40:10` | 6,797 | 103 / 2,810 | 3.67% |
| Flash, whole recording from 02:00 | `02:00–60:00` | 19,223 | 137 / 6,580 | 2.08% |
| 10 min, base prompt | `34:48–44:48` | 0 | 77 / 1,399 | 5.50% |
| 10 min, language and verse hint | `15:17–25:17` | 0 | 67 / 1,358 | 4.93% |
| 10 min, plus title and author | `24:58–34:58` | 0 | 80 / 1,375 | 5.82% |
| 20 min, base prompt | `15:00–35:00` | 0 | 93 / 2,753 | 3.38% |
| 20 min, language and verse hint | `20:00–40:00` | 53 | 185 / 2,787 | 6.64% |
| 20 min, plus title and author | `25:00–45:00` | 0 | 118 / 2,803 | 4.21% |
| 22 min, base prompt | `15:00–37:00` | 0 | 98 / 3,061 | 3.20% |
| 22 min, language and verse hint | `20:00–42:00` | 7,518 | 153 / 3,067 | 4.99% |
| 22 min, plus title and author | `25:00–47:00` | 0 | 120 / 3,074 | 3.90% |
| 21:59, language and verse hint | `20:00–41:59` | 0 | 196 / 3,067 | 6.39% |
| 22:01, language and verse hint | `20:00–42:01` | 0 | 208 / 3,067 | 6.78% |
| 22:03, language and verse hint | `20:00–42:03` | 7,542 | 102 / 3,073 | 3.32% |
| 22:03, base prompt | `20:00–42:03` | 7,417 | 107 / 3,073 | 3.48% |
| 22:03, plus title and author | `20:00–42:03` | 46 | 185 / 3,073 | 6.02% |

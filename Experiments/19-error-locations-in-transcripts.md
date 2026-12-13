# Where word errors occur in transcripts

## What we tested

Where substitutions, omissions, and insertions occurred in the 34 saved
*Pan Tadeusz* outputs scored in [Experiment 18](18-thinking-tokens-and-word-accuracy.md).
For the three runs on the same fragment from 20:00 to 42:03, we checked
whether prompt context changed errors near the beginning, middle, or end.

## Result

**Adding the title and author raised the total from 107 to 185 errors on
identical audio. The largest increase was in the middle third, from 25 to
61 errors. The last third had the highest error rate under all three
prompts. All three omitted the same final 43 scored words. The language
and verse hint alone reduced total errors to 102.**

## Same 22:03 clip, three prompts

All three runs used the same reference words in each third. Each cell
shows word errors / reference words, followed by word error rate (WER).

| Prompt context | Beginning (20:00–27:21) | Middle (27:21–34:42) | End (34:42–42:03) |
| --- | ---: | ---: | ---: |
| Base prompt | 27 / 983 (2.75%) | 25 / 1,038 (2.41%) | 55 / 1,052 (5.23%) |
| Polish audiobook in verse | 26 / 983 (2.64%) | 22 / 1,038 (2.12%) | 54 / 1,052 (5.13%) |
| Polish audiobook in verse, plus title and author | 45 / 983 (4.58%) | 61 / 1,038 (5.88%) | 79 / 1,052 (7.51%) |

The title and author added 19 errors at the beginning, 39 in the middle,
and 25 at the end compared with the format hint alone. Most of the
increase came from substitutions.

Each run omitted 46 words in the last third. Comparing positions in the
reference showed that 45 omissions were shared by all three runs. These
included the same final 43 scored words, in verses spanning
`41:35.44–41:56.12`, plus two isolated omissions earlier in the third.
The base and title-and-author runs omitted the same 46 words. The
format-only run kept one word those two omitted and omitted a different
word they kept.

This comparison covers one start point and one run per prompt.
The runs with other start points also used different audio for each
prompt, so they cannot isolate a context effect.
[Identical audio and prompt details](17-title-and-author-on-identical-audio.md)

## Same start and prompt, two clip lengths

The 20- and 22-minute runs in each row share a start point and a prompt.
Both scores use only the shared first 20 minutes and the same reference
words. The largest drop was in the last third for all three pairs.

| Prompt context | Start | Beginning errors, 20 → 22 min | Middle errors, 20 → 22 min | End errors, 20 → 22 min |
| --- | --- | ---: | ---: | ---: |
| Base prompt | 15:00 | 10 → 8 | 18 → 19 | 65 → 18 |
| Polish audiobook in verse | 20:00 | 54 → 34 | 51 → 39 | 80 → 32 |
| Verse hint, title and author | 25:00 | 29 → 27 | 22 → 19 | 67 → 15 |

[20- and 22-minute run settings](15-extending-the-same-clips-from-twenty-to-twenty-two-minutes.md)

## Error locations for all scored outputs

We divided each scored audio interval into three equal time windows,
using verse timestamps from the same Book I reference as Experiment 18.
Changes to reference words are assigned by the start time of their verse.
Insertions within the alignment are assigned to the preceding reference
word. The alignment chooses the contiguous transcript span with the fewest
word errors and excludes text outside it. Scoring ignores case and
punctuation and uses complete verses with the same five-second cut margins
as Experiment 18.

The table lists the original clip ranges. For clips that extend past Book
I, the scored interval ends at 49:20.67. Each cell shows errors / reference
words (WER). A dash indicates a third with no reference words. All 34
totals agree with Experiment 18. The highest WER was in the end third in
27 rows and the middle third in seven. Some rows are alternate merges
of the same source transcripts.

| Saved output | Audio range | Beginning | Middle | End |
| --- | --- | ---: | ---: | ---: |
| Flash, whole hour | `00:00–60:00` | 25 / 2,220 (1.13%) | 46 / 2,286 (2.01%) | 44 / 2,266 (1.94%) |
| Flash-Lite, part 2 | `20:00–40:10` | 110 / 907 (12.13%) | 665 / 934 (71.20%) | 683 / 969 (70.49%) |
| Flash-Lite, 90 seconds from the gap | `30:00–31:30` | 7 / 59 (11.86%) | 10 / 65 (15.38%) | 51 / 56 (91.07%) |
| Flash-Lite, part 1 with the cap | `00:00–20:10` | 301 / 820 (36.71%) | 441 / 994 (44.37%) | 867 / 921 (94.14%) |
| Whisper Base, five minutes | `00:00–05:00` | 24 / 137 (17.52%) | 60 / 223 (26.91%) | 79 / 214 (36.92%) |
| Whisper Base, 90 seconds | `00:00–01:30` | — | 9 / 59 (15.25%) | 43 / 45 (95.56%) |
| Flash, two at a time, merged | `00:00–60:00` | 24 / 2,220 (1.08%) | 47 / 2,286 (2.06%) | 48 / 2,266 (2.12%) |
| Flash, two at a time, exact-match merge | `00:00–60:00` | 24 / 2,220 (1.08%) | 47 / 2,286 (2.06%) | 71 / 2,266 (3.13%) |
| Flash, two at a time, concatenated | `00:00–60:00` | 24 / 2,220 (1.08%) | 68 / 2,286 (2.97%) | 71 / 2,266 (3.13%) |
| Flash, three at once, merged | `00:00–60:00` | 25 / 2,220 (1.13%) | 47 / 2,286 (2.06%) | 38 / 2,266 (1.68%) |
| Flash, three at once, exact-match merge | `00:00–60:00` | 25 / 2,220 (1.13%) | 47 / 2,286 (2.06%) | 60 / 2,266 (2.65%) |
| Flash, three at once, concatenated | `00:00–60:00` | 25 / 2,220 (1.13%) | 68 / 2,286 (2.97%) | 60 / 2,266 (2.65%) |
| Flash, two at a time, part 1 | `00:00–20:10` | 4 / 820 (0.49%) | 13 / 994 (1.31%) | 57 / 921 (6.19%) |
| Flash, two at a time, part 2 | `20:00–40:10` | 23 / 907 (2.54%) | 21 / 934 (2.25%) | 66 / 969 (6.81%) |
| Flash, two at a time, part 3 | `40:00–60:00` | 4 / 435 (0.92%) | 12 / 415 (2.89%) | 10 / 365 (2.74%) |
| Flash, three at once, part 1 | `00:00–20:10` | 6 / 820 (0.73%) | 13 / 994 (1.31%) | 59 / 921 (6.41%) |
| Flash, three at once, part 2 | `20:00–40:10` | 20 / 907 (2.21%) | 20 / 934 (2.14%) | 62 / 969 (6.40%) |
| Flash, three at once, part 3 | `40:00–60:00` | 4 / 435 (0.92%) | 12 / 415 (2.89%) | 5 / 365 (1.37%) |
| Flash, middle part with thought summary | `20:00–40:10` | 24 / 907 (2.65%) | 19 / 934 (2.03%) | 60 / 969 (6.19%) |
| Flash, whole recording from 02:00 | `02:00–60:00` | 32 / 2,216 (1.44%) | 64 / 2,193 (2.92%) | 41 / 2,171 (1.89%) |
| 10 min, base prompt | `34:48–44:48` | 9 / 472 (1.91%) | 4 / 487 (0.82%) | 64 / 440 (14.55%) |
| 10 min, language and verse hint | `15:17–25:17` | 7 / 462 (1.52%) | 5 / 461 (1.08%) | 55 / 435 (12.64%) |
| 10 min, plus title and author | `24:58–34:58` | 12 / 450 (2.67%) | 10 / 470 (2.13%) | 58 / 455 (12.75%) |
| 20 min, base prompt | `15:00–35:00` | 10 / 919 (1.09%) | 18 / 916 (1.97%) | 65 / 918 (7.08%) |
| 20 min, language and verse hint | `20:00–40:00` | 54 / 898 (6.01%) | 51 / 928 (5.50%) | 80 / 961 (8.32%) |
| 20 min, plus title and author | `25:00–45:00` | 29 / 918 (3.16%) | 22 / 966 (2.28%) | 67 / 919 (7.29%) |
| 22 min, base prompt | `15:00–37:00` | 9 / 1,010 (0.89%) | 23 / 1,012 (2.27%) | 66 / 1,039 (6.35%) |
| 22 min, language and verse hint | `20:00–42:00` | 38 / 983 (3.87%) | 41 / 1,030 (3.98%) | 74 / 1,054 (7.02%) |
| 22 min, plus title and author | `25:00–47:00` | 27 / 1,012 (2.67%) | 21 / 1,067 (1.97%) | 72 / 995 (7.24%) |
| 21:59, language and verse hint | `20:00–41:59` | 52 / 983 (5.29%) | 54 / 1,030 (5.24%) | 90 / 1,054 (8.54%) |
| 22:01, language and verse hint | `20:00–42:01` | 59 / 983 (6.00%) | 60 / 1,038 (5.78%) | 89 / 1,046 (8.51%) |
| 22:03, language and verse hint | `20:00–42:03` | 26 / 983 (2.64%) | 22 / 1,038 (2.12%) | 54 / 1,052 (5.13%) |
| 22:03, base prompt | `20:00–42:03` | 27 / 983 (2.75%) | 25 / 1,038 (2.41%) | 55 / 1,052 (5.23%) |
| 22:03, plus title and author | `20:00–42:03` | 45 / 983 (4.58%) | 61 / 1,038 (5.88%) | 79 / 1,052 (7.51%) |

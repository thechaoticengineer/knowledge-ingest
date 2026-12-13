# Gemini Flash with three concurrent chunks

## What we tested

How long the same hour of *Pan Tadeusz* took with all three overlapping parts
in flight at once and a 20,000-token cap, and how well the merged result
matched the printed text at the two joins.

## Result

**All three jobs completed on the first attempt. The run took 1 min 45 s
from splitting through merge and had 110 errors over 6,772 words, or 1.62%
word error rate.**

| Clip | Thinking tokens |
| --- | ---: |
| `00:00–20:10` | 391 |
| `20:00–40:10` | 7,427 |
| `40:00–60:00` | 6,213 |
| Total | 14,031 |

All three uploads reached the API in the same logged millisecond. Splitting
took 2.36 s, upload and transcription took 102.07 s, and merging took 0.62 s.
Gemini reported 85,982 of 90,767 input tokens as cached. The estimated cost was
$0.132 at the observed cache rates and $0.190 at the regular input rate.

The merge removed 21 exact duplicate words at the first join. At the second
join, one Flash-Lite call confirmed another 22 duplicate words. That call used
771 input tokens, five text tokens, and zero thinking tokens. The reference
windows at 20:00 and 40:00 matched 62 of 63 and 71 of 71 words respectively.
The 110 errors comprised 91 substitutions, 15 deletions, and four insertions.

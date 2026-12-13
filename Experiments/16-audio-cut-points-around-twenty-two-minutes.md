# Audio cut points around twenty-two minutes

## What we tested

Whether small changes around 22 minutes would reproduce the jump in Gemini
3.8 Flash thinking tokens. Every clip started at `20:00` and used the same
Polish audiobook-in-verse hint and 20,000-token cap.

## Result

**The 21:59 and 22:01 clips used zero thinking tokens. The 22:03 clip used
7,542. All three completed on the first attempt with zero cached tokens.**

| Clip duration | End of clip | Thinking tokens | Word errors | WER |
| --- | --- | ---: | ---: | ---: |
| 21 min 59 s | `41:59` | 0 | 196 | 6.39% |
| 22 min, earlier comparison | `42:00` | 7,518 | 153 | 4.99% |
| 22 min 1 s | `42:01` | 0 | 208 | 6.78% |
| 22 min 3 s | `42:03` | 7,542 | 96 | 3.13% |

The first 21 min 59 s matched sample for sample across the three new inputs.
All four WER scores use the same 3,067 reference words inside the shortest
clip. Thinking usage switched between zero and about 7,500. The higher
thinking runs had fewer errors in this series.
[Matched quality comparison](18-thinking-tokens-and-word-accuracy.md#same-prompt-with-endpoints-around-22-minutes)

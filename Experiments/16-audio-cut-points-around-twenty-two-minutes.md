# Audio cut points around twenty-two minutes

## What we tested

Whether small changes around 22 minutes would reproduce the jump in Gemini
3.8 Flash thinking tokens. Every clip started at `20:00` and used the same
Polish audiobook-in-verse hint and 20,000-token cap.

## Result

**The 21:59 and 22:01 clips used zero thinking tokens. The 22:03 clip used
7,542. All three completed on the first attempt with zero cached tokens.**

| Clip duration | End of clip | Thinking tokens |
| --- | --- | ---: |
| 21 min 59 s | `41:59` | 0 |
| 22 min, earlier comparison | `42:00` | 7,518 |
| 22 min 1 s | `42:01` | 0 |
| 22 min 3 s | `42:03` | 7,542 |

The first 21 min 59 s matched sample for sample across the three new inputs.
Thinking usage switched between zero and about 7,500 in the cuts tested.
[Earlier exact 22-minute run](15-extending-the-same-clips-from-twenty-to-twenty-two-minutes.md)

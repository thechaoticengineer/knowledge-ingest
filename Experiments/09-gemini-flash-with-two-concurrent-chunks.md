# Gemini Flash with two concurrent chunks

## What we tested

Whether splitting the same hour of *Pan Tadeusz* into three overlapping parts
improved accuracy, speed, or cost while keeping Gemini 3.8 Flash and running
two parts at a time.

## Result

**The merged result had 1.76% word error rate, compared with 1.70% for the
whole file. The cost estimate for three successful parts and the merge was
$0.188 at regular input rates, compared with $0.137 for the whole file.**

| Metric | Whole file | Three successful parts |
| --- | ---: | ---: |
| Input tokens | 90,089 | 90,767 |
| Text tokens | 18,077 | 18,197 |
| Thinking tokens | 342 | 13,675 |
| Word errors over 6,772 reference words | 115 | 119 |

Two initial jobs hit the 10,000-token cap after using 7,048 and 8,229 thinking
tokens. Both completed with a 20,000-token cap. The observed run with retries
and cache rates took 3 min 48 s and cost an estimated $0.269. The successful-only
estimate includes the overlap check and prices input at the regular rate.

The merge removed 21 and 23 duplicate words at the two joins. Using only exact
overlaps produced 2.10% word error rate.
[Original whole-file run](06-pan-tadeusz-one-hour-flash-vs-flash-lite.md)

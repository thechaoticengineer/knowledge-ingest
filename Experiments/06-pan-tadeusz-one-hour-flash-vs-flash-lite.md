# Pan Tadeusz for one hour with Gemini Flash and Flash-Lite

## What we tested

Whether Flash-Lite on three overlapping parts, with two jobs running at a
time, could match Flash on the whole file in accuracy and elapsed time. The
input was the first hour of Wiktor Korzeniewski's reading of *Pan Tadeusz*.
[Wolne Lektury audio and text](https://wolnelektury.pl/katalog/lektura/pan-tadeusz/)

## Result

**Flash completed in 2 min 36 s at an estimated $0.137. The Flash-Lite
run took 5 min 55 s at an estimated $0.364, with one job marked complete
out of three.**

| Variant | Thinking tokens | Outcome |
| --- | ---: | --- |
| Gemini 3.8 Flash, whole file | 342 | 115 word errors across 6,772 reference words in Book I, or 1.70% WER |
| Gemini 3.5 Flash-Lite, part 1 | 0 | Incomplete after 65,521 text tokens |
| Gemini 3.5 Flash-Lite, part 2 | 0 | Marked complete, with a gap of about 4 min 45 s |
| Gemini 3.5 Flash-Lite, part 3 | 0 | Incomplete after 65,521 text tokens |

One eight-word sequence appeared 88 times in a Flash-Lite response. The
decoded chunks matched the source sample for sample. The tool stopped before
merging. Cost estimates use the reported token usage.

A diagnostic rerun of 90 seconds from the gap completed in about 11 seconds
and produced 467 text tokens. The word error rate was about 43.3% over 208
reference words from that interval.
[Flash pricing](https://aistudio.google.com/docs/models/gemini-3.8-flash#pricing) ·
[Flash-Lite pricing](https://aistudio.google.com/docs/models/gemini-3.5-flash-lite#pricing)

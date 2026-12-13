# Local Whisper Base with Voxtype

## What we tested

Whether the installed multilingual Whisper Base in Voxtype could transcribe
files locally and how its output compared with Gemini on the same Polish
verses.

## Result

**The first five minutes of *Pan Tadeusz* took 35 seconds on a Ryzen 7 6800H
using four CPU threads. Whisper had a 29.0% word error rate across 579
reference words.**

| Model | Word error rate on the same reference verses |
| --- | ---: |
| Whisper Base via Voxtype | 29.0% |
| Gemini 3.5 Flash-Lite, from the earlier 20:10 result | 22.5% |
| Gemini 3.8 Flash, from the earlier hour-long result | 0.7% |

Every eight-word sequence in the five-minute Whisper transcript was unique.
On the hour-long input, Voxtype detected a phrase loop and retried with beam
search. We stopped the CPU run at about 10 min 23 s during that retry.

Voxtype 1.3.2 with Vulkan on the RTX 3060 aborted with a memory error after
decoding the first 20:10 part. Short WAV and MP4 inputs completed through the
CPU prototype. [Local prototype commands](../README.md#local-whisper-prototype)

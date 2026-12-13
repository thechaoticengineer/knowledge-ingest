# Extending the same clips from twenty to twenty-two minutes

## What we tested

Whether adding two minutes at the end would change thinking usage. Each
variant kept its previous start, prompt, and API settings. The first 20
minutes of decoded audio matched the earlier files sample for sample.

## Result

**Thinking rose from 53 to 7,518 tokens for the clip starting at 20:00.
The other two variants stayed at zero. All six jobs completed with zero
cached input tokens.**

| Context | Extended clip | Thinking at 20 min | Thinking at 22 min | WER at 20 min | WER at 22 min |
| --- | --- | ---: | ---: | ---: | ---: |
| Base prompt only | `15:00–37:00` | 0 | 0 | 3.38% | 1.63% |
| Polish audiobook in verse | `20:00–42:00` | 53 | 7,518 | 6.64% | 3.77% |
| Polish audiobook in verse, plus title and author | `25:00–47:00` | 0 | 0 | 4.21% | 2.18% |

Within each row, both WER scores use the same reference verses from the
shared first 20 minutes. The baseline, language-and-verse, and title-and-author
pairs used 2,753, 2,787, and 2,803 reference words respectively. WER improved
in all three pairs, including the two with zero thinking tokens in both runs.
[Previous twenty-minute trials](14-context-hints-on-twenty-minute-clips.md) ·
[Scoring method](18-thinking-tokens-and-word-accuracy.md#all-scored-outputs)

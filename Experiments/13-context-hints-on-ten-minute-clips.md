# Context hints on ten-minute clips

## What we tested

Whether giving Gemini 3.8 Flash the language, format, title, or author
changes its thinking usage. Three ten-minute clips were drawn within
`15:00–45:00` of *Pan Tadeusz* and randomly assigned to the prompt variants.

## Result

**All three clips completed on the first attempt with zero thinking tokens
and zero cached input tokens.**

| Clip | Added context | Input tokens | Text tokens | Thinking tokens | Word errors / reference words | WER |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `34:48–44:48` | Base prompt only | 15,089 | 3,125 | 0 | 77 / 1,399 | 5.50% |
| `15:17–25:17` | Polish audiobook in verse | 15,104 | 2,966 | 0 | 67 / 1,358 | 4.93% |
| `24:58–34:58` | Polish audiobook in verse, plus title and author | 15,117 | 3,262 | 0 | 80 / 1,375 | 5.82% |

The pairs overlapped by 0, 10, and 19 seconds. All three used the default
thinking level and a 20,000-token cap. The base prompt already used zero
thinking tokens. The quality scores cover different verses in each variant.
[Scoring method](18-thinking-tokens-and-word-accuracy.md#all-scored-outputs)

The format hint was `This is a Polish-language audiobook of a work written in verse.`
The title-and-author variant appended `This is an excerpt from Pan Tadeusz by Adam Mickiewicz.`

# Context hints on ten-minute clips

## What we tested

Whether giving Gemini 3.8 Flash the language, format, title, or author
changes its thinking usage. Three ten-minute clips were drawn within
`15:00–45:00` of *Pan Tadeusz* and randomly assigned to the prompt variants.

## Result

**All three clips completed on the first attempt with zero thinking tokens
and zero cached input tokens.**

| Clip | Added context | Input tokens | Text tokens | Thinking tokens |
| --- | --- | ---: | ---: | ---: |
| `34:48–44:48` | Base prompt only | 15,089 | 3,125 | 0 |
| `15:17–25:17` | Polish audiobook in verse | 15,104 | 2,966 | 0 |
| `24:58–34:58` | Polish audiobook in verse, plus title and author | 15,117 | 3,262 | 0 |

The pairs overlapped by 0, 10, and 19 seconds. All three used the default
thinking level and a 20,000-token cap. The base prompt already used zero
thinking tokens, leaving the effect of the hints unresolved.

The format hint was `This is a Polish-language audiobook of a work written in verse.`
The title-and-author variant appended `This is an excerpt from Pan Tadeusz by Adam Mickiewicz.`

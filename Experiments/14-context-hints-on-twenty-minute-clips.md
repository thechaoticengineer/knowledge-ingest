# Context hints on twenty-minute clips

## What we tested

Whether the [same three context hints](13-context-hints-on-ten-minute-clips.md)
would affect thinking usage on 20-minute fragments with five minutes between
starts. The model remained Gemini 3.8 Flash at its default thinking level
with a 20,000-token cap.

## Result

**The three jobs completed on the first attempt and used 0, 53, and 0
thinking tokens. All three reported zero cached input tokens.**

| Clip | Added context | Input tokens | Text tokens | Thinking tokens | Word errors / reference words | WER |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `15:00–35:00` | Base prompt only | 30,089 | 5,977 | 0 | 93 / 2,753 | 3.38% |
| `20:00–40:00` | Polish audiobook in verse | 30,104 | 6,736 | 53 | 185 / 2,787 | 6.64% |
| `25:00–45:00` | Polish audiobook in verse, plus title and author | 30,117 | 6,076 | 0 | 118 / 2,803 | 4.21% |

The earlier `20:00–40:10` run used 7,427 thinking tokens with a warm cache.
The two observations differ in endpoint, prompt, and cache state.
[Earlier parallel test](10-gemini-flash-with-three-concurrent-chunks.md) ·
[Scoring method](18-thinking-tokens-and-word-accuracy.md#all-scored-outputs)

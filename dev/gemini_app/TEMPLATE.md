# Packet: <id>

Status: ready
Model: Gemini Pro (Thinking). Deep Research: no
Attach: `<id>.bundle.txt` (build with `python -I dev/gemini_app/pack.py <id>`)
Answer goes in: `<id>.answer.md`
Feeds: <wave / task this informs>

## Files

```files
# globs relative to the repo root, one per line
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing part of a C++ mod for the game Dirt Town. The attached bundle contains the source, and every line has
a number. Cite locations as `path:line` using those numbers. Do not guess at code that is not in the bundle.

<context, task, constraints>

### Answer format

<a table or list, a length limit, and a confidence level (high/medium/low) for each item>

# Chinese localization and an illustrated quick start

Discussion notes from 19 December 2026. A player asked for a Chinese version of Survey and Design. These ideas are unscheduled and carry no release commitment.

## Start with a player task

Ask whether the player reads Simplified or Traditional Chinese and whether they'd be interested in trying a short tutorial. Could they make their first level pad and tell where to add or remove dirt without someone walking them through it?

An illustrated Chinese quick start could help even while the controls are in English. Keep the exact on-screen English labels beside the translated instructions so players can find the buttons. Use the [first pad walkthrough](../../docs/GUIDE.md#your-first-level-pad) as a pilot.

1. Show where to click in **EDIT > DRAW > NEW PAD**, then highlight **2 corners** and **Level**. A close crop would help here.
2. Show the diagonal preview before the second click. Explain which click sets the height and how to cancel.
3. Reuse the [selected corner](../../docs/images/first_pad_edit.jpg). Ask how much dirt to add. The mark is 10.54 m, the ground is 10.26 m, so the answer is 0.28 m of fill.
4. Reuse the [view from the pad](https://github.com/SRP1612/dirttown-survey-design/blob/v1.0.0.1/docs/images/quick_start_pad.jpg). Point to **HERE** and explain how the reading changes as the player walks from fill to cut.

The current guide references 49 distinct pictures and has roughly 27,000 words. The [manual builder](../../docs/build_manual.py#L127) already uses Markdown image descriptions for visible captions and alt text. Translate those captions independently of the image files. Keep each picture next to the step it explains. Use numbers or arrows with explanations in the caption so one image works across languages. Keep the essential action and result in text too.

Share terrain, overlay and geometry pictures across editions. For dense menus, use a localized crop only if the player struggles to match the controls. Retake those crops when the relevant UI changes. Check readability at actual PDF and web sizes. If this works, try a road profile and a cut/fill map next. The full guide, website, release notes and optional tools can stay in English initially.

## In-game feasibility and delivery

The [Dirt Town Trainer package notes](https://github.com/veilednet/DirtTownTrainer/blob/main/package.py) describe following the game's language and using game fonts for Chinese, Japanese and Korean. Investigate how it works. S&D still needs its own in-game test with real Chinese labels on the slip, a map button, a wrapped tooltip and a world label. Check for missing characters, clipping and line breaks, especially with numbers and units. [Our wrapping code](../../mod/src/word_wrap.h) relies heavily on spaces.

Keep one normal download and one DLL. Try a shared set of translation files bundled in the ZIP or compiled into the DLL. Prefer the game's language when detectable, allow an override and fall back to English for missing entries. Keep control IDs, configuration keys, saved designs, exports and multiplayer data stable. Check separately what the loader lets us translate for the [84 settings](../../mod/mod.toml).

Most of the initial engineering work is finding English text throughout the UI and separating it from program logic. Inventory it before estimating. If the pilot works, cover the HUD, map, radial menus, quantities, shortcuts, tooltips and warnings. Consider this after 1.0.

## Translation quality and upkeep

Use an LLM for drafts with screenshots, the relevant code, space limits and a reviewed surveying glossary. For example, distinguish road gradient from design elevation and being on grade. Have a fluent player check the actual actions, especially cut versus fill, warnings and undo. Record approved wording for reuse.

Track new and changed English strings. Preserve reviewed translations, flag stale entries and check placeholders, hotkeys, units, missing glyphs and overflow. Each language adds ongoing review and layout work. Consider German, French, Brazilian Portuguese, Spanish, Polish, Japanese, Korean or the other Chinese script as requests and reviewers emerge.

## Questions for next time

- Is the player's main obstacle finding the controls, understanding the live readings, or both?
- Would an illustrated quick start solve enough of that problem on its own?
- Who could review the terminology and test a Chinese UI as the mod changes?

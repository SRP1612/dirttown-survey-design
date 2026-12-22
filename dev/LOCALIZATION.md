# Localization pilot for [issue 51](https://github.com/SRP1612/dirttown-survey-design/issues/51)

This branch starts with Simplified Chinese. Confirm the requested script with the player before expanding coverage. English is the default. Choose **Settings > Units & HUD > Language (pilot)** or set `language = zh-CN` in the existing INI. Both hosts load the same compiled messages. No external language pack or game language detection is required.

## Working together

- **OpenAI** owns English source keys, UI and font integration, settings, generated output and tests. Give each key a specific meaning, including where it appears, available space and the action it describes. Keep IDs, evidence, bindings, units, format strings, settings keys and serialized data outside translated text.
- **Claude** drafts [Simplified Chinese](../mod/src/locales/zh-CN.toml) against [English](../mod/src/locales/en.toml). Copy the exact current English wording into `source` when reviewing a translation. Edit only the translation catalog for wording changes. Record ambiguity for a fluent player. The integration owner regenerates the header.
- **Player review** should cover cut versus fill, the choice of 场坪 for pad, and whether 已达标高 makes the tolerance clear. The pilot uses 需挖 and 需填 for how much to dig or add here. Reserve 挖方 and 填方 for volumes. Keep elevation distinct from slope and from the action of levelling points.

## Adding a message

1. Add a descriptive key in English. Use plain text. Keep `##` identifiers and number formatting in code. Use `l10n::Resolve` during drawing, and use its returned face for measurement and rendering. For map buttons use `LocalTool` with the original control ID.
2. Add a translation with its source wording. Unknown keys fail validation. Missing or stale entries compile as English and are listed by the generator. `--strict` requires coverage of the catalog only. It cannot find hardcoded strings elsewhere in the mod.
3. Regenerate and commit [messages.h](../mod/src/messages.h) with the catalogs. The build and native test runner check that the header matches. To add another language, append its code to `LOCALES` in [locales.py](../mod/locales.py), add the matching TOML and update help and tests. Keep English first.

~~~powershell
python -I mod/locales.py --write
python -I mod/locales.py --strict
python -I dev/test_locales.py
.\mod\tests\run_tests.bat mapview_test
~~~

## What to verify in game

Follow [display.language](CHECKLIST.md#simplified-chinese-language-pilot) on both hosts. Test with English and Chinese game settings, and record the available glyphs and any clipped text. The mod checks the preferred face and other faces in the current game atlas. If no single face covers a label, it displays English. The Microsoft YaHei test loads a font into a disposable ImGui context only. It cannot establish what fonts Dirt Town provides.

The ten pilot messages cover New pad, the shape toggle and its tooltip, and the HERE row. Most text remains in English. Check the live fonts and review the wording before widening the pilot to other map readings, warnings, radial menus and world labels. See the [original research](research/localization_2026-12-19.md) for the proposed walkthrough and scope.

# Localization pilot for [issue 51](https://github.com/SRP1612/dirttown-survey-design/issues/51)

This pilot uses Simplified Chinese. The original requester's script preference and fluent review are still open. English is the default. Choose **Settings > Units & HUD > Language (pilot)** or set `language = zh-CN` in the existing INI. Both hosts load the same compiled messages. No external language pack or game language detection is required.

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
.\mod\tests\run_tests.bat test_guide_test
.\mod\tests\run_tests.bat mapview_test
.\mod\tests\playtest_integration.bat
~~~

## What to verify in game

Follow [display.language](CHECKLIST.md#simplified-chinese-language-pilot) on both hosts. Test with English and Chinese game settings, and record the available glyphs and any clipped text. The mod checks the preferred face and other faces in the current game atlas. If no single face covers a label, it displays English. The Microsoft YaHei test loads a font into a disposable ImGui context only. It cannot establish what fonts Dirt Town provides.

The 100 messages cover the Draw menu, shared snapping and draft actions, pad shapes and heights, road locks, direction and parallel offsets, their tooltips and basic drawing prompts, plus the slip's position, heading, selected target, bearing, design height, expanded point coordinates and HERE readings. Check both shapes at normal and narrow widths. Keep punctuation with the preceding character, degree signs with angles and 按 Enter 键 together when it fits.

For [drawing checks](CHECKLIST.md#rotate-a-level-pad), compare the same draft in en and zh-CN. Verify the New pad tooltip shows the configured Undo shortcut. Confirm 旋转 changes the rectangle orientation while 上坡方向 controls the slope. Check 标高偏移 with a negative value in both unit systems. Check that 撤回上一点 removes one draft point, 取消绘制 clears the draft before exiting on a second click, and right-click on the map does both. A fluent reviewer should check that 撤销 clearly refers to undoing the finished placement.

For fluent review, select a point on a slope and stand away from it. Compare 地面标高 (ground under you), 所选点设计标高 (selected point height) and 当前位置 (local cut or fill). Check 朝向 for camera or travel heading versus 方位角 for the bearing to the point. Compare 设计点 in S&D with 标桩 in game stake mode. Confirm 施工放样 works for the stakeout heading. Keep compass abbreviations, units, point names and IDs unchanged.

For [road locks](../docs/GUIDE.md#place-a-point-precisely), compare the first-point and missing-preview warnings. Right-click each lock in both unit systems. Try a length of 10 ft, a grade of -2%, an invalid bearing of 361° and a valid 360°. Check the popup stays open after rejection and that Lock and Enter both work. Confirm 锁定标高 sets an elevation, 等高 matches the previous point, and 反向 reverses the draft without changing automatic links. Check that 向左偏移 and 向右偏移 describe placing a copy, with the original road still in place. Review these terms with a fluent player.

Most other text remains English, including More point info itself, source controls, bank and volume details, destination names, preview measurements, Apply, most validation errors, radial menus and world labels. Check live fonts and review wording before expanding further. See the [original research](research/localization_2026-12-19.md) for the proposed walkthrough and scope.

# In-game localization

Choose **Settings > Units & HUD > Language (pilot)** or set `language` in the existing INI. English (`en`) is the default and fallback. Both hosts use the same compiled messages, including the German (`de`) and Simplified Chinese (`zh-CN`) previews.

A French draft (`language = fr`) covers the beta messages in [fr.toml](../mod/src/locales/fr.toml). It is a machine draft with no fluent review and no in-game check. Long rows, accents in the game fonts and the narrow panels at 1280x800 need checking first. The [French review sheet](../docs/fr-review.html) is ready for a fluent speaker. There is no French guide yet.

## German preview

Review [German](../mod/src/locales/de.toml) against the current English source. Keep commands short and use informal singular instructions. Use *Planum* for a pad, *Pflock* for a stake, *Entwurf* for the design and *Skizze* for an unfinished drawing. Distinguish *Steigung* along a road, *Querneigung* across it and *Überhöhung* in a bend. Keep binding names and the decimal point used by input fields.

On each host, follow `display.language` and compare **ABTRAG** above the target with **AUFTRAG** below it. Check **IM SOLL** for a difference under 3 cm. Try a named road, an umlaut and ß, then restore **Einstellungen > Einheiten & HUD > Sprache (Test) > en**. Check narrow controls and the actual game fonts. Catalog validation cannot establish fit or fluent wording. The bilingual review sheet below covers Chinese only.

## Simplified Chinese pilot for [issue 51](https://github.com/SRP1612/dirttown-survey-design/issues/51)

### In-game translation progress

All 14 planned groups have a source pass on `feature/localization-51`. That pass grew from 748 to 3,147 paired messages. This count measures extracted messages. Every row still needs in-game review in both editions.

| Area | Groups covered | What to compare in English and zh-CN |
|---|---|---|
| Files and co-op | Import and export · Multiplayer owners and sharing | Compare the two folders, terrain mismatch, counts, 10-second Add and Plant confirmations and the guest view of live rules versus an imported copy. |
| Map editing | Elements and legend actions · Point menu and properties · Multiple selection and bulk edits | Search by name and kind. Check codes and names, map and world visibility, lock, point menu, Set all versus Offset and the three-second deletion prompt. |
| Road and pad tools | Alignment, transitions and banking · Ramps and grading · Pad boundaries and interiors · Baking, copying and subdivision | Check a fitted join, signed bank, a large ramp change, convex fallback, interior markers, locked destinations and the preview before planting. |
| Field work | Survey, overlay and bottom toolbar · Tracking, passes and limiter · Machine Inspector and switching | Compare the survey date and depth mode, rebound toolbar hints, pass offset, braking and manual release, sample counts and the solo restriction. |
| Controls | On-foot radial menus · Keys, rebinding and in-game help | Try both pages, cancel a move, release to select, switch to the controller picker and reject a reserved shortcut. Compare F1 with the HUD key card. |

Unknown or truncated compound messages can still fall back to English. Keep unrecognized history labels and player-entered names intact. Check the remaining file-reader and save diagnostics in context before treating them as instructions. Preserve diagnostics, native loader toasts, player data, commands, colour identifiers, units and bindings. Record the exact screen, language and triggering action for each untranslated player instruction seen during live review.

### Follow-up audit

World labels now share cut/fill and bend explanations with the map and slip. Compare a reduced bend joined on a tangent, a short bank with each high side, signed grade bands, the height keypad and the footer during a drag, snap, ramp confirmation and clear-all timeout. Check that a narrow map drops the grade before the snap and that owner data and key names survive the language switch.

Both radial pages now use translated measurements and road-snap previews. Check the radius cap, automatic grade break, overlap and missing road hints. Compare bake spacing, bank limits, selected stakes, extra coverage, clipped triangles and a multiline planting plan before confirmation. Switch languages without changing the underlying plan. Repeat imports with locked colours and skipped stakes. Verify a generated Undo step keeps colour names and the rebound shortcut.

The source audit matched all 166 distinct single-literal Say calls in survey_design.cpp to map and HUD captions or explicit notices. This excludes formatted calls and messages assembled elsewhere. The follow-up after `d41e10a` adds 178 result templates plus file-reader and import confirmation handling. Check signed offsets, failed and partial operations, loop order, locked colours, grade and bank limits, survey dates and replacement counts. Exercise a malformed colour on a known line, a terrain mismatch and a single replacement with differing pad trim. Compare the launch key with the ADD and PLANT buttons. Verify the filename, raw colour and invalid value survive unchanged. The native regression cases added for these changes still need the playtest thread.

The follow-up after `7261228` covers all 46 project action labels and 26 fixed game-stake actions, plus generated history for named ramps, selections, colours and new or extended roads and pads. Confirm Undo and Redo show the same action before and after a language switch. Include a partial Undo with blocked coordinates, creation with a size or offset, a split refusal, a missing original stake and a bake refusal with a suggested section. Compare the HUD with the map banner. Check the original label and numeric fields in logs. Test a rebound shortcut, a rejected edit step and a cut-off message.

The map follow-up after `b31e8f2` covers generated Properties readings and key hints, grade and ramp confirmation, named ramps, pad and fork joins, planting destinations, legend hints, drag and selection feedback, the vehicle footprint and superelevation graph. Compare English with zh-CN on the same road. Check a manual loop and unlinked stick, two different vertical transition lengths, the ground placeholder, and a saved ramp after editing. Switch languages before swapping occupied planting colours. Verify that the original names, counts, units, bindings and selection survive. Inspect clipping in the graph legend, long hints and narrow Properties panel. These are source changes only.

## Builder handoff

Use the clean tip of `feature/localization-51` in `survey_design_l10n`. Include the follow-up work after `b94a0f3`, starting with `fa4f00a` and continuing through the map readings and Properties changes. Preserve the active playtest checkout. The owner assigned compilation and packaging to the playtest thread or designated builder.

From this checkout run the following in order, recording exit codes and the source revision. Stop on a failure. Earlier work-in-progress binaries and native results do not verify this tip.

~~~powershell
git status --short --branch
git rev-parse HEAD
python -I mod/locales.py --strict
python -I dev/translation_review.py --check
python -I dev/checklist.py
.\mod\tests\run_tests.bat
.\mod\tests\playtest_integration.bat
.\mod\build.bat both
.\mod\tests\standalone_smoke.bat
Get-FileHash -Algorithm SHA256 mod/build/survey_design.dll, mod/build/standalone/version.dll
~~~

Confirm the native map test exercises the test atlas with Microsoft YaHei. Check missing-glyph fallback first, then hidden IDs, dynamic element names, guest permissions and each row above. Keep live gameplay, fluent review, release decisions and any sharing separate.

## Working together

- **OpenAI** owns English source keys, UI and font integration, settings, generated output and tests. Give each key a specific meaning, including where it appears, available space and the action it describes. Keep IDs, evidence, bindings, units, format strings, settings keys and serialized data outside translated text.
- **Claude** drafts [Simplified Chinese](../mod/src/locales/zh-CN.toml) against [English](../mod/src/locales/en.toml). Copy the exact current English wording into `source` when reviewing a translation. Edit only the translation catalog for wording changes. Record ambiguity for a fluent player. The integration owner regenerates the header.
- **Player review** should cover cut versus fill, the choice of 场坪 for pad, and whether 已达标高 makes the tolerance clear. The pilot uses 需挖 and 需填 for how much to dig or add here. Reserve 挖方 and 填方 for volumes. Keep elevation distinct from slope and from the action of levelling points.

## Invite corrections

Run `python -I dev/translation_review.py` from the checkout root to regenerate the [GitHub Pages review sheet](../docs/zh-CN-review.html) and its identical offline copy in `mod/build/zh-CN-review.html`. Check the tracked version with `python -I dev/translation_review.py --check`. The homepage links to the sheet. The live site changes when the release process updates the `site` branch. This standalone bilingual sheet contains the current English and Chinese draft, five context questions, stable message IDs and a copyable reply form. It has no submission or storage service. Reviewers can reply where they found the invitation or comment on [issue 51](https://github.com/SRP1612/dirttown-survey-design/issues/51). They can review one phrase without installing the mod. Regenerate after wording changes.

The same command writes the [French sheet](../docs/fr-review.html) and its offline copy `mod/build/fr-review.html`. It asks five French context questions and marks short labels that may not fit on screen. It leaves out the private beta's point sharing messages, listed in `PRIVATE` and `PRIVATE_PREFIXES`, so the file can be posted publicly. Add new sharing messages there. The homepage does not link to it until French ships in a public release.

Keep suggestions separate from approved terms. Check the action in context and ask a second speaker about conflicting meanings, especially cut and fill, cancel and undo, and continuing an existing road. Apply accepted wording to the catalog, rerun checks and report which suggestions changed the draft. Sharing a playable build follows the [owner-first beta process](RELEASING.md#private-volunteer-betas).

## Adding a message

1. Add a descriptive key in English. Use plain text. Keep `##` identifiers and number formatting in code. Use `l10n::Resolve` during drawing, and use its returned face for measurement and rendering. For map buttons use `LocalTool` with the original control ID.
   Static `Ui` entries without slots form a sorted exact-caption index. The lookup ignores hidden ImGui suffixes for display only. Duplicate English captions in this index fail generation. Use explicit messages for ambiguous words such as Pad in a controller table. Keep user names and numeric bindings out of caption lookup.
2. For a dynamic line use `l10n::Format` or `l10n::Compose`. Pass values formatted by C++ into numbered slots such as `{0}` and `{1}`. The catalog check permits reordering while preserving every slot and its count. Give each complete line one face for measurement, wrapping and drawing. Keep engine diagnostics in English. [Drawing warnings](../mod/src/drawing_reason.h) match known messages at display time and show the original when a pattern changes.
3. Add a translation with its source wording. Unknown keys fail validation. Missing or stale entries compile as English and are listed by the generator. `--strict` requires coverage of the catalog only. It cannot find hardcoded strings elsewhere in the mod.
4. Regenerate and commit [messages.h](../mod/src/messages.h) with the catalogs. The build and native test runner check that the header matches. To add another language, append its code to `LOCALES` in [locales.py](../mod/locales.py), add the matching TOML and update help and tests. Keep English first.

~~~powershell
python -I mod/locales.py --write
python -I mod/locales.py --strict
python -I dev/test_locales.py
python -I dev/translation_review.py --check
python -I dev/test_translation_review.py
.\mod\tests\run_tests.bat test_guide_test
.\mod\tests\run_tests.bat mapview_test
.\mod\tests\playtest_integration.bat
~~~

## What to verify in game

Follow [display.language](CHECKLIST.md#german-and-simplified-chinese-language-previews) on both hosts. Test with English and Chinese game settings, and record the available glyphs and any clipped text. The mod checks the preferred face and other faces in the current game atlas. If no single face covers a label, it displays English. The Microsoft YaHei test loads a font into a disposable ImGui context only. It cannot establish what fonts Dirt Town provides.

Earlier groups cover the File menu, sharing instructions, snapshot status, project recovery, design checks and correction tips, all six map settings groups, road profiles, Layers, map and world visibility, guest access hints, Full and Lite views, Quantities, cut/fill layers, earthwork readings and coverage warnings, map navigation, Measure, design sources, Undo and Redo, Units & HUD, expanded point and banking information, the Draw menu, shared snapping and draft actions, pad shapes and heights, road locks, direction and parallel offsets, the destination picker, tooltips, snap and cursor measurements, Apply, drawing prompts and common refusals, plus the slip's position, heading, selected target, bearing, design height, expanded point coordinates and HERE readings. Check both shapes at normal and narrow widths. Keep punctuation with the preceding character, degree signs with angles and 按 Enter 键 together when it fits.

For [file sharing](CHECKLIST.md#export-a-layout-from-each-source), open 文件 > 如何分享 in all three modes. Check shortcuts after rebinding and with no binding. Check the recovery section in S&D points and the distinction between 导出 and 导出设计 in multiplayer. Verify the same revision, survey progress and filename survive a language switch. A fluent player should check whether 一致 makes sense for a matching view even when the host has a newer snapshot. Compare 添加 and 放置标桩 with their distinct confirmation buttons within ten seconds. Check both folder filters and rejected files. Native toasts, technical failure details and logs retain their original wording.

For [design checks](CHECKLIST.md#locate-a-steep-leg), switch languages with the same report open. Compare the error, warning and advisory counts, the colour or element ID and the units. Have a fluent reviewer check the difference between 高 and 低 at a join and the two grade thresholds. Hover for a correction hint, then click and verify the selected points. Repeat with a locked colour.

For [drawing checks](CHECKLIST.md#rotate-a-level-pad), compare the same draft in en and zh-CN. Verify the New pad tooltip shows the configured Undo shortcut. Confirm 旋转 changes the rectangle orientation while 上坡方向 controls the slope. Check 标高偏移 with a negative value in both unit systems. Check that 撤回上一点 removes one draft point, 取消绘制 clears the draft before exiting on a second click, and right-click on the map does both. A fluent reviewer should check that 撤销 clearly refers to undoing the finished placement.

For fluent review, select a point on a slope and stand away from it. Compare 地面标高 (ground under you), 所选点设计标高 (selected point height) and 当前位置 (local cut or fill). Check 朝向 for camera or travel heading versus 方位角 for the bearing to the point. Compare 设计点 in S&D with 标桩 in game stake mode. Confirm 施工放样 works for the stakeout heading. Keep compass abbreviations, units, point names and IDs unchanged.

For [road locks](../docs/GUIDE.md#place-a-point-precisely), compare the first-point and missing-preview warnings. Right-click each lock in both unit systems. Try a length of 10 ft, a grade of -2%, an invalid bearing of 361° and a valid 360°. Check the popup stays open after rejection and that Lock and Enter both work. Confirm 锁定标高 sets an elevation, 等高 matches the previous point, and 反向 reverses the draft without changing automatic links. Check that 向左偏移 and 向右偏移 describe placing a copy, with the original road still in place. Review these terms with a fluent player.

On a narrow map, compare Auto, an empty colour, a locked row and continuing a road in both languages. Confirm the banner still agrees with the selected code or colour. Compare a 90° rotated pad and a sloped pad over uneven ground. Check the area, corner heights, highest cut and fill depths and the sign of the offset. Try overlapping a stake, drawing a crossing outline and inserting a point on the draft with Ctrl. Verify the reason, units, point numbers and corrective action. Check the preview clears the panel and legend.

Compare the highlighted source on the map and slip. Test a solo switch in each direction, the multiplayer restriction, and a draft awaiting a game save. Check that the history buttons show the actual shortcuts and leave step names intact. Select a banked bend to distinguish 路面横坡 at your position from 弯道超高 at the bend. Compare angle, outside rise, width, speed and minimum radius in both unit systems. In 测量, reverse the endpoints to check signed rise and grade. Check that 设置 > 单位与 HUD > 语言（试行） > en restores English.

Compare 工程量 with Quantities on the same design. Change 允许偏差 in both directions. Confirm 未达标区域 uses that tolerance. Check that switching the comparison surface under 图层 > 挖填方 leaves the totals alone. Compare 剩余挖方 and 剩余填方 with the detailed slip in both unit systems. Confirm 富余 means surplus cut and 不足 means more fill is needed. Compare missing footprint and slope readings with clipped slopes. Verify the host code stays unchanged.

Open 图层 and compare 自动 with a fixed 等高距 at different zoom levels. Change 地面 under 不透明度 to 50% and back. Compare the six vehicle previews and the current grade thresholds. Confirm that hiding a colour on the map excludes its points from picking and snapping while hiding it in the world leaves the map alone. Check host and guest editing permissions. Compare 完整 and 精简 in both languages, including the 小地图线条 switch.

In 设置 compare 默认平曲线半径 with 竖曲线半径 and confirm their help distinguishes bends from crests. Check ft and mph entry against the metric limits in the tips. Verify the tracking hint uses the current binding, 强制动 and 柔和制动 retain their configured values, and host design settings stay disabled. Check that the instructions name Auto sync when following automatically and Close snapshot for a manual snapshot. In 纵断面 compare the coloured lines, chainage, grade signs, selected elevation and edited stretch labels. Check Edit, View, locked and guest states. Restore English without changing units or geometry.

Identifiers and original names are preserved. Unknown diagnostics stay in English. Check live fonts on the release candidate and collect corrections through the review sheet. See the [original research](research/localization_2026-12-19.md) for the proposed walkthrough and scope.

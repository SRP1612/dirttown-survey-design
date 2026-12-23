# Guide, website and Nexus media

Use the [documentation skill](../.agents/skills/survey-design-documentation/SKILL.md) and the [case inventory](CHECKLIST.md). The [1.2 gallery order and captions](nexus/gallery-1.2.0.0.toml) retain the [1.1 examples](nexus/B004-highlights-draft.md) and add the section, project, measurement and subdivision previews. Review stills at print size as well as on screen. Keep raw evidence and the WIP reference in private storage.

## Running shot list

Use the [English guide](../docs/GUIDE.md) for English frames and the [Chinese supplement](../docs/GUIDE.zh-CN.md) for Chinese frames. Keep matched pairs under one shot ID. For bilingual rows the destination points to the Chinese example, with the English topic linked from the case inventory. The English cut and fill pair is under [Survey slip](../docs/GUIDE.md#survey-slip).

Keep one row per useful view or matched comparison, in capture priority order within each screen. Carry IDs across releases. Reopen the same row when a change affects its proof. Use the [case](CHECKLIST.md) for detailed prerequisites and the [batch](checklist/RUNS.md) for grouping. A case can have several independent shots.

- **Review** means a change may have opened a gap. Check the current UI, existing illustrations and [private captures](#search-existing-captures-before-recording) first. Drop the request if the step reads clearly without another image.
- **Capture** means a useful view is missing. **Replace** means the previous view teaches an obsolete state. Record the reason and exact visible difference. Keep unusable media private.
- **Done** means a reviewed asset is in place. Record its filename and check the linked destination. Keep build, time, crop and evidence references on the private sheet. A photo never closes a gameplay or UI test.

| Shot ID | Status | Screen | Case | Change or gap | Setup and visible proof | Destination |
|---|---|---|---|---|---|---|
| lowboy-trial | Capture | Map | road.lowboy | Prototype only | Pin a tractor and trailer by the exit of a 20 m bend on a narrow road. Show the band turning red at the edge with its labels, then flip the route at the same zoom. | [Design vehicle and grades](../docs/GUIDE.md#design-vehicle-and-grades) |
| language-pilot | Capture | Field | display.language | Simplified Chinese pilot | Review the earlier pad capture for clipping and retake with both slip views. Show the translated language setting with en and zh-CN visible and both shape tooltips with punctuation and Enter visible. Compare ELEV, DESIGN, expanded coordinates and HERE in both languages on the same sloped pad. Include cut and fill. | [zh-CN · 安装与常用按键](../docs/GUIDE.zh-CN.md#安装与常用按键) |
| bottom-controls | Done | Map | map.navigate | Toolbar with Passes | `map_passes_depth.png` shows Tracking, Passes, World, Depth, Detail and HUD. | [The toolbar](../docs/GUIDE.md#the-toolbar) |
| import-language | Capture | Map | share.preflight | Chinese file preview | Compare 添加 and 放置标桩 with the same counts, mismatch and confirmation window. Show the line number for an invalid colour and the replacement count beside a trim difference. | [zh-CN · 联机与文件](../docs/GUIDE.zh-CN.md#联机与文件) |
| owners-language | Capture | Player | owners.permissions | Chinese owner rules | Show host and guest views with one restricted colour. Exclude player identities. | [zh-CN · 联机与文件](../docs/GUIDE.zh-CN.md#联机与文件) |
| edit-language | Capture | Map | edit.multiselect | Chinese point tools | Include a named legend row, the point menu, offset, level and bulk delete count. Show the moving selection count, coordinates and distance in feet. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| road-language | Capture | Map | road.ramp | Chinese road grading | Compare a banked join and marked ramp before and after confirmation. Include the graph edge labels, the current bank reading and a saved ramp with its edited marker. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| pad-language | Capture | Map | pad.outline | Chinese pad controls | Show interior and boundary markers, convex fallback and the bake preview colour order. Compare a spacing refusal and a multiline stake plan in both languages. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| field-language | Capture | Player | machine.limiter | Chinese tracking | Compare Survey, overlay and bottom controls with the pass and limiter status. | [zh-CN · 工程量详情与设置](../docs/GUIDE.zh-CN.md#工程量详情与设置) |
| inspector-language | Capture | Player | machine.inspect | Chinese machine tools | Show the picker, F8 count and controller headings with names masked. | [zh-CN · 工程量详情与设置](../docs/GUIDE.zh-CN.md#工程量详情与设置) |
| controls-language | Capture | Player | radial.actions | Chinese wheel and key help | Show both pages, a cancelled move and a reserved key in the F1 editor. Include the radius limit and a failed road snap. | [zh-CN · 安装与常用按键](../docs/GUIDE.zh-CN.md#安装与常用按键) |
| source-language | Capture | Field | source.switch | Chinese source selection | Show the same highlighted source in both places and compare the autosave countdown in en and zh-CN. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| slip-bank-language | Capture | Field | display.slip | Expanded point details | Select a banked bend, stand in the transition and show the cross slope and selected bank together in zh-CN. Check the minimum radius warning fits. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| history-language | Capture | Map | edit.history | Undo and Redo in Chinese | Capture a named ramp and a grouped height edit with a rebound shortcut in both languages. Include a partial Undo notice and an empty history tooltip. | [zh-CN · 安装与常用按键](../docs/GUIDE.zh-CN.md#安装与常用按键) |
| measure-map | Capture | Map | map.measure | Chinese measurement footer | `measure_leg.png` and `measure_centreline.png` show the English examples. Repeat in zh-CN with the measurement footer visible for both the snapped leg with rise and grade and the full highlighted road. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| quantities-menu | Done | Map | survey.report | Fixed ground samples | `ground_change.png` shows the age, survey coverage, 0/512 changed and 0.3% complete. Keep `quantities_report_menu.jpg` for the B018 PDF only. | [Check a pass](../docs/GUIDE.md#check-what-is-left-after-a-pass) |
| ground-recheck | Capture | Map | survey.report | Changes after grading | Compare unchanged counts at Fit and zoom. On the same patch show a positive count after grading and zero after refresh with the new age. Capture Samples unavailable for recheck separately from missing footprint readings. | [Check a pass](../docs/GUIDE.md#check-what-is-left-after-a-pass) |
| add-drafts | Done | Map | draw.add | Start a road or pad | `add_to_drafts.jpg` shows the new choices and existing elements. `add_road_preview.jpg` shows the first point and Finish in Draw. | [S&D elements](../docs/GUIDE.md#independent-sd-elements-solo-only) |
| report-window | Done | Map | survey.window | Move and fold the report | `report_collapsed.jpg` and `report_restored.jpg` show the title control. `earthwork_section.jpg` shows the moved window after panning and zooming. | [Earthwork report](../docs/GUIDE.md#earthwork-report) |
| report-language | Capture | Map | survey.report | Simplified Chinese report | Pair the same project in English and zh-CN with matching units and no selection. Include the title, section hint, refresh control, net haul and last row. Check the warning wraps without stranded punctuation. | [zh-CN · 道路区段](../docs/GUIDE.zh-CN.md#道路区段) |
| earthwork-project | Done | Map | survey.report | Progress by element | `earthwork_project.jpg` shows measured road and pad percentages, warnings, density, units and project totals. | [Earthwork report](../docs/GUIDE.md#earthwork-report) |
| section-delivery | Done | Map | survey.section | Order fill for two legs | `section_delivery.png` shows R03.2 to R03.4, 40.3 m³ of fill and 64.5 t to bring in. Compare the longer range below and the whole-road row on the slip. | [Earthwork report](../docs/GUIDE.md#earthwork-report) |
| section-two-roads | Done | Map | survey.section | Disabled section | `section_two_roads.png` and `section_unavailable_zh.png` show the two different road codes and the resulting Whole project view with Road section disabled. | [zh-CN · 道路区段](../docs/GUIDE.zh-CN.md#道路区段) |
| earthwork-section | Done | Map | survey.section | Selected bend | `earthwork_section.jpg` shows the selected endpoints beside the matching range, fill estimate, density and coverage warning. | [Earthwork report](../docs/GUIDE.md#earthwork-report) |
| selection-fold | Done | Map | edit.multiselect | Recognise a folded group | `selection_folded_en.png` and `selection_folded_zh.png` show the same two R03 points still selected after switching languages with the list closed. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| selection-box | Replace | Map | edit.multiselect | Direction changes selection | The earlier `multi_select.jpg` only showed a count. Show ADD and REPLACE with the same starting selection, then the scrolled list and hover ring. For the folded list in both languages see selection-fold. | [Selecting several points](../docs/GUIDE.md#selecting-and-editing-several-sticks) |
| point-menu | Done | Map | edit.pointmenu | Menu near the bottom | `point_menu_corner.png` shows the lower-right menu for R08.7 with Select none above the game toolbar. | [The toolbar](../docs/GUIDE.md#the-toolbar) |
| settings-language | Capture | Map | display.language | Chinese Settings | Show all six headings, both bucket limiter choices and the configured tracking shortcut. Compare the ft and mph hints with their input units. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| checks-language | Capture | Map | road.check | Chinese design checks | Show 检查设计 with a steep leg and a mismatched join. Capture the height correction tip and the selected endpoint at narrow width. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| profile-language | Capture | Map | road.profile | Chinese road profile | Compare 纵断面 at the same crest in en and zh-CN. Include both grades, the axes, selected elevation and locked hint. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| layers-language | Capture | Map | map.layers | Chinese layer controls | In 图层 show the requested and drawn 等高距, a vehicle preset, 地面 50% and 设计 100%. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| visibility-language | Capture | Map | map.legend | Chinese visibility controls | Compare the two Chinese hide commands on the same legend row. Keep the world swatch visible. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| layers-menu | Replace | Map | map.layers | Earlier map used Centre on me and Fit design | Open Layers with Me, Fit, View and Edit visible. Show the contour and opacity controls. | [Read a busy map](../docs/GUIDE.md#read-a-busy-map) |
| bend-area | Done | Map | bake.restore | Extra area inside a bend | `bake_coverage_notice.png` and `bake_orange_bend.png` show 42 Red stakes and 2,553.8 of 6,248.9 ft² in orange. `bake_confirm.png` shows the controls after Switch to Edit. | [Read the preview](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| spacing-pair | Capture | Map | bake.section | Spacing refusal on a selected section | `spacing_warning.png` and `spacing_locator.png` show a whole road. Select two endpoints on a dense bend and preview just that section. Show the gap and minimum, then Show on map with the red pair visible. | [Bake a section](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| road-colours | Capture | Map | bake.divide | Join between two stake colours | `bake_colour_counts.png` shows the ordered counts. Select one point on a long open road and choose Pads > Auto subdivide road. Zoom in to show the join with both colour labels legible. Cancel. | [Split a long road](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| shorter-section | Done | Map | bake.section | Recovery after refusal | `bank_section_advice.png` suggests points 1–5 to avoid the steep leg at 6–7. `bank_section_count.png` and `bank_section_preview.png` show the shorter R02 preview with 34 Red stakes. | [Bake a section](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| trim-warning | Done | Map | bake.restore | Pad max edge hides faces | `bake_coverage_notice.png` shows the 3 m limit as 9.84 ft. Only 3 of 60 triangles remain visible. Hold Grade uses the entire pad. | [Full pad](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| notch-preview | Done | Map | bake.whole | Notch filled in preview | `notch_warning.png` and `notch_game_preview.png` show the warning and the bridge across the notch in View. Compare the six-point outline in `notch_after_cancel.png`. | [Full pad](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| view-edit | Capture | Map | edit.view | View protects edits | Hold the same road point and zoom. Show the same command disabled in View and available in Edit, with the active mode visible. | [Toolbar](../docs/GUIDE.md#the-toolbar) |
| clear-group | Capture | Map | edit.multiselect | Right-click clears selection | With placement off, show the group count then the same points unselected after clicking empty ground with the right button. Exclude unrelated deletion messages. | [Editing](../docs/GUIDE.md#editing-on-the-map) |
| shared-colour | Capture | Map | edit.identity | Colours repeat after eight elements | Open Elements in a nine-element S&D project. Show the ninth code and the distinct IDs of two roads with one colour. | [Elements](../docs/GUIDE.md#independent-sd-elements-solo-only) |
| pad-notch | Capture | Map | pad.outline | Existing loop hides the notch | Use the private loop for framing. Compare Outline and hull on a clear notch with Properties, boundary circles and an interior diamond verified more than 1 m inside. | [Pad shape](../docs/GUIDE.md#how-pads-take-their-shape) |
| loop-profile | Capture | Map | road.loop | Closing leg | On a closed S&D road show the numbered last leg and Profile returning to point 1. | [Loops](../docs/GUIDE.md#loop-roads-ctrlnum7) |
| vehicle-turn | Capture | Map | road.vehicle | Turning clearance | Pin the design vehicle on a tight bend. Show its arrow, turning circle, preset and R min warning. | [Design vehicle](../docs/GUIDE.md#design-vehicle-and-grades) |
| auto-bank | Review | Map | bank.angle | Manual wheel only shows one angle | Check Properties on the same fitted bend at manual zero and Auto. Keep the high-side arrow visible where applicable. | [Bank](../docs/GUIDE.md#banked-curves-superelevation) |
| keys-hint | Replace | Map | keys.rebind | Right-click hint changed | Open Keys F1 with default controls and show the current cancellation hint in context. | [Keys](../docs/GUIDE.md#change-keys) |
| mouse-preset | Capture | Map | keys.radial | Mouse presets | Open Change keys. Show the selected preset, hold button and radial key together. | [Change keys](../docs/GUIDE.md#change-keys) |
| replace-stakes | Capture | Map | share.plant | Existing stakes at risk | On a disposable solo copy in Game stakes, preview an occupied destination under File > Import. Show replaces, colour and count with neutral names. Stop before confirmation. | [Copy](../docs/GUIDE.md#copy-between-game-stakes-and-sd-points) |
| language-grade | Done | Field | display.language | Translated survey slip | `here_cut_en.png` and `here_cut_zh.png` show red cut. `here_fill_en.png` and `here_fill_zh.png` show blue fill. Each pair matches position and reads 3.28 ft on P06. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| minimap-lines | Capture | Map | display.slip | New minimap setting | Show Minimap lines in Settings > Units & HUD. Close the map after each change and compare the same road and pad with lines on and off. Restore the original setting. | [Survey slip](../docs/GUIDE.md#survey-slip) |
| slip-modes | Capture | Field | display.slip | New minimap and slip views | [Website clip](../docs/media/survey-slip.mp4) shows Full, Lite and Minimap only at the same bend, with HERE in Lite. For the guide, capture the three views with both a road and a pad visible. Keep the north marker, scale and heading visible. | [Survey slip](../docs/GUIDE.md#survey-slip) |
| key-card | Replace | Field | keys.card | Beta heading in old shot and new slip shortcut | Show the full current key card, Ctrl+Home, Ctrl+Shift+Home, Ctrl+End and the radial hint on a clean public-facing build. | [Key card](../docs/GUIDE.md#key-card) |
| shared-point-labels | Review | Field | display.labels | A road and pad can share a point location | In Everything, frame the road ID before and after revealing the pad, then select the pad. Keep both IDs, grade lines and the selected crosshair readable. Check motion in the recording. | [Detail modes](../docs/GUIDE.md#detail-modes-ctrlf2) |
| road-detail | Capture | Field | display.roads | Two new world views | From one camera on a bend, pair Alignment only with Road only. Show the same yellow centreline, then its cut/fill ribbon, without coloured stake lines, labels or pads. | [Detail modes](../docs/GUIDE.md#detail-modes-ctrlf2) |
| width-reset | Capture | Field | radial.road | Leg adjustment already illustrated | On foot compare individual leg widths before and after Road width resets them. Show the distinct Leg width choice. | [Wheel](../docs/GUIDE.md#adjust-one-leg-on-foot) |
| bank-cross | Capture | Field | bank.angle | Target and local slope differ | Stand on a banked transition. Expand More point info and show BANK and CROSS in degrees with the high side. | [Bank](../docs/GUIDE.md#banked-curves-superelevation) |
| host-road | Review | Map | road.coop | Host edits after an autosave | Show Game stakes, Multiplayer and the 4 m whole road width. Compare the same endpoint before and after Unlink. Exclude player names. | [Selected stick](../docs/GUIDE.md#the-selected-stick-card-top-right) |
| guest-tools | Capture | Player | road.coop | Guest map availability | Select a road. Show grey Edit with its host tooltip, width and Tracking. In Pads compare grey bake actions with active Open snapshot. Exclude player names and paths. | [Guest experience](../docs/GUIDE.md#guest-experience) |
| guest-wheel | Capture | Player | road.coop | Guest wheel permissions | Aim at a road stake on an allowed colour. Show the grey editing wedges on both pages, host hint and Select or Cancel centre. Exclude player names. | [On-foot radial menu](../docs/GUIDE.md#on-foot-radial-menu) |
| files-language | Capture | Map | project.conflict | Chinese recovery guidance | Hover the unlinked draft warning, then show 恢复项目 in 文件 > 如何分享. Exclude local paths. | [zh-CN · 联机与文件](../docs/GUIDE.zh-CN.md#联机与文件) |
| guest-match | Capture | Player | design.sync | Guest snapshot | On the guest screen show MATCH and the revision with names and file paths excluded. | [Snapshot](../docs/GUIDE.md#send-or-open-a-multiplayer-snapshot) |
| guest-auto | Capture | Player | design.auto | Automatic Steam sync | Pair host and guest File menus after a bank change. Show Auto sync, revision, guest MATCH and live rules, then matching Original HOST codes. Hide identities. | [Automatic sync](../docs/GUIDE.md#automatic-sync-on-steam) |
| guest-rejoin | Capture | Player | design.auto | Rejoining can change the guest number | On the same Steam site compare Ctrl+G before and after a slot change. Show the new number and Live host rules, then File with Auto sync on, MATCH and the current host revision. Exclude identities. | [After rejoining](../docs/GUIDE.md#automatic-sync-on-steam) |
| guest-owners | Capture | Player | owners.permissions | Guest number and permissions | Compare Ctrl+G before and after Read again. Show the current number, unknown permissions and an imported copy. Exclude identities. | [Guest experience](../docs/GUIDE.md#guest-experience) |
| guest-share | Capture | Player | design.sync | Multiplayer help in Chinese | In zh-CN show How to share, Export design and Open snapshot, then compare the revision and 设计视图 result with en. Hide names and file paths. | [zh-CN · 联机与文件](../docs/GUIDE.zh-CN.md#联机与文件) |
| seat-list | Capture | Player | machine.choose | Solo selector | Park and open the selector. Show available rows and previous seat. | [Switch machines](../docs/GUIDE.md#switch-machines-in-solo-play) |
| vehicle-register | Capture | Player | machine.register | New registration and control status | Show Add vehicle with edge width and guidance status. Re-enter the same seat and show Local. Compare with a supported automatic blade. | [Tool calibration](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) |
| boom-response | Capture | Player | machine.response | Test a lever-driven boom | Show raise and lower readings, the explicit start action and Tested height on the slip. | [Tool calibration](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) |
| bucket-coupler | Capture | Player | machine.coupler | Change a PC900 bucket | Compare the Reviewed tool, width and tracking mode before and after a swap. | [Tool calibration](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) |
| tool-sweep | Capture | Player | machine.sweep | Automatic calibration | Show the remap, moving axis with stop shortcut, review and the resulting tracking mode on a disposable solo site. | [Calibration](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) |
| blade-edge | Capture | Player | machine.tracking | Edge allowance | Show the tracking target, edge readings and GAME HOLD OFF in the same view. | [Tracking](../docs/GUIDE.md#sd-contour-tracking-ctrlt) |
| blade-midpoint | Capture | Player | machine.coverage | K11 side plate below the cutting edge | Show the centred, tilted blade and road edges from above, then the same view with tracking rearmed and Game Hold off. | [Tracking](../docs/GUIDE.md#sd-contour-tracking-ctrlt) |
| blade-warning | Capture | Player | machine.coverage | K11 tracking an unreachable cut and a steep bank | Show the slip during SETTLING, then OFF PLANE with signed centre or tip error and each verified limit. Include the blade and track position. | [Tracking](../docs/GUIDE.md#sd-contour-tracking-ctrlt) |
| bake-menus | Done | Map | bake.restore | Road actions in Pads | `pads_road_actions.png` shows Bake roadway to game pad and Auto subdivide road available in View. Create S&D pad is disabled. `bake_elements.jpg` shows Elements on a different job. | [Choose the road](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| bake-count | Done | Map | bake.restore | Result after planting | Red pad with 90 stakes and Undo hint. `bake_result.jpg` | [Confirmation](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| bake-bend | Done | Field | bake.restore | Same bend before and after | Match the truck and camera for the 90-stake bake. `bake_before.jpg` and `bake_after.jpg` | [Walk the bend](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) |
| bank-wheel | Done | Field | bank.angle | Manual angle | Point 2 at 11.5°. `bank_wheel.jpg` | [Bank](../docs/GUIDE.md#banked-curves-superelevation) |
| bake-action | Done | Field | bake.restore | Work-site result | Player, stakes and grid together. `bake_field.jpg` | [Nexus gallery](nexus/gallery-1.2.0.0.toml) |
| quantities-language | Capture | Map | survey.quantities | Chinese quantities | Compare 工程量 and Quantities at the same tolerance. Include 刷新工程量, a stale result and missing or clipped readings. | [zh-CN · 工程量与完成度](../docs/GUIDE.zh-CN.md#工程量与完成度) |
| slip-clear | Done | Field | edit.navigate | Bilingual S&D selection notice | `slip_clear_en.png` and `slip_clear_zh.png` show the same pair cleared on foot. The Game stakes notice still needs its own check. | [zh-CN · 工程量详情与设置](../docs/GUIDE.zh-CN.md#工程量详情与设置) |
| slip-summary-key | Done | Field | survey.remaining | Short-screen shortcut replaces Esc | `slip_clear_en.png` and `slip_clear_zh.png` show the default shortcut on the detailed slip. See slip-summary-warnings for the result. | [zh-CN · 工程量详情与设置](../docs/GUIDE.zh-CN.md#工程量详情与设置) |
| slip-summary-warnings | Done | Field | survey.remaining | Full summary puts warnings above point guidance | `slip_summary_en.png` and `slip_summary_zh.png` show the hide shortcut, remaining quantities, completion, all three warnings and HERE at 1280 × 800 with R03.2 and R03.4 selected. | [zh-CN · 工程量与完成度](../docs/GUIDE.zh-CN.md#工程量与完成度) |
| slip-road | Done | Field | survey.remaining | Full slip on a short screen | `slip_road_en.png` and `slip_road_zh.png` show the original amount for R03, Remaining, completion and all three warnings. The crops exclude the scroll hint. Different endpoint pairs on the same road. | [zh-CN · 工程量详情与设置](../docs/GUIDE.zh-CN.md#工程量详情与设置) |
| earthwork-language | Capture | Field | survey.remaining | Summary, detail and signed balance | At 1280 × 800 pair the summary and detail in both languages with the same selection and with none. Include the warning rows and compare signed map balance with 富余 or 不足 in matching units. See slip-summary-warnings for matched selected summaries and slip-road for the whole-road totals. The latter use different endpoint pairs. | [zh-CN · 工程量详情与设置](../docs/GUIDE.zh-CN.md#工程量详情与设置) |
| tint-language | Capture | Map | survey.shading | Chinese cut and fill | Show 图层 > 挖填方 with the ground comparison, depth bands and bold zero line visible. | [zh-CN · 测量与挖填](../docs/GUIDE.zh-CN.md#测量与挖填) |
| cut-map | Done | Map | survey.shading | Current toolbar adds Pads | Keep both cut and fill visible on the approach and the four-yard site. `map_cutfill_curved.jpg` and `site_balance.jpg` | [Volumes](../docs/GUIDE.md#volumes-ctrlb) |
| stake-crest | Done | Map | road.profile | Earlier profile toolbar | Keep both grades, crest and corresponding blue road visible. `stake_profile.jpg` | [Profile](../docs/GUIDE.md#road-profile) |
| bank-plot | Done | Map | bank.runoff | Earlier Elements toolbar | Show the bank diagram and three bends together. `loop_bank.jpg` | [Banking](../docs/GUIDE.md#banked-curves-superelevation) |
| rotated-pad | Capture | Map | draw.rectangle | Chinese drawing toolbar | Match the English `pad_two_corners.jpg` in zh-CN with rotation at 90°, both-corner instructions and dotted preview visible. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| road-destination-language | Capture | Map | draw.road | Chinese drawing destination | Show the selected road beside Auto, a locked row and a continuing road. Match the resulting banner to the legend. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| snap-warning-language | Capture | Map | draw.snap | Chinese spacing warning | Capture a refused snap and the corrected preview in feet, including the original name and minimum gap. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| pad-preview-language | Capture | Map | draw.rectangle | Chinese corner readings | Show the same rectangle in en and zh-CN with dimensions, area, design elevation and both corner depths legible beside the panel. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| road-locks-language | Capture | Map | draw.snap | Chinese road locks | Frame the four locks and the length popup in zh-CN at narrow width. Show the 10 ft value after confirmation and compare the bearing limits in en. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| road-offset-language | Capture | Map | draw.offset | Chinese parallel copies | Show both offset buttons and the 6 m distance with the original and the parallel copy. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| drawing-language | Capture | Map | draw.freeform | Shared drawing controls and height modes | Show a sloped freeform pad in zh-CN with grade, uphill direction, grid and draft controls. Capture the point count before and after Undo point. | [zh-CN · 绘制与编辑](../docs/GUIDE.zh-CN.md#绘制与编辑) |
| grade-warnings | Done | Map | road.check | Old bank advisories used percent | Keep the steep legs and mismatched join. `check_design.png` | [Check design](../docs/GUIDE.md#check-design) |
| selection-rings | Done | Map | edit.multiselect | Earlier panel omitted Offset and Set all | Isolate the rings around four selected corners. `selected_sticks.jpg` | [Group selection](../docs/GUIDE.md#selecting-and-editing-several-sticks) |
| target-arrow | Done | Field | display.slip | Bend details moved into More point info | Keep the bearing, distance and HERE reading. `stakeout_target.png` | [Survey slip](../docs/GUIDE.md#survey-slip) |
| colour-visibility | Done | Map | map.legend | Additional road pathing command | Show the visibility commands in the upper part of the menu. `colour_menu.png` | [Site map](../docs/GUIDE.md#site-map) |

### Plan a Terra capture pass

Use the [shot list reader](../.agents/skills/survey-design-documentation/scripts/shot_list.py) from the checkout root. It checks IDs, statuses, screens and case assignments. With no arguments it lists all open rows in table order. Narrow the list to map captures and replacements for one solo batch like this.

```powershell
python -I .agents/skills/survey-design-documentation/scripts/shot_list.py --solo-map --batch bake
```

Use the [Terra map capture skill](../.agents/skills/survey-design-terra-capture/SKILL.md) for an approved pass. Run the reader with `--brief` for the first eligible batch or `--brief --batch bake --shots spacing-pair` for a single shot. The dashboard copies a request for the visible eligible rows of one batch. Check the fresh list before playing. Reserve Player rows for the owner.

Stop at the requested state. If a fixture is missing, the UI disagrees or the next action exceeds scope, record the blocker and leave the shot open. Return candidate frames keyed by shot ID for review. A candidate alone leaves the row open.

## 1.1 playtest selections

The baking walkthrough shows the Pads and Elements paths, the 90-stake confirmation and matched field views. The bank wheel shows 11.5° on point 2. Use the field action shot on Nexus. Keep the earlier all-green preview and its clip private because the current draft marks extra coverage in orange.

The previous set adds the walk along the grade, the point wheel, the lakeside approach and the pad inside the loop to the Nexus gallery. The guide pairs the two fork approaches and the closed and open road. It also shows the point chooser and four world detail modes from one camera position. Keep the beta key card and outdated warnings private.

The loop, menus, dozer and lakeside ride are from a Complete owner playtest on game build `8bc760ee0dcf`. The recordings predate the frozen package. Use them to illustrate the visible controls and geometry. Preserve the exact build, recording timestamps, offsets, crop rectangles and unresolved checks in the private guide sheet. The current image inventory lives in [release_gate.toml](release_gate.toml).

The new crops replace examples with percentage banking, obsolete menu actions, older tracking limits and duplicate or misleading overlays. Historical footage and the old numbered capture list remain in the [1.0.0.1 capture log](https://github.com/SRP1612/dirttown-survey-design/blob/v1.0.0.1/dev/SCREENSHOTS.md). The archive also covers the older Flower Hill, junction, controller and pad examples still used for unchanged steps.

## Dump matching

Match F8 and video by build, site, tool state and time. Check the frame itself for private details and conflicting labels. Use a clean video frame if the matching dump has a banner. Pair a movie with a printable still. A still can show a menu or a height, while a persistence claim needs evidence after reload.

### Search existing captures before recording

1. Pick a gap above. Write down the visible proof, such as a selected branch, the road profile or the width of one leg. Search for distinctive labels and values. Toolbar buttons alone can appear even when the feature is off.
2. Run `uv run dev/media_search.py --videos "E:/S&D/VideoDumps"` from the checkout root. Open `surveys/evidence/media-search/index.html` locally. The page combines cached F8 reports by dump name and reads text from saved video frames using Windows OCR. For new dumps, first run `python -I dev/evidence.py` to refresh the local F8 cache. The index, frames, OCR and recording links stay private.
3. Try `R02 7.68`, `detach pad`, `new legs` or `midpoint`. Check F8 and Video separately. A Near link estimates playback from the dump time and recording filename, starting two seconds early. Confirm the action visually. If the clocks overlap or there is no matching recording, the F8 result has no video link.
4. For footage between captures, skim contact sheets and extract a few promising times at full size. In PowerShell, set `$clip` to the recording's full path and use the following commands. Change the sample times for each recording.

   ```powershell
   $name = [IO.Path]::GetFileNameWithoutExtension($clip)
   uv run dev/video_frames.py sheets $clip "surveys/evidence/sheets/$name" --every 5
   uv run dev/video_frames.py frames $clip "surveys/evidence/video-stills/$name" 6:19 6:26 6:45
   uv run dev/media_search.py --videos (Split-Path $clip)
   ```

   For older `SESSION/vSECONDS.png` stills, the optional private `surveys/evidence/video-stills/sources.json` maps session IDs to recording names without the extension. Confirm each name against the original extraction notes.
5. Compare the best two or three originals at the intended display size. Check the build, labels, grade and selection. Exclude debug banners and personal details. Record the shot ID, source, time or tick, crop and destination on the private sheet. Request a retake only for missing or outdated views. A search hit never counts as test sign-off.

## 20 December gallery sources

[Historical 1.0 gallery order](showcase/1.0-launch.md#nexus-gallery--10-shots-in-upload-order). The website also uses the ON GRADE example. The first three maps below are one build sequence. Other examples show separate jobs. No screenshot demonstrates sustained automatic tracking.

The local review sampled four frames per recording from 44 Bandicam files starting at 07:29 through 11:23 and checked 151 F8 UI stills from 07:00 through 11:23. The selected shots are from public build 8bc760ee0dcf. Keep the originals private. Times are local archive write times for F8 and recording start plus elapsed seconds for video. Coordinates are the top left of the extracted region.

| Image | Source on 20 Dec | Region |
|---|---|---|
| site_pads | F8 10:32:10 | 1600 × 900 at 480,300 |
| site_roads | F8 10:34:06 | 1600 × 900 at 480,300 |
| site_balance | F8 10:39:30 | 2544 × 1168 at 8,120 |
| stake_profile | F8 10:27:54 (approx.) | 2544 × 1120 at 8,168 |
| grade_pass | 08-46-09-079 + 6.64 s | 2280 × 1140 at 8,74 |
| dozer_cut | 08-50-07-434 + 10.68 s | 1920 × 1080 at 364,150 |
| excavator_fill | 09-32-07-579 + 14.22 s | 1920 × 1080 at 364,182 |
| blade_edge | 10-50-16-457 + 15.36 s | 1920 × 1080 at 370,158 |
| loop_bank | 11-18-49-608 + 149.40 s | 2544 × 1088 at 8,200 |

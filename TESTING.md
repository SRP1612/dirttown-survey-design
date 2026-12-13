# In-game test checklist

Tick items as you go (`[x]`). Make an F8 dump when something looks wrong and note the item number.
Before you start: Num Lock on; load a site with some grade sticks; `stakeout from = sticks` in
`<game folder>\mod_configs\survey_design.ini`.

Status key: **new** = never tried in game; **retest** = changed since you last tried it.

## Stick editing
- [ ] 1. **Num4 / Num6** on a stick: the game's own guide lines / grid redraw at the new spot at once.
- [ ] 2. **Ctrl+Num5** on a curved road stick: sticks appear on every ring in a free colour; **Num0** removes them.
- [ ] 3. **Ctrl+Num0** deletes the selected stick; **Num0** puts it back.
- [ ] 4. **Ctrl+B** volumes look sensible; HERE on the slip follows the pad / road shapes.
- [ ] 5. `<game folder>\mods\modloader.log` has `gamefn: design height found, rebuild found, stick edit found`.

## Original ground (retest: automatic now, 0.5 m)
- [ ] 6. **Automatic capture**: load a site with no snapshot (or delete `Documents\Dirt Town Surveys\<site>_original_ground.dteg`
      with the game closed). About 5 s after loading: "first visit to this site, capturing the whole map", a CAPTURING
      bar, then ORIGINAL with the size, % and today's date.
- [ ] 7. Reload the site: no new capture; ORIGINAL row is back with the same date.
- [ ] 8. **Ctrl+L once**: a message says it is already captured. **Ctrl+L twice within 4 s**: re-takes it (a `.dteg.bak`
      appears). **Ctrl+L while capturing** stops it and keeps the old one.
- [ ] 9. Dig inside the design, then **Ctrl+B**: cut / fill doesn't jump where the ground was captured.
- [ ] 10. **Ctrl+E**: the new export folder has `_original_ground` files (xml, csv, asc, png).

## Map (Ctrl+M) (retest: layout)
- [ ] 11. The map opens to the right of the slip and the key card (Num.), not over them.
- [ ] 12. Contours are 0.5 m by default (footer says "contours every 0.5 m" when zoomed in); "Step" button cycles.
- [ ] 13. **EDIT**: the edit tools sit on their own second row; cycling **ADD** through the colours (yellow!) and
      toggling **New pad / New road** never moves any button.
- [ ] 14. Drag a stick to move it; **Shift**-drag snaps to a ring; right-click empty ground adds one; **Num0** undoes.
- [ ] 15. With a capture: **vs now / vs original** next to Cut / fill; the readout shows ORIG where you've dug.
- [ ] 16. **Pyramid**: add a stick inside a pad, raise it (**Num8**): clean outline, faint lines to the peak;
      HERE and volumes follow it.
- [ ] 17. **New road**: ADD to an empty colour, New road, right-click 3 times: a new road.
- [ ] 18. **Middle-click** a stick deletes it; **Clear <colour>** twice removes the colour; **Num0** brings all back
      (still a pad / road).

## Overlay (Ctrl+O)
- [ ] 19. On foot: lines and posts sit on the sticks. Ctrl+I cycles detail; labels don't overlap.
- [ ] 20. **In a machine** (known issue, being investigated): describe what you see - does it swim only while
      driving / turning the camera, or is it off even when everything is still? A short video or two dumps
      (one still, one while turning) helps.

## Coming next (not in your build yet)
- [ ] 21. **Share a design**: Ctrl+E writes a `.dtdesign` file; another player puts it in
      `Documents\Dirt Town Surveys\import\` and imports it in game (key to be announced).

## Done
(move items here once they pass)

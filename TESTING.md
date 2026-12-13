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
- [ ] 19. On foot: lines and posts sit on the sticks. Ctrl+I cycles detail; labels don't overlap.  *(you said: still OK)*
- [ ] 20. **In a machine (real fix, retest).** The mod was rejecting the game's camera in machines and falling back
      to a stale copy. On the bike / in a machine, chase view: posts and lines on the sticks while driving and
      turning the camera; cab view too; start a session already seated. `modloader.log` F8 line should say
      `(render camera)`, not `(fallback search)`.
- [ ] 20b. **Cab view on a slope** (C in a machine, parked across a side slope): posts stay upright with the 3D
      sticks. If they lean the opposite way to the screen, tell me (the roll sign is one line).

## Share a design (retest: new folders)
- [ ] 21. **Ctrl+E** (or **EXPORT** on the map): the note says `share\<site>_<date>.dtdesign`. In
      `Documents\Dirt Town Surveys`: `share\` has the .dtdesign, `civil3d\` has the CAD folder, plus a README.
- [ ] 22. **Ctrl+J** with an empty `import\`: Explorer opens it. Copy the .dtdesign from `share\` into `import\`.
- [ ] 23. Change some sticks, then **IMPORT** on the map (or Ctrl+J): note "Ctrl+J (or IMPORT on the map) again
      within 10 s to plant N sticks, replacing M colours"; the button reads **SURE? IMPORT**. Press it again: sticks
      planted, guide lines redraw.
- [ ] 24. **Num0** undoes the whole import (your sticks back, pad / road as before).
- [ ] 25. Edit the `site` line in the file and import: the note says "MADE ON ..." (still allowed).

## Map UI and files (new)
- [ ] 27. **Legend** top-left of the map: each colour in use, pad / road, stick count. **Click a row**: that colour
      disappears from the Ctrl+O world overlay (row says `(hidden)`, hollow swatch); click again to bring it back.
- [ ] 28. Click a stick: a **card** top-right with E, N, mark, ground + cut/fill, original + cut/fill, and for a road
      the distance / grade to the neighbours (and the bend note on curves).
- [ ] 29. EDIT: **ADD TO** opens a list (colour, pad / road, count); pick one. The next button says **IS: ROAD** /
      **IS: PAD** for a colour with sticks, **STARTS: PAD / ROAD** (clickable) for an empty one.
- [ ] 30. Hover any map button: a tip appears (paper coloured, readable). Footer in EDIT mentions middle-click.
- [ ] 31. **Files** (FILES button now sits next to EXPORT / IMPORT): your `output folder` setting is now blank (as a new player has it). Load a map: the folder
      `Documents\Dirt Town Surveys\import` exists with a README. The map's **FILES** button opens
      `Documents\Dirt Town Surveys` in Explorer. Your original ground was copied there, so the slip should still show
      CAPTURED Dec 13 (not a new capture).
- [ ] 32. **Ctrl+E** says the full path of the export and share file. **Ctrl+J** with an empty import folder opens it.

## Slip
- [ ] 26. ORIGINAL row reads like `128x264 m 100%` with a separate CAPTURED date row; nothing overlaps.

## Done
(move items here once they pass)

# Gemini app packets

Gemini work done by hand in the **Gemini app** (gemini.google.com or the phone app). This uses the Google AI Pro
**app** quota, which agents can't use and which is separate from Antigravity's quota (see `../QUOTA.md`). The user
sends every prompt themselves, so this stays within Google's terms. **Never** automate the Gemini website or reuse its
sign-in elsewhere.

## Good fits

- Reading a lot at once: audits across the whole of `mod/src`, or checking docs against the code.
- Second-opinion reviews of a diff, when the wave can wait for the answer.
- Deep Research: file formats (LandXML, Civil 3D), game and loader behaviour, outside references.

**Not** implementation: Codex does that. Never put secrets (API keys, `.env`) in a bundle.

## Steps

1. **Agent writes** `dev/gemini_app/<id>.md` from `TEMPLATE.md` and sets `Status: ready`.
2. **User builds the bundle:** `python -I dev/gemini_app/pack.py <id>` makes `<id>.bundle.txt`, or parts
   `<id>.bundle-<k>-of-<n>.txt` of at most 300 KB (the app cut a 1.5 MB file at ~393 KB on 2026-12-15). It is gitignored and
   numbers every line, so the answer's path:line references match our tree.
3. **User sends it:** in the Gemini app, pick the model the packet names, attach the bundle, **all parts in one message**
   (the prompt is at the top of part 1) and type "Follow the instructions at the top of the attached file." Set `Status: sent`.
4. **User saves the answer:** paste Gemini's whole reply into `dev/gemini_app/<id>.answer.md` and set
   `Status: answered`. A screenshot or a share link works too if pasting is awkward.
5. **Next agent acts on it:** it checks each claim against the code (Gemini can be wrong), turns the confirmed items
   into wave tasks, and sets `Status: applied`, with a one-line summary in the packet.

## Rules for agents writing packets

- Each packet stands alone: Gemini has no memory of the repo or of earlier packets.
- Ask for a fixed answer format (a table with path:line), say how long it can be, and ask Gemini to mark how sure it
  is about each item.
- Keep the bundle under about 3 MB (`pack.py` warns). Include only the files the question needs.
- Check `## Index` below at the start of a wave, and add each packet to it.

## Index

| id | Status | Purpose | Feeds |
|---|---|---|---|
| [io-hitch-audit](io-hitch-audit.md) | applied | Static audit of game-thread I/O and per-frame cost behind the 0.2-0.8 s hitches | Wave 6 item 2, with WAVE5 task 1 |
| [untested-features-review](untested-features-review.md) | applied (rounds 1-2; see ../REVIEW_R2_PLAYTEST.md) | Play-test by reading: predicts which open Wave 1-4 TESTING checks fail | Wave 6 item 1 |
| [fix-review-r3](fix-review-r3.md) | applied (verdict in packet; queued w6/r3-fixes, w6/loop-legs) | Checks the round-1/2 and R-LOOP fixes close their findings; looks for regressions (bundle adds `git diff c0ad4cb..HEAD`) | closes Wave 5 review loop |
| [docs-vs-code](docs-vs-code.md) | applied (6.6A-D done; see ../RELEASE_VERIFY_6.6D.md) | Player docs (GUIDE, KEYS, CHANGELOG Unreleased, READMEs) against the code: keys, settings, menus, files, behaviour | Wave 6 item 6, 0.9.0 release |
| [w7-map-perf-review](w7-map-perf-review.md) | answered (triaged: ../REVIEW_GEMINI_W7.md) | Review of the real-`Draw` frame-cost test: does it show what a player sees, what it misses, are the budgets sane; the design-layer stall it found | Wave 7 `w7/map-perf-real-draw` |
| [w7-shapepad-review](w7-shapepad-review.md) | answered (triaged: ../REVIEW_GEMINI_W7.md) | Unified `ShapePad` / `bake::Delaunay` triangulation (`w7/shapepad-delaunay`): behaviour changes vs the old ShapePad, numerical robustness, edge-map correctness (bundle adds `git diff 6b45c6b..HEAD`) | Wave 7 shapepad merge |
| [overlay-performance](overlay-performance.md) | answered (verified; tasks in ../WAVE6_FOLLOWUPS.md 6.8) | Static review of `92a6bb9` row-filtered overlay sampling: equivalence, per-frame cost, test gaps | Wave 6 `w6/overlay-row` |
| [playtest-route](playtest-route.md) | answered (tasks in ../WAVE6_FOLLOWUPS.md 6.9) | First 30-minute in-game route for 0.8.3 plus doc contradictions | 0.8.3 in-game sign-off |
| [audit-controls-review](audit-controls-review.md) | answered (triaged: ../REVIEW_GEMINI_W7.md) | Focused review of the 6.6A guest radius/bank gate (`CanEdit` in `BendRadiusStep` / `BendBankStep`, guest-silent `SaveRadii` / `SaveBank`), its tests and hint fixes (bundle adds `git diff 147c495..HEAD`) | Wave 6 6.6A / 6.6D |

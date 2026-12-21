# S&D points in multiplayer: release plan

Agreed in outline on 2026-12-21. This is the plan for the next large release. The
[roadmap](ROADMAP.md) keeps a one-paragraph summary and points here. Record decisions and stage
results in this file as they happen.

## Goal

S&D points becomes the main way to design, in solo and multiplayer.

- **Everyone sees the plan.** Each player browses the host's design and picks their own focus.
- **Everyone grades their own area.** Each driver tracks their own road or pad with S&D contour
  tracking, without affecting anyone else.
- **Everyone counts the same work.** Every player's quantities come from the same original ground,
  design revision and volume settings, and players can confirm that they match.
- **More than 8 elements.** S&D stays separate from the game's 8 stake colours. Baking to game stakes
  is an export, used as needed, never the place the design lives.
- **Mixed groups keep working.** A player without S&D grades baked colours with Dirt Town's Hold Grade.

## Starting point

- `SoloSession()` (`mod/src/survey_design.cpp`) refuses any session, host included. This was a scoping
  choice in `c18d9ac`, not a known technical limit.
- **No way for the mod to send data to other players.** The loader reports only whether a session
  exists and the local player number (`mod/vendor/sdk/modloader.h`, `Session`). The game sends stake
  edits itself. Group owners (`mpowner.h`) hooks the host's frame dispatcher for stake edits (kind 0x22)
  and has no message of its own, so its rules travel as a copied file.
- **Original ground is per PC.** Each PC captures `<site>_original_ground.dteg` the first time the mod
  sees a site. A guest who joins after digging has started captures a different "original", so their
  ORIGINAL quantities differ from the host's.
- **Save linking is solo tested only.** The project follows Dirt Town's log for save writes, with drafts
  in `pending/`. A guest has no local save.
- **Blade authority is unknown.** It isn't known which PC simulates a guest's machine.

## Decisions

| Decision | Proposal | Status |
|---|---|---|
| Version | 1.1.0.0 (minor: GitHub and Nexus, full regression, multiplayer and upgrade review). Keep 2.0.0.0 for making S&D the default and Game stakes editing legacy. | Open |
| Ship pending work first | Release 1.0.0.2 before stage 1 | Proposed |
| Sharing method | Share file first. Network message only if the research spike succeeds. | Agreed |
| Guest tracking | In 1.1 if stage 3 passes with testers in time, otherwise 1.2 with tracking still solo in 1.1 | Open |
| Players | Support Dirt Town's official 4. Test up to 8 for player-count mods. | Agreed |

## Stage 0: ship what is waiting (1.0.0.2)

Main carries the stakes and S&D copy (#45), radial To ground and the #54-57 fixes, untested in game.

- [ ] Release 1.0.0.2 through the normal [release process](RELEASING.md).
- [ ] Finish the 1.0 checks this plan depends on ([POST_RELEASE_1.0.md](POST_RELEASE_1.0.md)):
  MAN-COPY-1 and MAN-CONFLICT-1 (save linking), MAN-PAUSE-1 (tracking stops on pause), MAN-3
  (host and guest permissions).

**Done when** 1.0.0.2 is published and those four checks have recorded results.

## Stage 1: the host designs (testable alone)

1. **Split the session check.** Replace `SoloSession()` with "can design" (solo or host) and "solo only"
   (guest tracking, until stage 3). Audit each caller.
2. **Host save linking.** Test first save, autosave, Save As and reload while hosting. Confirm first that
   hosting with nobody joined counts as a session, so this can be tested alone.
3. **Guest safety.** A guest never writes, moves or overwrites a project, source choice or draft.
4. **Bake picker.** One dialog replaces Properties > Bake to game stakes and File > Import > S&D points
   to game stakes:
   - Every S&D element, with search and a road/pad filter. Tick the ones to bake.
   - The 8 game colours and what each holds: empty, N stakes, locked, or a bake of element X at revision N.
   - Assign each ticked element a colour before **Confirm**. Refuse more than 8. Ask before replacing a
     colour with stakes, naming the colour and count.
   - Name spacing conflicts (0.5 m) and elements over 256 stakes before planting anything.
   - One Ctrl+Z undoes the whole bake. Works for the host during a session.
5. **Work ledger.** A list the host keeps of what has gone out to stakes and what is finished, so a crew
   can work through more than 8 elements with game stakes alone:
   - Each element shows **Not baked**, **Baked** (colour, design revision, date), **Out of date** (edited
     since baking), **Complete** (COMPLETE % at the tolerance used, date) or **Cleared** (colour freed,
     record kept).
   - Workflow: bake up to 8, crews grade with Hold Grade, the host measures and marks complete, clears the
     colour, then bakes the next element into it.
   - Warn before clearing a colour whose element is not marked complete.
   - Saved with the project and written to `share\` with a readable copy (for example Markdown or CSV)
     to post for the group.
   - This is also the fallback if stage 2 or 3 fails. It needs no sharing beyond the game's own stakes.
6. **Host tracking (optional).** Check readouts on the host's own machine during a session. Allow blade
   control only if it behaves exactly as in solo.

**Done when** the host can design, bake, keep the ledger and reload in a session, with all solo tests
passing and guests unchanged.

## Stage 2: everyone sees the plan and counts the same work (mostly testable alone)

1. **Share bundle.** The host writes one bundle to `share\` whenever the project is saved:
   - The design revision, with stable element IDs, widths, banks, joins and fitting settings.
   - The host's original ground (`.dteg`) or a hash and a way to fetch it.
   - The volume settings that change quantities: road half width, slope reach, cut and fill slopes,
     survey spacing and tolerance.
   - The site key and terrain hash, so a bundle for another site or map version is refused.
   - The work ledger.
2. **Guest view.** A guest copies the bundle into `import\` and gets a read-only **Host design** source:
   map, overlay, slip, volumes and profile, with their own selection. Missing, mismatched or old bundles
   say so plainly. A guest's own solo projects are never touched.
3. **Common reference for quantities.**
   - Guests measure ORIGINAL quantities against the host's original ground from the bundle, never their own.
   - The slip and Ctrl+B show a short **check code** built from the design revision, original ground and
     volume settings. If two players' codes match, their ORIGINAL quantities match.
   - REMAINING and COMPLETE use current ground, which the game shares. Measure how closely host and guest
     agree on the same ground and set the tolerance for "matching" from that result.
   - With a network message (spike below), compare codes automatically and warn on a mismatch.
4. **Test alone first.** Load a copied bundle in solo play with the guest view forced on. Confirm matching
   check codes and identical ORIGINAL quantities between the two views. Then confirm once with a real guest.

**Done when** a real guest sees the host's design, both show the same check code and ORIGINAL
quantities, and REMAINING agrees within the measured tolerance.

## Stage 3: everyone grades their own area (needs testers)

1. **Blade authority.** With readouts only, find which PC simulates a guest's machine and where its
   controls can be set. Keep automatic control off while authority or session state is uncertain.
2. **Per-driver selection.** Each driver picks a road, pad or approach from a joined pad and sees their
   own target code, vehicle and tracking status.
3. **Per-driver tracking.** Requires an explicit start from the current driver. Releases on manual input,
   game Hold Grade, seat change, lost authority, disconnect or an out-of-date design. Never resumes on its
   own. If the host's design changes, affected drivers review it and start again.
4. **Playtests**, with 2 players, then 4:
   - [ ] Host and guest follow different approaches into one pad. Compare targets on both sides of each
     transition. Swap targets, stop one driver and confirm the other continues.
   - [ ] Two drivers on the same road, then a stock dozer and a modded dozer. Switch seats and confirm
     tracking stays off for the incoming driver.
   - [ ] Late join, disconnect, a missing or mismatched bundle and a host revision change. No old target
     can move a blade.
   - [ ] A player without S&D grades a baked colour with Hold Grade while others track S&D elements.

**Done when** every playtest above passes with recorded evidence, or the owner moves guest tracking to 1.2.

## Research spike: the game's network code

Runs alongside stages 1 and 2. Static analysis first, as in
[the ownership research](research/multiplayer_ownership_2026-12-13.md). Record results in
`dev/research/network_<date>.md`.

- Map the frame dispatcher on build `8bc760ee0dcf`: frame kinds, sizes, ordering and reliability, and
  what happens to an unknown kind on a peer without S&D.
- Find whether the mod can send its own frame (a new kind, or a field inside an existing one) and
  receive it on every peer, with a handshake so nothing is sent to a player without S&D.
- Find which PC simulates a guest's machine (feeds stage 3, step 1).
- Find how terrain changes reach guests and how exactly guest heights match the host's (feeds stage 2,
  step 3).
- Every address is checked against the build's bytes first, as `mpowner.h` does. Any mismatch turns the
  feature off and leaves the share file working.

**Outcome:** a go or no-go for a network message. Go means sharing, check code comparison and late join
can become automatic after 1.1. No-go keeps the share file and the work ledger.

## Stage 4: release

- [ ] Guide: rewrite design source, multiplayer and quantities sections. README quick start.
- [ ] Changelog, upgrade notes, known issues and experimental labels for untested behaviour.
- [ ] Nexus page, gallery and Discord draft per [RELEASING.md](RELEASING.md) for the chosen version.
- [ ] Full regression, upgrade from the last Nexus version, multiplayer and large-site performance review.

## Later: Game stakes editing

After stages 1 to 3 have been played, decide whether to keep both modes or to move mod editing of game
stakes behind a legacy setting, copy old saves' stake layouts into S&D once automatically, and later remove
the stake editing code. Game stakes stay visible and readable either way, because Dirt Town's Grade Sticks
tool keeps planting them.

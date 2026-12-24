# Checking guest bake ZIPs

For the maintainer. Testers use [the trial steps](GUEST_BAKE_TEST.md).

Keep each round's ZIPs in a private folder outside the checkout. Label the round and role in your private notes. Run this from the checkout root for each round.

```powershell
python -I dev/compare_stakes.py --host HOST.zip --guest GUEST.zip --observer OBSERVER.zip
```

Leave out `--observer` for two players or repeat it for more. The tool reads `sticks.toml` and `state.txt` in place and extracts nothing. It prints roles, colours, counts and modes, never paths, player numbers, site names or coordinates.

| Exit | Result | Meaning |
| --- | --- | --- |
| 0 | AGREEMENT | The supplied ZIPs hold the same groups, modes, positions, heights and order |
| 1 | MISMATCH | At least one recorded value differs. Read the lines above the result |
| 2 | INCONCLUSIVE | A file is missing, damaged, ambiguous or does not fit its role |

- **Agreement alone is not a pass.** Check that the agreed colour is listed as a pad with the count from the preview. PCs that all lack the bake also agree.
- **IDs stay unknown.** Dirt Town's stake file records colour, position, height and mode. It has no stake IDs, base heights or step counts.
- **A missing `sticks.toml` is unknown.** The game writes none when a PC has no stakes, and none if the write fails. The source road should keep the file present in this trial, so treat its absence as something to explain.
- **The first F8 answers the main question.** If the pad only appears after the height change, the automatic bake failed.
- **To check a restored height or a rejoin**, pass the host ZIP from the earlier round with the guest ZIP from the later one. Ticks and archive times are not compared, so record which rounds you used.
- Capture times, game builds, authorship and ground are not checked. Compare builds and times from the testers' notes.

Record results against the exact beta number. One agreeing session does not establish that guest baking works in general. Keep DT-0260 open until its own checks are met.

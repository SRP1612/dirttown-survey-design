"""Read the shared screenshot checklist. Never open the game or write run sheets."""
import argparse
from pathlib import Path
import re
import sys
from typing import NamedTuple

DEV = Path(__file__).resolve().parents[4] / "dev"
sys.path.insert(0, str(DEV))
from checklist import load_batches, load_cases, read


class Shot(NamedTuple):
    batch: str
    scope: str
    screen: str
    case: str
    key: str
    status: str
    reason: str
    proof: str
    destination: str

    @property
    def eligible(self):
        return (self.scope == "Solo" and self.screen == "Map"
                and self.status in {"Capture", "Replace"})


def shots(text, assignments, *, include_done=False):
    header = "| Shot ID | Status | Screen | Case | Change or gap | Setup and visible proof | Destination |"
    if text.count(header) != 1:
        raise ValueError("Expected one shot table in dev/SCREENSHOTS.md")
    table = text.split(header)[1].strip().split("\n#", 1)[0].rstrip().splitlines()
    if not table or table[0] != "|---" * 7 + "|":
        raise ValueError("Missing shot table separator")
    seen = set()
    for line in table[1:]:
        cells = [c.strip() for c in line.strip("|").split("|")]
        if not line.startswith("|") or not line.endswith("|") or len(cells) != 7 or not all(cells):
            raise ValueError(f"Expected seven filled cells in {line}")
        key, status, screen, case, reason, proof, destination = cells
        if key in seen or not re.fullmatch(r"[a-z][a-z0-9-]*", key):
            raise ValueError(f"Duplicate or invalid shot ID {key}")
        seen.add(key)
        if status not in {"Review", "Capture", "Replace", "Done"}:
            raise ValueError(f"{key} has unknown status {status}")
        if screen not in {"Map", "Field", "Player"} or case not in assignments:
            raise ValueError(f"{key} has unknown screen or case {screen} / {case}")
        batch, scope = assignments[case]
        if include_done or status != "Done":
            yield Shot(batch, scope, screen, case, key, status, reason, proof, destination)
    if not seen:
        raise ValueError("Empty shot table")


def brief(rows, batch=None, ids=()):
    """Resolve a fresh single-batch assignment, including dashboard requests."""
    if ids and not batch:
        raise ValueError("Supply --batch with --shots")
    eligible = [r for r in rows if r.eligible and (not batch or r.batch == batch)]
    if ids:
        skipped = set(ids) - {r.key for r in eligible}
        if skipped:
            raise ValueError("Unknown, stale or ineligible shots for batch: " + ", ".join(sorted(skipped)))
        eligible = [r for r in eligible if r.key in ids]
    if not eligible:
        return "No eligible map shots. Stop without launching."
    batch = eligible[0].batch
    selected = [r for r in eligible if r.batch == batch]
    cases = " ".join(dict.fromkeys(r.case for r in selected))
    lines = [f"Terra / {batch} / Solo map / {len(selected)} shots",
             "Inspect existing fixtures only. Cancel previews. No confirmation or design changes."]
    for r in selected:
        lines.extend([f"\n{r.key} [{r.status}] {r.case} — {r.reason}", r.proof, r.destination])
    lines.extend(["", "After approval and build verification, set $edition and $build and run this once.",
                  f"python -I dev/checklist.py --sheet {cases} --edition $edition --build $build --save map-{batch}"])
    return "\n".join(lines)


def main():
    cases = load_cases(DEV / "checklist")
    batches = load_batches(DEV / "checklist/RUNS.md", cases)
    assignments = {case: (batch, scope) for batch, (scope, _, ids) in batches.items()
                   for case in ids}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--batch", choices=batches)
    parser.add_argument("--solo-map", action="store_true",
                        help="Only Map captures and replacements in Solo batches")
    parser.add_argument("--brief", action="store_true", help="Plan one Terra map pass without playing")
    parser.add_argument("--shots", nargs="+", help="Limit --brief --batch to these exact shot IDs")
    args = parser.parse_args()
    rows = list(shots(read(DEV / "SCREENSHOTS.md"), assignments))
    if args.brief:
        print(brief(rows, args.batch, args.shots))
        return
    if args.shots:
        parser.error("--shots requires --brief and --batch")
    count = 0
    for row in rows:
        if args.batch and row.batch != args.batch:
            continue
        if args.solo_map and not row.eligible:
            continue
        count += 1
        print(f"{row.batch} ({row.scope}) / {row.screen} / {row.case} / {row.key} [{row.status}] {row.reason}")
        print(f"  {row.proof}\n  {row.destination}")
    print(f"{count} open shots in selection. Planning only.")


if __name__ == "__main__":
    try:
        main()
    except ValueError as error:
        sys.exit(str(error))

"""Check S&D tool coverage, rebuild the index or print a private run sheet."""
import argparse
import hashlib
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
INDEX = ROOT / "dev/CHECKLIST.md"
PRIVATE = ROOT / "surveys/checklist"


def read(path):
    return path.read_text(encoding="utf-8")


def map_events(source):
    # Support the plain enumerators used by MapEvent. Fail visibly on a new format.
    source = re.sub(r"//[^\n]*|/\*.*?\*/", "", source, flags=re.S)
    match = re.search(r"\bstruct\s+MapEvent\s*\{\s*enum\s+Kind\s*\{([^{}]+)\}", source)
    if not match:
        raise ValueError("Cannot read MapEvent::Kind from mapview.h")
    names = [s.strip() for s in match[1].rstrip().rstrip(",").split(",")]
    if "None" not in names or not all(n.isidentifier() for n in names):
        raise ValueError("Unexpected MapEvent::Kind syntax")
    return set(names) - {"None"}


def wheel_labels(source):
    pages = re.findall(r"const char\*\s+\w+\[fpselect::sectorCount\]\s*=\s*\{([^}]+)\}", source)
    if len(pages) < 2:
        raise ValueError("Cannot read both radial pages from radial.h")
    return {s.replace("\\n", " ") for page in pages for s in re.findall(r'"([^"]+)"', page)}


def load_cases(folder):
    cases = {}
    for path in sorted(folder.glob("*.toml")):
        data = tomllib.loads(read(path))
        if set(data) != {"case"} or not isinstance(data["case"], list) or not data["case"]:
            raise ValueError(f"{path.name} needs [[case]] entries")
        for item in data["case"]:
            for key in ("id", "title", "example", "expect", "ui", "guide"):
                if not isinstance(item.get(key), str) or not item[key].strip():
                    raise ValueError(f"{path.name} {item.get('id')} needs {key}")
            name = item["id"]
            if not re.fullmatch(r"[a-z][a-z0-9_-]*(?:\.[a-z0-9_-]+)+", name) or name in cases:
                raise ValueError(f"Invalid or duplicate case ID {name}")
            item.setdefault("radial", [])
            for key in ("events", "settings", "tests", "radial"):
                if not isinstance(item.get(key), list) or not all(
                        isinstance(x, str) and x.strip() for x in item[key]):
                    raise ValueError(f"{name} needs a list of {key}")
            cases[name] = dict(item, file=path.name)
    return cases


def validate(root, cases):
    entries = tomllib.loads(read(root / "mod/mod.toml"))["setting"]
    defaults = {s["name"]: s["default"] for s in entries}
    if len(defaults) != len(entries):
        raise ValueError("Duplicate setting in mod/mod.toml")
    sources = {
        "settings": set(defaults),
        "events": map_events(read(root / "mod/src/mapview.h")),
        "radial": wheel_labels(read(root / "mod/src/radial.h")),
    }
    headings = set(re.findall(r"^#{3,4} (.+)$", read(root / "docs/GUIDE.md"), re.M))
    errors = []
    for key, available in sources.items():
        mapped = {value for c in cases.values() for value in c[key]}
        if missing := available - mapped:
            errors.append(f"Unmapped {key} — {', '.join(sorted(missing))}")
        for name, c in cases.items():
            if stale := set(c[key]) - available:
                errors.append(f"{name} unknown {key} — {', '.join(sorted(stale))}")
    for name, c in cases.items():
        if c["guide"] not in headings:
            errors.append(f"{name} missing guide heading — {c['guide']}")
        for path in c["tests"]:
            target = (root / path).resolve()
            if not target.is_relative_to(root) or not target.is_file():
                errors.append(f"{name} missing test — {path}")
    if errors:
        raise ValueError("\n".join(errors))
    return defaults, {k: len(v) for k, v in sources.items()}


def guide_anchor(heading):
    return re.sub(r"[^\w -]", "", heading.lower()).replace(" ", "-")


def load_batches(path, cases):
    batches, assigned = {}, set()
    for row in read(path).splitlines():
        if not row.startswith("| `"):
            continue
        key, scope, title, ids = (v.strip().strip("`") for v in row.strip("|").split("|"))
        names = ids.split()
        if not re.fullmatch("[a-z]+", key) or key in batches or not scope or not title:
            raise ValueError(f"Invalid or duplicate batch {key}")
        if not (1 if scope in {"Loader", "Offline"} else 5) <= len(names) <= 10:
            raise ValueError(f"Check batch size for {key}")
        for name in names:
            if name not in cases or name in assigned:
                raise ValueError(f"Unknown or repeated case in {key} — {name}")
            assigned.add(name)
        batches[key] = (scope, title, names)
    if missing := cases.keys() - assigned:
        raise ValueError("Missing from RUNS.md — " + ", ".join(sorted(missing)))
    return batches


def render(cases, defaults, counts):
    lines = [
        "# Survey and Design tool checklist", "",
        f"{len(cases)} scenarios cover {counts['events']} map event names, "
        f"{counts['settings']} settings and {counts['radial']} radial labels. "
        "These are inventory counts. Linked tests are related sources, never proof of a pass.", "",
        "Choose a [playtest run](checklist/RUNS.md) or [update private progress](checklist/README.md#choose-cases-for-a-recording) "
        "for the tested build and edition. "
        "Edit the linked TOML files and run `python -I dev/checklist.py --write` to regenerate this page.", "",
    ]
    for group in sorted({key.split(".")[0] for key in cases}):
        lines.append(f"[{group.title()}](#{group})")
    lines.append("")
    previous = None
    for name, c in sorted(cases.items()):
        group = name.split(".")[0]
        if group != previous:
            lines.extend([f"## {group.title()}", ""])
            previous = group
        refs = ", ".join(f"[{Path(t).stem}](../{t})" for t in c["tests"]) or "No test linked"
        controls = c["events"] + c["radial"] + [
            f"{s} = {defaults[s]}" if defaults[s] != "" else f"{s} (empty)" for s in c["settings"]]
        lines.extend([
            f"### {c['title']}", "",
            f"[`{name}`](checklist/{c['file']}) · "
            f"[{c['guide']}](../docs/GUIDE.md#{guide_anchor(c['guide'])}) · {refs}", "",
            f"- **Try** {c['example']}", f"- **Expect** {c['expect']}",
            f"- **UI and guide capture** {c['ui']}",
        ])
        if controls:
            lines.append("- **Actions and defaults** " + ", ".join(f"`{s}`" for s in controls))
        lines.append("")
    return "\n".join(lines)


def case_stamp(case):
    fields = ("example", "expect", "ui", "guide")
    return hashlib.sha256("\n".join(case[k] for k in fields).encode()).hexdigest()[:16]


def run_sheet(cases, requested, scope=None):
    names = list(dict.fromkeys(requested)) or sorted(cases)
    if unknown := set(names) - cases.keys():
        raise ValueError("Unknown case IDs — " + ", ".join(sorted(unknown)))
    lines = [
        "# Private S&D run sheet", "", "Build / DLL hash · edition · site fixture · resolution · date",
        "Run · journal session · recording mode · clip files · changed bindings", "",
        "Record pass, fail or blocked and evidence separately for behavior and UI. "
        "Leave unrun checks open. Mark guide candidates independently. "
        "Keep machine operation with the player. Confirm writes only within the approved scope.", "",
    ]
    if scope:
        lines.extend([f"Checklist scope — {scope}", "",
                      "After review fill the four fields on each Result line in order. "
                      "Behavior and UI use pass, fail or blocked. Guide uses covered, updated, "
                      "text, image or blocked. Leave unreviewed fields open. "
                      "Give an evidence reference in the last field.", ""])
    for name in names:
        c = cases[name]
        lines.extend([f"## {name} — {c['title']}", "", c["example"], ""])
        prefix = "- " if scope else "- [ ] "
        lines.extend([f"{prefix}Behavior — {c['expect']}", f"{prefix}UI — {c['ui']}",
                      f"{prefix}Guide review — {c['guide']}", ""])
        if scope:
            lines.extend([f"<!-- case {name} {case_stamp(c)} -->",
                          "- Result | open | open | open |", ""])
        lines.extend(["- Observed steps and result —",
                      "- Evidence — F8 sequence / ZIP · journal event · clip and offset",
                      "- Bug if any — reproduction · impact · linked fix and retest on new build",
                      "- Guide — covered / text / image / blocked · wording or missing shot",
                      "- Candidate frame — time · crop · alt text · privacy check", ""])
    return "\n".join(lines)


def save_sheet(folder, label, content):
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", label):
        raise ValueError("Use letters, digits, underscores or hyphens for the run name")
    folder.mkdir(parents=True, exist_ok=True)
    path = folder / f"run-{label}.md"
    with path.open("x", encoding="utf-8") as out:
        out.write(content)
    return path


def reviewed_results(folder, scope, cases):
    """Merge only explicit, evidenced decisions, in run creation order."""
    results = {}
    for path in sorted(folder.glob("run-*.md")):
        header, *blocks = read(path).split("\n## ")
        if f"Checklist scope — {scope}" not in header.splitlines() or not blocks:
            raise ValueError(f"Wrong scope or missing cases in {path.name}")
        for block in blocks:
            name = block.split(" ", 1)[0]
            lines = block.splitlines()
            rows = [line for line in lines if line.startswith("- Result |")]
            if len(rows) != 1 or len(parts := rows[0].split("|", 4)) != 5:
                raise ValueError(f"Check Result line in {path.name} for {name}")
            _, behavior, ui, guide, evidence = (p.strip() for p in parts)
            checks = {"open", "pass", "fail", "blocked"}
            if (behavior not in checks or ui not in checks or
                    guide not in {"open", "covered", "updated", "text", "image", "blocked"}):
                raise ValueError(f"Unknown result in {path.name} for {name}")
            if (behavior, ui, guide) == ("open", "open", "open"):
                continue
            if not evidence:
                raise ValueError(f"Missing evidence in {path.name} for {name}")
            if name not in cases or f"<!-- case {name} {case_stamp(cases[name])} -->" not in lines:
                continue  # Superseded instructions cannot complete a current case.
            state = results.setdefault(name, {})
            for field, decision in zip(("Behavior", "UI", "Guide"), (behavior, ui, guide)):
                if decision != "open":
                    state[field] = (decision, path.name)
    return results


def next_batch(batches, results):
    for key, (scope, _, names) in batches.items():
        if scope != "Solo":
            continue
        pending = []
        for name in names:
            fields = results.get(name, {})
            if any(fields[k][0] in {"fail", "blocked"} for k in ("Behavior", "UI") if k in fields):
                continue  # Return to known problems explicitly when the fix or fixture is ready.
            if "Behavior" not in fields or "UI" not in fields:
                pending.append(name)
        if pending:
            return key, pending
    return None, []


def progress_page(scope, batches, cases, results):
    lines = []
    tested = documented = complete = 0
    for key, (setup, title, names) in batches.items():
        lines.extend([f"## {key} — {title} ({setup})", ""])
        for name in names:
            fields = results.get(name, {})
            ok = all(fields.get(field, ("open",))[0] == "pass" for field in ("Behavior", "UI"))
            docs = fields.get("Guide", ("open",))[0] in ("covered", "updated")
            tested += ok
            documented += docs
            complete += ok and docs
            labels = []
            for field in ("Behavior", "UI", "Guide"):
                if field in fields:
                    decision, source = fields[field]
                    labels.append(f"[{field} {decision}]({source})")
                else:
                    labels.append(f"{field} open")
            lines.append(f"- [{'x' if ok and docs else ' '}] `{name}` {cases[name]['title']} · " +
                         " · ".join(labels))
        lines.append("")
    return "\n".join([f"# Private checklist — {scope}", "",
                      f"{complete}/{len(cases)} complete · {tested} behavior and UI passed · "
                      f"{documented} guide items closed", "",
                      "Generated from the numbered sheets. Edit their Result lines and refresh progress.", "",
                      *lines])


def build_brief(cases, batches, results, requested, scope):
    selected = set(requested)
    if unknown := selected - cases.keys():
        raise ValueError("Unknown case IDs: " + ", ".join(sorted(unknown)))
    lines = [f"# Plan A | {scope}", "Proposed checks only. No run or sign-off recorded."]
    tests = sorted({test for name in selected for test in cases[name]["tests"]})
    lines.append("Related offline test sources: " + (", ".join(tests) or "review coverage manually"))
    pending = 0
    for key, (setup, title, names) in batches.items():
        rows = []
        for name in names:
            if name not in selected:
                continue
            case = cases[name]
            state = results.get(name, {})
            checks = []
            for field, target in (("Behavior", "expect"), ("UI", "ui")):
                verdict = state.get(field, ("open",))[0]
                if verdict != "pass":
                    checks.append(f"  {field} ({verdict}): {case[target]}")
            if checks:
                pending += 1
                rows.extend([f"- {name}: {case['example']}", *checks])
        if rows:
            lines.extend(["", f"## {setup} | {key} | {title}", *rows])
    lines.append(f"\n{pending}/{len(selected)} selected cases need behavior or UI review.")
    lines.append("Resolve failures and blockers before repeating. Review guide gaps separately.")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--brief", nargs="+", metavar="ID", help="preview remaining checks for affected cases")
    mode.add_argument("--write", action="store_true", help="regenerate dev/CHECKLIST.md")
    mode.add_argument("--sheet", nargs="*", metavar="ID", help="print selected cases or all if empty")
    mode.add_argument("--batch", metavar="NAME", help="select one group from checklist/RUNS.md")
    mode.add_argument("--next", action="store_true", help="suggest the next unfinished solo group")
    mode.add_argument("--progress", action="store_true", help="refresh the private checklist from reviewed sheets")
    parser.add_argument("--build", help="immutable beta number or DLL hash")
    parser.add_argument("--edition", choices=["complete", "plugin", "standalone"])
    parser.add_argument("--save", metavar="NAME", help="save a new private sheet under surveys/checklist")
    args = parser.parse_args()
    selecting = args.sheet is not None or args.batch or args.next
    if args.save is not None and not re.fullmatch("[A-Za-z0-9][A-Za-z0-9_-]*", args.save):
        parser.error("use letters, digits, underscores or hyphens for the run name")
    if args.save and not selecting:
        parser.error("--save needs --sheet, --batch or --next")
    if args.save and args.batch and not args.build:
        parser.error("save a tracked batch with --build and --edition")
    if args.build is not None or args.edition or args.next or args.progress or args.brief:
        if not args.edition or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*(\.[0-9]+)?", args.build or ""):
            parser.error("supply --edition and --build with a beta ID or DLL hash")
        if not (selecting or args.progress or args.brief):
            parser.error("choose --brief, --next, --batch, --sheet or --progress")
    try:
        cases = load_cases(ROOT / "dev/checklist")
        defaults, counts = validate(ROOT, cases)
        batches = load_batches(ROOT / "dev/checklist/RUNS.md", cases)
        folder = PRIVATE
        scope = None
        if args.build:
            scope = f"{args.edition}-{args.build.lower()}"
            folder /= scope
            results = reviewed_results(folder, scope, cases)
            if args.brief:
                print(build_brief(cases, batches, results, args.brief, scope))
                return 0
            page = progress_page(scope, batches, cases, results)
            folder.mkdir(parents=True, exist_ok=True)
            progress = folder / "PROGRESS.md"
            progress.write_text(page, encoding="utf-8", newline="\n")
            if args.progress:
                print(page.splitlines()[2])
                print(progress)
                return 0
        if selecting:
            names = args.sheet
            if args.next:
                args.batch, names = next_batch(batches, results)
                if not names:
                    print("Solo review queue finished. Check PROGRESS.md for failures, blockers and guide work.")
                    return 0
            elif args.batch:
                if args.batch not in batches:
                    raise ValueError(f"Unknown batch {args.batch}. Choose from {', '.join(batches)}")
                names = batches[args.batch][2]
            sheet = run_sheet(cases, names, scope)
            if args.batch:
                setup, title, _ = batches[args.batch]
                sheet = sheet.replace("# Private S&D run sheet",
                                      f"# Private S&D run sheet — {args.batch} · {title} ({setup})", 1)
            if args.save:
                label = args.save
                if scope:
                    numbers = [int(m[1]) for p in folder.glob("run-*.md")
                               if (m := re.match(r"run-(\d+)-", p.name))]
                    label = f"{max(numbers, default=0) + 1:05d}-{label}"
                print(save_sheet(folder, label, sheet))
            else:
                print(sheet)
            return 0
        output = render(cases, defaults, counts)
        if args.write:
            INDEX.write_text(output, encoding="utf-8", newline="\n")
        elif not INDEX.exists() or read(INDEX) != output:
            raise ValueError("Stale dev/CHECKLIST.md. Review changes and run with --write.")
        print(output.splitlines()[2])
        return 0
    except (ValueError, OSError, KeyError) as exc:
        print(exc, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

"""Keep the host manifest, both references and the test inventory in sync with kKeySpecs."""
from pathlib import Path
import json
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]


def actions():
    source = (ROOT / "mod/src/mapview.h").read_text(encoding="utf-8")
    prefix, rest = source.split("// Additional actions. Empty menu strings", 1)
    rows, suffix = rest.split("\n};", 1)
    dispatch = prefix + suffix + "".join((ROOT / "mod/src" / f).read_text(encoding="utf-8")
        for f in ("survey_design.cpp", "mpowner.h", "machine_inspector_ui.h", "vehicle_wizard_ui.h", "test_guide.h"))
    group = ""
    seen = set()
    for line in rows.splitlines()[1:]:
        if not line.strip():
            continue
        category, name, default, label, menu = re.findall(r'"([^"]*)"', line)
        group = category or group
        if not group or name in seen:
            raise ValueError(f"Missing category or duplicate binding {name}")
        seen.add(name)
        if name.startswith(("cycle ", "edit setting ")):
            setting = name.removeprefix("cycle ").removeprefix("edit setting ")
            if json.dumps(setting) not in (ROOT / "mod/src/settings_spec.h").read_text(encoding="utf-8"):
                raise ValueError(f"Unknown setting {setting}")
        if menu and json.dumps(menu) not in dispatch:
            raise ValueError(f"Unknown menu {menu}")
        if not name.startswith(("menu ", "cycle ", "height digit ", "edit setting ")) and json.dumps(name) not in dispatch:
            raise ValueError(f"Unrouted command {name}")
        yield group, name, default.replace("PgDn", "PageDown").replace("PgUp", "PageUp"), label
    for name in re.findall(r'commands::(?:Take|Hit|Target)\("([^"]+)"', dispatch):
        if name not in seen and name != "height digit ":
            raise ValueError(f"No binding for {name}")


def offered():
    """The actions Controls & bindings lists before they have a shortcut."""
    source = (ROOT / "mod/src/mapview.h").read_text(encoding="utf-8")
    block = source.split("kOffered[] = {", 1)[1].split("\n};", 1)[0]
    return re.findall(r'"([^"]+)"', block)


def main(write=False):
    listed = offered()
    if unknown := set(listed) - {name for _, name, _, _ in actions()}:
        raise ValueError(f"Offered actions without a binding {sorted(unknown)}")
    manifest, reference, tests = [], [], ["settings = ["]
    assigned_only = []
    previous = ""
    for group, name, default, label in actions():
        if name in listed and previous != group:
            reference.extend(["", "#### " + group.title(), "", "| Default | Setting | Action |", "|---|---|---|"])
            previous = group
        manifest.extend(["", "[[setting]]", f'name = "{name}"', f'default = "{default}"',
                         f'help = "{group.title()} / {label}."'])
        if name in listed:
            reference.append(f"| {default} | `{name}` | {label} |")
        else:
            assigned_only.append(f"| {default} | `{name}` | {group.title()} / {label} |")
        tests.append(f'    "{name}",')
    tests.append("]")
    if assigned_only:
        reference.extend([
            "", "<details><summary>Commands shown only when assigned</summary>", "",
            "If your setup already uses one of these shortcuts, it still works. "
            "Clearing its last binding removes the row from Controls & bindings.", "",
            "| Default | Setting | Action |", "|---|---|---|", *assigned_only,
            "", "</details>", "",
        ])
    reference.insert(0, "Assign these under **Map > Settings > Controls & bindings**. "
                     "Use panel commands with their panel open. Aim at the desired entry for pointer actions. "
                     "For two-press tools, mark the start and end with the same button.")
    for file, lines in [("mod/mod.toml", manifest), ("dev/checklist/controls.toml", tests),
                        ("docs/GUIDE.md", reference), ("docs/KEYS.md", reference)]:
        path = ROOT / file
        text = path.read_text(encoding="utf-8")
        marker = "<!-- {} generated action bindings -->" if file.endswith(".md") else "# {} generated action bindings"
        head, rest = text.split(marker.format("BEGIN"))
        _, tail = rest.split(marker.format("END"))
        updated = head + marker.format("BEGIN") + "\n" + "\n".join(lines) + "\n" + marker.format("END") + tail
        if file.endswith(".toml"):
            data = tomllib.loads(updated)
            if "setting" in data:
                keys = [item["name"].lower() for item in data["setting"]]
                if len(keys) != len(set(keys)):
                    raise ValueError("Duplicate setting name")
        if updated != text:
            if not write:
                raise ValueError(f"{file} needs python -I dev/action_bindings.py --write")
            path.write_bytes(updated.encode())
    print(f"{len(tests)-2} additional bindings checked")


if __name__ == "__main__":
    main("--write" in sys.argv)

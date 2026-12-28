"""Compare the shared S&D vehicle readers against private Workshop snapshots."""
import argparse
from collections import Counter
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "mod/tests"
PROBE = TESTS / "build/vehicle_probe.exe"


def compile_probe():
    subprocess.run([TESTS / "vehicle_probe.bat"], cwd=ROOT, check=True)


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def workshop():
    paths = list((Path(os.environ["APPDATA"]) / "Dirt Town").glob("*/workshop-mods"))
    if len(paths) != 1:
        raise ValueError("Expected one Dirt Town account. Select its workshop-mods folder with --workshop.")
    return paths[0]


def name(value):
    if not isinstance(value, str) or not re.fullmatch(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,158}", value):
        raise ValueError(f"Invalid item or file name {value!r}")
    return value


def collect(root, *, manual=False, prefix="", allow_empty=False):
    """Keep just the files consumed by the runtime, preserving bytes and line endings."""
    files = {}
    for folder in sorted(root.iterdir()):
        if not folder.is_dir() or (not manual and not folder.name.isdecimal()):
            continue
        if folder.resolve().parent != root.resolve():
            raise ValueError(f"Workshop folder points outside the collection: {folder}")

        if manual and not (folder / "mod.toml").exists():
            continue
        pack_key = prefix + folder.name

        def read(filename, suffix):
            path = folder / name(filename)
            reserved = os.path.isreserved(filename) if hasattr(os.path, "isreserved") else path.is_reserved()
            if (not filename.endswith(suffix) or reserved or
                    path.resolve().parent != folder.resolve() or not path.is_file()):
                raise ValueError(f"Missing or unsafe reference: {path}")
            key = pack_key + "/" + filename
            if key not in files:
                with path.open("rb") as stream:
                    data = stream.read(65536)
                if not data or len(data) >= 65536 or b"\0" in data:
                    raise ValueError(f"Empty, binary or outside S&D's 65535-byte limit: {path}")
                files[key] = data.decode("utf-8")
            return files[key]

        try:
            manifest = tomllib.loads(read("mod.toml", ".toml").removeprefix("\ufeff"))
            if not manifest.get("item"):
                del files[pack_key + "/mod.toml"]
                continue
            if manifest.get("format") != 2:
                raise ValueError("Expected format 2")
            name(manifest["id"])
            if not isinstance(manifest["version"], int):
                raise ValueError("Expected an integer mod version")
            seen = set()
            for item in manifest["item"]:
                key = name(item["id"])
                if key in seen:
                    raise ValueError(f"Duplicate item {key}")
                seen.add(key)
                definition = tomllib.loads(read(item["file"], ".toml").removeprefix("\ufeff"))
                step = definition.get("scripts", {}).get("step")
                if step is not None:
                    read(step, ".luau")
        except (ValueError, KeyError, TypeError, AttributeError) as error:
            raise ValueError(f"{folder.name}: {error}") from error
    if not files and not allow_empty:
        raise ValueError("No item definitions found. Baseline unchanged.")
    return files


def probe(files):
    packs, rows = {}, {}
    for path, raw in sorted(files.items()):
        if not path.endswith("/mod.toml"):
            continue
        folder = path.rsplit("/", 1)[0]
        manifest = tomllib.loads(raw.removeprefix("\ufeff"))
        packs[folder] = dict(name=manifest.get("name", manifest["id"]), version=manifest["version"],
                             id=manifest["id"], source="manual" if folder.startswith("manual_") and "/" in folder else "workshop", hash=digest({k: v for k, v in files.items()
                                                            if k.startswith(folder + "/")}))
        for item in manifest["item"]:
            rows.setdefault(item["id"], {"packs": [], "sources": []})["packs"].append(folder)
            rows[item["id"]]["sources"].append(packs[folder]["source"])
    records = [*files.items(), *(("item", key) for key in rows)]
    payload = "".join(f"{k}\0{v}\0" for k, v in records).encode()
    result = subprocess.run([PROBE], input=payload, stdout=subprocess.PIPE, timeout=60, check=True)
    header, *lines = result.stdout.decode().splitlines()
    if not header.startswith("build\t"):
        raise ValueError("Probe returned no build identity")
    for line in lines:
        key, feature, value = line.split("\t")
        rows[key][feature] = value
    for key, row in rows.items():
        if not row.get("revision"):
            raise ValueError(f"Missing probe result for {key}")
    return dict(build=header.split("\t")[1], snapshot=digest(files), packs=packs, items=rows)


def compare(before, after, *, frozen=False):
    """Conservatively flag both lost support and unexpected new control capabilities."""
    changes = []
    if before["build"] != after["build"]:
        changes.append(f"Target build {before['build']} -> {after['build']}")
    old, new = before["items"], after["items"]
    for key in sorted(old.keys() | new.keys()):
        if key not in new or key not in old:
            changes.append(f"{key} {'removed' if key in old else 'added'}")
            continue
        a, b = old[key], new[key]
        for field in sorted(a.keys() | b.keys()):
            if field == "catalog_status" and field not in a:
                continue
            if field == "sources" and (a.get(field) or ["workshop"] * len(a.get("packs", []))) == (b.get(field) or ["workshop"] * len(b.get("packs", []))):
                continue
            if field == "revision" and not frozen:
                continue
            if a.get(field) != b.get(field):
                changes.append(f"{key} {field}  {a.get(field, '-')} -> {b.get(field, '-')}")
    return changes


def updates(before, after):
    old, new = before["packs"], after["packs"]
    for folder in sorted(old.keys() | new.keys()):
        if {**old.get(folder, {}), "source": old.get(folder, {}).get("source", "workshop")} == {**new.get(folder, {}), "source": new.get(folder, {}).get("source", "workshop")}:
            continue
        def label(packs):
            if folder not in packs:
                return "absent"
            p = packs[folder]
            return f"{p['id']} v{p['version']} ({p['hash'][:10]})"
        yield f"{folder}  {label(old)} -> {label(new)}"


def fields(row, prefix):
    return [key.removeprefix(prefix) for key in sorted(row) if key.startswith(prefix)]


def next_check(row):
    if "mode" not in row:
        return "Resolve definition or ID conflict"
    if row["edge"] == "pinned":
        return "Mount each tool, swap and recheck identity and width"
    if row["mode"] != "guidance":
        return "Verify edge, tracking and manual override"
    if row["lever_only"] == "1" and row["boom_probe"] == "1":
        return "Measure boom travel, response and release"
    if row["edge"] != "-":
        return "Check edge and manual guidance"
    return "Check inspector or attachment in context"


def render(run):
    items = run["items"]
    counts = Counter(r.get("mode", "unresolved") for r in items.values())
    presets = sum(len(fields(r, "preset.")) + (r.get("reviewed_grade") == "1") for r in items.values())
    lines = ["# S&D vehicle compatibility", "",
             f"{run['time']} · {run['source']} · target game build {run['build']}", "",
             f"**{len(run['packs'])} mods · {len(items)} item IDs · {presets} reviewed setup matches**", "",
             " · ".join(f"{n} {mode}" for mode, n in sorted(counts.items())), "",
             "Offline recognition only. Guidance is the fallback even on items without a usable edge. "
             "Reviewed grades check build, revision, linkage and declared width. Confirm the live seat, mount, target and coverage. "
             "Coupler widths are assumed until measured. "
             "No motion, mounting, geometry or hydraulic response has been verified.", "",
             f"Snapshot {run['snapshot']}", "", f"Baseline {run['baseline']}", ""]
    for title, key in [("Reader changes on frozen files", "reader_changes"),
                       ("Workshop file updates", "updates"), ("Changes from updated files", "mod_changes"),
                       ("Unresolved items", "errors")]:
        lines += [f"## {title}", ""] + (["- " + s for s in run[key]] or ["None"]) + [""]
    lines += ["## Item results", "", "| Item | Edge | File profile | Reason | Unique axes | Player check |",
              "|---|---|---|---|---|---|"]
    for key, r in sorted(items.items()):
        edge = r.get("edge", "-")
        if r.get("width", "0") != "0":
            edge += " " + r["width"] + " m"
        axes = [r["axis."+a].split()[0] for a in fields(r, "axis.")]
        roles = ", ".join(a for a in axes if a != "-") or "-"
        lines.append(f"| {key} | {edge} | {r.get('mode', '-')} | {r.get('reason', r['revision'])} "
                     f"| {roles} | {next_check(r)} |")
    lines += ["", "## Reviewed setups", ""]
    for key, r in sorted(items.items()):
        if r.get("reviewed_grade") == "1":
            lines.append(f"- {key} / {r['mode']} ({r['width']} m, confirm at seat)")
        for tool in fields(r, "preset."):
            lines.append(f"- {key} / {tool} ({r['preset.'+tool]} m)")
    lines += ["", "## Pack inventory", ""]
    for folder, p in sorted(run["packs"].items()):
        ids = ", ".join(k for k, r in sorted(items.items()) if folder in r["packs"])
        lines.append(f"- {folder} · {p['id']} v{p['version']} · {ids}")
    lines += ["", "## Calibration detail", "",
              "Ranges are declared limits. A dash means no unique implement role. "
              "Tool-specific axes assume a verified mount.", ""]
    for key, r in sorted(items.items()):
        lines.append(f"- {key} ({r.get('controls', '-')} controls, {r.get('joints', '-')} joints)")
        for feature, value in sorted(r.items()):
            if feature.startswith(("axis.", "ambiguous.")) or ".axis." in feature:
                lines.append(f"  - {feature}  {value}")
    return "\n".join(lines) + "\n"


def write(path, value):
    temp = path.with_suffix(path.suffix + ".tmp")
    temp.write_text(value if isinstance(value, str) else json.dumps(value, indent=2, sort_keys=True),
                    encoding="utf-8")
    temp.replace(path)


def load_snapshot(store, key):
    if not re.fullmatch("[a-f0-9]{64}", key):
        raise ValueError("Invalid snapshot ID")
    data = json.loads((store / "snapshots" / (key + ".json")).read_text("utf-8"))
    if digest(data) != key:
        raise ValueError("Snapshot integrity check failed")
    return data


def run(store, root=None, *, manual_roots=(), accept=False, replay=False):
    baseline = store / "baseline.json"
    if isinstance(replay, str):
        if not re.fullmatch("[a-f0-9]{64}", replay):
            raise ValueError("Expected a full archived baseline ID")
        baseline = store / "accepted" / (replay + ".json")
    previous = json.loads(baseline.read_text("utf-8")) if baseline.exists() else None
    if previous and isinstance(replay, str) and digest(previous) != replay:
        raise ValueError("Archived baseline integrity check failed")
    if replay and not previous:
        raise ValueError("No accepted baseline to replay")
    frozen = probe(load_snapshot(store, previous["snapshot"])) if previous else None
    if replay:
        current = frozen
    else:
        files = collect(root if root else workshop(), allow_empty=bool(manual_roots))
        for i, manual_root in enumerate(manual_roots):
            files.update(collect(manual_root, manual=True, prefix=f"manual_{i}/", allow_empty=True))
        if not files:
            raise ValueError("No item definitions found. Baseline unchanged.")
        current = frozen if frozen and digest(files) == frozen["snapshot"] else probe(files)
    report = dict(current, time=datetime.now(timezone.utc).isoformat(timespec="seconds"),
                  source="frozen replay" if replay else ("Workshop and manual scan" if manual_roots else "Workshop scan"),
                  baseline=digest(previous) if previous else "none",
                  reader_changes=compare(previous, frozen, frozen=True) if previous else [],
                  updates=list(updates(frozen, current)) if previous else [],
                  mod_changes=compare(frozen, current) if previous else [],
                  errors=([f"{k} {r.get('catalog_status', r['revision'])}" for k, r in current["items"].items()
                           if "mode" not in r or r.get("catalog_status", "resolved") != "resolved"] +
                          [f"{k} attachment {field.removeprefix('attachment_unresolved.')}: {value}"
                           for k, r in current["items"].items() for field, value in r.items()
                           if field.startswith("attachment_unresolved.")]))
    store.mkdir(parents=True, exist_ok=True)
    if not replay:
        snapshots = store / "snapshots"
        snapshots.mkdir(exist_ok=True)
        target = snapshots / (current["snapshot"] + ".json")
        if not target.exists():
            write(target, files)
        load_snapshot(store, current["snapshot"])
    output = store / ("replay.md" if replay else "report.md")
    write(output.with_suffix(".json"), report)
    write(output, render(report))
    print(f"{len(current['packs'])} mods, {len(current['items'])} items, "
          f"{len(report['updates'])} Workshop changes, {len(report['reader_changes'])} reader changes, "
          f"{len(report['mod_changes'])} item changes, {len(report['errors'])} unresolved.")
    print(output)
    if report["errors"]:
        return 1
    if accept:
        archive = store / "accepted"
        archive.mkdir(exist_ok=True)
        write(archive / (digest(current) + ".json"), current)
        write(baseline, current)
        print("Accepted local baseline", digest(current))
    elif not previous:
        print("Initial inventory only. Review it and run again with --accept to freeze it.")
    elif report["reader_changes"] or report["mod_changes"]:
        return 1
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--store", type=Path, default=Path(os.environ["LOCALAPPDATA"]) /
                        "DirtTown-Testing" / "vehicle-suite", help="Private snapshots and reports")
    parser.add_argument("--workshop", type=Path, help="One account's workshop-mods folder")
    parser.add_argument("--manual-root", action="append", type=Path, default=[],
                        help="Directory containing manually installed pack folders; repeat for multiple roots")
    options = parser.add_mutually_exclusive_group()
    options.add_argument("--accept", action="store_true", help="Replace the approved baseline after review")
    options.add_argument("--replay", nargs="?", const=True, metavar="ID",
                         help="Only test approved files, optionally from an older baseline ID")
    args = parser.parse_args()
    if (args.workshop or args.manual_root) and args.replay:
        parser.error("--replay uses the frozen collection only")
    compile_probe()
    return run(args.store, args.workshop, manual_roots=args.manual_root, accept=args.accept, replay=args.replay)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as exc:
        sys.exit(f"Vehicle suite failed: {exc}")

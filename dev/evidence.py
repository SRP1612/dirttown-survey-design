"""Review local Dirt Town sessions without editing dumps, images or checklists.

    python -I dev/evidence.py
    python -I dev/evidence.py --list
    python -I dev/evidence.py --journal-only
    python -I dev/evidence.py --session SESSION --no-shots

The latest run supplies test evidence. Older runs supply screenshot candidates
and comparison timings only. Reports contain local paths and are for private use.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from datetime import datetime
from html import escape
import json
import math
import os
from pathlib import Path
import re
from statistics import mean, median
import sys
from zipfile import BadZipFile, ZipFile
import zlib

HERE = Path(__file__).resolve().parent
REPO = HERE.parent
TESTS = HERE / "TESTING.md"
GAME = Path(os.getenv("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Steam/steamapps/common/Dirt Town"
EVIDENCE = GAME / "mod_configs/survey_design/evidence"


def number(x):
    return isinstance(x, (float, int)) and not isinstance(x, bool) and math.isfinite(x)


def frame_stats(text):
    """FPS from elapsed wall time. The low uses the slowest 1% of frames."""
    lines = [s.split() for s in text.splitlines() if s.strip()]
    if not lines or "wall_ms" not in lines[0]:
        return {}
    col = lines[0].index("wall_ms")
    times = []
    for row in lines[1:]:
        try:
            ms = float(row[col])
        except (ValueError, IndexError):
            continue
        if 0 < ms < math.inf:
            times.append(ms)
    if not times:
        return {}
    slow = sorted(times, reverse=True)[:math.ceil(len(times) * .01)]
    return dict(frames=len(times), fps=1000 / mean(times), low_1_fps=1000 / mean(slow),
                frame_max_ms=max(times), spikes_33ms=sum(t > 33.33 for t in times))


@dataclass
class Dump:
    path: Path
    time: datetime
    run: str
    build: str
    site: str
    log: str
    perf: dict
    snapshot: dict | None = None
    ocr: str = ""


def read_dump(path):
    # Archive names use local time at F8. runtime.txt can be a second later.
    with ZipFile(path) as z:
        def read(name, limit=1_000_000):
            if name not in z.namelist():
                return ""
            with z.open(name) as f:
                return f.read(limit).decode("utf-8", "replace").replace("\r", "")

        match = re.search(r"(\d{8}-\d{6})(?!\d)", path.stem)
        if match:
            time = datetime.strptime(match[1], "%Y%m%d-%H%M%S")
        else:
            time = datetime.fromisoformat(read("runtime.txt", 256).split()[1])
        log = read("log.txt")
        run = re.search(r"run\.\d{8}-\d{6}\.\d+", log)
        build = re.search(r"Dirt Town [\d.]+ \((\w+)\)", log)
        site = re.search(r"^site (.+)$", read("state.txt", 4096), re.M)
        lines = [s[:350] for s in log.splitlines()
                 if re.search(r"^(save: loaded|tick ms p50|settings:)|survey_design", s)]
        return Dump(path, time, run[0] if run else path.stem, build[1] if build else "?",
                    Path(site[1]).stem if site else "?", "\n".join(lines[-12:]),
                    frame_stats(read("frames.txt")))


def load_records(folder, warnings):
    """Prefer a sidecar over its matching journal row. Never replay embedded recent_actions."""
    records = {}
    for path in sorted(folder.glob("*.jsonl")) + sorted(folder.glob("*_survey.json")):
        with path.open("rb") as f:
            for i, line in enumerate(f if path.suffix == ".jsonl" else [f.read()], 1):
                try:
                    row = json.loads(line)
                    session, seq = row["session"], row["seq"]
                    stamp = datetime.fromisoformat(row["timestamp"])
                    if (row["schema"] != 1 or not isinstance(session, str) or not session
                            or type(seq) is not int or not isinstance(row["event"], str)
                            or stamp.tzinfo or (path.suffix == ".json" and row["event"] != "capture")):
                        raise ValueError("expected a schema 1 record with local time")
                except (KeyError, TypeError, ValueError) as error:
                    warnings.append(f"{path.name} line {i} ignored ({error})")
                    continue
                old = records.get((session, seq))
                if old and any(old[k] != row.get(k) for k in old if not k.startswith("_") and k != "recent_actions"):
                    warnings.append(f"Conflicting evidence for {session} #{seq}")
                    old["_conflict"] = True
                    continue
                row.update(_time=stamp, _file=path, _line=i)
                records[session, seq] = row
                if row.get("snapshot_missing"):
                    warnings.append(f"{session} #{seq} missing sidecar. Using the journal row.")
    groups = defaultdict(list)
    for (session, seq), row in sorted(records.items()):
        groups[session].append(row)
    for session, rows in groups.items():
        if incomplete(rows):
            warnings.append(f"{session} contains dropped, missing or conflicting events. Confirm results manually.")
    return groups


def incomplete(rows):
    return (any(r.get("dropped") or r.get("_conflict") for r in rows)
            or any(b["seq"] != a["seq"] + 1 for a, b in zip(rows, rows[1:])))


def pair(dumps, groups, warnings):
    """Only accept a unique match in both directions, within two seconds."""
    candidates = defaultdict(list)
    for session, rows in groups.items():
        for row in rows:
            if row["event"] != "capture":
                continue
            nearby = [d for d in dumps if abs((d.time - row["_time"]).total_seconds()) <= 2
                      and (d.build == "?" or not row.get("game_build") or d.build == row["game_build"])]
            if len(nearby) != 1 or row.get("_conflict"):
                warnings.append(f"{session} #{row['seq']} has {len(nearby)} possible archives. Pair manually.")
            for d in nearby:
                candidates[d.path].append((row, len(nearby)))
    for d in dumps:
        options = candidates[d.path]
        if len(options) == 1 and options[0][1] == 1 and not options[0][0].get("_conflict"):
            d.snapshot = options[0][0]
        elif options:
            warnings.append(f"{d.path.name} has uncertain timing. Snapshot not attached.")
    # An archive without a snapshot can still belong to a known game run.
    runs = defaultdict(set)
    for d in dumps:
        if d.snapshot:
            runs[d.run].add(d.snapshot["session"])
    for d in dumps:
        if d.snapshot:
            d.run = d.snapshot["session"]
        elif len(runs[d.run]) == 1:
            d.run = next(iter(runs[d.run]))


def checklist(text):
    """Keep the full instructions, including multiline criteria."""
    checks = {}
    current = None
    for line in text.splitlines():
        found = re.match(r"^- \[ \] ([A-Za-z0-9]+(?:-[A-Za-z0-9]+)*)\.?\s+(.*)", line)
        if found:
            current = found[1]
            checks[current] = found[2]
        elif current and line.startswith("  "):
            checks[current] += " " + line.strip()
        else:
            current = None
    return checks


@dataclass
class Finding:
    status: str
    reason: str
    refs: tuple = ()


def assess(rows):
    """Conservative checks. A guide click or a screenshot alone can never pass a test."""
    findings = {}
    rank = ["untested", "blocked", "needs review", "pass", "fail"]

    def note(test, status, reason, *refs):
        if test not in findings or rank.index(status) >= rank.index(findings[test].status):
            findings[test] = Finding(status, reason, tuple(r["seq"] for r in refs))

    ramp = None
    prior = None
    edits = []
    for r in rows:
        kind = r["event"]
        # Measurements and input requests are observations. Actual mutations
        # and save boundaries still break the checklist's edit sequence.
        if kind in ("debug_sample", "debug_loader", "debug_state", "debug_bookmark",
                    "debug_input", "debug_click", "debug_request"):
            continue
        if kind in ("reset", "save"):
            prior = None
        if kind not in ("guide", "capture", "perf", "map", "hitch"):
            edits = (edits + [r])[-5:]
        if kind == "undo" and [e["event"] for e in edits] == ["height", "delete", "replant", "undo", "undo"]:
            h, deletion, plant, replant_undo, restore = edits
            if (all(e.get("area") == h.get("area") for e in edits) and h.get("id")
                    and h["id"] == deletion.get("id") == plant.get("old_id") == replant_undo.get("id")
                    and plant.get("id") and plant["id"] != h["id"] and restore.get("id") == plant["id"]
                    and all(e.get("back") == 1 and e.get("gone") == e.get("kept") == 0 for e in edits[-2:])
                    and number(h.get("before_m")) and h["before_m"] != h.get("after_m")
                    and restore.get("verified") is True and restore.get("restored_m") == h["before_m"]):
                note("U5", "pass", "Replanted ID followed by the prior height undo. Original height verified.", *edits)
        if kind == "guide" and isinstance(r.get("test_id"), str):
            note(r["test_id"], "needs review", f"Guide step {r.get('status', 'seen')}. Confirm manually.", r)
        if kind == "capture":
            s = r.get("settings", {})
            if not isinstance(s, dict):
                continue
            edge, blades = s.get("pad max edge m"), s.get("blades follow curves")
            if number(edge):
                if edge == 0:
                    note("PM1", "needs review", "Trimming disabled. Compare the outline with the original.", r)
                    for n in range(2, 7):
                        note(f"PM{n}", "blocked", "Pad trimming disabled at capture.", r)
                else:
                    note("PM1", "blocked", "Requires pad max edge m = 0.", r)
                    if edge == 20:
                        note("PM2", "needs review", "20 m trim active. Check outline, dashes and card.", r)
                    else:
                        note("PM2", "blocked", "Requires pad max edge m = 20.", r)
            if blades in (False, "off"):
                for tid in ("S9", "PM6"):
                    note(tid, "blocked", "Blades follow curves disabled at capture.", r)
            if blades in (True, "on"):
                note("S9", "needs review", "Check grade hold on a banked bend.", r)
                if number(edge) and edge > 0:
                    note("PM6", "needs review", "Curve following and pad trimming enabled. Check both.", r)
            layers, sticks = r.get("layers", {}), r.get("sticks", [])
            if not isinstance(layers, dict) or not isinstance(sticks, list):
                continue
            bends = [pt for pt in sticks if isinstance(pt, dict) and number(pt.get("effective_radius"))]
            banked = [pt for pt in bends if number(pt.get("effective_bank")) and pt["effective_bank"] > 0]
            if r.get("map_open") and sticks:
                if "contours" in layers and "proposed" in layers:
                    if layers["contours"] and layers["proposed"]:
                        note("LB2", "needs review", "Check each label where contour numbers cross sticks.", r)
                    else:
                        note("LB2", "blocked", "Enable both Contours and Proposed for this check.", r)
                if layers.get("bank_panel") and banked:
                    note("S7", "needs review", "Confirm the bank diagram and high-side arrows.", r)
                if layers.get("tint") and bends:
                    note("PC1", "needs review", "Check that the tint follows the bend.", r)
                    if banked:
                        note("PC3", "needs review", "Compare the tint across the banked bend.", r)
                    if s.get("cut slope") == 2 or s.get("fill slope") == 2:
                        note("PC2", "needs review", "Inspect the 2:1 slope transition.", r)
            if banked and s.get("road width m") == 8:
                note("S18", "needs review", "Check edges 4 m either side and slip width.", r)
            if len({b["effective_bank"] for b in banked}) > 1:
                note("S6", "needs review", "Check transition between different bend banks.", r)
            if bends and s.get("design speed kmh") == 30:
                note("S10", "needs review", "Verify automatic and manual bank values at 30 km/h.", r)
            if number(r.get("cut_m3")) and number(r.get("fill_m3")) and not r.get("stale"):
                note("LB1", "needs review", f"Cut {r['cut_m3']:.1f}, fill {r['fill_m3']:.1f} m³. Check long pad rows.", r)
        if kind == "bank":
            note("S1", "needs review", f"Bank requested {r.get('requested')} and applied {r.get('applied')}. Check slip.", r)
        if kind == "ramp" and r.get("marked") is True and number(r.get("count")) and r["count"] > 0:
            ramp = r
            status = "fail" if r.get("verified") is False and r.get("complete", True) else "needs review"
            if r.get("verified") is True and r.get("complete") and r.get("profile"):
                if (prior and prior.get("area") == r.get("area") and prior.get("from") == r.get("to")
                        and prior.get("to") == r.get("from") and r.get("from") != r.get("to")):
                    def geometry(event):
                        return [(p["id"], p["x"], p["z"], p["before_m"]) for p in event["profile"]]
                    try:
                        if geometry(r) == geometry(prior):
                            same = all(a["after_m"] == b["after_m"] for a, b in zip(prior["profile"], r["profile"]))
                            note("RR5", "pass" if same else "fail",
                                 "Reversed ramp produced " + ("identical" if same else "different") + " heights.", prior, r)
                    except (KeyError, TypeError):
                        note("RR5", "needs review", "Incomplete road profile.", prior, r)
                prior = r
            note("RR3", status, f"{r['count']} changed. Max error {r.get('max_error_m', '?')} m. Confirm range and untouched sticks.", r)
        elif kind == "undo" and r.get("source") == "ramp" and ramp:
            paired = (ramp, r)
            if (r.get("verified") is True and r.get("back") == ramp["count"]
                    and r.get("kept") == r.get("gone") == 0 and ramp.get("verified") is True):
                note("RR4", "pass", f"One undo restored all {r['back']} marked-ramp changes by readback.", *paired)
            elif r.get("verified") is False:
                note("RR4", "fail", "Ramp undo failed readback.", *paired)
            else:
                note("RR4", "needs review", "Incomplete ramp undo evidence.", *paired)
            ramp = None
        elif kind not in ("perf", "capture", "guide", "map", "hitch"):
            ramp = None
    # Missing events may hide a second action or a failed check.
    if incomplete(rows):
        for f in findings.values():
            if f.status == "pass":
                f.status, f.reason = "needs review", "Journal has gaps or conflicting evidence."
    return findings


DEPTH_TIMES = ("depth_prepare_ms", "depth_upload_ms", "depth_draw_ms")
METRICS = ("fps", "low_1_fps", "frame_max_ms", "spikes_32ms", "update_ms", "draw_ms", "ground_ms",
           "design_ms", "contours_ms", "tint_ms", "world_ms", "rebuilds", "io_ms", "capture_ms", *DEPTH_TIMES,
           "depth_prepare_max_ms", "depth_upload_max_ms", "depth_draw_max_ms")
RATES = ("spikes_32ms", "rebuilds")


HITCH_PARTS = ("update_ms", "world_ms", "first_person_ms", "multiplayer_ms", "io_ms", "capture_ms",
               "controllers_ms", "startup_ms", *DEPTH_TIMES)


def hitches(rows):
    """Spike frames (over 100 ms) the mod logged, with its measured share and largest timed part.

    Parts: the layers, the map window's own work besides them (map_other_ms) and the hooks outside the map.
    update_ms excludes the separately timed controllers_ms and startup_ms, which older journals lack.
    update_ms and io_ms can overlap (file work in the update half).
    Depth hooks may overlap frame work. Rank them separately without adding to mod_ms."""
    out = []
    for r in rows:
        frame, mod = r.get("frame_ms"), r.get("mod_ms")
        if r["event"] != "hitch" or not number(frame) or not number(mod) or frame <= 0:
            continue
        layers = r.get("layers") if isinstance(r.get("layers"), dict) else {}
        hooks = r.get("hooks") if isinstance(r.get("hooks"), dict) else {}
        parts = {k: v for k, v in layers.items() if number(v)}
        parts.update({k: hooks[k] for k in HITCH_PARTS if number(hooks.get(k))})
        if "update_ms" in parts:
            parts["update_ms"] = max(0.0, parts["update_ms"] - parts.get("controllers_ms", 0) - parts.get("startup_ms", 0))
        if number(hooks.get("map_ms")):
            parts["map_other_ms"] = max(0.0, hooks["map_ms"] - sum(v for v in layers.values() if number(v)))
        share = mod / frame
        top = max(parts.items(), key=lambda kv: kv[1], default=("", 0))
        out.append(dict(seq=r["seq"], time=r.get("timestamp", "?"), scene=r.get("scene") or "unknown", frame_ms=frame,
                        mod_ms=mod, share=share, top=top[0] if top[1] > 0 else "",
                        top_ms=top[1], parts=parts, suppressed=r.get("suppressed", 0)))
    return out


def spike_summary(rows, spikes):
    high = sum(h["share"] >= .5 for h in spikes)
    low = sum(h["share"] < .1 for h in spikes)
    limited = any(r["event"] == "hitch_limit" for r in rows) or any(h["suppressed"] for h in spikes)
    return (f"{len(spikes)} spike frames logged (S&D share >=50% on {high}, "
            f"10% to <50% on {len(spikes) - high - low}, <10% on {low})"
            + (". Recording limit reached. Later spikes omitted." if limited else ""))


def summarize(data):
    summary = {}
    for key in METRICS:
        values = [r[key] * 1000 / r["frames"] if key in RATES else r[key]
                  for r in data if number(r.get(key))]
        if values:
            summary[key] = median(values)
    return summary


def regressed(key, baseline, current):
    if key == "capture_ms":
        return False  # total time also depends on the number of captures
    if key.endswith("fps"):
        return current < .9 * baseline
    return current > max(1.1 * baseline, baseline + .1)


def comparisons(groups, session):
    """Use comparable site, save, scene, game build and recording mode only."""
    samples = defaultdict(list)
    for sid, records in groups.items():
        for row in records:
            if row["event"] != "perf" or not number(row.get("frames")) or row["frames"] < 100:
                continue
            scene = tuple(str(row.get(key) or "") for key in ("site", "save", "scene", "game_build"))
            commit, recording = row.get("commit"), row.get("recording")
            if (not all(scene) or not isinstance(commit, str) or not commit or commit.startswith(("unknown", "?"))
                    or type(recording) is not bool):
                continue
            samples[scene, sid, commit, recording].append(row)
    results = []
    for (scene, sid, commit, recording), records in samples.items():
        if sid != session:
            continue
        start = min(r["_time"] for r in records)
        older = [(max(r["_time"] for r in data), other, version, data)
                 for (key, other, version, mode), data in samples.items()
                 if key == scene and version != commit and mode == recording
                 and max(r["_time"] for r in data) < start]
        pairs = []
        current = summarize(records)
        if older:
            history = [(version, other, summarize(data)) for _, other, version, data in sorted(older)]
            version, other, previous = history[-1]
            pairs.append((f"{version} ({other}) to {commit}", previous, current, "previous"))
            if len(history) > 1:
                version, other, first = history[0]
                pairs.append((f"Since {version} ({other})", first, current, "history"))
        opposite = [r for (key, _, version, mode), data in samples.items()
                    if key == scene and version == commit and mode != recording
                    for r in data if r["_time"] <= records[-1]["_time"]]
        if opposite:
            other_mode = summarize(opposite)
            off, on = (other_mode, current) if recording else (current, other_mode)
            pairs.append((f"{commit} recording off to on", off, on, "overhead"))
        for title, before, after, comparison in pairs:
            changes = []
            for metric in METRICS:
                if metric not in before or metric not in after:
                    continue
                x, y = before[metric], after[metric]
                flag = ""
                if comparison != "overhead" and regressed(metric, x, y):
                    flag = commit
                    if comparison == "history":
                        for version, _, past in reversed(history[1:]):
                            if metric not in past or not regressed(metric, x, past[metric]):
                                break
                            flag = version
                label = metric + " / 1k frames" if metric in RATES else metric
                changes.append((label, x, y, flag))
            if changes:
                mode = "recording" if recording else "benchmark"
                results.append((" / ".join((*scene, mode)), title, changes))
    return results


def esc(value):
    return escape(str(value))


def link(path, label):
    return f'<a href="{esc(path.resolve().as_uri())}">{esc(label)}</a>'


def html_table(headers, rows):
    head = "".join(f"<th>{esc(t)}</th>" for t in headers)
    body = "".join("<tr>" + "".join(f"<td>{v}</td>" for v in row) + "</tr>" for row in rows)
    return f'<div class="wide"><table><thead><tr>{head}</tr></thead><tbody>{body}</tbody></table></div>'


STYLE = """
*{box-sizing:border-box}body{margin:auto;max-width:1260px;padding:24px;background:#faf8f1;color:#14352e;
font:16px/1.48 'Segoe UI',sans-serif}h1,h2{letter-spacing:-.025em}h2{border-top:2px solid #23594e;
padding-top:16px;margin:40px 0 12px}a{color:#11655e}a:hover{color:#a34d13}
nav,.counts{display:flex;gap:12px;flex-wrap:wrap}nav{position:sticky;top:0;background:#14352e;
padding:12px 18px;z-index:2}nav a{color:white}nav a:hover{color:#fcd492}
.counts b{font-size:1.1rem;padding:10px 16px;border-radius:6px}small{color:#536663}
.wide{overflow:auto}table{width:100%;border-collapse:collapse;text-align:left}
th,td{padding:8px 12px;vertical-align:top;border-bottom:1px solid #cad2c9}th{background:#e7e9df}
td:first-child,th{white-space:nowrap}tr:target,details:target{outline:2px solid #da9739;outline-offset:-2px}
pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:13px;background:#efeee7;padding:12px}
summary{cursor:pointer;padding:6px 0}.pass{background:#cee6cc}.fail{background:#ffd9cc;color:#8e2710}
.blocked{background:#ffe6ad}.review{background:#d5e6f6}.untested{background:#e8e8de}
.badge{display:inline-block;white-space:nowrap;border-radius:4px;padding:2px 6px}
#captures img{max-width:240px;height:auto}details{margin-bottom:5px}code{overflow-wrap:anywhere}
"""


def metrics(data):
    return " · ".join(f"{name} {value:.3g}" for name, value in data.items() if number(value))


def visual_checks(dumps):
    """OCR locates relevant images. It cannot establish the outcome of an action."""
    cues = {
        "RR1": ("ramp from", "ramp to", "clear"),
        "RR2": ("from g2", "to g5"),
        "RR3": ("ramped", "changed"),
        "LB1": ("pad", "cut", "fill", "net"),
        "LB2": ("contours every", "survey map"),
        "PM2": ("left out", "pad max edge"),
        "S1": ("outside edge", "inside", "bank"),
        "S7": ("superelevation", "left edge", "right edge"),
        "U3": ("undone", "stick", "back"),
    }
    matches = defaultdict(list)
    for i, dump in enumerate(dumps):
        for tid, words in cues.items():
            if all(w in dump.ocr for w in words):
                matches[tid].append(i)
    return matches


def render(out, session, dumps, groups, warnings, gallery, videos=None, video_shift=0):
    rows = groups.get(session, [])
    findings = assess(rows)
    matches = visual_checks(dumps)
    for key in matches:
        findings.setdefault(key, Finding("needs review", "Possible visual match. Check the setup and result."))
    tests = checklist(TESTS.read_text("utf-8"))
    results = {key: findings.get(key, Finding("untested", "No matching evidence.")) for key in tests}
    counts = Counter(f.status for f in results.values())
    statuses = ("fail", "blocked", "needs review", "pass", "untested")
    def badge(status, count=""):
        color = status.split()[-1]
        return f'<b class="badge {color}">{count} {status}</b>'

    have_timeline = rows and (videos or any(row["event"].startswith("debug_") for row in rows))
    jump = '<a href="#timeline">Timeline</a>' if have_timeline else ""
    page = ['<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">',
            f"<title>Survey &amp; Design | {esc(session)}</title><style>{STYLE}</style><body>",
            f'<small>DIRT TOWN &nbsp; / &nbsp; SURVEY &amp; DESIGN &nbsp; / &nbsp; {esc(session)}</small>',
            f'<h1>Session review</h1><nav>{jump}<a href="#checks">Checks</a><a href="#performance">Performance</a>'
            '<a href="#captures">Captures</a><a href="#journal">Journal</a><a href="#gallery">Screenshot search</a></nav>',
            f'<p>Open items in {link(TESTS,"TESTING.md")} · {len(dumps)} dumps · {len(rows)} journal entries. '
            'Checks use this session only. Historical captures can suggest images for the guide.</p>',
            '<div class="counts">' + "".join(badge(s, counts[s]) for s in statuses) + '</div>']
    if not rows:
        page.append("<p>Legacy session or missing journal. Review screenshots and frame samples manually.</p>")
    if warnings:
        page.append(f'<details><summary class="blocked">{len(warnings)} input or pairing warnings across runs</summary>'
                    + "<br>".join(map(esc, warnings)) + "</details>")
    if have_timeline:
        sys.path.insert(0, str(HERE))  # python -I omits the script directory
        from debug_timeline import timeline
        page.append(timeline(rows, videos, video_shift))
    page.append('<h2 id="checks">Checks</h2>')
    proposals = [f"# Suggested TESTING.md edits for {session}", "", "Review before applying.", ""]
    for status in statuses:
        items = []
        for key, f in results.items():
            if f.status != status:
                continue
            refs = " ".join(f'<a href="#event-{n}">#{n}</a>' for n in f.refs)
            refs += " ".join(f' <a href="#dump-{i}">{dumps[i].time:%H:%M:%S}</a>' for i in matches[key])
            items.append((esc(key), esc(tests[key]), esc(f.reason) + " " + refs))
            if status == "pass":
                proposals.append(f"- [x] {key}. {tests[key]} ({f.reason} Journal entries {', '.join(map(str, f.refs))}.)")
        if items:
            opened = "" if status == "untested" else " open"
            page.append(f'<details{opened}><summary>{badge(status, len(items))}</summary>'
                        + html_table(("ID", "Checklist", "Evidence"), items) + "</details>")
    if not counts["pass"]:
        proposals.append("No new boxes supported by complete evidence.")
    (out / "proposals.md").write_text("\n".join(proposals) + "\n", "utf-8")
    page.append('<p><a href="proposals.md">Proposed checklist edits</a> · No checklist was changed.</p>')
    page.append('<h2 id="performance">Performance</h2>')
    spikes = hitches(rows)
    if (any("depth_prepare_ms" in r for r in rows if r["event"] == "perf")
            or any("depth_prepare_ms" in h["parts"] for h in spikes)):
        page.append("<p>Depth timings measure CPU time spent preparing, uploading and submitting the world overlay. "
                    "They exclude the game's own callbacks and do not measure GPU execution. Each window shows "
                    "per-frame means and peaks. Spikes show work completed since the last sample. This work can overlap update "
                    "and drawing, so the S&amp;D share excludes these timings.</p>")
    diffs = comparisons(groups, session)
    if diffs:
        page.append("<p>Medians of windows with at least 100 frames. Compare the latest and earliest matching builds, "
                    "or recording off and on within a build. A drop over 10% in FPS or a rise over 10% and 0.1 "
                    "in cost is a regression candidate. Confirm on repeat runs. The first measured change "
                    "may span untested commits. Builds marked dirty can include additional edits.</p>")
        for scene, title, changes in diffs:
            page.append(f"<h3>{esc(title)}</h3><p>{esc(scene)}</p>")
            page.append(html_table(("Metric", "From", "To", "Delta", "Potential regression since"), [
                (metric, f"{x:.3f}", f"{y:.3f}", f"{y-x:+.3f}", f'<b class="fail">{esc(flag)}</b>' if flag else "")
                for metric, x, y, flag in changes]))
    else:
        page.append("<p>No equivalent baseline. Repeat the same site, save and scene with a known build and matching recording mode.</p>")
    windows = [(f'<a href="#event-{r["seq"]}">#{r["seq"]}</a>', esc(r.get("scene", "?")),
                esc(r.get("commit", "?")), esc(r.get("recording", "?")), metrics({k: r.get(k) for k in METRICS}))
               for r in rows if r["event"] == "perf"]
    if windows:
        page.append(html_table(("Window", "Scene", "Build", "Recording", "Timings"), windows))
    page.append('<h3 id="spikes">Spike frames (over 100 ms)</h3>')
    page.append(f"<p>{esc(spike_summary(rows, spikes))}</p>")
    if spikes:
        page.append("<p>Share measures time in S&amp;D update and drawing. Other frame time can include "
                    "the game, recording and system load. These timings alone cannot identify the cause.</p>")
        page.append(html_table(("Entry", "Time", "Scene", "Frame ms", "Mod ms", "S&D share", "Largest part", "Parts"), [
            (f'<a href="#event-{h["seq"]}">#{h["seq"]}</a>', esc(h["time"]), esc(h["scene"]), f"{h['frame_ms']:.1f}",
             f"{h['mod_ms']:.1f}", f"{h['share']:.1%}", esc(f"{h['top']} {h['top_ms']:.1f}" if h["top"] else "—"),
             metrics({k: v for k, v in h["parts"].items() if v >= .05 or k in DEPTH_TIMES}))
            for h in spikes]))
    else:
        page.append("<p>Spike logging requires benchmark, record, guided or debug mode.</p>")
    if dumps:
        page.append("<p>F8 samples use game frame wall times. The 1% low uses the mean time of the slowest 1%. "
                    "Short samples can overlap and do not isolate the mod.</p>")
        page.append(html_table(("Time", "Site", "Frames", "FPS", "1% low", "Peak ms", "Over 33.33 ms"), [
            (f'<a href="#dump-{i}">{d.time:%H:%M:%S}</a>', esc(d.site),
             *(f"{d.perf[k]:.1f}" if isinstance(d.perf.get(k), float) else d.perf.get(k, "—")
               for k in ("frames", "fps", "low_1_fps", "frame_max_ms", "spikes_33ms")))
            for i, d in enumerate(dumps)]))
    page.append('<h2 id="captures">Captures</h2>')
    for i, d in enumerate(dumps):
        page.append(f'<h3 id="dump-{i}">{d.time} · {esc(d.site)} · {esc(d.build)}</h3>')
        page.append(link(d.path, d.path.name))
        if d.snapshot:
            seq = d.snapshot["seq"]
            page.append(f' · <a href="#event-{seq}">Snapshot #{seq} and settings</a>')
            readings = {k: d.snapshot.get(k) for k in ("original_m", "current_m", "design_m", "cut_m3", "fill_m3")}
            if number(readings["current_m"]) and number(readings["design_m"]):
                delta = readings["design_m"] - readings["current_m"]
                readings["design minus current (m)"] = round(delta, 4)
            if metrics(readings):
                page.append(f"<p>{metrics(readings)}</p>")
                if d.snapshot.get("stale") or d.snapshot.get("missing"):
                    page.append('<p class="blocked">Volumes stale or partially sampled. Verify before use.</p>')
        else:
            page.append(" · No matched snapshot")
        page.append('<div>')
        for name in ("shot_ui.jpg", "shot.jpg"):
            img = out / "shots" / d.path.stem / name
            if img.is_file():
                url = esc(img.relative_to(out).as_posix())
                page.append(f'<a href="{url}"><img alt="{name}" loading="lazy" src="{url}"></a>')
        page.append(f'</div><details><summary>Log excerpts</summary><pre>{esc(d.log)}</pre></details>')
        if d.ocr:
            page.append(f'<details><summary>Recognized screen text</summary><pre>{esc(d.ocr)}</pre></details>')
    page.append('<h2 id="journal">Journal</h2>')
    guided = [(f'<a href="#event-{r["seq"]}">#{r["seq"]}</a>', esc(r.get("test_id", "?")),
               esc(r.get("status", "?"))) for r in rows if r["event"] == "guide"]
    if guided:
        page.append("<h3>Guided steps</h3><p>Includes skipped steps and checks already ticked in the checklist.</p>")
        page.append(html_table(("Entry", "ID", "Action"), guided))
    for r in rows:
        detail = {k: v for k, v in r.items() if not k.startswith("_") and k != "recent_actions"}
        page.append(f'<details id="event-{r["seq"]}"><summary>#{r["seq"]} · {esc(r["timestamp"])} · '
                    f'{esc(r["event"])} · {esc(r.get("mod_version","?"))} / {esc(r.get("commit","?"))}</summary>'
                    + link(r["_file"], f"{r['_file'].name} line {r['_line']}")
                    + f'<pre>{esc(json.dumps(detail, indent=2, ensure_ascii=False))}</pre></details>')
    page.append(f'<section id="gallery">{gallery}</section></body></html>')
    (out / "index.html").write_text("\n".join(page), "utf-8")
    return counts


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--dumps", type=Path, help="directory of F8 zips (default all Dirt Town profiles)")
    parser.add_argument("--evidence", type=Path, default=EVIDENCE, help="directory of mod journals and snapshots")
    parser.add_argument("--out", type=Path, default=REPO / "surveys/evidence", help="local report directory")
    parser.add_argument("--session", help="journal session or game run name (default latest)")
    parser.add_argument("--list", action="store_true", help="list available sessions without writing reports")
    parser.add_argument("--no-shots", action="store_true", help="skip screenshot matching and gallery generation")
    parser.add_argument("--journal-only", action="store_true", help="skip all F8 archives and review the journal timeline")
    parser.add_argument("--videos", type=Path, help="local Bandicam MP4 folder (debug default E:/S&D/VideoDumps)")
    parser.add_argument("--video-shift", type=float, default=0, help="seconds to add to clip start times")
    args = parser.parse_args(argv)
    if not math.isfinite(args.video_shift):
        parser.error("video shift must be finite")
    warnings = []
    groups = load_records(args.evidence.resolve(), warnings)
    profiles = Path(os.getenv("APPDATA", Path.home())) / "Dirt Town"
    archives = args.dumps.resolve().glob("*.zip") if args.dumps else profiles.glob("*/dumps/*.zip")
    dumps = []
    for path in (() if args.journal_only else sorted(archives)):
        try:
            dumps.append(read_dump(path))
        except (BadZipFile, OSError, ValueError, IndexError, RuntimeError, EOFError, zlib.error) as exc:
            warnings.append(f"{path.name} ignored ({exc})")
    dumps.sort(key=lambda d: d.time)
    if not args.journal_only:
        pair(dumps, groups, warnings)
    sessions = {sid: max(r["_time"] for r in rows) for sid, rows in groups.items()}
    for d in dumps:
        sessions[d.run] = max(d.time, sessions.get(d.run, d.time))
    if not sessions:
        parser.error("\n".join(warnings + ["No usable F8 dumps or journals. Check --dumps and --evidence."]))
    if args.list:
        for sid in sorted(sessions, key=sessions.get, reverse=True):
            print(sessions[sid], sid, sum(d.run == sid for d in dumps), "dumps", len(groups.get(sid, [])), "entries")
        return
    sid = args.session or max(sessions, key=sessions.get)
    if sid not in sessions:
        parser.error("Unknown session. Use --list for session names.")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    gallery = "<h2>Screenshot search disabled</h2>" if args.no_shots else "<h2>No screenshots found</h2>"
    if not args.no_shots and dumps:
        sys.path.insert(0, str(HERE))  # Python -I omits the script directory.
        from evidence_shots import generate
        snapshots = {d.path.stem: {k: v for k, v in d.snapshot.items() if not k.startswith("_")}
                     for d in dumps if d.snapshot}
        print(f"Searching {len(dumps)} archives for screenshot candidates...", flush=True)
        observations = {}
        gallery = generate([d.path for d in dumps], out, snapshots=snapshots, observations=observations)
        for d in dumps:
            d.ocr = observations.get(d.path.stem, "")
    selected = [d for d in dumps if d.run == sid]
    videos = args.videos
    if args.journal_only or any(r["event"].startswith("debug_") for r in groups.get(sid, [])):
        videos = videos or Path("E:/S&D/VideoDumps")
    counts = render(out, sid, selected, groups, warnings, gallery, videos, args.video_shift)
    spikes = hitches(groups.get(sid, []))
    print(f"{sid} | {len(selected)} dumps | {len(warnings)} warnings | " +
          " | ".join(f"{n} {status}" for status, n in counts.items()) +
          f" | {spike_summary(groups.get(sid, []), spikes)}")
    print(out / "index.html")


if __name__ == "__main__":
    main()

"""One foreground Dirt Town action and a debug bookmark with its F8 bundle. See PLAYTEST.md."""
import argparse
import ctypes as ct
from ctypes import wintypes as win
from datetime import datetime
import json
import math
import os
from pathlib import Path
import re
import sys
import time
from zipfile import ZipFile, BadZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import evidence as ev

OUT = ev.REPO / "surveys/playtest"
DUMPS = Path(os.environ["APPDATA"]) / "Dirt Town"
KEYS = {"map": "M", "world": "F3", "slip": "Home", "volumes": "B", "volume-details": "B",
        "keys": "End", "source": "F6", "tracking-request": "T"}
BINDINGS = {"map": "show map", "world": "show in world", "slip": "show hud", "volumes": "volumes",
            "volume-details": "volumes", "keys": "show keys", "source": "independent design",
            "tracking-request": "follow curves"}
# Only Move and its preview can opt in to a fresh four-stick native road.
# No arbitrary coordinates, repeated scrolling, Level or Delete release.
# Deltas in client pixels from the centre of the wheel.
PROJECT_WHEEL = {"radial-height": (0, -130), "radial-radius": (92, -92),
                 "radial-bank": (130, 0), "radial-grade": (92, 92),
                 "radial-place": (0, 130), "radial-cancel": (0, -130),
                 "radial-move-preview": (-92, 92), "radial-move": (-92, 92),
                 "radial-escape": (-92, 92), "radial-return": (-92, -92)}
EXTRA_HUBS = {"rebound-centre", "mouse-centre"}
HELD_CAPTURE = {"radial-centre", "grade-wheel", "radial-cancel", "radial-move-preview", "radial-return", *EXTRA_HUBS}
# One bounded step to test Move from farther away or clear the gold target.
DEMO_STEPS = {"step-back": "S", "step-right": "D"}
DEMO_ACTIONS = {"radial-move", "radial-move-preview", *DEMO_STEPS}
# Binding, displayed name, VK, mouse down / up flags, side-button identifier.
MOUSE_PRESETS = {
    "3 button": ("select target alternate", "Mouse3", 4, 0x20, 0x40, 0),
    "5 button": ("select target", "Mouse4", 5, 0x80, 0x100, 1),
    "right mouse": (None, "Mouse2", 2, 0x08, 0x10, 0),
}
# Named solo input checks only. Each uses the same single tap and post-action dump
# as the map shortcuts. An equipped probe must never run as a normal edit instead.
# Action -> required binding, displayed key, virtual key, must have Grade Sticks.
FOOT_KEYS = {
    "grade-move": ("move stake here", "Num4", 0x64, True),
    "grade-snap": ("snap to curve", "Num6", 0x66, True),
    "grade-raise": ("raise stake", "Num8", 0x68, True),
    "grade-lower": ("lower stake", "Num2", 0x62, True),
    "grade-type": ("type height", "Num5", 0x65, True),
    "grade-target": ("radial key", "R", ord("R"), True),
    "grade-wheel": ("radial key", "R", ord("R"), True),
    "grade-middle": ("select target alternate", "Mouse3", 4, True),
    "grade-stow": ("raise stake", "Num8", 0x68, True),
    "raise-selected": ("raise stake", "Num8", 0x68, False),
    "select-target": ("radial key", "R", ord("R"), False),
    "radial-centre": ("radial key", "R", ord("R"), False),
    **{name: ("radial key", "R", ord("R"), False) for name in PROJECT_WHEEL},
    "clear-selection": ("clear selection", "Num-", 0x6D, False),
    "old-keys": ("show keys", "Ctrl+End", 0x6E, False),  # Unbound Num. in 1.0
}

# Action -> binding, displayed name, virtual key, Ctrl, Shift, Alt, where it may run.
# Machine switching is not in the snapshot bindings. Its keys come from the settings file.
SHORTCUTS = {
    "add-point": ("add point here", "Alt+Ins", 0x2D, False, False, True, "foot"),
    "bake-preview": ("bake bank to pad", "Ctrl+Num6", 0x66, True, False, False, "foot"),
    "machine-list": ("choose machine", "Alt+V", ord("V"), False, False, True, "either"),
    "machine-return": ("return to machine", "Alt+Home", 0x24, False, False, True, "either"),
    "limiter-cycle": ("cycle limiter", "Alt+F5", 0x74, False, False, True, "seat"),
    "limiter-toggle": ("toggle limiter", "Alt+T", ord("T"), False, False, True, "seat"),
    "slip-view": ("cycle slip", "Ctrl+Shift+Home", 0x24, True, True, False, "either"),
    "minimap-in": ("minimap zoom in", "Ctrl+=", 0xBB, True, False, False, "either"),
    "minimap-out": ("minimap zoom out", "Ctrl+-", 0xBD, True, False, False, "either"),
}
UNRECORDED = {"machine-list", "machine-return"}
NEXT_LIMITER = {"off": "soft", "soft": "hard", "hard": "off"}


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def records(session):
    groups = ev.load_records(ev.EVIDENCE, [])
    require(session in groups, "No such recording. Check playtest mode and session ID.")
    return groups, groups[session]


def archives():
    return set(DUMPS.glob("*/dumps/*.zip"))


def active_design(row):
    # 'live' names the native stick reader, which switches off in a solo project.
    # A file preview, a menu and a contradictory pair of flags still fail closed.
    if row.get("independent") is True:
        return row.get("live") is False and bool(row.get("site")) and row["site"] != "site"
    return row.get("live") is True and row.get("independent", False) is False


def bundle(session, seq, action="review", start=None, fresh=None, bookmark_seq=None):
    groups, rows = records(session)
    row = next((r for r in rows if r["seq"] == seq and r["event"] == "capture"), None)
    require(row, "No capture at that sequence.")
    dumps = []
    for path in archives():
        # F8 archive names carry local time. Skip unrelated historical zips.
        stamp = re.search(r"(\d{8}-\d{6})(?!\d)", path.stem)
        if stamp and abs((datetime.strptime(stamp[1], "%Y%m%d-%H%M%S") - row["_time"]).total_seconds()) > 2:
            continue
        dumps.append(ev.read_dump(path))
    ev.pair(dumps, groups, [])
    matches = [d for d in dumps if d.snapshot is row]
    require(len(matches) == 1 and (fresh is None or matches[0].path in fresh),
            "No unique matching F8 archive. Check the report manually.")
    dump = matches[0]
    with ZipFile(dump.path) as z:
        ui = z.read("shot_ui.jpg")
        require(ui.startswith(b"\xff\xd8") and ui.endswith(b"\xff\xd9"), "Incomplete UI screenshot.")
    folder = OUT / session / str(seq)
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "shot_ui.jpg").write_bytes(ui)
    events = [r for r in rows if (start or 0) < r["seq"] <= seq]
    summary = {k: row.get(k) for k in ("session", "seq", "timestamp", "commit", "game_build",
               "mod_version", "site", "save", "live", "independent", "map_open", "edit", "selected",
               "grade_sticks_equipped", "tracking", "world", "layers", "solo", "machine_detected",
               "project_status", "draw_tool", "draft_points", "volumes_on", "volumes_detail", "undo_depth",
               "selected_ref", "radial")}
    summary.update(archive=dump.path.name, action=action, after_seq=start,
                   events=[(r["seq"], r["event"]) for r in events if r["event"] not in ("perf", "hitch")],
                   incomplete=ev.incomplete(rows) or rows[0]["seq"] != 1,
                   image=str(folder / "shot_ui.jpg"))
    if bookmark_seq is not None:
        summary["bookmark_seq"] = bookmark_seq
    if action == "map":
        changes = [r.get("open") for r in events if r["event"] == "map"]
        summary["map_event_matches"] = changes == [row.get("map_open")] and type(row.get("map_open")) is bool
    if action == "source":
        prior = next((r for r in reversed(rows) if r["event"] == "capture" and r["seq"] <= (start or 0)), None)
        summary["source_changed"] = bool(prior and type(prior.get("independent")) is bool
                                         and prior.get("site") and prior["site"] == row.get("site")
                                         and prior.get("save") == row.get("save")
                                         and row.get("independent") is (not prior["independent"]))
    if action in SHORTCUTS and start is not None:
        prior = next((r for r in reversed(rows) if r["event"] == "capture" and r["seq"] <= start), None)
        summary.update(shortcut_result(action, prior, row, events))
    stem = action.split()[0]
    (folder / (stem + ".json")).write_text(json.dumps(summary, indent=2), encoding="utf-8")
    (folder / "snapshot.json").write_text(json.dumps({k:v for k,v in row.items() if not k.startswith("_")},
                                                    indent=2), encoding="utf-8")
    note = folder / (stem + ".md")
    if not note.exists():
        note.write_text(
            f"# {action} · {session} #{seq}\n\n"
            f"Mod `{row.get('mod_version')}` · commit `{row.get('commit')}` · game `{row.get('game_build')}`  \n"
            f"F8 `{dump.path.name}` · [Action and events]({stem}.json) · [Snapshot](snapshot.json)\n\n"
            "![Dirt Town UI at capture](shot_ui.jpg)\n\n"
            "- Checklist ID and expected behavior — pending\n- Observed in journal — pending\n"
            "- Visible in screenshot — pending\n- Verdict — unreviewed\n- Fix and retest — pending\n",
            encoding="utf-8")
    print(json.dumps(summary, indent=2))
    require(not summary["incomplete"] and summary.get("map_event_matches", True)
            and summary.get("source_changed", True) and summary.get("input_matches", True)
            and summary.get("result_matches", True) and active_design(row),
            "Inconclusive. Inspect the recording before proceeding.")


def shortcut_result(action, prior, row, events):
    """Check that only the intended shortcut registered, and any state it should change."""
    name = SHORTCUTS[action][0]
    inputs = [r for r in events if r["event"] == "debug_input" and r.get("action") != "debug bookmark"]
    if action == "slip-view":  # The loader can report the plain Home shortcut too. The mod ignores it.
        inputs = [r for r in inputs if r.get("action") != "show hud"]
    result = dict(input_matches=len(inputs) == 1 and inputs[0].get("action") == name
                  and inputs[0].get("keyboard") is True and inputs[0].get("controller") is False)
    before, after = prior or {}, row
    if action.startswith("limiter-"):
        old, new = (r.get("settings", {}).get("excavator limiter") for r in (before, after))
        result.update(limiter=[old, new], result_matches=old in NEXT_LIMITER and new in NEXT_LIMITER and
                      (new == NEXT_LIMITER[old] if action == "limiter-cycle" else (old == "off") != (new == "off")))
    elif action in ("add-point", "bake-preview"):
        result["undo"] = [before.get("undo_depth"), after.get("undo_depth")]
        if action == "bake-preview":  # A refusal can leave the map closed. Neither outcome may plant.
            result["result_matches"] = type(before.get("undo_depth")) is int \
                and before["undo_depth"] == after.get("undo_depth")
    return result


def saved_binding(name):
    """Read a shortcut the snapshot leaves out from the settings of the copy under test."""
    path = ev.GAME / "mod_configs/survey_design.ini"
    require(path.is_file(), "Settings file not found. Cannot verify the shortcut.")
    found = [value.strip() for key, sep, value in
             (line.partition("=") for line in path.read_text(encoding="utf-8-sig").splitlines()
              if not line.lstrip().startswith(("#", ";")))
             if sep and key.strip().lower() == name]
    require(len(found) == 1, "Shortcut missing or repeated in the settings file.")
    return found[0]


def validate_shortcut(prior, action):
    name, label, _, _, _, _, where = SHORTCUTS[action]
    tracking = prior.get("tracking", {})
    require(prior.get("solo") is True and prior.get("save_solo") is True and prior.get("restore_pending") is False
            and prior.get("site") and prior["site"] != "site" and type(prior.get("independent")) is bool
            and prior.get("map_open") is False and prior.get("edit") is False
            and prior.get("draw_tool") == 0 and prior.get("draft_points") == 0
            and prior.get("grade_sticks_equipped") is False and prior.get("radial", {}).get("open") is False
            and all(tracking.get(k) is False for k in ("enabled", "following", "native_hold")),
            "Use a solo site with the map and wheel closed, Grade Sticks stowed and tracking off.")
    seated = prior.get("machine_detected")
    require(type(seated) is bool and (where == "either" or seated is (where == "seat")),
            {"foot": "Leave the machine first.", "seat": "Take the machine's seat first."}.get(where, "Seat state unknown."))
    bindings = prior.get("bindings", {})
    actual = saved_binding(name) if action in UNRECORDED else bindings.get(name)
    require(actual == label and list(bindings.values()).count(label) == (action not in UNRECORDED),
            "Check the current shortcut and remove any conflicting binding.")
    if where == "foot":
        require(prior.get("save"), "Use a named disposable save for design actions.")
    if action == "bake-preview":
        require(prior.get("selected"), "Select one road point first.")
    if where == "seat":
        require(prior.get("settings", {}).get("excavator limiter") in NEXT_LIMITER, "Unknown limiter mode.")


def shortcut_probe(pid, action):
    _, _, vk, ctrl, shift, alt, _ = SHORTCUTS[action]
    u = ct.windll.user32
    foreground(pid)
    require(action != "bake-preview" or u.GetKeyState(0x90) & 1, "Turn Num Lock on.")
    require(not u.GetAsyncKeyState(vk) & 0x8000, "Release the test key first.")
    tap(pid, vk, ctrl, shift, alt=alt)


def foreground(pid, *, held_mouse=None):
    u = ct.windll.user32
    u.GetForegroundWindow.restype = win.HWND
    hwnd = win.HWND(u.GetForegroundWindow())
    owner = win.DWORD()
    u.GetWindowThreadProcessId(hwnd, ct.byref(owner))
    require(owner.value == pid and not u.IsIconic(hwnd), "Dirt Town lost focus. Stopped.")
    require(not any(u.GetAsyncKeyState(k) & 0x8000 for k in (1, 2, 4, 5, 6, 16, 17, 18, 27, 91, 92)
                    if k != held_mouse),
            "Mouse button, modifier or Escape held. Stopped.")
    return hwnd


def check_process(pid, session):
    k = ct.windll.kernel32
    k.OpenProcess.restype = win.HANDLE
    handle = win.HANDLE(k.OpenProcess(0x1000, False, pid))
    require(handle.value, "Game process unavailable.")
    try:
        name = ct.create_unicode_buffer(32768)
        size = win.DWORD(len(name))
        require(k.QueryFullProcessImageNameW(handle, 0, name, ct.byref(size))
                and Path(name.value).name.lower() == "dirttown.exe", "Expected dirttown.exe.")
        times = [ct.c_ulonglong() for _ in range(4)]
        require(k.GetProcessTimes(handle, *(ct.byref(t) for t in times))
                and 0 < times[0].value <= int(session.split("_")[0]), "Stale recording for reused PID.")
    finally:
        k.CloseHandle(handle)


def shortcut_vk(action):
    key = KEYS[action]
    return ord(key) if len(key) == 1 else {"Home": 0x24, "End": 0x23, "F3": 0x72, "F6": 0x75}[key]


EXTENDED = (0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2D)  # End, Home, arrows, Insert. Otherwise numpad.


def tap(pid, key, ctrl=False, shift=False, *, alt=False, while_held=None, held_mouse=None):
    u = ct.windll.user32
    if held_mouse is None:
        foreground(pid)
    else:
        require(key == 0x77 and held_mouse in (2, 4, 5) and not (ctrl or shift or alt or while_held)
                and u.GetAsyncKeyState(held_mouse) & 0x8000, "Only take F8 during a held preset.")
        foreground(pid, held_mouse=held_mouse)
    keys = ([17] if ctrl else []) + ([16] if shift else []) + ([18] if alt else []) + [key]
    try:
        for code in keys:
            u.keybd_event(code, u.MapVirtualKeyW(code, 0), 1 if code in EXTENDED else 0, 0)
        time.sleep(.55 if key == 0x77 else .12)  # F8 can stall the game before the mod polls it.
        if while_held:
            while_held()
    finally:
        for code in reversed(keys):
            u.keybd_event(code, u.MapVirtualKeyW(code, 0), 3 if code in EXTENDED else 2, 0)


POINTER = {"click":4, "edit-click":4, "road-click":4, "right-click":4, "edit-right-click":4, "ctrl-click":4,
           "shift-click":4, "edit-shift-click":4, "hover":4, "edit-hover":4, "box":6}


def click(pid, action, x, y, *values):
    width, height = values[-2:]
    right = action in ("right-click", "edit-right-click")
    modifier = {"ctrl-click":17, "box":16, "shift-click":16, "edit-shift-click":16}.get(action)
    u = ct.windll.user32
    hwnd = foreground(pid)
    rect, pt = win.RECT(), win.POINT(x, y)
    require(u.GetClientRect(hwnd, ct.byref(rect)) and (rect.right, rect.bottom) == (width, height)
            and 0 <= x < width and 0 <= y < height, "Outside client or screenshot dimensions changed.")
    require(u.ClientToScreen(hwnd, ct.byref(pt)) and u.SetCursorPos(pt.x, pt.y), "Cannot move cursor.")
    time.sleep(.15)
    actual = win.POINT()
    u.WindowFromPoint.restype = win.HWND
    require(foreground(pid).value == hwnd.value and u.WindowFromPoint(pt) == hwnd.value
            and u.GetCursorPos(ct.byref(actual)) and (actual.x, actual.y) == (pt.x, pt.y),
            "Game does not own the requested point.")
    if action in ("hover", "edit-hover"):
        return
    if action == "box":
        end = win.POINT(*values[:2])
        require(0 <= end.x < width and 0 <= end.y < height and u.ClientToScreen(hwnd, ct.byref(end))
                and u.WindowFromPoint(end) == hwnd.value, "Invalid box endpoint.")
    try:
        if modifier:
            u.keybd_event(modifier, u.MapVirtualKeyW(modifier, 0), 0, 0)
            time.sleep(.08)
        u.mouse_event(8 if right else 2, 0, 0, 0, 0)
        time.sleep(.09)
        if action == "box":
            for i in range(1, 17):
                p = win.POINT(pt.x + (end.x-pt.x)*i//16, pt.y + (end.y-pt.y)*i//16)
                require(u.GetForegroundWindow() == hwnd.value and u.WindowFromPoint(p) == hwnd.value
                        and u.SetCursorPos(p.x, p.y), "Lost game during drag.")
                time.sleep(.03)
    finally:
        u.mouse_event(16 if right else 4, 0, 0, 0, 0)
        if modifier:
            time.sleep(.06)
            u.keybd_event(modifier, u.MapVirtualKeyW(modifier, 0), 2, 0)


def demo_road(rows, prior, start):
    """Keep the native Move case restricted to a reviewed, initially empty test slot."""
    first = next((r for r in rows if r["event"] == "capture" and r["seq"] == start), None)
    require(first and first["seq"] < prior["seq"] and first.get("sticks") == []
            and first.get("live") is True and first.get("independent") is False
            and first.get("solo") is True and first.get("save_solo") is True
            and first.get("restore_pending") is False and first.get("machine_detected") is False
            and first.get("map_open") is False and first.get("grade_sticks_equipped") is False
            and first.get("undo_depth") == 0 and first.get("selected") == "",
            "Supply --demo-start with the inspected empty on-foot F8 for this disposable save.")
    keys = ("session", "site", "save", "game_build", "commit")
    require(all(first.get(k) and first[k] == prior.get(k) for k in keys)
            and all(r["event"] != "reset" and (r["event"] != "capture" or
                    (r.get("live") is True and r.get("independent") is False
                     and all(r.get(k) == prior[k] for k in keys)))
                    for r in rows if start < r["seq"] <= prior["seq"]),
            "Do not cross a reload, source change or save boundary.")
    sticks = prior.get("sticks")
    ref = prior.get("selected_ref")
    require(isinstance(ref, dict) and type(ref.get("area")) is int and 0 <= ref["area"] < 8
            and type(ref.get("id")) is int and isinstance(sticks, list) and len(sticks) == 4
            and all(isinstance(s, dict) and s.get("pad") is False and s.get("area") == ref["area"]
                    and type(s.get("id")) is int and s["id"] > 0 for s in sticks)
            and len({s["id"] for s in sticks}) == 4 and any(s["id"] == ref["id"] for s in sticks),
            "Select one point of a four-stick demo road, with all other groups empty.")


def validate_scene(rows, action, source, demo_start=None):
    require(demo_start is None or action in DEMO_ACTIONS, "--demo-start is only for a native Move trial.")
    prior = next((r for r in reversed(rows) if r["event"] == "capture"), None)
    if prior:
        age = time.time() - prior["unix_ms"]/1000
        require(age > 5, "Space F8 captures more than five seconds apart.")
    if action == "capture":
        return
    require(prior and active_design(prior) and prior["seq"] == source and age < 120
            and not any(r["event"] not in ("perf", "hitch", "debug_sample") for r in rows if r["seq"] > source),
            "Capture the current scene first and supply its sequence with --source.")
    if action in SHORTCUTS:
        validate_shortcut(prior, action)
        return
    require(prior.get("solo", True) is True and prior.get("machine_detected", False) is False,
            "This tool is for solo use on foot.")
    if action in POINTER:
        # The Edit tab stays highlighted while the separate road pen owns clicks.
        tool = prior.get("draw_tool")
        if action == "road-click":
            require(prior.get("map_open") is True and prior.get("edit") is False
                    and type(tool) is int and tool == 1 and type(prior.get("draft_points")) is int
                    and prior["draft_points"] >= 0 and prior.get("solo") is True
                    and prior.get("save_solo") is True and prior.get("machine_detected") is False
                    and prior.get("restore_pending") is False,
                    "road-click requires an inspected solo road drawing on foot, with EDIT off.")
        else:
            require(prior.get("map_open") and prior.get("edit") is action.startswith("edit-"),
                    "Map or EDIT state does not match the requested pointer action.")
            require(tool != 1 or action in ("hover", "right-click"),
                    "Road drawing is active. Inspect the draft and use road-click for a left click.")
    elif action in FOOT_KEYS or action in EXTRA_HUBS or action in DEMO_STEPS:
        if action in DEMO_STEPS:
            require(demo_start is not None and prior.get("independent") is False,
                    "Only step on a reviewed native Move trial with --demo-start.")
            demo_road(rows, prior, demo_start)
            binding, label, equipped = None, DEMO_STEPS[action], False
        elif action in EXTRA_HUBS:
            preset = prior.get("settings", {}).get("radial mouse")
            require(preset in MOUSE_PRESETS, "Unknown radial mouse preset.")
            binding, label, equipped = "radial key", "Y", False
            if action == "mouse-centre":
                binding, label = MOUSE_PRESETS[preset][:2]
        else:
            binding, label, _, equipped = FOOT_KEYS[action]
        bindings = prior.get("bindings", {})
        require(prior.get("solo") is True and prior.get("save_solo") is True
                and prior.get("machine_detected") is False and prior.get("restore_pending") is False
                and prior.get("site") and prior["site"] != "site" and prior.get("save")
                and type(prior.get("independent")) is bool and prior.get("map_open") is False
                and prior.get("edit") is False and prior.get("draw_tool") == 0 and prior.get("draft_points") == 0
                and all(prior.get("tracking", {}).get(k) is False for k in ("enabled", "following", "native_hold")),
                "Use a named solo save on foot, map closed, no draft, tracking off.")
        require(prior.get("grade_sticks_equipped") is equipped, "Wrong Grade Sticks state for this check.")
        if action in DEMO_STEPS:
            require(not any(str(k).strip().upper() == label for k in bindings.values()),
                    "The movement key is assigned in the mod.")
        elif binding is None:
            require(not any(str(k).lower().replace(" ", "") in ("mouse2", "rmb", "rightmouse", "rbutton")
                            for k in bindings.values()), "Right mouse has another assignment.")
        else:
            require(bindings.get(binding) == label and list(bindings.values()).count(label) == 1,
                    "Check the current shortcut and remove any conflicting binding.")
        if action in PROJECT_WHEEL:
            if demo_start is not None:
                require(prior.get("independent") is False, "Use --demo-start only with Game stakes.")
                demo_road(rows, prior, demo_start)
            else:
                require(prior.get("independent") is True and prior.get("project_status") == "Saved project",
                        "Use a saved disposable S&D project or qualify a native Move trial with --demo-start.")
            selected = prior.get("selected")
            require(isinstance(selected, str) and bool(selected) == (action != "radial-place"),
                    "Clear the destination and selection before Place. Select a demo point for other gestures.")
        elif action == "old-keys":
            require(not any(k.lower().replace(" ", "") in ("num.", "numdecimal", "numpad.", "numpaddecimal", "decimal")
                            for k in bindings.values()),
                    "The previous key is assigned. Do not probe it.")
        elif action not in ("select-target", "clear-selection", "radial-centre", *EXTRA_HUBS):
            require(prior.get("selected"), "Select one disposable point for this check first.")
        if action == "grade-stow":
            require("1" not in bindings.values(), "The game's No tool shortcut is assigned in the mod.")
        if action == "grade-middle":
            require(prior.get("settings", {}).get("radial mouse") == "3 button", "Use the three-button preset.")
    else:
        require(prior.get("bindings", {}).get(BINDINGS[action]) == "Ctrl+" + KEYS[action],
                "Shortcut differs from default. Check the recorded bindings.")
        if action == "volume-details":
            require(prior.get("volumes_on") is True, "Turn volumes on and inspect the slip first.")
        if action in ("source", "tracking-request"):
            require(type(prior.get("independent")) is bool and prior.get("map_open") is False
                    and prior.get("edit") is False and prior.get("grade_sticks_equipped") is False
                    and all(prior.get("tracking", {}).get(k) is False for k in ("enabled", "following", "native_hold")),
                    "Use on foot, with the map closed, Grade Sticks stowed and tracking off.")
            if action == "tracking-request":
                require(prior.get("solo") is True and prior.get("machine_detected") is False,
                        "Only check the on-foot refusal with a current solo capture.")


def confirm_move_preview(session, source, prior):
    # The screenshot shows the actual wheel target. A different point can be
    # under the crosshair even when the journal has an active map selection.
    path = OUT / session / str(source) / "radial-move-preview.json"
    require(path.is_file(), "Inspect a fresh Move preview before releasing on Move.")
    preview = json.loads(path.read_text(encoding="utf-8"))
    require(preview.get("session") == session and preview.get("seq") == source
            and preview.get("action") == "radial-move-preview" and preview.get("incomplete") is False
            and preview.get("selected") and preview.get("save") and prior.get("seq") == source
            and all(preview.get(k) == prior.get(k) for k in
                    ("session", "site", "save", "commit", "independent", "selected", "selected_ref", "radial"))
            and path.with_name("shot_ui.jpg").is_file(), "Missing or mismatched Move preview.")
    wheel, ref = prior.get("radial"), prior.get("selected_ref")
    require(isinstance(wheel, dict) and isinstance(ref, dict)
            and wheel.get("open") is True and wheel.get("chooser") is False and wheel.get("sector") == 5
            and type(wheel.get("automatic")) is bool
            and all(type(ref.get(k)) is int and wheel.get(k) == ref[k] for k in ("area", "id"))
            and all(type(wheel.get(k)) in (int, float) and math.isfinite(wheel[k]) for k in ("move_x", "move_z")),
            "Inspect a Move preview with a destination and the same ID as the selection.")


def wheel_probe(pid, action):
    # Called while R is held. FreeMouse has to centre the pointer before
    # a gesture is safe. Fail closed on lost focus, resizing or a stale cursor.
    u = ct.windll.user32
    time.sleep(.63)
    hwnd = foreground(pid)
    rect, centre, actual = win.RECT(), win.POINT(1280, 720), win.POINT()
    require(u.GetClientRect(hwnd, ct.byref(rect)) and (rect.right, rect.bottom) == (2560, 1440)
            and u.ClientToScreen(hwnd, ct.byref(centre)) and u.GetCursorPos(ct.byref(actual)),
            "Expected a readable wheel at 2560 x 1440.")
    dx, dy = PROJECT_WHEEL[action]
    def hover(x, y):
        require(foreground(pid).value == hwnd.value, "Window changed during the gesture.")
        click(pid, "hover", 1280+x, 720+y, 2560, 1440)
    # After Escape the game can leave the cursor ten pixels below centre.
    # Stay well inside its 28px startup threshold and verify the exact hub
    # before requesting a wedge. A captured or distant cursor is a hard stop.
    delta = (actual.x - centre.x, actual.y - centre.y)
    if delta != (0, 0):
        require(delta[0]**2 + delta[1]**2 <= 12**2, f"Wheel off centre by {delta} px. Inspect before retrying.")
        hover(0, 0)
        require(u.GetCursorPos(ct.byref(actual)) and (actual.x, actual.y) == (centre.x, centre.y),
                "Wheel could not be centred. Inspect before retrying.")
    release_on_wedge = False
    try:
        hover(dx, dy)
        time.sleep(.38)
        require(foreground(pid).value == hwnd.value and u.GetCursorPos(ct.byref(actual))
                and (actual.x, actual.y) == (centre.x+dx, centre.y+dy), "The cursor left the requested wedge.")
        if action in ("radial-place", "radial-move"):
            release_on_wedge = True
            return
        if action == "radial-escape":
            tap(pid, 0x1B)
            return
        if action in ("radial-cancel", "radial-return"):
            hover(0, 0)
        if action in HELD_CAPTURE:
            tap(pid, 0x77)
        else:
            u.mouse_event(0x0800, 0, 0, 120, 0)  # One upward notch
            time.sleep(.48)
            release_on_wedge = True
    finally:
        if not release_on_wedge:
            hover(0, 0)


def foot_probe(pid, action, preset=None):
    u = ct.windll.user32
    if action == "mouse-centre":
        require(preset in MOUSE_PRESETS, "Unknown radial mouse preset.")
        _, _, vk, down, up, data = MOUSE_PRESETS[preset]
        foreground(pid)
        try:
            u.mouse_event(down, 0, 0, data, 0)
            time.sleep(.68)
            tap(pid, 0x77, held_mouse=vk)
        finally:
            u.mouse_event(up, 0, 0, data, 0)
        return
    if action in DEMO_STEPS:
        require(not any(u.GetAsyncKeyState(ord(key)) & 0x8000 for key in "WASD"),
                "Release movement controls first.")
        def hold_step():
            for _ in range(4):
                foreground(pid)
                time.sleep(.1)
        tap(pid, ord(DEMO_STEPS[action]), while_held=hold_step)
        return
    vk = ord("Y") if action == "rebound-centre" else FOOT_KEYS[action][2]
    require(vk in (ord("R"), ord("Y"), 4) or u.GetKeyState(0x90) & 1, "Turn Num Lock on.")
    require(not u.GetAsyncKeyState(vk) & 0x8000, "Release the test key first.")
    if action == "grade-middle":
        foreground(pid)
        try:
            u.mouse_event(0x20, 0, 0, 0, 0)
            time.sleep(.52)
        finally:
            u.mouse_event(0x40, 0, 0, 0, 0)
    elif action in PROJECT_WHEEL:
        tap(pid, vk, while_held=lambda: wheel_probe(pid, action))
    elif action in HELD_CAPTURE:
        # The wheel centres its own cursor. Sample the held state before releasing.
        def capture_hub():
            time.sleep(.58)
            tap(pid, 0x77)
        tap(pid, vk, while_held=capture_hub)
    elif action == "grade-stow":
        require(not u.GetAsyncKeyState(ord("1")) & 0x8000, "Release the No tool shortcut first.")
        tap(pid, vk, while_held=lambda: tap(pid, ord("1")))
    else:
        tap(pid, vk)


def live(session, action, point, source, demo_start=None):
    pid = int(session.split("_")[1])
    check_process(pid, session)
    ct.windll.user32.SetThreadDpiAwarenessContext(ct.c_void_p(-4))
    foreground(pid)
    groups, rows = records(session)
    require(session == max((s for s in groups if s.endswith("_" + str(pid))), key=lambda s:int(s.split("_")[0])),
            "Newer recording available.")
    start = rows[-1]["seq"]
    require(abs(time.time() - rows[-1]["unix_ms"]/1000) < 15 and not ev.incomplete(rows),
            "Stale or incomplete journal. Check recording mode.")
    validate_scene(rows, action, source, demo_start)
    bookmark = action not in HELD_CAPTURE
    if bookmark:
        config = next((r for r in reversed(rows) if r["event"] == "debug_start"), None)
        require(config and config.get("bookmark") == "Alt+End",
                "Verify playtest mode = debug and the default Alt+End bookmark before input.")
        require(not any(r["event"] == "debug_limit" for r in rows), "Debug recorder budget exhausted.")
    prior = next((r for r in reversed(rows) if r["event"] == "capture"), None)
    if action == "radial-move":
        confirm_move_preview(session, source, prior)
    old = archives()
    if action != "capture":
        if action in POINTER:
            click(pid, action, *point)
            action += " " + " ".join(map(str, point))
        elif action in FOOT_KEYS or action in EXTRA_HUBS or action in DEMO_STEPS:
            foot_probe(pid, action, prior.get("settings", {}).get("radial mouse"))
        elif action in SHORTCUTS:
            shortcut_probe(pid, action)
        else:
            tap(pid, shortcut_vk(action), True, action == "volume-details")
        time.sleep(.8)
    if bookmark:
        # The mod requests the native dump after Alt is released. Never send a second F8.
        tap(pid, 0x23, alt=True)
        time.sleep(5)  # Allow the bookmark's follow-up samples before returning control.
    deadline = time.monotonic() + 12
    while time.monotonic() < deadline:
        time.sleep(.4)
        _, rows = records(session)
        captures = [r for r in rows if r["seq"] > start and r["event"] == "capture"]
        require(len(captures) <= 1, "Multiple captures. Review manually.")
        if captures and archives() - old:
            seq = captures[0]["seq"]
            mark = None
            if bookmark:
                marks = [r["seq"] for r in rows if r["seq"] > start and r["event"] == "debug_bookmark"]
                require(len(marks) == 1 and marks[0] < seq,
                        "Expected one new debug bookmark before the dump. Inspect before retrying.")
                mark = marks[0]
            try:
                return bundle(session, seq, action, start, archives() - old, mark)
            except (BadZipFile, PermissionError):
                continue
    raise ValueError("Missing fresh F8 journal entry or zip. Inspect before retrying the action.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("session")
    p.add_argument("--source", type=int, help="sequence of the last inspected F8 capture for live input")
    p.add_argument("--demo-start", type=int, help="initial empty solo capture for a four-stick native Move trial")
    p.add_argument("action", choices=["review", "capture", *POINTER, *KEYS, *FOOT_KEYS, *SHORTCUTS,
                                      *sorted(EXTRA_HUBS), *DEMO_STEPS])
    p.add_argument("values", type=int, nargs="*", help="review: SEQ, click: X Y WIDTH HEIGHT, box: X Y X2 Y2 WIDTH HEIGHT")
    args = p.parse_args()
    require(re.fullmatch(r"[0-9]+_[0-9]+", args.session), "Use the numeric journal session ID.")
    require(len(args.values) == {"review":1, **POINTER}.get(args.action, 0), "Check action arguments with -h.")
    if args.action == "review":
        require(args.demo_start is None, "--demo-start is only for a native Move trial.")
        bundle(args.session, args.values[0])
    else:
        live(args.session, args.action, args.values, args.source, args.demo_start)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, BadZipFile) as exc:
        sys.exit(str(exc))

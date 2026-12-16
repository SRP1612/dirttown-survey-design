"""One foreground Dirt Town action and an F8 evidence bundle. See PLAYTEST.md."""
import argparse
import ctypes as ct
from ctypes import wintypes as win
from datetime import datetime
import json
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
KEYS = {"map": "M", "world": "O", "slip": "U", "volumes": "B"}
BINDINGS = {"map": "show map", "world": "show in world", "slip": "show hud", "volumes": "volumes"}


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def records(session):
    groups = ev.load_records(ev.EVIDENCE, [])
    require(session in groups, "No such recording. Check playtest mode and session ID.")
    return groups, groups[session]


def archives():
    return set(DUMPS.glob("*/dumps/*.zip"))


def bundle(session, seq, action="review", start=None, fresh=None):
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
               "mod_version", "site", "save", "live", "map_open", "edit", "selected", "world", "layers")}
    summary.update(archive=dump.path.name, action=action, after_seq=start,
                   events=[(r["seq"], r["event"]) for r in events if r["event"] not in ("perf", "hitch")],
                   incomplete=ev.incomplete(rows) or rows[0]["seq"] != 1,
                   image=str(folder / "shot_ui.jpg"))
    if action == "map":
        changes = [r.get("open") for r in events if r["event"] == "map"]
        summary["map_event_matches"] = changes == [row.get("map_open")] and type(row.get("map_open")) is bool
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
    require(not summary["incomplete"] and summary.get("map_event_matches", True) and row.get("live"),
            "Inconclusive. Inspect the recording before proceeding.")


def foreground(pid):
    u = ct.windll.user32
    u.GetForegroundWindow.restype = win.HWND
    hwnd = win.HWND(u.GetForegroundWindow())
    owner = win.DWORD()
    u.GetWindowThreadProcessId(hwnd, ct.byref(owner))
    require(owner.value == pid and not u.IsIconic(hwnd), "Dirt Town lost focus. Stopped.")
    require(not any(u.GetAsyncKeyState(k) & 0x8000 for k in (1, 2, 16, 17, 18, 27, 91, 92)),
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


def tap(pid, key, ctrl=False):
    u = ct.windll.user32
    foreground(pid)
    keys = [17, key] if ctrl else [key]
    try:
        for code in keys:
            u.keybd_event(code, u.MapVirtualKeyW(code, 0), 0, 0)
        time.sleep(.55 if key == 0x77 else .12)  # F8 can stall the game before the mod polls it.
    finally:
        for code in reversed(keys):
            u.keybd_event(code, u.MapVirtualKeyW(code, 0), 2, 0)


POINTER = {"click":4, "edit-click":4, "right-click":4, "ctrl-click":4, "box":6}


def click(pid, action, x, y, *values):
    width, height = values[-2:]
    right = action == "right-click"
    modifier = {"ctrl-click":17, "box":16}.get(action)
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


def validate_scene(rows, action, source):
    prior = next((r for r in reversed(rows) if r["event"] == "capture"), None)
    if prior:
        age = time.time() - prior["unix_ms"]/1000
        require(age > 5, "Space F8 captures more than five seconds apart.")
    if action == "capture":
        return
    require(prior and prior.get("live") and prior["seq"] == source and age < 120
            and not any(r["event"] not in ("perf", "hitch") for r in rows if r["seq"] > source),
            "Capture the current scene first and supply its sequence with --source.")
    if action in POINTER:
        require(prior.get("map_open") and prior.get("edit") is (action == "edit-click"), "Map or EDIT state does not match the requested click.")
    else:
        require(prior.get("bindings", {}).get(BINDINGS[action]) == "Ctrl+" + KEYS[action],
                "Shortcut differs from default. Check the recorded bindings.")


def live(session, action, point, source):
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
    validate_scene(rows, action, source)
    if action != "capture":
        if action in POINTER:
            click(pid, action, *point)
            action += " " + " ".join(map(str, point))
        else:
            tap(pid, ord(KEYS[action]), True)
        time.sleep(.8)
    old = archives()
    tap(pid, 0x77)
    deadline = time.monotonic() + 12
    while time.monotonic() < deadline:
        time.sleep(.4)
        _, rows = records(session)
        captures = [r for r in rows if r["seq"] > start and r["event"] == "capture"]
        require(len(captures) <= 1, "Multiple captures. Review manually.")
        if captures and archives() - old:
            try:
                return bundle(session, captures[0]["seq"], action, start, archives() - old)
            except (BadZipFile, PermissionError):
                continue
    raise ValueError("Missing fresh F8 journal entry or zip. Inspect before retrying the action.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("session")
    p.add_argument("--source", type=int, help="sequence of the last inspected F8 capture for live input")
    p.add_argument("action", choices=["review", "capture", *POINTER, *KEYS])
    p.add_argument("values", type=int, nargs="*", help="review: SEQ, click: X Y WIDTH HEIGHT, box: X Y X2 Y2 WIDTH HEIGHT")
    args = p.parse_args()
    require(re.fullmatch(r"[0-9]+_[0-9]+", args.session), "Use the numeric journal session ID.")
    require(len(args.values) == {"review":1, **POINTER}.get(args.action, 0), "Check action arguments with -h.")
    if args.action == "review":
        bundle(args.session, args.values[0])
    else:
        live(args.session, args.action, args.values, args.source)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, BadZipFile) as exc:
        sys.exit(str(exc))

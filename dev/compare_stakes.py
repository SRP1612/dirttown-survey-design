"""Compare actual Dirt Town Grade Sticks offline.

Give SESSION:SEQ frames for reviewed S&D playtest bundles from one PC, or give
--host, --guest and --observer the original F8 ZIPs from several PCs in one
session. The ZIP comparison needs no S&D files. It exits 0 for agreement,
1 for a mismatch and 2 when the evidence is missing or unusable.
"""
import argparse
from datetime import datetime
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import sys
import tomllib
from zipfile import BadZipFile, ZIP_DEFLATED, ZIP_STORED, ZipFile
import zlib


REPO = Path(__file__).resolve().parents[1]
MARK = re.compile(r"mark_[A-Za-z0-9]+-([0-9]{8}-[0-9]{6})_t([0-9]+)\.zip")
HEADER = re.compile(rb"# grade sticks at tick ([0-9]+), player [0-9]+, "
                    rb"mark anchor \(-?[0-9]+(?:\.[0-9]+)?, -?[0-9]+(?:\.[0-9]+)?\)\r?")

# Raw F8 ZIPs come from other people's PCs. Read two small members in place.
GROUPS = ("Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan")
MAX_ZIP = 129 * 1024 * 1024
MAX_ENTRIES = 1000
MAX_DIRECTORY = 1024 * 1024
MAX_STICKS = 1024 * 1024  # 8 groups of 256 stakes stay well under this.
MAX_STATE = 2 * 1024 * 1024
WORLD = re.compile(rb"^\[world\]\r?\ntick [0-9]+\r?\nsite ([^\r\n]+)\r?\n"
                   rb"player ([0-9]{1,9})\r?\nnet_active ([01])\r?\n", re.MULTILINE)


class EvidenceError(ValueError):
    """Safe to print. Raw file and parser errors can contain private paths or data."""


def check(ok, reason):
    if not ok:
        raise EvidenceError(reason)


def read_object(path):
    def unique(pairs):
        result = dict(pairs)
        check(len(result) == len(pairs), "Duplicate JSON field in capture evidence.")
        return result
    row = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique)
    check(isinstance(row, dict), "Expected a JSON object in the capture bundle.")
    return row


def read_frame(root, dumps, ref, used=None):
    check(isinstance(ref, str) and re.fullmatch(r"[0-9]+_[0-9]+:[0-9]+", ref),
          "Use SESSION:SEQ for each frame.")
    try:
        return verified_frame(root, dumps, ref, used)
    except EvidenceError:
        raise
    except (OSError, KeyError, ValueError, OverflowError, RuntimeError, EOFError, BadZipFile, zlib.error):
        raise EvidenceError(f"{ref} missing, damaged or unreadable capture evidence.") from None


def verify_snapshot(snapshot, ref):
    session, seq = ref.split(":")
    check(snapshot.get("session") == session and type(snapshot.get("seq")) is int and
          str(snapshot["seq"]) == seq and snapshot.get("capture_id") == f"{session}_{seq}" and
          snapshot.get("event") == "capture" and type(snapshot.get("schema")) is int and snapshot["schema"] == 1 and
          snapshot.get("dropped", 0) == 0 and not snapshot.get("snapshot_missing"),
          f"{ref} needs a complete capture matching its folder.")
    check(all(isinstance(snapshot.get(k), str) and re.fullmatch(r"[A-Za-z0-9_.-]+", snapshot[k])
              for k in ("site", "game_build", "mod_version")) and snapshot["site"] != "site" and
          isinstance(snapshot.get("save"), str) and re.fullmatch(r"[a-z0-9_]*", snapshot["save"]),
          f"{ref} missing or invalid site, save or version.")
    live, points = snapshot.get("live"), snapshot.get("independent", False)
    check((live is True and points is False) or (live is False and points is True),
          f"{ref} expected Game stakes or S&D points.")
    check(isinstance(snapshot.get("sticks"), list) and all(isinstance(row, dict) for row in snapshot["sticks"]),
          f"{ref} missing displayed stick list.")
    check(isinstance(snapshot.get("timestamp"), str), f"{ref} missing capture time.")


def original_mark(folder, snapshot, ref):
    stamp = datetime.fromisoformat(snapshot["timestamp"])
    fields = ("session", "seq", "timestamp", "site", "save", "game_build", "mod_version", "live")
    names = set()
    for path in folder.glob("*.json"):
        if path.name == "snapshot.json":
            continue
        action = read_object(path)
        events = action.get("events")
        check(action.get("incomplete") is False and isinstance(events, list) and events and
              events[-1] == [snapshot["seq"], "capture"] and
              all(type(action.get(k)) is type(snapshot[k]) and action[k] == snapshot[k] for k in fields) and
              ("independent" not in action or action["independent"] is snapshot.get("independent")),
              f"{ref} incomplete action or action does not match the snapshot.")
        name = action.get("archive")
        check(isinstance(name, str) and MARK.fullmatch(name), f"{ref} invalid original mark name.")
        names.add(name)  # A later review can refer to the same unambiguous capture.
    check(len(names) == 1, f"{ref} needs one unambiguous, complete action bundle.")
    name = names.pop()
    mark = MARK.fullmatch(name)
    # Use the same local-time tolerance as playtest.py and evidence.py.
    check(stamp.tzinfo is None and abs((stamp - datetime.strptime(mark[1], "%Y%m%d-%H%M%S")).total_seconds()) <= 2,
          f"{ref} original mark time does not match the capture.")
    return name, mark[2].encode()


def verified_frame(root, dumps, ref, used):
    folder = root.joinpath(*ref.split(":"))
    snapshot = read_object(folder / "snapshot.json")
    verify_snapshot(snapshot, ref)
    name, tick = original_mark(folder, snapshot, ref)
    if used is not None:
        check(name not in used, f"{ref} reuses another capture's original dump.")
    paths = [p for p in dumps if p.name == name]
    check(len(paths) == 1, f"{ref} needs exactly one matching original dump.")
    with ZipFile(paths[0]) as z:
        check(z.namelist().count("shot_ui.jpg") == 1, f"{ref} needs one original UI screenshot.")
        ui = z.read("shot_ui.jpg")
        check(ui.startswith(b"\xff\xd8") and ui.endswith(b"\xff\xd9") and
              ui == (folder / "shot_ui.jpg").read_bytes(), f"{ref} incomplete or mismatched screenshot.")
        check(z.namelist().count("sticks.toml") == 1,
              f"{ref} lacks a unique sticks.toml. A missing file cannot establish an empty design.")
        header, _, body = z.read("sticks.toml").partition(b"\n")
    native = HEADER.fullmatch(header)
    check(native and native[1] == tick, f"{ref} missing or mismatched native mark header.")
    check(re.search(rb"^\[\[stick\]\]\r?$", body, re.MULTILINE), f"{ref} missing native stick markers.")
    records = tomllib.loads(body.decode("utf-8"))
    sticks, edits = records.get("stick"), records.get("stick_edit", [])
    check(isinstance(sticks, list) and sticks and isinstance(edits, list) and
          all(isinstance(s, dict) and type(s.get("area")) is int and s["area"] >= 0 for s in sticks + edits) and
          all(type(s.get(k)) in (int, float) and math.isfinite(s[k]) for s in sticks for k in ("x", "y", "z")) and
          all(isinstance(e.get("op"), str) and e["op"] for e in edits),
          f"{ref} expected native records with positions, heights and valid edit operations.")
    if used is not None:
        used.add(name)
    return snapshot, records, body


def compare(root, dumps, refs):
    check(len(refs) >= 2 and len(set(refs)) == len(refs), "Use at least two distinct captures.")
    used = set()
    dumps = list(dumps)
    frames = [read_frame(root, dumps, ref, used) for ref in refs]
    first, records, body = frames[0]
    for ref, (shot, data, raw) in zip(refs, frames):
        check(shot["site"] == first["site"], "Different sites.")
        check(shot["game_build"] == first["game_build"], "Different game builds.")
        check(shot["save"] == first["save"], "Different save keys. Check the selected slots.")
        source = "S&D" if shot.get("independent") else "Game"
        print(f"{ref} {shot['mod_version']} {shot['site']}/{shot['save'] or 'unnamed'} "
              f"{source} {len(shot['sticks'])} displayed, {len(data['stick'])} native, "
              f"SHA-256 {hashlib.sha256(raw).hexdigest()}")
        check(data == records, f"{ref} native stick records or edit operations changed.")
        check(raw == body, f"{ref} parsed records match but raw bytes differ.")
    if not first["save"]:
        print("Unnamed captures cannot establish slot identity.")
    print("Identical native records including order, coordinates, heights and operations. "
          "Only the tick/player/anchor header was excluded.")


def check_directory(file, role):
    """Bound the central directory before ZipFile loads all of it."""
    size = file.seek(0, 2)
    check(size <= MAX_ZIP, f"{role} ZIP exceeds the size limit.")
    start = max(0, size - 65557)
    file.seek(start)
    tail = file.read(65557)
    at = tail.rfind(b"PK\5\6")
    check(at >= 0 and len(tail) - at >= 22, f"{role} file is not a complete ZIP.")
    entries, length = struct.unpack_from("<HI", tail, at + 10)
    check(entries <= MAX_ENTRIES and length <= MAX_DIRECTORY and tail[max(0, at - 20):at][:4] != b"PK\6\7",
          f"{role} ZIP has too many entries or an unsupported directory.")
    file.seek(0)


def member(z, name, limit, role):
    """Read one root member. None means absent. A second copy anywhere is ambiguous."""
    found = [i for i in z.infolist() if i.orig_filename.replace("\\", "/").split("/")[-1].split("\0")[0].lower() == name]
    if not found:
        return None
    entry = found[0]
    check(len(found) == 1 and entry.orig_filename == name, f"{role} ZIP has an ambiguous {name}.")
    check(entry.file_size <= limit, f"{role} {name} exceeds the size limit.")
    check(entry.compress_type in (ZIP_STORED, ZIP_DEFLATED) and not entry.flag_bits & 1,
          f"{role} {name} uses unsupported compression or encryption.")
    with z.open(entry) as stream:
        data = stream.read(limit + 1)  # Reading to the end also checks the CRC.
    check(len(data) == entry.file_size, f"{role} {name} is incomplete.")
    return data


def raw_groups(data, player, role):
    """Return {group: (mode, [(x, z, height)])} from the game's own stake file."""
    header, _, body = data.partition(b"\n")
    native = HEADER.fullmatch(header)
    check(native, f"{role} sticks.toml has no game header.")
    found = re.search(rb"player ([0-9]+)", header)[1]
    check(len(found) < 10 and int(found) == player, f"{role} sticks.toml and state.txt disagree about the player.")
    records = tomllib.loads(body.decode("utf-8"))
    sticks, edits = records.get("stick"), records.get("stick_edit", [])
    check(set(records) <= {"stick", "stick_edit"} and isinstance(sticks, list) and sticks and isinstance(edits, list) and
          all(isinstance(s, dict) and set(s) == {"area", "x", "y", "z"} for s in sticks) and
          all(isinstance(e, dict) and set(e) == {"area", "op"} for e in edits) and
          all(type(r["area"]) is int and 0 <= r["area"] < 8 for r in sticks + edits) and
          all(type(s[k]) in (int, float) and math.isfinite(s[k]) and abs(s[k]) <= 100000
              for s in sticks for k in ("x", "y", "z")),
          f"{role} sticks.toml has unexpected, missing or out-of-range records.")
    check(len({(s["x"], s["z"]) for s in sticks}) == len(sticks), f"{role} sticks.toml repeats a stake position.")
    modes = {}
    for edit in edits:
        check(edit["area"] not in modes and edit["op"] in ("road", "pad"), f"{role} sticks.toml has an ambiguous group mode.")
        modes[edit["area"]] = edit["op"]
    groups = {}
    for s in sticks:
        groups.setdefault(s["area"], []).append((s["x"], s["z"], s["y"]))
    # The game writes one mode per occupied group, after every stake.
    check(set(modes) == set(groups), f"{role} sticks.toml lacks a mode for each occupied group. It may be cut short.")
    check(all(len(rows) <= 256 for rows in groups.values()), f"{role} sticks.toml has an overfull group.")
    return {area: (modes[area], rows) for area, rows in sorted(groups.items())}


def read_raw(path, role):
    """Return (player, site, groups). Groups are None when the game wrote no stake file."""
    try:
        check(path.is_file(), f"{role} ZIP is missing.")
        with path.open("rb") as file:
            check_directory(file, role)
            with ZipFile(file) as z:
                check(len(z.infolist()) <= MAX_ENTRIES, f"{role} ZIP has too many entries.")
                state = member(z, "state.txt", MAX_STATE, role)
                sticks = member(z, "sticks.toml", MAX_STICKS, role)
        check(state is not None, f"{role} ZIP has no state.txt. Its role and site are unknown.")
        world = WORLD.findall(state)
        check(len(world) == 1, f"{role} state.txt has no single readable world record.")
        site, player, online = world[0]
        check(online == b"1", f"{role} was not in a multiplayer session at F8.")
        player = int(player)
        return player, site, None if sticks is None else raw_groups(sticks, player, role)
    except EvidenceError:
        raise
    except (OSError, KeyError, ValueError, OverflowError, RuntimeError, EOFError, BadZipFile, struct.error, zlib.error):
        raise EvidenceError(f"{role} ZIP is damaged or unreadable.") from None


def count(rows):
    return f"{len(rows)} stake{'' if len(rows) == 1 else 's'}"


def differences(first, second, a, b):
    """Describe differences by group. Never print coordinates."""
    for area in sorted(first.keys() | second.keys()):
        name = GROUPS[area]
        if area not in first or area not in second:
            have, lack = (a, b) if area in first else (b, a)
            yield f"{name} has {count((first.get(area) or second.get(area))[1])} on {have} and none on {lack}"
            continue
        (mode, rows), (other_mode, other_rows) = first[area], second[area]
        if mode != other_mode:
            yield f"{name} is {mode} on {a} and {other_mode} on {b}"
        left, right = ({(x, z): y for x, z, y in r} for r in (rows, other_rows))
        only, other = len(left.keys() - right.keys()), len(right.keys() - left.keys())
        if only or other:
            yield f"{name} positions differ, {only} only on {a} and {other} only on {b}"
        gaps = [abs(left[k] - right[k]) for k in left.keys() & right.keys() if left[k] != right[k]]
        if gaps:
            yield f"{name} heights differ at {len(gaps)} shared position{'' if len(gaps) == 1 else 's'}, by up to {max(gaps):.3g} m"
        if not only and not other and list(left) != list(right):
            yield f"{name} stakes are in a different order"


def compare_raw(captures):
    """Compare (role, path) pairs, host first. Return the process exit code."""
    frames = [(role, *read_raw(path, role)) for role, path in captures]
    players = [player for _, player, _, _ in frames]
    check(all((player == 0) == (role == "Host") for role, player, _, _ in frames),
          "A ZIP does not match its host, guest or observer role.")
    check(len(set(players)) == len(players), "Two ZIPs come from the same player. Use one per PC.")
    check(len({site for _, _, site, _ in frames}) == 1, "Site names differ, so the ZIPs may not show the same site.")
    for role, _, _, groups in frames:
        if groups is None:
            print(f"{role}: UNKNOWN. No sticks.toml. The game skips it for zero stakes and after a failed write.")
        else:
            print(f"{role}: " + ", ".join(f"{GROUPS[a]} {count(rows)} {mode}" for a, (mode, rows) in groups.items()))
    present = [(role, groups) for role, _, _, groups in frames if groups is not None]
    mismatch = False
    for role, groups in present[1:]:
        base, reference = present[0]
        found = list(differences(reference, groups, base, role))
        mismatch |= bool(found)
        for line in found:
            print(f"DIFFERENT: {line}.")
        if not found:
            print(f"MATCH: {role} and {base} have the same groups, modes, positions, heights and order.")
    print("UNKNOWN: stake IDs, base heights and height steps. Dirt Town's F8 stake file does not record them.")
    print("Not checked: who placed a stake, game build, capture times or ground. Each ZIP shows one PC at its own F8.")
    if mismatch:
        print("RESULT: MISMATCH")
        return 1
    if len(present) < len(frames):
        print("RESULT: INCONCLUSIVE")
        return 2
    print("RESULT: AGREEMENT in the recorded stake state of the supplied ZIPs only")
    return 0


class Parser(argparse.ArgumentParser):
    def error(self, message):
        self.exit(2, "Invalid arguments. Run with --help.\n")  # The original can repeat a private path.


def main():
    p = Parser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("frames", metavar="SESSION:SEQ", nargs="*")
    p.add_argument("--dumps", type=Path, help="A private folder containing the original mark ZIPs")
    p.add_argument("--host", type=Path, metavar="ZIP", help="The host's original F8 ZIP")
    p.add_argument("--guest", type=Path, metavar="ZIP", help="The F8 ZIP of the guest who designed or baked")
    p.add_argument("--observer", type=Path, metavar="ZIP", action="append", default=[],
                   help="Another guest's F8 ZIP. Repeat for more players")
    args = p.parse_args()
    if args.host or args.guest or args.observer:
        if not (args.host and args.guest) or args.frames or args.dumps:
            p.exit(2, "Use --host and --guest together, without SESSION:SEQ or --dumps.\n")
        try:
            sys.exit(compare_raw([("Host", args.host), ("Guest", args.guest),
                                  *((f"Observer {i}", path) for i, path in enumerate(args.observer, 1))]))
        except EvidenceError as error:
            p.exit(2, f"RESULT: INCONCLUSIVE. {error}\n")
    check(args.dumps or os.environ.get("APPDATA"), "Use --dumps to locate the original mark ZIPs.")
    dumps = args.dumps.glob("*.zip") if args.dumps else (Path(os.environ["APPDATA"]) / "Dirt Town").glob("*/dumps/*.zip")
    compare(REPO / "surveys/playtest", dumps, args.frames)


if __name__ == "__main__":
    try:
        main()
    except EvidenceError as error:
        sys.exit(str(error))
    except OSError:
        sys.exit("Unable to read the original mark folder.")

"""Compare actual Dirt Town Grade Sticks in reviewed playtest bundles, offline."""
import argparse
from datetime import datetime
import hashlib
import json
import math
import os
from pathlib import Path
import re
import sys
import tomllib
from zipfile import BadZipFile, ZipFile
import zlib


REPO = Path(__file__).resolve().parents[1]
MARK = re.compile(r"mark_[A-Za-z0-9]+-([0-9]{8}-[0-9]{6})_t([0-9]+)\.zip")
HEADER = re.compile(rb"# grade sticks at tick ([0-9]+), player [0-9]+, "
                    rb"mark anchor \(-?[0-9]+(?:\.[0-9]+)?, -?[0-9]+(?:\.[0-9]+)?\)\r?")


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


def valid_save_key(key):
    # persave::SaveSlug keeps simple legacy keys or encodes bytes in ~slot~.
    if not isinstance(key, str):
        return False
    if re.fullmatch(r"[a-z0-9_]*", key):
        return True
    if not key.startswith("~slot~") or len(key) > 128:
        return False
    encoded = key[6:]
    # SaveSlug strips path components and folds ASCII case before escaping.
    def canonical_escapes(text):
        for pair in re.findall(r"%([0-9a-f]{2})", text):
            byte = int(pair, 16)
            if byte in b"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/\x00\\":
                return False
        return True

    truncated = re.fullmatch(r"(.+)~(0|[1-9a-f][0-9a-f]{0,15})", encoded)
    if truncated:
        prefix = truncated[1]
        if len(prefix) != 105:  # 111 characters including ~slot~
            return False
        return bool(re.fullmatch(r"(?:[a-z0-9_]|%[0-9a-f]{2})*(?:%[0-9a-f]?)?", prefix)) and canonical_escapes(prefix)
    return bool(re.fullmatch(r"(?:[a-z0-9_]|%[0-9a-f]{2})+", encoded)) and canonical_escapes(encoded)


def verify_snapshot(snapshot, ref):
    session, seq = ref.split(":")
    check(snapshot.get("session") == session and type(snapshot.get("seq")) is int and
          str(snapshot["seq"]) == seq and snapshot.get("capture_id") == f"{session}_{seq}" and
          snapshot.get("event") == "capture" and type(snapshot.get("schema")) is int and snapshot["schema"] == 1 and
          snapshot.get("dropped", 0) == 0 and not snapshot.get("snapshot_missing"),
          f"{ref} needs a complete capture matching its folder.")
    check(all(isinstance(snapshot.get(k), str) and re.fullmatch(r"[A-Za-z0-9_.-]+", snapshot[k])
              for k in ("site", "game_build", "mod_version")) and snapshot["site"] != "site" and
          valid_save_key(snapshot.get("save")),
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


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("frames", metavar="SESSION:SEQ", nargs="+")
    p.add_argument("--dumps", type=Path, help="A private folder containing the original mark ZIPs")
    args = p.parse_args()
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

"""Read and write Dirt Town grade sticks in a save file (DIGSAVE version 39, game 0.2.0).

    python dt_sticks.py list  <file.save>
    python dt_sticks.py export <file.save> <out.csv>
    python dt_sticks.py import <in.save> <sticks.csv> <out.save> [--keep] [--origin E0 N0] [--only green,black] [--force]

out.save may be in.save itself (the save you will load). A save that gets replaced is first copied to
survey_design\\backups\\<name>-<date-time>.save.

The CSV has a header row: colour,mode,x,z,elev   (mode = road or pad; game coordinates, metres)
or, straight from Civil 3D: colour,mode,easting,northing,elev  (x = easting - E0, z = -(northing - N0));
use the same --origin as dt_survey.py (default 0 0). "elevation" works as well as "elev".
The mod's export adds radius and bank columns (a road bend's radius in metres and bank in %, empty when not set):
radius is read, bank ignored; neither is written to the save (they live in the mod's own files; import the mod's
.dtdesign in the game to keep them).
Or Civil 3D's own point export, PNEZD comma delimited with no header, the description naming colour and mode
("GREEN PAD", "BLACK ROAD"); each colour's sticks go in point-number order.
Or a LandXML file (.xml) from Civil 3D's Output > Export to LandXML with the feature lines ticked: each feature line
named with a colour and road/pad ("GREEN PAD") becomes that colour's sticks, one per vertex, in line order.
Rows are kept in file order within each colour (a road's sticks in chain order, a pad's around its edge).
Without --keep, every colour named in the CSV is replaced; colours not named are left as they are.

The game holds one road or pad per colour (8 in all) and 256 sticks per colour. A design with two feature lines of one
colour, one colour that mixes road and pad, or more than 256 sticks in a colour is refused, and nothing is written; import a
design that big in stages with --only (the colours to take from the file), or --force to write it anyway.

Save layout found by experiment (2026-12-12), 8 area blocks back to back, one per colour:
    u8  mode            1 road, 0 pad
    u32 next_id         the id the next planted stick gets (ids start at 2)
    u32 count
    count x { f32 x, f32 z, f32 mark, f32 base, i32 steps, u32 id }    mark = base + steps * 0.02
"""
import itertools
import math
import os
import shutil
import struct
import sys
import xml.etree.ElementTree as ET
from datetime import datetime

COLOURS = ["red", "blue", "yellow", "green", "black", "purple", "pink", "cyan"]
STEP = 0.02
REC = struct.Struct("<4fiI")
HEAD = struct.Struct("<BII")
OVERLAY = b"DIGOVRLY"                                  # the ground overlay's tag, 4 bytes after the stick section
MAX_SECTION = 8 * (HEAD.size + 4096 * REC.size)        # the longest section parse_areas accepts
LIMIT = 100000                                         # parse_areas refuses coordinates this far out
BACKUPS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "backups")


def parse_areas(b, off):
    """8 area blocks at off, or None when they do not look right."""
    areas = []
    for _ in range(8):
        if off + HEAD.size > len(b):
            return None
        mode, next_id, count = HEAD.unpack_from(b, off)
        if mode > 1 or count > 4096 or next_id > 1_000_000 or next_id < 1:
            return None
        off += HEAD.size
        sticks = []
        for _ in range(count):
            if off + REC.size > len(b):
                return None
            x, z, mark, base, steps, sid = REC.unpack_from(b, off)
            if not all(math.isfinite(v) and abs(v) < 100000 for v in (x, z, mark, base)):
                return None
            if abs(base + steps * STEP - mark) > 0.005 or sid >= next_id:
                return None
            sticks.append(dict(x=x, z=z, mark=mark, base=base, steps=steps, id=sid))
            off += REC.size
        areas.append(dict(mode="road" if mode else "pad", next_id=next_id, sticks=sticks))
    return areas, off


def find_sticks(b):
    """(start, end, areas) of the stick section: 8 blocks, each starting with mode 0/1, then a u32, then the ground
    overlay. Every candidate must have the overlay's tag in that place, so the search goes back from each tag."""
    hits = []
    mark = b.find(OVERLAY)
    while mark >= 0:
        end = mark - 4
        for start in range(max(20, end - MAX_SECTION), end - 8 * HEAD.size + 1):
            if b[start] > 1:
                continue
            r = parse_areas(b, start)
            if r and r[1] == end:
                hits.append((start, end, r[0]))
        mark = b.find(OVERLAY, mark + 1)
    if len(hits) != 1:
        raise SystemExit(f"stick section not found exactly once ({len(hits)} candidates): this save may be another version")
    return hits[0]


def build(areas):
    out = bytearray()
    for a in areas:
        out += HEAD.pack(1 if a["mode"] == "road" else 0, a["next_id"], len(a["sticks"]))
        for s in a["sticks"]:
            out += REC.pack(s["x"], s["z"], s["mark"], s["base"], s["steps"], s["id"])
    return bytes(out)


def snap(v):
    return round(round(v / STEP) * STEP, 4)


def read_bytes(path):
    with open(path, "rb") as f:
        return f.read()


def read_text(path):
    """UTF-8 with or without a BOM; a CSV saved in the Windows code page still reads."""
    b = read_bytes(path)
    try:
        return b.decode("utf-8-sig")
    except UnicodeDecodeError:
        return b.decode("cp1252", "replace")


def number(text, what, line):
    try:
        return float(text)
    except (TypeError, ValueError):
        raise SystemExit(f"line {line}: {what} {text!r} is not a number")


def cmd_list(path):
    b = read_bytes(path)
    start, end, areas = find_sticks(b)
    print(f"{path}: stick section at bytes {start}..{end}")
    for i, a in enumerate(areas):
        if not a["sticks"]:
            continue
        print(f"  {COLOURS[i]:7s} {a['mode']:4s} {len(a['sticks'])} stick(s), next id {a['next_id']}")
        for s in a["sticks"]:
            print(f"      id {s['id']:3d}  x {s['x']:9.3f}  z {s['z']:9.3f}  elev {s['mark']:8.3f}  ({s['base']:.3f} {s['steps']:+d} steps)")


def cmd_export(path, out):
    b = read_bytes(path)
    _, _, areas = find_sticks(b)
    with open(out, "w", newline="", encoding="utf-8") as f:
        f.write("colour,mode,x,z,elev\n")
        for i, a in enumerate(areas):
            for s in a["sticks"]:
                f.write(f"{COLOURS[i]},{a['mode']},{s['x']:.4f},{s['z']:.4f},{s['mark']:.3f}\n")
    print(f"wrote {out}")


def name_to_area(name):
    """Colour and mode anywhere in the name, with or without spaces: "GREEN PAD", "GreenPad", "black_road_2"."""
    n = name.lower()
    hits = sorted((n.find(c), c) for c in COLOURS if c in n)
    mode = "pad" if "pad" in n else "road" if "road" in n else None     # pad wins, as in the mod (stakeout.h)
    return (hits[0][1] if hits else None), mode


def read_landxml(path, origin):
    """Feature lines from Civil 3D's Output > Export to LandXML (Sites > feature lines), as PlanFeatures.
    The feature line's name gives colour and mode ("GREEN PAD", "Black Road 1"); others are skipped.
    Every vertex (PI and elevation point) becomes a stick; arcs are split into chords of about 5 m."""
    try:
        root = ET.parse(path).getroot()
    except ET.ParseError as ex:
        raise SystemExit(f"{path}: not valid XML ({ex})")
    tag = lambda e: e.tag.rsplit("}", 1)[-1]
    def numbers(e, name):
        try:
            v = [float(t) for t in (e.text or "").split()]
        except ValueError:
            v = None
        if v is None or not all(map(math.isfinite, v)):
            raise SystemExit(f"feature line {name!r}: <{tag(e)}> holds something that is not a number")
        return v
    def nez(e, name):
        v = numbers(e, name)
        if len(v) < 2:
            raise SystemExit(f"feature line {name!r}: <{tag(e)}> needs 'northing easting elevation', has {e.text!r}")
        return v[0], v[1], v[2] if len(v) > 2 else None
    out, skipped = [], []
    for pf in root.iter():
        if tag(pf) != "PlanFeature":
            continue
        name = pf.get("name", "")
        colour, mode = name_to_area(name)
        if not colour:
            skipped.append(name)
            continue
        pts = []
        for g in pf.iter():
            t = tag(g)
            if t not in ("Line", "Curve", "PntList3D"):
                continue
            if t == "PntList3D":
                v = numbers(g, name)                      # an empty list adds nothing
                pts += [(v[i], v[i + 1], v[i + 2]) for i in range(0, len(v) - 2, 3)]
                continue
            kids = {tag(k): k for k in g}
            if "Start" not in kids or "End" not in kids:
                raise SystemExit(f"feature line {name!r}: a <{t}> has no <Start> or no <End>")
            a, b = nez(kids["Start"], name), nez(kids["End"], name)
            seg = [a]
            if t == "Curve" and "Center" in kids:
                cn, ce, _ = nez(kids["Center"], name)
                r = math.hypot(a[0] - cn, a[1] - ce)
                t0, t1 = math.atan2(a[0] - cn, a[1] - ce), math.atan2(b[0] - cn, b[1] - ce)
                cw = g.get("rot", "ccw").lower() == "cw"
                d = (t1 - t0) % (2 * math.pi)
                if cw:
                    d -= 2 * math.pi
                k = max(1, int(abs(d) * r / 5))
                za, zb = a[2], b[2]
                if za is None and pts and math.hypot(pts[-1][0] - a[0], pts[-1][1] - a[1]) <= 0.01:
                    za = pts[-1][2]                       # the joint's elevation is on the segment before
                for i in range(1, k):
                    f = i / k
                    z = None if za is None or zb is None else za + (zb - za) * f    # None: refused below
                    seg.append((cn + r * math.sin(t0 + d * f), ce + r * math.cos(t0 + d * f), z))
            seg.append(b)
            pts += seg
        clean = []
        for q in pts:                                   # drop repeats where one segment meets the next
            if not clean or math.hypot(q[0] - clean[-1][0], q[1] - clean[-1][1]) > 0.01:
                clean.append(q)
        closed = len(clean) > 2 and math.hypot(clean[0][0] - clean[-1][0], clean[0][1] - clean[-1][1]) < 0.01
        if closed:
            clean.pop()                                 # a closed pad: the last point is the first
        if not clean:
            print(f"skipped (no points): {name!r}")
            continue
        if any(q[2] is None for q in clean):
            raise SystemExit(f"feature line {name!r} has points with no elevation")
        mode = mode or ("pad" if closed else "road")
        print(f"feature line {name!r}: {colour} {mode}, {len(clean)} vertices")
        for n_, e_, z_ in clean:
            out.append((0, dict(colour=colour, mode=mode, x=e_ - origin[0], z=-(n_ - origin[1]), elev=z_, feature=name)))
    if skipped:
        print(f"skipped (no colour in the name): {', '.join(repr(n) for n in skipped)}")
    if not out:
        raise SystemExit(f"{path}: no feature line named with a colour ({', '.join(COLOURS)}) and holding points")
    return out


def read_design(path, origin):
    """[(line number, {colour, mode, x, z, elev})] from either CSV form:
    with a header (colour,mode,x,z,elev or colour,mode,easting,northing,elevation), or
    Civil 3D's PNEZD export with no header: point,northing,easting,elevation,description where the description
    says the colour and the mode, "GREEN PAD" or "black road 1"; rows go in point-number order."""
    if path.lower().endswith(".xml"):
        return read_landxml(path, origin)
    lines = [(n, l.strip()) for n, l in enumerate(read_text(path).splitlines(), 1) if l.strip()]
    if not lines:
        raise SystemExit(f"{path} is empty")
    first = lines[0][1].split(",")[0].strip()
    out = []
    if first.replace(".", "", 1).isdigit():                    # PNEZD, no header
        for n, l in lines:
            v = [t.strip() for t in l.split(",")]
            if len(v) < 5:
                raise SystemExit(f"line {n}: PNEZD needs 5 values (point,northing,easting,elevation,description)")
            colour, mode = name_to_area(v[4])
            mode = mode or "road"
            if colour is None:
                raise SystemExit(f"line {n}: description {v[4]!r} names none of the colours {COLOURS}")
            out.append((number(v[0], "point number", n), n,
                        dict(colour=colour, mode=mode, x=number(v[2], "easting", n) - origin[0],
                             z=-(number(v[1], "northing", n) - origin[1]), elev=number(v[3], "elevation", n))))
        out.sort(key=lambda t: t[0])
        return [(n, r) for _, n, r in out]
    head = [h.strip().lower() for h in lines[0][1].split(",")]
    for n, l in lines[1:]:
        r = dict(zip(head, (t.strip() for t in l.split(","))))
        if "x" not in r and "easting" in r and "northing" in r:
            r["x"] = number(r["easting"], "easting", n) - origin[0]
            r["z"] = -(number(r["northing"], "northing", n) - origin[1])
        if "elev" not in r and "elevation" in r:
            r["elev"] = r["elevation"]
        if "x" not in r or "z" not in r or "elev" not in r or "colour" not in r:
            raise SystemExit(f"line {n}: needs colour, x,z or easting,northing, and elev")
        r["colour"] = r["colour"].lower()
        rad = r.get("radius", "")                              # the mod's bend radius: optional, odd values dropped
        try:
            r["radius"] = float(rad) if rad and 0 < float(rad) < 1e4 else None
        except ValueError:
            r["radius"] = None
        out.append((n, r))
    return out


MAX_STICKS = 256                                       # the game's cap per colour (save validator 0x454ED8: an area over it is dropped on load)
MIN_GAP = 0.5                                          # the stick tool's minimum spacing, all colours (warned, not refused)


def check_coords(rows):
    """Turn x, z, elev of [(line, row)] into numbers; refuse the lot if any would not read back from a save."""
    bad = []
    for n, r in rows:
        for k in ("x", "z", "elev"):
            r[k] = number(r[k], k, n)
        if not all(math.isfinite(r[k]) and abs(r[k]) < LIMIT for k in ("x", "z", "elev")):
            bad.append(f"  line {n}: x {r['x']:g}  z {r['z']:g}  elev {r['elev']:g}")
    if bad:
        more = f"\n  ... and {len(bad) - 5} more" if len(bad) > 5 else ""
        raise SystemExit(f"{len(bad)} stick(s) with coordinates that are not finite or are {LIMIT} m or more out:\n"
                         + "\n".join(bad[:5]) + more
                         + "\nnothing written. For real-world easting/northing (easting,northing columns, PNEZD or "
                           "LandXML) pass --origin E0 N0, the same as for dt_survey.py")


def new_backup(stem):
    """Reserve a backup file name; two imports within one second do not share one."""
    os.makedirs(BACKUPS, exist_ok=True)
    stamp = f"{datetime.now():%Y%m%d-%H%M%S}"
    for n in itertools.count(1):
        path = os.path.join(BACKUPS, f"{stem}-{stamp}{'' if n == 1 else f'-{n}'}.save")
        try:
            with open(path, "xb"):
                return path
        except FileExistsError:
            pass


def check_new_save(new, start, areas):
    """The bytes about to be written must read back as the sticks we meant."""
    try:
        s, _, got = find_sticks(new)
    except SystemExit:
        s, got = None, None
    if s != start or build(got) != build(areas):
        raise SystemExit("the new save would not read back (too many sticks of one colour, or a stick id over the "
                         "limit): nothing written")


def cmd_import(src, csv_path, dst, keep=False, origin=(0.0, 0.0), only=None, force=False):
    b = read_bytes(src)
    start, end, areas = find_sticks(b)
    rows, feats = {}, {}
    wanted = []
    for n, r in read_design(csv_path, origin):
        c = r["colour"]
        if c not in COLOURS:
            raise SystemExit(f"line {n}: colour {c!r} is none of {COLOURS}")
        if only and c not in only:
            continue
        wanted.append((n, r))
    check_coords(wanted)
    for _, r in wanted:
        c = r["colour"]
        rows.setdefault(c, []).append(r)
        feats.setdefault(c, [])
        f = r.get("feature", c)
        if f.lower().endswith("inner") and len(f) > 5:     # "GreenPadInner": the sticks inside GreenPad (mod export)
            f = f[:-5].rstrip(" _-")
        if f not in feats[c]:
            feats[c].append(f)
    if not rows:
        raise SystemExit(f"nothing to import (--only {','.join(only)} matched no colour)" if only else "nothing to import")
    # the game has one area per colour (8 in all) and 256 sticks per colour: a design bigger than that goes in by stages
    problems = []
    for c, fs in feats.items():
        if len(fs) > 1:
            problems.append(f"{c}: {len(fs)} feature lines ({', '.join(fs)}) but the game has one {c} area; "
                            f"rename all but one to a free colour, or import them one at a time with --only")
        modes = {r.get("mode", "road").lower() for r in rows[c]}
        if len(modes) > 1:
            problems.append(f"{c}: mixes {' and '.join(sorted(modes))}; one colour is one road or one pad")
    free = [c for c in COLOURS if c not in rows and not areas[COLOURS.index(c)]["sticks"]]
    for c, rs in rows.items():
        kept = len(areas[COLOURS.index(c)]["sticks"]) if keep else 0
        if len(rs) + kept > MAX_STICKS:
            problems.append(f"{c}: {len(rs)} new" + (f" + {kept} kept" if kept else "") + f" = {len(rs) + kept} sticks, over the "
                            f"game's {MAX_STICKS} per colour (the game would drop the whole colour on load); "
                            f"split the line into two colours, or space the sticks further apart")
    # the stick tool keeps sticks 0.5 m apart (all colours); a save with closer ones still loads, so only warn
    pts = [(c, r["x"], r["z"]) for c, rs in rows.items() for r in rs]   # game x, z (read_design applied --origin)
    for i, a in enumerate(areas):
        if COLOURS[i] not in rows or keep:
            pts.extend((COLOURS[i], st["x"], st["z"]) for st in a["sticks"])
    close = 0
    for i in range(len(pts)):
        for j in range(i + 1, len(pts)):
            if math.hypot(pts[i][1] - pts[j][1], pts[i][2] - pts[j][2]) < MIN_GAP:
                close += 1
                if close <= 5:
                    print(f"note: a {pts[i][0]} and a {pts[j][0]} stick are under {MIN_GAP} m apart at "
                          f"({pts[i][1]:.2f}, {pts[i][2]:.2f}); the game's stick tool would not place them that close")
    if close > 5:
        print(f"note: {close} pairs of sticks under {MIN_GAP} m apart in all")
    if problems:
        print("this design does not fit the game's sticks:")
        for p in problems:
            print("  - " + p)
        if free:
            print(f"  (colours with no sticks in the save: {', '.join(free)})")
        if not force:
            raise SystemExit("nothing written (--force writes it anyway)")
        print("--force: writing it anyway")
    total = 0
    for c, rs in rows.items():
        a = areas[COLOURS.index(c)]
        mode = rs[0].get("mode", "road").lower()
        if mode not in ("road", "pad"):
            raise SystemExit(f"{c}: mode {mode!r} is neither road nor pad")
        if not keep:
            a["sticks"] = []
        a["mode"] = mode
        nid = max([a["next_id"], 2] + [s["id"] + 1 for s in a["sticks"]])
        for r in rs:
            e = snap(r["elev"])
            a["sticks"].append(dict(x=r["x"], z=r["z"], mark=e, base=e, steps=0, id=nid))
            nid += 1
        a["next_id"] = nid
        if mode == "pad" and len(a["sticks"]) < 3:
            print(f"warning: {c} pad has {len(a['sticks'])} stick(s); a pad needs 3")
        total += len(rs)
    all_n = sum(len(a["sticks"]) for a in areas)
    new = b[:start] + build(areas) + b[end:]
    check_new_save(new, start, areas)
    if os.path.exists(dst):                           # never lose a save: keep the one being replaced
        bak = new_backup(os.path.splitext(os.path.basename(dst))[0])
        try:
            shutil.copy2(dst, bak)
        except OSError:
            os.remove(bak)
            raise
        print(f"backed up the old {os.path.basename(dst)} to {bak}")
    tmp = dst + ".tmp"
    try:
        with open(tmp, "wb") as f:
            f.write(new)
        os.replace(tmp, dst)
    finally:
        if os.path.exists(tmp):
            os.remove(tmp)
    print(f"wrote {dst}: {total} stick(s) from {csv_path}, {all_n} in the save")
    cmd_list(dst)


def usage(message=None):
    print(__doc__)
    if message:
        print(f"dt_sticks.py: {message}", file=sys.stderr)
    sys.exit(2)


def parse_import(args):
    """The arguments after `import` -> (paths, options for cmd_import)."""
    paths, opt = [], dict(keep=False, origin=(0.0, 0.0), only=None, force=False)
    i = 0
    while i < len(args):
        t = args[i]
        i += 1
        if t == "--origin":
            try:
                opt["origin"] = (float(args[i]), float(args[i + 1]))
            except (IndexError, ValueError):
                usage("--origin needs two numbers: --origin E0 N0")
            i += 2
        elif t == "--only":
            only = [c.strip().lower() for c in args[i].split(",") if c.strip()] if i < len(args) else []
            if not only:
                usage("--only needs one or more colours, e.g. --only green,black")
            bad = [c for c in only if c not in COLOURS]
            if bad:
                usage(f"--only: {', '.join(bad)} is none of {COLOURS}")
            opt["only"] = only
            i += 1
        elif t in ("--keep", "--force"):
            opt[t[2:]] = True
        elif t.startswith("--"):
            usage(f"unknown option {t}")
        else:
            paths.append(t)
    if len(paths) != 3:
        usage(f"import takes <in.save> <sticks.csv> <out.save>, got {len(paths)} file name(s)")
    return paths, opt


def main(a):
    if not a:
        usage()
    what, rest = a[0], a[1:]
    if what == "list":
        if len(rest) != 1:
            usage("list takes <file.save>")
        cmd_list(rest[0])
    elif what == "export":
        if len(rest) != 2:
            usage("export takes <file.save> <out.csv>")
        cmd_export(*rest)
    elif what == "import":
        paths, opt = parse_import(rest)
        cmd_import(*paths, **opt)
    else:
        usage(None if what in ("-h", "--help") else f"unknown command {what!r}")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except OSError as ex:                              # a missing file, a locked save, no permission
        raise SystemExit(f"dt_sticks.py: {ex}")

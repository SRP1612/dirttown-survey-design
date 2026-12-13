"""Read and write Dirt Town grade sticks in a save file (DIGSAVE version 39, game 0.2.0).

    python dt_sticks.py list  <file.save>
    python dt_sticks.py export <file.save> <out.csv>
    python dt_sticks.py import <in.save> <sticks.csv> <out.save> [--keep] [--origin E0 N0] [--only green,black] [--force]

out.save may be in.save itself (the save you will load). A save that gets replaced is first copied to
survey_design\\backups\\<name>-<date-time>.save.

The CSV has a header row: colour,mode,x,z,elev   (mode = road or pad; game coordinates, metres)
or, straight from Civil 3D: colour,mode,easting,northing,elev  (x = easting - E0, z = -(northing - N0));
use the same --origin as dt_survey.py (default 0 0). "elevation" works as well as "elev".
Or Civil 3D's own point export, PNEZD comma delimited with no header, the description naming colour and mode
("GREEN PAD", "BLACK ROAD"); each colour's sticks go in point-number order.
Or a LandXML file (.xml) from Civil 3D's Output > Export to LandXML with the feature lines ticked: each feature line
named with a colour and road/pad ("GREEN PAD") becomes that colour's sticks, one per vertex, in line order.
Rows are kept in file order within each colour (a road's sticks in chain order, a pad's around its edge).
Without --keep, every colour named in the CSV is replaced; colours not named are left as they are.

The game holds one road or pad per colour (8 in all) and 256 sticks a map. A design with two feature lines of one
colour, one colour that mixes road and pad, or more than 256 sticks is refused, and nothing is written; import a
design that big in stages with --only (the colours to take from the file), or --force to write it anyway.

Save layout found by experiment (2026-12-12), 8 area blocks back to back, one per colour:
    u8  mode            1 road, 0 pad
    u32 next_id         the id the next planted stick gets (ids start at 2)
    u32 count
    count x { f32 x, f32 z, f32 mark, f32 base, i32 steps, u32 id }    mark = base + steps * 0.02
"""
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
    """(start, end, areas) of the stick section. The section has 8 blocks, each starting with mode 0/1."""
    hits = []
    for start in range(20, len(b) - 9 * 8):
        if b[start] > 1:
            continue
        r = parse_areas(b, start)
        if r:
            hits.append((start, r[1], r[0]))
            if len(hits) > 3:
                break
    if len(hits) > 1:                                 # an empty section can also parse 1-2 bytes early; the real one
        hits = [h for h in hits if b[h[1] + 4:h[1] + 12] == b"DIGOVRLY"]   # is followed by a u32, then the ground overlay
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


def cmd_list(path):
    b = open(path, "rb").read()
    start, end, areas = find_sticks(b)
    print(f"{path}: stick section at bytes {start}..{end}")
    for i, a in enumerate(areas):
        if not a["sticks"]:
            continue
        print(f"  {COLOURS[i]:7s} {a['mode']:4s} {len(a['sticks'])} stick(s), next id {a['next_id']}")
        for s in a["sticks"]:
            print(f"      id {s['id']:3d}  x {s['x']:9.3f}  z {s['z']:9.3f}  elev {s['mark']:8.3f}  ({s['base']:.3f} {s['steps']:+d} steps)")


def cmd_export(path, out):
    b = open(path, "rb").read()
    _, _, areas = find_sticks(b)
    with open(out, "w", newline="") as f:
        f.write("colour,mode,x,z,elev\n")
        for i, a in enumerate(areas):
            for s in a["sticks"]:
                f.write(f"{COLOURS[i]},{a['mode']},{s['x']:.4f},{s['z']:.4f},{s['mark']:.3f}\n")
    print(f"wrote {out}")


def name_to_area(name):
    """Colour and mode anywhere in the name, with or without spaces: "GREEN PAD", "GreenPad", "black_road_2"."""
    n = name.lower()
    hits = sorted((n.find(c), c) for c in COLOURS if c in n)
    mode = "road" if "road" in n else "pad" if "pad" in n else None
    return (hits[0][1] if hits else None), mode


def read_landxml(path, origin):
    """Feature lines from Civil 3D's Output > Export to LandXML (Sites > feature lines), as PlanFeatures.
    The feature line's name gives colour and mode ("GREEN PAD", "Black Road 1"); others are skipped.
    Every vertex (PI and elevation point) becomes a stick; arcs are split into chords of about 5 m."""
    root = ET.parse(path).getroot()
    tag = lambda e: e.tag.rsplit("}", 1)[-1]
    def nez(e):
        v = [float(t) for t in e.text.split()]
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
                v = [float(x) for x in g.text.split()]
                pts += [(v[i], v[i + 1], v[i + 2]) for i in range(0, len(v) - 2, 3)]
                continue
            kids = {tag(k): k for k in g}
            a, b = nez(kids["Start"]), nez(kids["End"])
            seg = [a]
            if t == "Curve" and "Center" in kids:
                cn, ce, _ = nez(kids["Center"])
                r = math.hypot(a[0] - cn, a[1] - ce)
                t0, t1 = math.atan2(a[0] - cn, a[1] - ce), math.atan2(b[0] - cn, b[1] - ce)
                cw = g.get("rot", "ccw").lower() == "cw"
                d = (t1 - t0) % (2 * math.pi)
                if cw:
                    d -= 2 * math.pi
                k = max(1, int(abs(d) * r / 5))
                za, zb = a[2] or 0, b[2] or 0
                for i in range(1, k):
                    f = i / k
                    seg.append((cn + r * math.sin(t0 + d * f), ce + r * math.cos(t0 + d * f), za + (zb - za) * f))
            seg.append(b)
            pts += seg
        clean = []
        for q in pts:                                   # drop repeats where one segment meets the next
            if not clean or math.hypot(q[0] - clean[-1][0], q[1] - clean[-1][1]) > 0.01:
                clean.append(q)
        if len(clean) > 2 and math.hypot(clean[0][0] - clean[-1][0], clean[0][1] - clean[-1][1]) < 0.01:
            clean.pop()                                 # a closed pad: the last point is the first
        if any(q[2] is None for q in clean):
            raise SystemExit(f"feature line {name!r} has points with no elevation")
        mode = mode or ("pad" if len(clean) > 2 and len(pts) and pts[0][:2] == pts[-1][:2] else "road")
        print(f"feature line {name!r}: {colour} {mode}, {len(clean)} vertices")
        for n_, e_, z_ in clean:
            out.append((0, dict(colour=colour, mode=mode, x=e_ - origin[0], z=-(n_ - origin[1]), elev=z_, feature=name)))
    if skipped:
        print(f"skipped (no colour in the name): {', '.join(repr(n) for n in skipped)}")
    if not out:
        raise SystemExit(f"{path}: no feature line named with a colour ({', '.join(COLOURS)})")
    return out


def read_design(path, origin):
    """[(line number, {colour, mode, x, z, elev})] from either CSV form:
    with a header (colour,mode,x,z,elev or colour,mode,easting,northing,elevation), or
    Civil 3D's PNEZD export with no header: point,northing,easting,elevation,description where the description
    says the colour and the mode, "GREEN PAD" or "black road 1"; rows go in point-number order."""
    if path.lower().endswith(".xml"):
        return read_landxml(path, origin)
    lines = [(n, l.strip()) for n, l in enumerate(open(path, encoding="utf-8-sig"), 1) if l.strip()]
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
            out.append((float(v[0]), n, dict(colour=colour, mode=mode, x=float(v[2]) - origin[0],
                                              z=-(float(v[1]) - origin[1]), elev=float(v[3]))))
        out.sort(key=lambda t: t[0])
        return [(n, r) for _, n, r in out]
    head = [h.strip().lower() for h in lines[0][1].split(",")]
    for n, l in lines[1:]:
        r = dict(zip(head, (t.strip() for t in l.split(","))))
        if "x" not in r and "easting" in r:
            r["x"] = float(r["easting"]) - origin[0]
            r["z"] = -(float(r["northing"]) - origin[1])
        if "elev" not in r and "elevation" in r:
            r["elev"] = r["elevation"]
        if "x" not in r or "z" not in r or "elev" not in r or "colour" not in r:
            raise SystemExit(f"line {n}: needs colour, x,z or easting,northing, and elev")
        r["colour"] = r["colour"].lower()
        out.append((n, r))
    return out


MAX_STICKS = 256                                       # the game's cap per map (patch notes, players' reports)


def cmd_import(src, csv_path, dst, keep=False, origin=(0.0, 0.0), only=None, force=False):
    b = open(src, "rb").read()
    start, end, areas = find_sticks(b)
    rows, feats = {}, {}
    for n, r in read_design(csv_path, origin):
        c = r["colour"]
        if c not in COLOURS:
            raise SystemExit(f"line {n}: colour {c!r} is none of {COLOURS}")
        if only and c not in only:
            continue
        rows.setdefault(c, []).append(r)
        feats.setdefault(c, [])
        f = r.get("feature", c)
        if f not in feats[c]:
            feats[c].append(f)
    if not rows:
        raise SystemExit(f"nothing to import (--only {','.join(only)} matched no colour)" if only else "nothing to import")
    # the game has one area per colour (8 in all) and 256 sticks a map: a design bigger than that goes in by stages
    problems = []
    for c, fs in feats.items():
        if len(fs) > 1:
            problems.append(f"{c}: {len(fs)} feature lines ({', '.join(fs)}) but the game has one {c} area; "
                            f"rename all but one to a free colour, or import them one at a time with --only")
        modes = {r.get("mode", "road").lower() for r in rows[c]}
        if len(modes) > 1:
            problems.append(f"{c}: mixes {' and '.join(sorted(modes))}; one colour is one road or one pad")
    free = [c for c in COLOURS if c not in rows and (keep or not areas[COLOURS.index(c)]["sticks"])]
    new_n = sum(len(rs) for rs in rows.values())
    kept_n = sum(len(a["sticks"]) for i, a in enumerate(areas) if keep or COLOURS[i] not in rows)
    if new_n + kept_n > MAX_STICKS:
        problems.append(f"{new_n} new + {kept_n} already in the save = {new_n + kept_n} sticks, over the game's "
                        f"{MAX_STICKS}; import part of the design with --only, or clear colours in game first")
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
            e = snap(float(r["elev"]))
            a["sticks"].append(dict(x=float(r["x"]), z=float(r["z"]), mark=e, base=e, steps=0, id=nid))
            nid += 1
        a["next_id"] = nid
        if mode == "pad" and len(a["sticks"]) < 3:
            print(f"warning: {c} pad has {len(a['sticks'])} stick(s); a pad needs 3")
        total += len(rs)
    all_n = sum(len(a["sticks"]) for a in areas)
    new = b[:start] + build(areas) + b[end:]
    if os.path.exists(dst):                           # never lose a save: keep the one being replaced
        bdir = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "backups")
        os.makedirs(bdir, exist_ok=True)
        stem = os.path.splitext(os.path.basename(dst))[0]
        bak = os.path.join(bdir, f"{stem}-{datetime.now():%Y%m%d-%H%M%S}.save")
        shutil.copy2(dst, bak)
        print(f"backed up the old {os.path.basename(dst)} to {bak}")
    tmp = dst + ".tmp"
    open(tmp, "wb").write(new)
    os.replace(tmp, dst)
    print(f"wrote {dst}: {total} stick(s) from {csv_path}, {all_n} in the save")
    cmd_list(dst)


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == "list":
        cmd_list(a[1])
    elif len(a) == 3 and a[0] == "export":
        cmd_export(a[1], a[2])
    elif len(a) >= 4 and a[0] == "import":
        origin = (0.0, 0.0)
        if "--origin" in a:
            k = a.index("--origin")
            origin = (float(a[k + 1]), float(a[k + 2]))
            del a[k:k + 3]
        only = None
        if "--only" in a:
            k = a.index("--only")
            only = [c.strip().lower() for c in a[k + 1].split(",") if c.strip()]
            bad = [c for c in only if c not in COLOURS]
            if bad:
                raise SystemExit(f"--only: {', '.join(bad)} is none of {COLOURS}")
            del a[k:k + 2]
        force = "--force" in a
        a = [x for x in a if x != "--force"]
        if len(a) not in (4, 5):
            print(__doc__)
            sys.exit(2)
        cmd_import(a[1], a[2], a[3], keep="--keep" in a, origin=origin, only=only, force=force)
    else:
        print(__doc__)
        sys.exit(2)

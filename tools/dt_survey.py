"""Survey the ground of the running Dirt Town site and write it for Civil 3D.

    python dt_survey.py area  <x0> <z0> <x1> <z1> [--spacing 2] [--out NAME]
    python dt_survey.py shots <points.csv>                      [--out NAME]
    python dt_survey.py here  [--radius 50] [--spacing 2]        [--out NAME]   (area around the player's machine)
    python dt_survey.py map   [--spacing 1] [--dry]              [--out NAME]   (the whole map, any site)

`map` reads the loaded site's rectangle from the game's own log (%APPDATA%\\Dirt Town\\<id>\\log\\run.*.log, the line
"site rect: ... sets the map W by H cells from (X0, Z0)", cells of 0.25 m), so it works on stock and custom maps.
--dry prints the rectangle, the point count and the time, and probes the corners, without surveying.

Needs the game running inside a site, unpaused, with the Mod Loader installed: the tool writes batches of
`ground <x> <z>` lines to <game>\\mods\\kit_cmd.txt, the loader answers about twice a second in mods\\modloader.log
("cmd: ground at (x, z) is h"), and the tool collects the answers. No flying, no mod item needed.

Output (NAME defaults to survey_<time>), next to the current folder:
    NAME.csv        PNEZD, comma separated, no header: point, northing, easting, elevation, description
                    (Civil 3D: Points > Point Creation Tools > Import Points, format "PNEZD (comma delimited)")
    NAME.xml        LandXML 1.2 TIN surface "EG_NAME" (Civil 3D: Insert > LandXML), area surveys only
    NAME.game.csv   the raw game coordinates x,z,y
    NAME.asc        Esri ASCII grid in E/N (Civil 3D: Create Surface from DEM; quicker than LandXML on big maps)
    NAME.png        a shaded picture of the grid, north up, to check the survey at a glance

Coordinates: game +X is east and -Z is north, so  easting = x + E0,  northing = -z + N0,  elevation = y.
--origin E0 N0 adds a false origin (default 0 0); give the same origin to dt_sticks.py when importing a design.
shots CSV: header with x,z (game) or easting,northing (Civil); an optional desc column.
"""
import argparse
import glob
import math
import os
import struct
import zlib
import re
import sys
import time
from datetime import datetime
from xml.sax.saxutils import escape

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town"
BATCH = 2000
# the loader prints %.3f with the Microsoft runtime, so no-ground answers can be nan, -nan, -nan(ind), inf or -inf
LINE = re.compile(r"cmd: ground at \((-?[\d.]+), (-?[\d.]+)\) is (-?nan(?:\([^)]*\))?|-?inf|-?[\d.]+)", re.I)
DUMP = re.compile(r"cmd: dump, tick \d+, seat (-?\d+)(?:, (\d+) machines)?")
MACHINE = re.compile(r"cmd:\s+(\d+) (\S+)\s+\??\((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)")


def height(text):
    """A height from the game's log, or None where there is no ground."""
    t = text.lower()
    if "nan" in t or "inf" in t:
        return None
    y = float(t)
    return y if abs(y) < 1e5 else None


class Game:
    def __init__(self, game_dir, timeout, batch=BATCH):
        self.batch = batch
        self.mods = os.path.join(game_dir, "mods")
        self.cmd = os.path.join(self.mods, "kit_cmd.txt")
        self.done = os.path.join(self.mods, "kit_cmd.done")
        self.log = os.path.join(self.mods, "modloader.log")
        self.timeout = timeout
        if not os.path.isfile(self.log):
            raise SystemExit(f"no {self.log}: is the Mod Loader installed in {game_dir}?")

    def run(self, lines):
        """Send command lines, wait until the loader has taken the file, return the new log text."""
        if os.path.exists(self.cmd):
            raise SystemExit(f"{self.cmd} is still waiting from an earlier run: is the game in a site and unpaused?")
        start = os.path.getsize(self.log)
        tmp = self.cmd + ".tmp"
        with open(tmp, "w", newline="\n", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
        os.replace(tmp, self.cmd)                      # the loader never sees half a file
        t0 = time.time()
        while os.path.exists(self.cmd):
            if time.time() - t0 > self.timeout:
                try:
                    os.remove(self.cmd)
                except FileNotFoundError:
                    break                              # the game took it just now
                raise SystemExit("the game did not take the commands: start the game, load a site and unpause it")
            time.sleep(0.1)
        time.sleep(0.3)                                # the loader runs the lines right after the rename
        self.start = start
        return self._since(start)

    def _since(self, start):
        with open(self.log, "rb") as f:
            f.seek(start)
            text = f.read().decode("utf-8", "replace")
        return text[:text.rfind("\n") + 1]             # not a line the loader is still writing

    def heights(self, pts):
        """[(x, z)] -> [y or None], in order, BATCH lines at a time."""
        out = []
        t_start = time.time()
        for i in range(0, len(pts), self.batch):
            chunk = pts[i:i + self.batch]
            want = len(chunk)
            text = self.run([f"ground {x:.2f} {z:.2f}" for x, z in chunk])
            got = LINE.findall(text)
            t0 = time.time()
            while len(got) < want and time.time() - t0 < self.timeout:
                time.sleep(0.2)
                got = LINE.findall(self._since(self.start))
            if len(got) < want:
                raise SystemExit(f"only {len(got)} of {want} heights came back; see {self.log}")
            for (x, z), (gx, gz, gy) in zip(chunk, got[:want]):
                if abs(float(gx) - round(x, 2)) > 0.011 or abs(float(gz) - round(z, 2)) > 0.011:
                    raise SystemExit(f"answer for ({gx}, {gz}) came back where ({x:.2f}, {z:.2f}) was asked")
                out.append(height(gy))
            k = min(i + self.batch, len(pts))
            left = (time.time() - t_start) / k * (len(pts) - k)
            print(f"  {k}/{len(pts)} points, {left:.0f} s left", flush=True)
        return out

    def player(self):
        # "cmd: dump, tick T, seat S, N machines" then "cmd:   i name (x, y, z)"; seat S is the machine the
        # player sits in (negative on foot, then the player is a walker_*). Unverified in game; `area` is the fallback.
        text = self.run(["dump"])
        t0 = grew = time.time()
        while True:                                     # until the header and its machine lines are all in the log
            m = DUMP.search(text)
            now = time.time()
            if m and (now - grew >= 1.0                 # the loader skips empty slots, so the count can fall short
                      or (m.group(2) and len(MACHINE.findall(text, m.end())) >= int(m.group(2)))):
                break
            if now - t0 >= self.timeout:
                break
            time.sleep(0.2)
            new = self._since(self.start)
            if new != text:
                text, grew = new, time.time()
        if not m:
            raise SystemExit(f"the game did not answer the dump; see {self.log}")
        seat = int(m.group(1))
        walker = None
        for i, name, x, y, z in MACHINE.findall(text, m.end()):
            if int(i) == seat:
                return float(x), float(z)
            if walker is None and name.startswith("walker"):
                walker = float(x), float(z)
        if walker:
            return walker
        raise SystemExit("could not find the player in the dump; use `area` with coordinates instead")


SITE_RECT = re.compile(r"site rect: the log's site_rect sets the map (\d+) by (\d+) cells from \((-?\d+), (-?\d+)\)")
CELL = re.compile(r"nx (\d+) editCount \d+ cellSize ([\d.]+)")
SEEDS = re.compile(r"seed cells of (\d+)")
LOADED = re.compile(r"site '(.*)' loaded in")


def site_rect(log_dir=None, quiet=False):
    """(site name, x0, z0, x1, z1) in metres for the site loaded last, from the newest game log."""
    if log_dir:
        logs = glob.glob(os.path.join(log_dir, "run.*.log"))
    else:
        logs = glob.glob(os.path.join(os.environ.get("APPDATA", ""), "Dirt Town", "*", "log", "run.*.log"))
    if not logs:
        raise SystemExit("no game log found (%APPDATA%\\Dirt Town\\<id>\\log\\run.*.log); pass --log-dir")
    log = max(logs, key=os.path.getmtime)
    with open(log, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    loads = [(i, m.group(1)) for i, l in enumerate(lines) if (m := LOADED.search(l)) and m.group(1) != "start"]
    if not loads:
        raise SystemExit(f"{log}: no site loaded yet in this game run (the menu's backdrop does not count)")
    end, name = loads[-1]
    prev = max([i for i, l in enumerate(lines[:end]) if LOADED.search(l)], default=-1)
    rect = cell = seeds = None
    for l in lines[prev + 1:end]:
        rect = SITE_RECT.search(l) or rect
        cell = CELL.search(l) or cell
        seeds = SEEDS.search(l) or seeds
    if not cell:
        raise SystemExit(f"{log}: no grid line (cellSize) for site {name!r}; this game build logs differently")
    c = float(cell.group(2))
    if rect:
        w, h, cx, cz = map(int, rect.groups())
    elif seeds:                                       # no site_rect: the TOML's own rectangle from (0, 0)
        w = int(cell.group(1)); h = int(seeds.group(1)) // w; cx = cz = 0
    else:
        raise SystemExit(f"{log}: could not find the size of site {name!r}")
    if not quiet:
        print(f"site {name!r} from {os.path.basename(log)}: {w} x {h} cells of {c:g} m from cell ({cx}, {cz})")
    return name, cx * c, cz * c, (cx + w) * c, (cz + h) * c


def frange(a, b, step):
    n = int(round((b - a) / step))
    return [round(a + k * step, 3) for k in range(n + 1)]


def write_outputs(name, rows, grid, origin):
    """rows: [(desc, x, z, y)]; grid: (xs, zs) when the rows are a full grid in z-major order."""
    e0, n0 = origin
    with open(name + ".game.csv", "w", newline="", encoding="utf-8") as f:
        f.write("x,z,y,desc\n")
        for d, x, z, y in rows:
            f.write(f"{x:.3f},{z:.3f},{'' if y is None else f'{y:.3f}'},{d}\n")
    with open(name + ".csv", "w", newline="", encoding="utf-8") as f:
        for p, (d, x, z, y) in enumerate(rows, 1):
            if y is not None:
                f.write(f"{p},{-z + n0:.3f},{x + e0:.3f},{y:.3f},{d}\n")
    print(f"wrote {os.path.basename(name)}.csv ({sum(r[3] is not None for r in rows)} points, PNEZD) and {os.path.basename(name)}.game.csv")
    if not grid:
        return
    xs, zs = grid
    nx = len(xs)
    ys = [r[3] for r in rows if r[3] is not None]
    if nx < 2 or len(zs) < 2 or not ys:
        print(f"warning: no surface, grid or picture: {nx} x {len(zs)} grid with {len(ys)} heights")
        return
    surf = "EG_" + os.path.basename(name)
    surf_xml = escape(surf, {'"': "&quot;"})
    pnts, faces = [], []
    for k, (d, x, z, y) in enumerate(rows, 1):
        if y is not None:
            pnts.append(f'<P id="{k}">{-z + n0:.3f} {x + e0:.3f} {y:.3f}</P>')   # LandXML: northing easting elev
    ok = [r[3] is not None for r in rows]
    for j in range(len(zs) - 1):
        for i in range(nx - 1):
            a, b = j * nx + i, j * nx + i + 1
            c, d = a + nx, b + nx
            # z grows southward, so walk each cell counter-clockwise in plan (E,N): a, c, d / a, d, b
            for t in ((a, c, d), (a, d, b)):
                if all(ok[v] for v in t):
                    faces.append(f"<F>{t[0] + 1} {t[1] + 1} {t[2] + 1}</F>")
    now = datetime.now()
    xml = f"""<?xml version="1.0" encoding="UTF-8"?>
<LandXML xmlns="http://www.landxml.org/schema/LandXML-1.2" version="1.2" date="{now:%Y-%m-%d}" time="{now:%H:%M:%S}">
  <Units><Metric areaUnit="squareMeter" linearUnit="meter" volumeUnit="cubicMeter" temperatureUnit="celsius" pressureUnit="milliBars" angularUnit="decimal degrees" directionUnit="decimal degrees"/></Units>
  <Application name="dt_survey" desc="Dirt Town ground survey" version="1"/>
  <Surfaces>
    <Surface name="{surf_xml}" desc="Dirt Town existing ground, {xs[1] - xs[0]:g} m grid">
      <Definition surfType="TIN" elevMin="{min(ys):.3f}" elevMax="{max(ys):.3f}">
        <Pnts>
          {chr(10).join('          ' + p for p in pnts).lstrip()}
        </Pnts>
        <Faces>
          {chr(10).join('          ' + f for f in faces).lstrip()}
        </Faces>
      </Definition>
    </Surface>
  </Surfaces>
</LandXML>
"""
    with open(name + ".xml", "w", newline="\n", encoding="utf-8") as f:
        f.write(xml)
    write_asc(name, rows, xs, zs, origin)
    write_png(name, rows, xs, zs)
    print(f"wrote {os.path.basename(name)}.xml (surface {surf}: {len(pnts)} points, {len(faces)} triangles, "
          f"elev {min(ys):.2f} to {max(ys):.2f})")


def write_asc(name, rows, xs, zs, origin):
    """Esri ASCII grid, rows north to south (z ascending is north to south), cell centres on the survey points."""
    e0, n0 = origin
    s = xs[1] - xs[0]
    nx = len(xs)
    with open(name + ".asc", "w", newline="\n", encoding="utf-8") as f:
        f.write(f"ncols {nx}\nnrows {len(zs)}\nxllcorner {xs[0] + e0 - s / 2:.3f}\n"
                f"yllcorner {-zs[-1] + n0 - s / 2:.3f}\ncellsize {s:g}\nNODATA_value -9999\n")
        for j in range(len(zs)):
            f.write(" ".join("-9999" if r[3] is None else f"{r[3]:.3f}" for r in rows[j * nx:(j + 1) * nx]) + "\n")
    print(f"wrote {os.path.basename(name)}.asc ({nx} x {len(zs)} grid, {s:g} m cells)")


def write_png(name, rows, xs, zs):
    """Grey by height with a light from the north-west, north up. Plain zlib, no Pillow needed."""
    nx, nz = len(xs), len(zs)
    s = xs[1] - xs[0]
    ys = [r[3] for r in rows if r[3] is not None]
    lo, hi = min(ys), max(ys)
    span = (hi - lo) or 1.0
    h = [r[3] if r[3] is not None else lo for r in rows]
    raw = bytearray()
    for j in range(nz):
        raw.append(0)
        for i in range(nx):
            y = h[j * nx + i]
            dx = (h[j * nx + min(i + 1, nx - 1)] - h[j * nx + max(i - 1, 0)]) / (2 * s)
            dz = (h[min(j + 1, nz - 1) * nx + i] - h[max(j - 1, 0) * nx + i]) / (2 * s)
            shade = max(0.0, min(1.0, 0.5 - (dx * 0.7 - dz * 0.7) * 0.8))     # sun to the west and north (-z)
            v = 0.35 + 0.45 * (y - lo) / span + 0.4 * (shade - 0.5)
            raw.append(0 if rows[j * nx + i][3] is None else max(0, min(255, int(v * 255))))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", nx, nz, 8, 0, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))
    with open(name + ".png", "wb") as f:
        f.write(png)
    print(f"wrote {os.path.basename(name)}.png ({nx} x {nz} px, north up, black = no data)")


def read_shots(path, origin):
    e0, n0 = origin
    rows = []
    try:
        with open(path, encoding="utf-8-sig") as f:
            lines = f.read().splitlines()
    except UnicodeDecodeError:                          # saved in the Windows code page
        with open(path, encoding="cp1252", errors="replace") as f:
            lines = f.read().splitlines()
    head = [h.strip().lower() for h in (lines[0] if lines else "").split(",")]
    for n, line in enumerate(lines[1:], 2):
        if not line.strip():
            continue
        r = dict(zip(head, (v.strip() for v in line.split(","))))
        try:
            if "x" in r and "z" in r:
                x, z = float(r["x"]), float(r["z"])
            elif "easting" in r and "northing" in r:
                x, z = float(r["easting"]) - e0, -(float(r["northing"]) - n0)
            else:
                raise SystemExit(f"{path}: line {n}: needs columns x,z or easting,northing")
        except ValueError:
            raise SystemExit(f"{path}: line {n}: a coordinate is not a number")
        if not (math.isfinite(x) and math.isfinite(z)):
            raise SystemExit(f"{path}: line {n}: a coordinate is not a number")
        rows.append((r.get("desc", "") or f"SHOT{n - 1}", x, z))
    return rows


SURVEYS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "surveys")


def run_prefix(a, site, label):
    """Each run gets its own folder, survey_design\\surveys\\<site>_<label>_<date-time>\\, with the files named after it."""
    if site is None:
        try:
            site = site_rect(a.log_dir, quiet=True)[0]
        except SystemExit:
            site = "survey"
    if a.out:
        folder = a.out
        d = os.path.join(a.dir, folder)
        os.makedirs(d, exist_ok=True)
    else:
        base = f"{re.sub(r'[^0-9A-Za-z]+', '_', site).strip('_').lower()}_{label}_{datetime.now():%Y%m%d-%H%M%S}"
        folder, k = base, 1
        while True:                                     # two runs within one second get -2, -3, ...
            d = os.path.join(a.dir, folder)
            try:
                os.makedirs(d)
                break
            except FileExistsError:
                k += 1
                folder = f"{base}-{k}"
    with open(os.path.join(d, "run_info.txt"), "w", encoding="utf-8") as f:
        f.write(f"command  dt_survey.py {' '.join(sys.argv[1:])}\nsite     {site}\nwhen     {datetime.now():%Y-%m-%d %H:%M:%S}\n"
                f"origin   E0 {a.origin[0]:g}  N0 {a.origin[1]:g}   (easting = x + E0, northing = -z + N0)\n")
    print(f"output folder: {d}")
    return os.path.join(d, folder)


def note(prefix, text):
    with open(os.path.join(os.path.dirname(prefix), "run_info.txt"), "a", encoding="utf-8") as f:
        f.write(text + "\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=["area", "shots", "here", "map"])
    ap.add_argument("args", nargs="*")
    ap.add_argument("--spacing", type=float, default=2.0, help="grid spacing in metres (area, here)")
    ap.add_argument("--radius", type=float, default=50.0, help="half-width of the square (here)")
    ap.add_argument("--origin", type=float, nargs=2, default=(0.0, 0.0), metavar=("E0", "N0"))
    ap.add_argument("--out", default=None, help="run folder name (default <site>_<kind>_<date-time>)")
    ap.add_argument("--dir", default=SURVEYS, help="where run folders go (default survey_design\\surveys)")
    ap.add_argument("--batch", type=int, default=BATCH, help="points the game answers per half second")
    ap.add_argument("--dry", action="store_true", help="map: show the rectangle and probe the corners only")
    ap.add_argument("--log-dir", default=None, help="map: the game's log folder, if not under %%APPDATA%%")
    ap.add_argument("--game", default=GAME, help="the Dirt Town folder")
    ap.add_argument("--timeout", type=float, default=20.0, help="seconds to wait for the game each batch")
    a = ap.parse_args()
    if a.what == "map" and a.spacing == 2.0 and "--spacing" not in sys.argv:
        a.spacing = 1.0
    if not (math.isfinite(a.spacing) and a.spacing > 0):
        ap.error("--spacing must be a number above 0")
    if not math.isfinite(a.radius):
        ap.error("--radius must be a number")
    if a.batch < 1:
        ap.error("--batch must be 1 or more")
    if not all(map(math.isfinite, a.origin)):
        ap.error("--origin needs two numbers")
    if a.what == "shots" and len(a.args) != 1:
        ap.error("shots takes one CSV")
    if a.what == "area":
        try:
            area = [float(v) for v in a.args]
        except ValueError:
            area = []
        if len(area) != 4 or not all(map(math.isfinite, area)):
            ap.error("area takes x0 z0 x1 z1 (four numbers)")
    g = Game(a.game, a.timeout, a.batch)
    site = None

    if a.what == "shots":
        shots = read_shots(a.args[0], a.origin)
        ys = g.heights([(x, z) for _, x, z in shots])
        pre = run_prefix(a, None, "shots")
        note(pre, f"shots    {len(shots)} from {os.path.abspath(a.args[0])}")
        write_outputs(pre, [(d, x, z, y) for (d, x, z), y in zip(shots, ys)], None, a.origin)
        return

    if a.what == "map":
        site, x0, z0, x1, z1 = site_rect(a.log_dir)
        print(f"map rectangle: x {x0:g}..{x1:g}, z {z0:g}..{z1:g} m ({x1 - x0:g} x {z1 - z0:g} m)")
        e = 0.05                                       # stay a hair inside the edge
        x0, z0, x1, z1 = x0 + e, z0 + e, x1 - e, z1 - e
        if a.dry:
            probe = [(x0, z0), (x1, z0), (x0, z1), (x1, z1), ((x0 + x1) / 2, (z0 + z1) / 2),
                     (x0 - 5, (z0 + z1) / 2), (x1 + 5, (z0 + z1) / 2)]
            ys = g.heights(probe)
            for (x, z), y, what in zip(probe, ys, ["NW corner", "NE corner", "SW corner", "SE corner", "middle",
                                                   "5 m outside west", "5 m outside east"]):
                print(f"  {what:17s} x {x:8.2f} z {z:8.2f}  ground {y}")
            s = a.spacing
            n = (int((x1 - x0) / s) + 1) * (int((z1 - z0) / s) + 1)
            print(f"at {s:g} m: {n} points, about {n / a.batch * 0.55:.0f} s")
            return
    if a.what == "here":
        px, pz = g.player()
        r = a.radius
        x0, z0, x1, z1 = px - r, pz - r, px + r, pz + r
        print(f"player at x {px:.1f} z {pz:.1f}")
    elif a.what == "area":
        x0, z0, x1, z1 = area
    x0, x1 = sorted((x0, x1))
    z0, z1 = sorted((z0, z1))
    s = a.spacing
    too_big = "more than 2 million points: use a wider spacing or a smaller area"
    if max(x1 - x0, z1 - z0) / s > 2_000_000:          # before the axis lists are built
        raise SystemExit(too_big)
    if a.what == "map":                                # whole multiples of the spacing inside the map's edge
        xs = frange(math.ceil(x0 / s) * s, math.floor(x1 / s) * s, s)
        zs = frange(math.ceil(z0 / s) * s, math.floor(z1 / s) * s, s)
    else:
        x0, z0 = round(x0 / s) * s, round(z0 / s) * s     # a grid on whole multiples of the spacing
        xs, zs = frange(x0, round(x1 / s) * s, s), frange(z0, round(z1 / s) * s, s)
    n = len(xs) * len(zs)
    if len(xs) < 2 or len(zs) < 2:
        raise SystemExit(f"the grid is {len(xs)} x {len(zs)} points and a surface needs at least 2 x 2: "
                         f"use a smaller --spacing or a larger area")
    print(f"surveying x {xs[0]:g}..{xs[-1]:g}, z {zs[0]:g}..{zs[-1]:g} at {s:g} m: {n} points, "
          f"about {n / a.batch * 0.55:.0f} s")
    if n > 2_000_000:
        raise SystemExit(too_big)
    pts = [(x, z) for z in zs for x in xs]
    ys = g.heights(pts)
    if all(y is None for y in ys):
        raise SystemExit("none of the points has ground (is the area outside the map?): nothing written")
    pre = run_prefix(a, site, f"{a.what}_{s:g}m")
    note(pre, f"grid     x {xs[0]:g}..{xs[-1]:g}, z {zs[0]:g}..{zs[-1]:g} at {s:g} m: {len(xs)} x {len(zs)} = {n} points\n"
              f"missing  {sum(y is None for y in ys)}")
    write_outputs(pre, [(f"EG", x, z, y) for (x, z), y in zip(pts, ys)], (xs, zs), a.origin)


if __name__ == "__main__":
    try:
        main()
    except OSError as ex:                               # a missing file, a locked output, no permission
        raise SystemExit(f"dt_survey.py: {ex}")

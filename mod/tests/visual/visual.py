"""Offline visual regression check of the map and minimap. See dev/VISUAL_TESTS.md.

visual.bat                       build, draw every case, compare with the reviewed references
visual.bat map-1080 ...          only these cases
visual.bat accept map-1080=ID    replace one reference with the picture you reviewed (ID is in the report)

Exit codes: 0 matches, 1 a picture changed (or has no reference), 2 could not give a verdict.
"""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import html
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zlib

HERE = Path(__file__).resolve().parent
MOD = HERE.parents[1]
REFERENCES = HERE / "references"
OUT = MOD / "tests/build/visual"  # ignored by Git
# Stand-ins for the game's faces: regular, bold, black, mono, mono bold, then Chinese.
FONTS = ("arial.ttf", "arialbd.ttf", "ariblk.ttf", "cour.ttf", "courbd.ttf", "msyh.ttc")
# A pixel differs when a colour channel is off by more than CHANNEL (of 255). A case fails above PIXELS of them.
CHANNEL = 8
PIXELS = 12


class Setup(Exception):
    """No verdict: something other than the picture is wrong."""


# ---- images: 8-bit RGB as (width, height, bytes) -------------------------------------------------------------------
def write_png(path, image):
    w, h, rgb = image
    rows = b"".join(b"\0" + rgb[i:i + w * 3] for i in range(0, w * h * 3, w * 3))
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def read_png(path):
    """Reads what write_png wrote. An image editor or optimizer may have used other PNG features."""
    data, at, idat, size = path.read_bytes(), 8, b"", None
    while at < len(data):
        length, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        if kind == b"IHDR":
            size = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        at += length + 12
    if not size or size[2:] != (8, 2, 0, 0, 0):
        raise Setup(f"{path.name} was not written by visual.py")
    w, h = size[:2]
    raw, row = zlib.decompress(idat), w * 3 + 1
    if len(raw) != row * h or any(raw[0::row]):
        raise Setup(f"{path.name} was not written by visual.py")
    return w, h, b"".join(raw[i + 1:i + row] for i in range(0, len(raw), row))


def read_ppm(path):
    magic, size, depth, rgb = path.read_bytes().split(b"\n", 3)
    w, h = map(int, size.split())
    if magic != b"P6" or depth != b"255" or len(rgb) != w * h * 3:
        raise Setup(f"{path.name} is not a complete picture")
    return w, h, rgb


def picture_id(image):
    return hashlib.sha256(b"%d %d " % image[:2] + image[2]).hexdigest()[:12]


def differing(reference, current):
    """Offsets (y * width + x) of the pixels outside the channel tolerance. The sizes must match."""
    w, h, a = reference
    b = current[2]
    found = []
    for start in range(0, len(a), w * 3):
        p, q = a[start:start + w * 3], b[start:start + w * 3]
        if p != q:
            changed = {i // 3 for i, (m, n) in enumerate(zip(p, q)) if abs(m - n) > CHANNEL}
            found += [start // 3 + x for x in sorted(changed)]
    return found


def difference(current, pixels):
    """The current picture faded, with every differing pixel solid red."""
    w, h, rgb = current
    faded = bytearray(rgb.translate(bytes(170 + i // 3 for i in range(256))))
    for i in pixels:
        faded[i * 3:i * 3 + 3] = b"\xe0\x00\x20"
    return w, h, bytes(faded)


# ---- the run -------------------------------------------------------------------------------------------------------
def font_hashes():
    folder = Path(os.environ["WINDIR"]) / "Fonts"
    missing = [name for name in FONTS if not (folder / name).is_file()]
    if missing:
        raise Setup(f"Fonts not installed in {folder}: {', '.join(missing)}")
    return folder, {name: hashlib.sha256((folder / name).read_bytes()).hexdigest() for name in FONTS}


def build():
    sys.path.insert(0, str(MOD))
    from native_build import FLAGS, imgui
    import locales
    os.chdir(MOD)
    locales.check()
    objects = imgui(OUT / "imgui")
    exe = OUT / "scenes.exe"
    exe.unlink(missing_ok=True)  # never compare with an older program
    result = subprocess.run(["cl", *FLAGS, "/W3", f"/Fe:{exe}", f"/Fo{OUT / 'scenes.obj'}", str(HERE / "scenes.cpp"),
                             *map(str, objects), "/link", "user32.lib", "shell32.lib"], stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    if result.returncode:
        sys.stdout.buffer.write(result.stdout)
        raise Setup("scenes.cpp did not compile")
    return exe


def draw(exe, folder, name):
    """Draw a case twice in separate processes. Any difference at all means the scene is not deterministic."""
    images = []
    for turn in ("a", "b"):
        ppm = OUT / f"{name}.{turn}.ppm"
        result = subprocess.run([exe, name, ppm, *(folder / f for f in FONTS)], stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors="replace", timeout=300)
        if result.returncode:
            raise Setup(f"{name}: {result.stdout.strip()} (exit {result.returncode})")
        images.append(read_ppm(ppm))
        ppm.unlink()
    if images[0] != images[1]:
        raise Setup(f"{name}: two runs of the same program drew different pictures")
    return images[0]


def check(name, current):
    """Compare one case and save its pictures. Returns its row for the report."""
    folder = OUT / "cases" / name
    folder.mkdir(parents=True)
    write_png(folder / "current.png", current)
    row = {"case": name, "id": picture_id(current), "status": "match", "note": "identical"}
    path = REFERENCES / f"{name}.png"
    if not path.is_file():
        return row | {"status": "new", "note": "no reference yet"}
    reference = read_png(path)
    if reference[2] == current[2] and reference[:2] == current[:2]:
        return row
    shutil.copyfile(path, folder / "reference.png")
    if reference[:2] != current[:2]:
        return row | {"status": "changed", "note": "size {}x{}, was {}x{}".format(*current[:2], *reference[:2])}
    pixels = differing(reference, current)
    write_png(folder / "difference.png", difference(current, pixels))
    if len(pixels) <= PIXELS:
        return row | {"note": f"{len(pixels)} pixels differ, within tolerance"}
    w = current[0]
    xs, ys = [i % w for i in pixels], [i // w for i in pixels]
    return row | {"status": "changed", "note": f"{len(pixels)} pixels differ, x {min(xs)}-{max(xs)} y {min(ys)}-{max(ys)}"}


def report(rows, notes):
    esc = html.escape
    page = ["<!doctype html><meta charset=utf-8><title>S&amp;D visual check</title><style>body{font:15px sans-serif;margin:24px;"
            "background:#f4f2ec;color:#222}img{max-width:100%;border:1px solid #999}figure{display:inline-block;width:32%;margin:0 1% 0 0;"
            "vertical-align:top}.changed,.new{color:#a31515}code{background:#fff;padding:2px 5px}</style>"
            "<h1>S&amp;D visual check</h1><p>Offline render with simulated data and substitute fonts. Not a game capture.</p>"]
    page += [f"<p class=changed>{esc(note)}</p>" for note in notes]
    for row in sorted(rows, key=lambda r: r["status"] == "match"):
        name = row["case"]
        page.append(f"<h2 class={row['status']}>{name}: {row['status']}</h2><p>{esc(row['note'])}</p>")
        if row["status"] != "match":
            page.append(f"<p>If this change is intended: <code>.\\mod\\tests\\visual.bat accept {name}={row['id']}</code></p>")
        for kind in ("reference", "current", "difference"):
            if (OUT / "cases" / name / f"{kind}.png").is_file():
                src = f"cases/{name}/{kind}.png"
                page.append(f"<figure><a href={src}><img src={src}></a><figcaption>{kind}</figcaption></figure>")
    (OUT / "report.html").write_text("\n".join(page), "utf-8")


def run(wanted):
    folder, fonts = font_hashes()
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "report.html").unlink(missing_ok=True)
    if (OUT / "cases").exists():
        shutil.rmtree(OUT / "cases")
    exe = build()
    cases = subprocess.run([exe, "--list"], stdout=subprocess.PIPE, text=True, check=True).stdout.split()
    unknown = [name for name in wanted if name not in cases]
    if unknown:
        raise Setup(f"Unknown case {', '.join(unknown)}. Choose from {', '.join(cases)}")
    chosen = wanted or cases
    with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        rows = list(pool.map(lambda name: check(name, draw(exe, folder, name)), chosen))
    notes = []
    orphans = sorted(p.stem for p in REFERENCES.glob("*.png") if p.stem not in cases)
    if orphans:
        notes.append("References without a case, delete them or restore the case: " + ", ".join(orphans))
    recorded = REFERENCES / "fonts.json"
    other = [f for f, digest in fonts.items() if recorded.is_file() and json.loads(recorded.read_text("utf-8")).get(f) != digest]
    failed = [row for row in rows if row["status"] != "match"]
    if other and failed:
        notes.append(f"No verdict: this PC has another version of {', '.join(other)} than the references were drawn with.")
    report(rows, notes)
    for row in rows:
        print(f"{row['status']:8} {row['case']:20} {row['id']}  {row['note']}")
    for note in notes:
        print(note)
    print(f"{len(rows) - len(failed)} of {len(rows)} match. Report {OUT / 'report.html'}")
    return 2 if other and failed else 1 if failed or orphans else 0


def accept(pairs):
    """Only takes named cases with the ID of the picture that was reviewed, never everything at once."""
    chosen = {}
    for pair in pairs:
        name, _, wanted = pair.partition("=")
        path = OUT / "cases" / name / "current.png"
        if not wanted or not name or not path.is_file():
            raise Setup(f"{pair}: use CASE=ID from the latest report")
        if picture_id(read_png(path)) != wanted:
            raise Setup(f"{name}: the latest picture is not {wanted}. Review it again")
        chosen[name] = path
    if not chosen:
        raise Setup("Name the cases to accept, as CASE=ID from the latest report")
    _, fonts = font_hashes()
    recorded = REFERENCES / "fonts.json"
    text = json.dumps(fonts, indent=2) + "\n"
    if recorded.is_file() and json.loads(recorded.read_text("utf-8")) != fonts:
        stale = sorted({p.stem for p in REFERENCES.glob("*.png")} - chosen.keys())
        if stale:
            raise Setup("The fonts changed, so accept every case together. Missing: " + ", ".join(stale))
    REFERENCES.mkdir(exist_ok=True)
    for name, path in chosen.items():
        shutil.copyfile(path, REFERENCES / f"{name}.png")
        print("Accepted", name)
    recorded.write_text(text, "utf-8", newline="\n")
    print("Review the images in the Git diff before committing.")
    return 0


def main(args):
    try:
        return accept(args[1:]) if args[:1] == ["accept"] else run(args)
    except (Setup, subprocess.SubprocessError, OSError) as exc:
        print("NO VERDICT:", exc)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

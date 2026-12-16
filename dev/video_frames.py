# /// script
# requires-python = ">=3.10"
# dependencies = ["imageio-ffmpeg"]
# ///
"""Pull guide-shot candidates out of a gameplay recording (no system ffmpeg needed).

    uv run dev/video_frames.py sheets VIDEO OUT [--every 3] [--grid 4x4] [--width 480]
    uv run dev/video_frames.py frames VIDEO OUT T [T ...]
    uv run dev/video_frames.py crop   VIDEO OUT T W:H:X:Y [--name NAME]

sheets: contact sheets, one cell every --every seconds. Cell k of sheet n (0-based) is at about
        t = (cells_per_sheet * n + k) * every; the printed table lists each sheet's time range.
frames: full-resolution JPEGs at the given times (seconds, or m:ss), named t<sec>.jpg.
crop:   one cropped frame (W:H:X:Y in video pixels), named <name>_t<sec>.jpg.
Frames are sampled slightly off the exact time; if a panel is missing, try +-1.5 s.
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

import imageio_ffmpeg

FFMPEG = imageio_ffmpeg.get_ffmpeg_exe()


def secs(s: str) -> float:
    if ":" in s:
        m, x = s.split(":", 1)
        return int(m) * 60 + float(x)
    return float(s)


def run(args: list[str]) -> None:
    r = subprocess.run([FFMPEG, "-hide_banner", "-loglevel", "error", "-y", *args])
    if r.returncode:
        sys.exit(f"ffmpeg failed ({r.returncode}): {' '.join(args)}")


def duration(video: str) -> float:
    r = subprocess.run([FFMPEG, "-hide_banner", "-i", video], capture_output=True, text=True)
    m = re.search(r"Duration: (\d+):(\d+):([\d.]+)", r.stderr)
    if not m:
        sys.exit("could not read the video duration")
    h, mi, s = m.groups()
    return int(h) * 3600 + int(mi) * 60 + float(s)


def frame(video: str, t: float, out: Path, vf: str | None = None) -> None:
    args = ["-ss", f"{t}", "-i", video, "-frames:v", "1", "-q:v", "2"]
    if vf:
        args += ["-vf", vf]
    run([*args, str(out)])
    print(out)


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("sheets")
    s.add_argument("video"); s.add_argument("out")
    s.add_argument("--every", type=float, default=3.0)
    s.add_argument("--grid", default="4x4")
    s.add_argument("--width", type=int, default=480)
    f = sub.add_parser("frames")
    f.add_argument("video"); f.add_argument("out"); f.add_argument("times", nargs="+")
    c = sub.add_parser("crop")
    c.add_argument("video"); c.add_argument("out"); c.add_argument("time"); c.add_argument("box")
    c.add_argument("--name", default="crop")
    a = p.parse_args()

    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    if a.cmd == "sheets":
        cols, rows = (int(x) for x in a.grid.lower().split("x"))
        per = cols * rows
        run(["-i", a.video, "-vf", f"fps=1/{a.every},scale={a.width}:-1,tile={a.grid}",
             "-q:v", "3", str(out / "s%02d.jpg")])
        total = duration(a.video)
        for n, sheet in enumerate(sorted(out.glob("s[0-9][0-9].jpg"))):
            lo, hi = n * per * a.every, min((n + 1) * per * a.every, total)
            print(f"{sheet.name}  t {lo:7.1f} - {hi:7.1f} s  ({int(lo // 60)}:{lo % 60:04.1f})")
    elif a.cmd == "frames":
        for t in map(secs, a.times):
            frame(a.video, t, out / f"t{t:g}.jpg")
    else:
        t = secs(a.time)
        w, h, x, y = a.box.split(":")
        frame(a.video, t, out / f"{a.name}_t{t:g}.jpg", f"crop={w}:{h}:{x}:{y}")


if __name__ == "__main__":
    main()

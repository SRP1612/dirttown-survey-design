# /// script
# requires-python = ">=3.10"
# dependencies = ["imageio-ffmpeg"]
# ///
"""Build a private, offline search page from F8 reports and saved video stills.

Run from the checkout root. See SCREENSHOTS.md for the review workflow.
"""
import argparse
from datetime import datetime
from html import escape
import json
import os
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from evidence_shots import _render

ROOT = Path(__file__).resolve().parents[1] / "surveys/evidence"


def recordings(folder):
    if not folder:
        return []
    from video_frames import duration
    result = []
    for path in sorted(folder.resolve().glob("bandicam *.mp4")):
        try:
            start = datetime.strptime(path.stem, "bandicam %Y-%m-%d %H-%M-%S-%f")
            result.append((path, start, duration(str(path))))
        except (ValueError, SystemExit) as exc:
            print(f"Skipping {path.name} ({exc})", file=sys.stderr)
    return result


def near_video(key, videos):
    stamp = re.search(r"(\d{8}-\d{6})_t", key)
    if not stamp:
        return None
    when = datetime.strptime(stamp[1], "%Y%m%d-%H%M%S")
    hits = []
    for path, start, length in videos:
        offset = (when - start).total_seconds()
        if 0 <= offset < length:
            hits.append((path, offset))
    return hits[0] if len(hits) == 1 else None


def frames(root):
    # Existing reviews store v<seconds>.png. video_frames.py writes t<seconds>.jpg.
    jobs, stills = [], []
    for pattern in ("134*/v*.png", "video-stills/*/t*.jpg"):
        for source in root.glob(pattern):
            if not re.fullmatch(r"[vt]\d+(\.\d+)?", source.stem):
                continue
            cache = root / "media-search/frames" / source.parent.name / source.stem
            cache.mkdir(parents=True, exist_ok=True)
            saved = cache / "visual.json"
            if (not saved.exists() or not (cache / "thumb.jpg").exists()
                    or saved.stat().st_mtime < source.stat().st_mtime):
                jobs.append(dict(folder=str(cache), view=os.path.relpath(source, cache)))
            stills.append((source, cache))
    _render(jobs)
    return stills


def card(source, cache, label, kind, video):
    try:
        text = json.loads((cache / "visual.json").read_text("utf-8-sig")).get("text") or ""
    except (OSError, ValueError):
        text = ""
    thumb = cache / "thumb.jpg"
    link = ""
    if video:
        path, seconds = video
        # Give the reviewer a moment before F8 brings up the debug banner.
        seek = max(0, seconds - 2) if kind == "F8" else seconds
        time = f"{int(seconds // 60):02}:{seconds % 60:04.1f}"
        link = (f'<a href="{escape(path.as_uri())}#t={seek:.2f}" title="{escape(path.name)}">'
                f'{"Near " if kind == "F8" else ""}{time} ↗</a>')
    return (f'<article data-kind="{kind}"><a href="{escape(source.as_uri())}">'
            f'<img loading="lazy" src="{escape((thumb if thumb.exists() else source).as_uri())}" '
            f'alt="{escape(label)}"></a><div>{escape(label)} {link}</div>'
            f'<details><summary>Recognized text</summary>{escape(text or "Unavailable")}</details></article>')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--videos", type=Path, help="Bandicam directory for local playback links")
    args = parser.parse_args()
    videos = recordings(args.videos)
    by_name = {p.stem: p for p, _, _ in videos}
    aliases = ROOT / "video-stills/sources.json"
    sources = json.loads(aliases.read_text("utf-8-sig")) if aliases.exists() else {}
    shots = {}
    for pattern in ("shots/mark_*/visual.json", "*/shots/mark_*/visual.json"):
        for file in ROOT.glob(pattern):
            if (file.parent / "shot_ui.jpg").exists():
                shots[file.parent.name] = file.parent
    rows = []
    linked = 0
    for key, cache in sorted(shots.items(), reverse=True):
        video = near_video(key, videos)
        linked += bool(video)
        rows.append(card(cache / "shot_ui.jpg", cache, key, "F8", video))
    stills = frames(ROOT)
    for source, cache in sorted(stills):
        name = source.parent.name
        video = by_name.get(sources.get(name, name))
        rows.append(card(source, cache, f"{source.parent.name} / {source.name}", "Video",
                         (video, float(source.stem[1:])) if video else None))
    info = (f"{len(shots):,} F8 captures · {len(stills):,} video stills · "
            f"{linked:,} possible F8 matches across {len(videos)} recordings")
    out = ROOT / "media-search/index.html"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(PAGE.replace("<!--stats-->", info).replace("<!--cards-->", "\n".join(rows)), "utf-8")
    print(info, out, sep="\n")


PAGE = """<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>S&amp;D capture search</title>
<style>
body{font:15px/1.5 system-ui;color:#f4efe6;background:#181511;margin:2vw}a{color:#ffc28d}
h1{font-size:24px;margin:0}p{color:#cec3b6;margin:.4em 0}
header{position:sticky;top:0;background:#181511;padding:10px 0}
input,select,button{font:inherit;background:#2c2722;border:1px solid #685a4c;border-radius:5px;
padding:6px;color:inherit;margin:3px 0;max-width:100%}input{width:min(460px,90%)}button{cursor:pointer}
button:hover{border-color:#ffc28d}main{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(340px,100%),1fr));gap:18px}
img{width:100%;display:block;aspect-ratio:16/9;object-fit:contain;background:#100e0c}
article{overflow-wrap:anywhere;font-size:13px}summary{cursor:pointer;color:#c6b9a6}
</style>
<h1>Survey and Design · Private capture search</h1>
<p><!--stats--></p>
<p>Open a thumbnail for the original. “Near” links use the recording clock and start two seconds early.
Check the footage, build and visible details before using a shot.</p>
<header><input type="search" placeholder="Search all words, a date or a tick" aria-label="Search captures">
<select aria-label="Source"><option value="">All sources</option><option>F8</option><option>Video</option></select>
<output aria-live="polite"></output><br>
<button>R02 45</button> <button>fork</button> <button>join pad</button> <button>midpoint</button>
<button>new legs</button> <button>bank diagram</button> <button>hold grade</button> <button>import</button>
</header><main><!--cards--></main>
<script>
const input=document.querySelector('input'), source=document.querySelector('select');
const cards=Array.from(document.querySelectorAll('article'), el=>[
  el,(el.querySelector('img').alt+' '+el.querySelector('details').lastChild.textContent).toLowerCase()
]);
function search(){
  const words=input.value.toLowerCase().trim().split(/\\s+/);
  let found=0;
  for(const [el,text] of cards){
    el.hidden=(source.value && source.value!==el.dataset.kind) || !words.every(word=>text.includes(word));
    if(!el.hidden)found++;
  }
  document.querySelector('output').textContent=' '+found+' matches';
}
input.oninput=source.onchange=search;
for(const button of document.querySelectorAll('button'))button.onclick=()=>{input.value=button.textContent;search()};
search();
</script></html>"""


if __name__ == "__main__":
    main()

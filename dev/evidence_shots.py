"""Local F8 contact sheets and candidate matches. No changes to the source or checklists.

Uses the Windows desktop imaging and OCR APIs through one PowerShell process.
If those APIs are unavailable the report still links to both original JPEGs.
"""
from __future__ import annotations

import base64
from dataclasses import dataclass, field
from datetime import datetime
from hashlib import sha256
from html import escape
import json
import os
from pathlib import Path
import re
import subprocess
import zipfile
import zlib


# Each row names a checklist target, related tests, desired scene and OCR cues.
# The first cue is required. Even a strong match needs visual approval.
_TARGETS = [
    ("1/7", "Hero overview / world overlay", "", "world", "survey|stakeout", "world|focus", "road|pad"),
    ("3", "Survey slip with CUT and no mismatch", "", "", "survey", "here", "cut"),
    ("12", "Map curve rings and labels", "", "map", "bend", "curves", "road"),
    ("13", "Import panel with dated files", "", "map", "import", "how to share", "all files|dtdesign|csv"),
    ("16", "Bank diagram and marked edges", "S7, BC", "map", "superelevation", "bank diagram", "left edge", "right edge"),
    ("17", "Selected bend slip", "S1/S8/S10", "", "bank", "bend", "cross", "outside"),
    ("18", "Baked road, stick pairs and grade grid", "S13/S14", "", "baked|baking", "pad", "sticks?", "grade"),
    ("20", "Two-column key card with current bindings", "", "", "num4|num9|numpad", "snap", "undo", "bake"),
    ("21", "Multiplayer group assignments", "", "", "group owners", "checking", "host"),
    ("25", "Banked bend with coloured cross-bars", "S2/S3, BC", "world", "bank", "high side|full bank", "level|outside"),
    ("26–30", "Machine on banked bend, hold grade and clean job area", "BC", "world",
     "following curves|follow curves|hold grade", "following curves", "on grade", "cross", "bank"),
    ("31", "Map overview with one hidden colour and edit off", "", "map", "show", "hidden", "ramp", "fit design"),
    ("32", "Map edit tools with an active selection", "", "map", "move all|add to", "ramp", "clear all", "selected"),
    ("33", "Cut/fill tint and side slopes", "PC1/PC2/PC3", "map", "cut / fill|cut fill", "shade", "c/f lines"),
    ("34", "Selected stick card with vehicle row", "VM6–VM8", "map", "to prev|to next", "vehicle", "ground"),
    ("35", "Machine cutting a sloped pad", "", "world", "pad", "cut", "blade|hold grade"),
    ("36", "Marked ramp range with both tags and grading prompt", "RR2", "map",
     r"from [a-z]\d+|ramp [a-z]\d+ to", r"to [a-z]\d+", "grades the sticks", "ramp"),
    ("37", "After ramp with matching grades on marked legs", "RR3", "world", "ramped", "changed"),
    ("38", "Same view before edge snap", "SE1/SE3/SE4", "", "possible snap before"),
    ("39", "Same view after edge snap", "SE1/SE3/SE4", "", "possible snap after|snapped"),
    ("40", "Banked bend with cut/fill across the road", "BC", "map",
     "superelevation|outside edge", "cut / fill|cut fill", "bank diagram"),
    ("41", "Pinned vehicle, turning circle and tight radius", "VM6–VM8", "map", "vehicle", "too tight", "pinned"),
    ("42", "Map grade bands and stick card warnings", "VM4", "map", "too steep|risky", "grades", "to next", "risky", "too steep"),
    ("43", "World leg labels in three grade bands", "VM4", "world", "too steep|risky", "risky", "too steep"),
    ("44", "Undo after CLEAR ALL, restored colours in legend", "U3", "map", "undone", r"\d{2,} stick", "back"),
    ("N1", "Curves inactive warning with reason", "", "", "not in effect", "curves"),
    ("N2", "Hillside cut with daylight line", "PC2", "world", "side slope|daylight", "cut"),
    ("LB1", "Volume slip with long rows", "LB1", "", "volumes|net", "cut", "fill", "pad"),
    ("LB2", "Stick labels with contours visible", "LB2", "map", "contours", "proposed", "stick"),
    ("PM", "Trimmed pad outline and proposed contours", "PM1/PM2/PM4", "map", "pad", "proposed", "max edge"),
]
# Older captures without a mod version can only be *suspected* of using an
# older toolbar. Missing text alone cannot identify a mod version.
_CHANGED = {"12", "13", "16", "20", "25", "26–30", "31", "32", "33", "34", "35",
            "36", "37", "38", "39", "40", "41", "42", "43", "44"}
_VIEWS = ("shot_ui.jpg", "shot.jpg")
_CROPS = ("hero.jpg", "social.jpg", "banner.jpg", "nexus.jpg")
_LAYERS = {"16": "bank_panel", "33": "tint", "41": "vehicle", "42": "grades",
           "LB2": "contours", "PM": "proposed"}
_MAX_BYTES = 24 * 1024 * 1024
_DOC = Path(__file__).with_name("SCREENSHOTS.md")


@dataclass
class Capture:
    path: Path
    folder: Path
    stamp: str
    build: str = ""
    version: str = ""
    text: str = ""
    scene: str = ""
    signature: str = ""
    camera: str = ""
    session: str = ""
    sticks: list = field(default_factory=list)
    views: list = field(default_factory=list)
    targets: list = field(default_factory=list)
    pair: str = ""
    duplicate: str = ""
    snapshot: dict = field(default_factory=dict)

    @property
    def key(self):
        return self.folder.name

    @property
    def label(self):
        return self.stamp or self.path.stem


def _member(archive, name, limit):
    if name not in archive.namelist() or archive.getinfo(name).file_size > limit:
        return b""
    return archive.read(name)


def _first(pattern, text):
    match = re.search(pattern, text, re.M)
    return match[1].strip() if match else ""


def _extract(path, root, snapshot):
    # Never use archive members as output paths. Copy only fixed filenames.
    key = path.stem
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,140}", key):
        key = sha256(str(path).encode()).hexdigest()[:24]
    folder = root / key
    with zipfile.ZipFile(path) as archive:
        state = _member(archive, "state.txt", 2 << 20).decode(errors="replace")
        log = _member(archive, "log.txt", 4 << 20).decode(errors="replace")
        runtime = _member(archive, "runtime.txt", 65536).decode(errors="replace")
        sticks = _member(archive, "sticks.toml", 1 << 20).decode(errors="replace")
        stamp = _first(r"^time (\S+)", runtime)
        if not stamp:
            match = re.search(r"(\d{8})-(\d{6})(?!\d)", path.stem)
            if match:
                stamp = datetime.strptime("".join(match.groups()), "%Y%m%d%H%M%S").isoformat()
        cap = Capture(path, folder, stamp, snapshot.get("game_build") or
                      _first(r"Dirt Town [\d.]+ \(([\da-f]+)\)", log), snapshot.get("mod_version", ""),
                      snapshot=snapshot)
        cap.camera = _first(r"^\[camera\]\s*([^\[]+)", state)
        cap.session = snapshot.get("session") or _first(r"^run log: (.+)", log)
        cap.sticks = re.findall(r"area = (\d+)\s+x = (\S+)\s+z = (\S+)\s+y = (\S+)", sticks)
        for name in _VIEWS:
            jpeg = _member(archive, name, _MAX_BYTES)
            if not jpeg.startswith(b"\xff\xd8"):
                continue
            folder.mkdir(parents=True, exist_ok=True)
            file = folder / name
            if not file.exists() or file.read_bytes() != jpeg:
                file.write_bytes(jpeg)
                for generated in ("visual.json", "thumb.jpg", "preview.jpg", *_CROPS):
                    (folder / generated).unlink(missing_ok=True)
            cap.views.append(name)
        return cap


# Keep OCR local. Paths are passed as JSON data, never interpolated into code.
_RENDER = r"""
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Runtime.WindowsRuntime
try {
$null=[Windows.Storage.StorageFile,Windows.Storage,ContentType=WindowsRuntime]
$null=[Windows.Storage.Streams.IRandomAccessStream,Windows.Storage.Streams,ContentType=WindowsRuntime]
$null=[Windows.Graphics.Imaging.BitmapDecoder,Windows.Graphics.Imaging,ContentType=WindowsRuntime]
$null=[Windows.Media.Ocr.OcrEngine,Windows.Foundation,ContentType=WindowsRuntime]
$null=[Windows.Media.Ocr.OcrResult,Windows.Foundation,ContentType=WindowsRuntime]
$null=[Windows.Graphics.Imaging.SoftwareBitmap,Windows.Graphics.Imaging,ContentType=WindowsRuntime]
$asTask=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'} | Select-Object -First 1
function Wait-Operation($op,[Type]$type) {
    $task=$asTask.MakeGenericMethod($type).Invoke($null,@($op))
    $task.GetAwaiter().GetResult()
}
$engine=[Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
} catch { $engine=$null }
function Read-ImageText($path) {
    $file=Wait-Operation ([Windows.Storage.StorageFile]::GetFileFromPathAsync($path)) ([Windows.Storage.StorageFile])
    $stream=Wait-Operation ($file.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
    try {
        $decoder=Wait-Operation ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
        $bitmap=Wait-Operation ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
        try {
            $ocr=Wait-Operation ($engine.RecognizeAsync($bitmap)) ([Windows.Media.Ocr.OcrResult])
            $ocr.Text
        } finally {$bitmap.Dispose()}
    } finally {$stream.Dispose()}
}

function Save-View($source,$name,$width,$height,$top) {
    $h=$source.Height-$top
    $ratio=[Math]::Min($source.Width/$width,$h/$height)
    $w=[int]($width*$ratio)
    $h=[int]($height*$ratio)
    $rect=[Drawing.Rectangle]::new([int](($source.Width-$w)/2),$top+[int](($source.Height-$top-$h)/2),$w,$h)
    $dest=[Drawing.Bitmap]::new($width,$height)
    $g=[Drawing.Graphics]::FromImage($dest)
    try {
        $g.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $g.DrawImage($source,[Drawing.Rectangle]::new(0,0,$width,$height),$rect,[Drawing.GraphicsUnit]::Pixel)
        $dest.Save($name,[Drawing.Imaging.ImageFormat]::Jpeg)
    } finally {$g.Dispose(); $dest.Dispose()}
}
$jobs=[Console]::In.ReadToEnd() | ConvertFrom-Json
foreach($job in $jobs) {
    $folder=$job.folder
    try {
        $path=[IO.Path]::GetFullPath((Join-Path $folder $job.view))
        $im=[Drawing.Image]::FromFile($path)
        try {
            $top=if ($job.view -eq 'shot_ui.jpg') {[int][Math]::Ceiling($im.Height*0.045)} else {0}
            if ($job.hero) {
                Save-View $im (Join-Path $folder 'hero.jpg') 1920 1080 $top
                Save-View $im (Join-Path $folder 'social.jpg') 1200 630 $top
                Save-View $im (Join-Path $folder 'banner.jpg') 1920 480 $top
                Save-View $im (Join-Path $folder 'nexus.jpg') 1300 372 $top
                continue
            }
            $w=[Math]::Min($im.Width,1920)
            $h=[Math]::Max(1,[int](($im.Height-$top)*$w/$im.Width))
            Save-View $im (Join-Path $folder 'preview.jpg') $w $h $top
            Save-View $im (Join-Path $folder 'thumb.jpg') 352 ([int](352*$h/$w)) $top
            $tiny=[Drawing.Bitmap]::new($im,9,8)
            try {
                $sig=foreach($y in 0..7) { foreach($x in 0..7) {
                    [int]($tiny.GetPixel($x,$y).GetBrightness() -gt $tiny.GetPixel(($x+1),$y).GetBrightness())
                }}
            } finally {$tiny.Dispose()}
        } finally {$im.Dispose()}
        $text=''
        $recognized=$false
        if ($engine) {try {$text=Read-ImageText $path; $recognized=$true} catch {}}
        @{signature=($sig -join '');text=$text;ocr=$recognized;view=$job.view} |
            ConvertTo-Json -Compress | Set-Content -LiteralPath (Join-Path $folder 'visual.json') -Encoding UTF8
    } catch {continue}
}
"""


def _render(jobs):
    if not jobs or os.name != "nt":
        return
    command = base64.b64encode(_RENDER.encode("utf-16le")).decode()
    try:
        subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-EncodedCommand", command],
                       input=json.dumps(jobs).encode("ascii"), capture_output=True, check=True,
                       timeout=60 + 3 * len(jobs), creationflags=subprocess.CREATE_NO_WINDOW)
    except (OSError, subprocess.SubprocessError):
        # Missing previews are explicitly indicated by the gallery.
        return


def _visuals(captures):
    pending = []
    for cap in captures:
        if not all((cap.folder / name).exists() for name in ("visual.json", "thumb.jpg", "preview.jpg")):
            pending.append(dict(folder=str(cap.folder), view=cap.views[0]))
    _render(pending)
    warnings = 0
    for cap in captures:
        try:
            data = json.loads((cap.folder / "visual.json").read_text("utf-8-sig"))
            cap.signature = data["signature"]
            cap.text = " ".join((data["text"] or "").lower().split())
            warnings += not data["ocr"]
        except (OSError, ValueError, KeyError, TypeError):
            warnings += 1
        cap.scene = _scene(cap)
    return warnings


def _scene(cap):
    if cap.snapshot.get("map_open") is True:
        return "map editing" if cap.snapshot.get("edit") else "map"
    if cap.snapshot.get("map_open") is False:
        return "vehicle" if re.search(r"blade|hold grade|dozer|grader|loader", cap.text) else "world"
    if re.search(r"move all|add to: as selected|drag to move", cap.text):
        return "map editing"
    if re.search(r"survey map|drag to pan|contours every|fit design|add to: as selected", cap.text):
        return "map"
    if re.search(r"group owners|settings|key bindings|numpad", cap.text):
        return "settings"
    if re.search(r"blade|hold grade|dozer|grader|loader", cap.text):
        return "vehicle"
    return "world" if cap.text else "unclassified"


def _group(captures):
    seen = []
    for i, cap in enumerate(captures):
        if re.fullmatch("[01]{64}", cap.signature):
            for old in reversed(seen):
                if old.scene == cap.scene and (int(old.signature, 2) ^ int(cap.signature, 2)).bit_count() <= 4:
                    cap.duplicate = old.key
                    break
            else:
                seen.append(cap)
        if not i or not cap.session or not cap.camera or not cap.sticks:
            continue
        prev = captures[i - 1]
        if prev.session != cap.session or prev.camera != cap.camera or len(prev.sticks) != len(cap.sticks) or prev.pair:
            continue
        changed = [(a, b) for a, b in zip(prev.sticks, cap.sticks) if a != b]
        if len(changed) == 1 and changed[0][0][0] == changed[0][1][0] and changed[0][0][1:3] != changed[0][1][1:3]:
            # Movement alone does not prove a successful snap.
            prev.pair, cap.pair = cap.key, prev.key
            prev.text += " possible snap before"
            cap.text += " possible snap after"


def _rank(target, captures):
    number, _, _, scene, *cues = target
    ranked = []
    for cap in captures:
        if scene == "map" and not cap.scene.startswith("map"):
            continue
        if scene == "world" and cap.scene not in ("vehicle", "world"):
            continue
        if (number == "31" and cap.snapshot.get("edit") is True or
                number == "32" and cap.snapshot.get("edit") is False):
            continue
        layer = _LAYERS.get(number)
        layers = cap.snapshot.get("layers")
        enabled = layers.get(layer) if layer and isinstance(layers, dict) else None
        if enabled is False:
            continue  # A visible toolbar button does not imply its layer was enabled.
        found = [re.search(r"\b(?:" + cue + r")\b", cap.text) for cue in cues]
        if not found[0] and enabled is not True:
            continue
        outdated = False
        if number in _CHANGED:
            version = re.match(r"(\d+)\.(\d+)\.(\d+)", str(cap.version))
            # The 0.8.2 merge was on 2026-12-14 at 19:12 local. Earlier
            # archives may still show 0.8.1. This is only a review flag.
            outdated = (tuple(map(int, version.groups())) < (0, 8, 2) if version else
                        bool(cap.stamp and cap.stamp < "2026-12-14T19:12" and
                             not re.search(r"\b(ramp|vehicle|grades)\b", cap.text)))
        matched = [m[0] for m in found if m]
        if enabled is True:
            matched.append(f"{layer} on (snapshot)")
        missing = ["multiple restored sticks" if number == "44" and c.startswith("\\d") else
                   c.replace("|", " or ") for c, m in zip(cues, found) if not m]
        status = "Check older UI" if outdated else "Partial" if missing or number in {"38", "39"} else "Strong"
        ranked.append((status, matched, missing, cap))
    ranked.sort(key=lambda row: (row[0] == "Strong", row[0] != "Check older UI",
                                 len(row[1]), row[3].stamp), reverse=True)
    picks = []
    for row in ranked:
        cap = row[3]
        if any((p[3].duplicate or p[3].key) == (cap.duplicate or cap.key) for p in picks):
            continue
        cap.targets.append(number)
        picks.append(row)
        if len(picks) == 3:
            break
    return picks

def _card(cap, note=""):
    link = "shots/" + cap.key + "/"
    img = ("thumb.jpg" if (cap.folder / "thumb.jpg").exists() else cap.views[0])
    links = [f'<a href="{link}{name}">{name}</a>' for name in
             [*cap.views, "preview.jpg", *_CROPS]
             if (cap.folder / name).exists()]
    if note:
        extra = note
        attr = ""
    else:
        extra = " · ".join(f'<a href="#target-{n}">#{n}</a>' for n in cap.targets)
        attr = f' id="shot-{cap.key}"'
        if cap.duplicate:
            extra += f' · <a href="#shot-{cap.duplicate}">Similar frame</a>'
        if cap.pair:
            extra += f' · <a href="#shot-{cap.pair}">Possible pair</a>'
        if cap.text:
            extra += f"<details><summary>OCR cues</summary>{escape(cap.text)}</details>"
    return (f'<div class="scard"{attr}><a href="{link}{cap.views[0]}">'
            f'<img loading="lazy" src="{link}{img}" alt="{escape(cap.label)}"></a>'
            f'<a href="#shot-{cap.key}">{escape(cap.label)}</a> · {cap.scene} · '
            f'{len(cap.sticks)} sticks<br>Game {escape(str(cap.build or "?"))} · '
            f'Mod {escape(str(cap.version or "?"))} {escape(str(cap.snapshot.get("commit") or "")[:10])}<br>'
            f'<a href="{escape(cap.path.as_uri())}">Archive</a> · {" · ".join(links)}<br>{extra}</div>')


def generate(dumps: list[Path], out: Path, *, snapshots: dict[str, dict] | None = None,
             observations: dict[str, str] | None = None) -> str:
    """Build a local gallery fragment with output paths relative to out."""
    root = Path(out).resolve() / "shots"
    captures, skipped = [], []
    for path in dict.fromkeys(Path(d).resolve() for d in dumps):
        try:
            cap = _extract(path, root, (snapshots or {}).get(path.stem) or {})
            if cap.views:
                captures.append(cap)
                continue
        except (zipfile.BadZipFile, OSError, ValueError, RuntimeError, EOFError, zlib.error):
            pass
        skipped.append(escape(path.name))
    captures.sort(key=lambda c: c.label)
    warnings = _visuals(captures)
    if observations is not None:
        observations.update({c.path.stem: c.text for c in captures})
    _group(captures)
    rows = [(t, _rank(t, captures)) for t in _TARGETS]
    heroes = [row[3] for t, picks in rows if t[0] == "26–30" for row in picks]
    _render([dict(folder=str(c.folder), view=c.views[0], hero=True) for c in heroes
             if not all((c.folder / name).exists() for name in _CROPS)])
    html = ['<style>.sgrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(265px,100%),1fr));'
            'gap:1rem}.scard{font-size:.88rem;overflow-wrap:anywhere;max-width:400px}'
            '.scard img{width:100%;display:block}.scard:target{outline:2px solid orange}</style>',
            '<h2 id="shot-targets">Screenshot candidates</h2>',
            f'<p>{len(captures)} captures · <a href="#shot-sheet">Contact sheet</a> · '
            f'<a href="{escape(_DOC.as_uri())}">Shot instructions</a>. '
            'Review the framing and build before use. OCR matches cannot pass a test. '
            'Previews omit the top 4.5% of the UI view. Hero crops are starting points only.</p>']
    if warnings:
        html.append(f"<p>OCR unavailable for {warnings} captures. Review the originals manually.</p>")
    if skipped:
        html.append("<p>Unreadable or missing screenshots: " + ", ".join(skipped) + "</p>")
    gaps = ["#22–24 Civil 3D screenshots require desktop captures"]
    for (number, title, tests, *_), picks in rows:
        if not picks:
            gaps.append(f"#{number} {title} {tests}")
            continue
        suffix = " · " + tests if tests else ""
        html.append(f'<h3 id="target-{number}">#{number} {title}{suffix}</h3><div class="sgrid">')
        for status, found, missing, cap in picks:
            details = status + " · " + ", ".join(dict.fromkeys(found))
            if missing:
                details += " · Check " + ", ".join(missing)
            html.append(_card(cap, escape(details)))
        html.append("</div>")
    html.append("<h3>No match found</h3><ul>" + "".join(f"<li>{s}</li>" for s in gaps) +
                '</ul><h2 id="shot-sheet">Contact sheet</h2>')
    for scene in sorted({c.scene for c in captures}):
        html.append(f'<h3>{scene.title()}</h3><div class="sgrid">')
        html.extend(_card(c) for c in reversed(captures) if c.scene == scene)
        html.append("</div>")
    return "\n".join(html)

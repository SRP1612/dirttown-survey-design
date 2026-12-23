"""Local Bandicam timing and the interactive section of a private evidence report."""
from datetime import datetime, timedelta
from html import escape
import re


def box(f, kind, end):
    """Find one ISO BMFF box, seeking over media data without loading it."""
    while f.tell() + 8 <= end:
        start = f.tell()
        size = int.from_bytes(f.read(4), "big")
        tag = f.read(4)
        if size == 1:
            size = int.from_bytes(f.read(8), "big")
        elif not size:
            size = end - start
        if not f.tell() <= start + size <= end:
            break
        if tag == kind:
            return start + size
        f.seek(start + size)
    raise ValueError("missing or unfinished MP4 box")


def duration(path):
    with path.open("rb") as f:
        end = box(f, b"moov", path.stat().st_size)
        end = box(f, b"mvhd", end)
        version = f.read(4)[:1]
        if version not in (b"\0", b"\1"):
            raise ValueError("unknown movie header version")
        width = 8 if version == b"\1" else 4
        f.seek(2 * width, 1)
        if f.tell() + 4 + width > end:
            raise ValueError("short movie header")
        scale = int.from_bytes(f.read(4), "big")
        ticks = int.from_bytes(f.read(width), "big")
        if not scale or not ticks or ticks == (1 << (8 * width)) - 1:
            raise ValueError("unknown movie duration")
        return ticks / scale


def clips(folder, first, last, shift=0):
    if not folder or not folder.is_dir():
        return
    for path in sorted(folder.glob("*.mp4")):
        match = re.fullmatch(r"(?:dirttown|bandicam) (.+)\.mp4", path.name, re.I)
        if not match:
            continue
        try:
            start = datetime.strptime(match[1], "%Y-%m-%d %H-%M-%S-%f") + timedelta(seconds=shift)
            if start > last:
                continue
            end = start + timedelta(seconds=duration(path))
            if end > first:
                yield start, end, path
        except (ValueError, OSError, OverflowError):
            continue  # Unfinished, inaccessible or unrelated file.


def video_links(stamp, videos):
    links = []
    for start, end, path in videos:
        if start <= stamp < end:
            sec = (stamp - start).total_seconds()
            url = escape(path.resolve().as_uri())
            links.append(f'<a class="seek" href="{url}#t={sec:.3f}" data-sec="{sec:.3f}">'
                         f'{escape(path.stem)} +{int(sec // 60)}m {sec % 60:06.3f}s</a>')
    return " ? ".join(links)


def label(row):
    kind = row["event"]
    if kind == "debug_loader":
        return (f'Lift input {row.get("lift_input", "?")} · tilt input {row.get("tilt_input", "?")} · '
                f'arm {row.get("lift_deg", "?")}° · tilt {row.get("tilt_deg", "?")}° · '
                f'edge {row.get("edge_y_m", "?")} m · Hold {row.get("native_hold", "?")} · '
                f'engaged {row.get("hold_engaged", "?")}')
    if kind == "debug_state":
        return (f'{"Map" if row.get("map") else "World"} ? tool {row.get("tool")} ? '
                f'selected {row.get("area")}/{row.get("id")} ? {row.get("menu", "")}')
    if kind == "debug_save":
        return "Saved" if row.get("success") else "Save failed"
    if kind == "debug_click":
        return f'{row.get("hover", "")} ? button {row.get("button")} {"down" if row.get("down") else "up"}'
    if kind == "hitch":
        return f'{row.get("frame_ms")} ms'
    return str(row.get("action") or row.get("reason") or row.get("machine") or "")


def history_table(row, videos):
    """Map pre-trigger samples onto the journal's local clock, even on another PC."""
    base = row.get("unix_ms")
    history = row.get("history")
    if type(base) is not int or not isinstance(history, list):
        return ""
    entries = []
    for sample in history:
        if not isinstance(sample, dict) or type(sample.get("sample_ms")) is not int:
            continue
        delta = sample["sample_ms"] - base
        if not -31000 <= delta <= 0:
            continue
        stamp = row["_time"] + timedelta(milliseconds=delta)
        edge = sample.get("edge") or {}
        state = sample.get("state") or {}
        cursor = sample.get("cursor") or {}
        if not all(isinstance(d, dict) for d in [edge, state, cursor]):
            continue
        def metres(key):
            value = edge.get(key)
            return f"{value:.3f}" if isinstance(value, (int, float)) else ""
        text = sample.get("machine") or cursor.get("hover") or state.get("menu") or ""
        entries.append(f'<tr><td>{delta / 1000:+.3f}</td><td>{escape(str(text))}</td>'
                       f'<td>{metres("centre_error_m")}</td><td>{metres("minus_error_m")}</td>'
                       f'<td>{metres("plus_error_m")}</td><td>{video_links(stamp, videos)}</td></tr>')
    if not entries:
        return ""
    return (f'<details><summary>Review {len(entries)} preceding samples</summary><div class="wide"><table>'
            '<thead><tr><th>Seconds</th><th>Machine or control</th><th>Centre (m)</th>'
            '<th>? tip (m)</th><th>+ tip (m)</th><th>Bandicam</th></tr></thead><tbody>'
            + "".join(entries) + '</tbody></table></div></details>')


def timeline(rows, folder, shift):
    if not rows:
        return ""
    videos = list(clips(folder, min(r["_time"] for r in rows), max(r["_time"] for r in rows), shift))
    markers = {"debug_bookmark", "debug_alert", "debug_limit"}
    result = ['<h2 id="timeline">Recorder timeline</h2>',
              '<p>Filter the journal by event, action or recorded value. Open an entry to see its details. '
              'Bookmarks and alerts include up to 30 seconds of history. Follow-up samples appear below them.</p>']
    if any(r["event"] == "debug_limit" for r in rows):
        result.append('<p class="blocked">Debug storage limit reached. Later debug events are missing.</p>')
    if videos:
        result.append(f'<p>Estimated Bandicam offsets from local clip names and playback duration. '
                      f'Applied start correction {shift:+g} s. Check alignment after pauses.</p>'
                      '<video id="clip" hidden controls preload="none" style="width:100%;max-height:50vh"></video>')
    else:
        result.append("<p>No matching complete Bandicam clips found. Journal times are local.</p>")
    result.append('<label>Search <input id="query" type="search"></label> '
                  '<label><input type="checkbox" id="markers"> Bookmarks and alerts only</label> '
                  '<output id="total"></output><div id="entries">')
    for row in rows:
        kind = row["event"]
        badge = "badge review" if kind == "debug_bookmark" else "badge blocked" if kind in markers else ""
        result.append(f'<div data-seq="{row["seq"]}" data-mark="{int(kind in markers)}">'
                      f'<a href="#event-{row["seq"]}">#{row["seq"]} {escape(row["timestamp"][11:])}</a> '
                      f'<b class="{badge}">{escape(kind)}</b> {escape(label(row))} '
                      f'{video_links(row["_time"], videos)}{history_table(row, videos)}</div>')
    result.append("""</div>
<style>#entries{max-height:55vh;overflow:auto;margin:12px 0}#entries>div{border-bottom:1px solid #ddd;padding:5px}
#entries a.seek{font-size:13px}details{scroll-margin-top:70px}</style>
<script>
const byId = id => document.getElementById(id);
const entries = Array.from(byId('entries').children);
const detailsFor = e => byId('event-' + e.dataset.seq);
function filter() {
    const q = byId('query').value.toLowerCase();
    let count = 0;
    for (const e of entries) {
        e.hidden = (byId('markers').checked && e.dataset.mark === '0') ||
            (q && !e.textContent.toLowerCase().includes(q) && !detailsFor(e).textContent.toLowerCase().includes(q));
        if (!e.hidden) count++;
    }
    byId('total').textContent = count + ' entries';
}
byId('query').oninput = byId('markers').onchange = filter;
document.addEventListener('DOMContentLoaded', filter);
byId('entries').onclick = event => {
    const a = event.target.closest('a');
    if (!a) return;
    if (!a.classList.contains('seek')) {
        detailsFor(a.parentElement).open = true;
        return;
    }
    if (event.ctrlKey || event.shiftKey || event.metaKey) return;
    event.preventDefault();
    const player = byId('clip');
    const url = a.href.split('#')[0];
    player.hidden = false;
    if (player.src !== url) player.src = url;
    player.currentTime = Number(a.dataset.sec);
    player.scrollIntoView({block:'nearest'});
};
</script>""")
    return "\n".join(result)

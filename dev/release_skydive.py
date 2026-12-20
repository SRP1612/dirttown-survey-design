"""Small, self-contained Skydive messages for the offline release packet."""
from html import escape
from pathlib import Path
import re

# Reserve space for the counter, heading, continuation cue and capture instructions.
BODY_LIMIT = 625
CAPTURE = "Capture before/control/result. F8 >5 s apart. Log IDs, results, times, clips and blockers. Wait."
TEMPLATE = Path(__file__).with_name("skydive_copier.html")


def units(text):
    """Count the same UTF-16 units as the browser, including supplementary characters."""
    return len(text.encode("utf-16-le")) // 2


def blocks(text, limit):
    """Split a long finding without losing its evidence or cutting a Unicode character."""
    while len(text) > limit or units(text) > limit:
        end = limit
        while units(text[:end]) > limit:
            end -= 1
        # Keep a sentence intact when practical. A long URL may have no spaces.
        split = max(text.rfind(sep, 0, end) for sep in ("\n", ". "))
        if split < end // 2:
            split = text.rfind(" ", 0, end)
        end = split + 1 if split > 0 else end
        yield text[:end]
        text = text[end:]
    yield text


def grouped(rows):
    """Keep nearby related checks together. Retain each complete ID in the message."""
    def assignment(batch):
        first, last = (row.partition(" — ")[0] for row in (batch[0], batch[-1]))
        title = first if first == last else f"{first} to {last}"
        if len(title) > 24:
            title = f"{first} (+{len(batch) - 1})" if len(batch) > 1 else first
        return title, "\n".join(batch), CAPTURE

    group, batch = "", []
    for row in rows:
        key = row.partition(" — ")[0]
        prefix = key.rpartition("-")[0] or key
        if re.fullmatch(r"[A-EV]\d+", key):
            prefix = key[0]
        if batch and (prefix != group or units("\n".join(batch + [row])) > BODY_LIMIT):
            yield assignment(batch)
            batch = []
        group = prefix
        batch.append(row)
    if batch:
        yield assignment(batch)


def tour_rows(playbook):
    """Reuse the same takes and rotations as the full written playbook."""
    route = playbook.partition("## Capture route")[2].partition("## Wrap and review")[0]
    for key, action in re.findall(r"^- \[ \] \*\*([A-E]\d+) (.+)$", route, re.M):
        yield f"{key} — " + action.replace("**", "")
    for key, action, shot in re.findall(r"^\| (V\d+) \| (.+?) \| (.+?) \|$", route, re.M):
        yield f"{key} — {action} Capture {shot}."


def messages(target, goal, cases, *, tour="", launch=False):
    if not cases:
        yield "Player checks only", (f"{target}\nNo Skydive checks assigned. Do not send input. "
                                     "Use manual-tests.md for player checks.")
        return

    yield "Setup", f"""{target}
Verify build, log local edits. Confirm one controller, disposable solo site AND project (auto-writes). Operate directly on foot or in map. Edit only new or approved demo work. No vehicles, multiplayer, imports, saves, settings, installs or publishing. Stop on takeover, lost focus, unexpected changes or foreign drafts. Inspect before retrying. Report session, site alias, resolution, loader and recording start. Wait."""
    yield "Input and recording", f"""{goal}
On foot in daylight, wait for ground capture. Check Num Lock and displayed bindings. Open the map (Ctrl+M), check KEYS and VIEW zoom and pan. Restore framing. Verify a saved F8 still or confirmed video before edits. Stop if neither works. For clean 5-10 s clips hold each end 2 s, cursor clear. F8 gives stills only. Preserve failures before recovery. Skip blocked checks. Report readiness and wait."""

    yield from grouped(cases)
    if tour:
        yield "Capture route", ("Use the following tour only on approved demo designs. Reuse verified shots. "
                                "Skip legacy tools outside their approved game-stakes fixture. "
                                "Complete A through E where available. Choose only three unused variations "
                                "across all V messages. Record skipped IDs and reasons. Wait.")
        yield from grouped(tour_rows(tour))

    media = (" Flag guide and showcase stills, GIF ranges, labels, captions, changed controls and migration gaps."
             if launch else "")
    yield "Final report", (
        "Finish or cancel your own draft, restore temporary visibility and leave the map in VIEW. "
        "Record final selection, counts and remaining changes. Return build, session and input limits. "
        "For each ID give setup, input, expected vs actual, PASS/FAIL/PARTIAL/BLOCKED, local F8 name/time "
        "and video offsets. Distinguish saved proof from toasts. Separate exploratory findings from regression. "
        "Include severity, frequency, repro steps, adjacent checks and missing takes." + media +
        " Keep evidence private. Never mark unseen results passed or sign off a release.")


def numbered(sections):
    parts = []
    for title, body, *suffix in sections:
        # Account for long IDs and the continuation notice even on a split finding.
        title = title[:24]
        cue = "\n" + suffix[0] if suffix else ""
        chunks = list(blocks(body, 746 - units(title) - units(cue)))
        for i, chunk in enumerate(chunks, 1):
            label = title
            if len(chunks) > 1:
                label += f" ({i}/{len(chunks)})"
            if i < len(chunks):
                label += " Read only. Wait for more."
            else:
                chunk = chunk.strip() + cue
            parts.append(f"{label}\n{chunk.strip()}")
    result = [f"{i:02}/{len(parts):02} {part}" for i, part in enumerate(parts, 1)]
    if any(units(part) >= 800 for part in result):
        raise ValueError("Skydive message exceeds the 799-character limit")
    return result


def write(folder, sections):
    """Render every format from the same numbered messages, including custom passes."""
    parts = numbered(sections)
    folder.mkdir(parents=True, exist_ok=True)
    choices, bodies = [], []
    index = ["# Skydive | Short prompts", "",
             "[Open the offline copier](copy-prompt.html) or copy one block below at a time.",
             "Start at 01. Stay in the same chat and wait for each result. Captures are included.", ""]
    for i, part in enumerate(parts, 1):
        name = f"{i:02}.txt"
        (folder / name).write_text(part, encoding="utf-8", newline="\n")
        title = part.splitlines()[0]
        choices.append(f"<option>{escape(title)}</option>")
        bodies.append(f"<textarea readonly hidden>{escape(part)}</textarea>")
        fence = "```"
        while fence in part:
            fence += "`"
        index.extend([f"## [{title}]({name})", "", fence + "text", part, fence, ""])
    (folder / "START.md").write_text("\n".join(index), encoding="utf-8")
    html = TEMPLATE.read_text(encoding="utf-8").replace("<!-- choices -->", "\n".join(choices))
    html = html.replace("<!-- messages -->", "\n".join(bodies))
    (folder / "copy-prompt.html").write_text(html, encoding="utf-8")
    # A filtered rerun can have fewer messages. Remove only stale numbered outputs.
    for path in folder.glob("*.txt"):
        if re.fullmatch(r"\d{2,}", path.stem) and int(path.stem) > len(parts):
            if path.read_bytes().startswith((path.stem + "/").encode()):
                path.unlink()

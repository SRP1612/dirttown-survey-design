"""Build the upload bundle for a Gemini app packet.

Usage:  python -I dev/gemini_app/pack.py <packet-id>

Reads dev/gemini_app/<packet-id>.md, takes the globs from its ```files block
(relative to the repo root) and writes dev/gemini_app/<packet-id>.bundle.txt (or .bundle-<k>-of-<n>.txt parts of at most
PART_BYTES each, because the Gemini app truncates large attachments):
one UTF-8 text file: the packet's prompt (everything under its "## Prompt" heading)
first, then a header (commit, date, file list) and every file with line numbers,
so Gemini's answers can cite path:line that match our tree. An optional ```diff block
(first line a base revision, then pathspecs) appends `git diff <base>..HEAD`. Attach the bundle (all parts, in one
message) and type "Follow the instructions at the top of the attached file."
Bundles are gitignored; rebuild before each send.
"""
import glob
import os
import re
import subprocess
import sys
from datetime import datetime

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LIMIT_BYTES = 3_000_000  # ~750k tokens; Gemini app handles ~1M, leave room for the prompt
# The Gemini app cut a 1.5 MB attachment at ~393 KB (2026-12-15), so bundles go up in parts of at most this size;
# attach all parts in one message.
PART_BYTES = 300_000


def files_block(text):
    m = re.search(r"```files\s*\n(.*?)```", text, re.S)
    if not m:
        sys.exit("packet has no ```files block")
    return [ln.strip() for ln in m.group(1).splitlines() if ln.strip() and not ln.strip().startswith("#")]


def diff_block(text):
    """Optional ```diff block: first line a base revision, then pathspecs. Returns (base, paths) or None."""
    m = re.search(r"```diff\s*\n(.*?)```", text, re.S)
    if not m:
        return None
    lines = [ln.strip() for ln in m.group(1).splitlines() if ln.strip() and not ln.strip().startswith("#")]
    if not lines:
        return None
    return lines[0], lines[1:]


def prompt_text(text):
    m = re.search(r"^## Prompt[^\n]*\n(.*)", text, re.S | re.M)
    if not m:
        sys.exit("packet has no '## Prompt' section")
    return m.group(1).strip()


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    pid = sys.argv[1].removesuffix(".md")
    packet = os.path.join(HERE, pid + ".md")
    with open(packet, encoding="utf-8") as f:
        text = f.read()
    globs = files_block(text)
    prompt = prompt_text(text)

    paths = []
    for g in globs:
        hits = sorted(glob.glob(os.path.join(ROOT, g), recursive=True))
        if not hits:
            print(f"warning: no match for {g}")
        for h in hits:
            rel = os.path.relpath(h, ROOT).replace("\\", "/")
            if os.path.isfile(h) and rel not in paths:
                paths.append(rel)

    try:
        commit = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"],
                                capture_output=True, text=True, check=True).stdout.strip()
        dirty = subprocess.run(["git", "-C", ROOT, "status", "--porcelain", "--"] + paths,
                               capture_output=True, text=True).stdout.strip()
        if dirty:
            commit += " (+ uncommitted changes in these files)"
    except Exception:
        commit = "unknown"

    head = [f"BUNDLE for packet {pid}", f"repo: survey_design   commit: {commit}",
            f"built: {datetime.now():%Y-%m-%d %H:%M}", f"files ({len(paths)}):"]
    head += [f"  {p}" for p in paths]
    head.append("Each file starts with '===== FILE: <path> =====' and every line is prefixed '<line>| '.")
    head.append("Cite locations as path:line using these numbers.")

    # sections: (title, lines). The diff (if any) goes first, so it survives even if a part is lost.
    sections = []
    diff = diff_block(text)
    if diff:
        base, specs = diff
        try:
            d = subprocess.run(["git", "-C", ROOT, "diff", f"{base}..HEAD", "--"] + specs,
                               capture_output=True, text=True, encoding="utf-8", errors="replace",
                               check=True).stdout
        except Exception as e:
            sys.exit(f"git diff {base}..HEAD failed: {e}")
        sections.append(("diff", [f"===== DIFF: git diff {base}..HEAD -- {' '.join(specs)} =====",
                                  "(The diff's own @@ line numbers are not the bundle's; cite the FILE sections.)"]
                         + d.splitlines() + ["===== END OF DIFF =====", ""]))
    for p in paths:
        with open(os.path.join(ROOT, p), encoding="utf-8", errors="replace") as f:
            lines = f.read().splitlines()
        sections.append((p, [f"===== FILE: {p} ====="] + [f"{i}| {ln}" for i, ln in enumerate(lines, 1)] + [""]))

    # pack sections into parts of at most PART_BYTES; a section too big for one part is cut between lines
    parts, cur, cur_size = [], [], 0
    def size_of(ln):
        return len(ln.encode("utf-8")) + 1
    for title, lines in sections:
        for k, ln in enumerate(lines):
            if cur and cur_size + size_of(ln) > PART_BYTES:
                parts.append(cur)
                cur, cur_size = [], 0
                if k > 0:
                    cont = f"===== FILE: {title} (continued; line numbers carry on) =====" if title != "diff" \
                        else "===== DIFF (continued) ====="
                    cur.append(cont); cur_size += size_of(cont)
            cur.append(ln); cur_size += size_of(ln)
    if cur:
        parts.append(cur)

    n = len(parts)
    for old in glob.glob(os.path.join(HERE, pid + ".bundle*.txt")):
        os.remove(old)
    total = 0
    for k, body in enumerate(parts, 1):
        if k == 1:
            top = ["===== INSTRUCTIONS (read these first; the source files follow) ====="]
            if n > 1:
                top.append(f"This bundle comes in {n} files: {pid}.bundle-1-of-{n}.txt to {pid}.bundle-{n}-of-{n}.txt. "
                           f"Read all {n} before answering. If any is missing or cut short, say which and stop.")
            top += [prompt, "", "===== END OF INSTRUCTIONS =====", ""] + head + [""]
        else:
            top = [f"PART {k} of {n} of bundle {pid} (commit {commit}). Continuation only: the instructions are "
                   f"at the top of part 1.", ""]
        tail = ["", f"===== END OF PART {k} of {n} ====="] if n > 1 else []
        data = "\n".join(top + body + tail)
        name = f"{pid}.bundle.txt" if n == 1 else f"{pid}.bundle-{k}-of-{n}.txt"
        with open(os.path.join(HERE, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(data)
        size = len(data.encode("utf-8"))
        total += size
        print(f"wrote dev/gemini_app/{name}: {size/1e3:.0f} KB")
    print(f"{len(paths)} files, {total/1e6:.2f} MB in {n} part(s) (~{total//4000}k tokens)")
    if total > LIMIT_BYTES:
        print("WARNING: bundle is over the ~3 MB budget; narrow the ```files globs")

if __name__ == "__main__":
    main()

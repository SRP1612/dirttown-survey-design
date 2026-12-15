"""Build the upload bundle for a Gemini app packet.

Usage:  python -I dev/gemini_app/pack.py <packet-id>

Reads dev/gemini_app/<packet-id>.md, takes the globs from its ```files block
(relative to the repo root) and writes dev/gemini_app/<packet-id>.bundle.txt:
one UTF-8 text file: the packet's prompt (everything under its "## Prompt" heading)
first, then a header (commit, date, file list) and every file with line numbers,
so Gemini's answers can cite path:line that match our tree. An optional ```diff block
(first line a base revision, then pathspecs) appends `git diff <base>..HEAD`. Attach the bundle and
type "Follow the instructions at the top of the attached file."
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

    out = ["===== INSTRUCTIONS (read these first; the source files follow) =====", prompt, "",
           "===== END OF INSTRUCTIONS =====", "",
           f"BUNDLE for packet {pid}", f"repo: survey_design   commit: {commit}",
           f"built: {datetime.now():%Y-%m-%d %H:%M}", f"files ({len(paths)}):"]
    out += [f"  {p}" for p in paths]
    out.append("Each file below starts with '===== FILE: <path> =====' and every line is prefixed '<line>| '.")
    out.append("Cite locations as path:line using these numbers.\n")
    for p in paths:
        with open(os.path.join(ROOT, p), encoding="utf-8", errors="replace") as f:
            lines = f.read().splitlines()
        out.append(f"===== FILE: {p} =====")
        out += [f"{i}| {ln}" for i, ln in enumerate(lines, 1)]
        out.append("")

    diff = diff_block(text)
    if diff:
        base, specs = diff
        try:
            d = subprocess.run(["git", "-C", ROOT, "diff", f"{base}..HEAD", "--"] + specs,
                               capture_output=True, text=True, encoding="utf-8", errors="replace",
                               check=True).stdout
        except Exception as e:
            sys.exit(f"git diff {base}..HEAD failed: {e}")
        out.append(f"===== DIFF: git diff {base}..HEAD -- {' '.join(specs)} =====")
        out.append("(The diff's own @@ line numbers are not the bundle's; cite the FILE sections above.)")
        out += d.splitlines()
        out.append("===== END OF DIFF =====")

    data = "\n".join(out)
    dest = os.path.join(HERE, pid + ".bundle.txt")
    with open(dest, "w", encoding="utf-8", newline="\n") as f:
        f.write(data)
    size = len(data.encode("utf-8"))
    print(f"wrote {os.path.relpath(dest, ROOT)}: {len(paths)} files, {size/1e6:.2f} MB (~{size//4000}k tokens)")
    if size > LIMIT_BYTES:
        print("WARNING: bundle is over the ~3 MB budget; narrow the ```files globs")


if __name__ == "__main__":
    main()

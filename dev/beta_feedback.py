"""Local index for optional volunteer uploads. Never extract, upload or alter submissions."""
from collections import Counter
import json
from pathlib import Path
import re
from zipfile import BadZipFile, ZipFile
import zlib

INBOX = Path.home() / "Dropbox/File requests/Survey and Design - Beta Evidence"
REVISION = re.compile(r"B[0-9]{3,}(?:\.[1-9][0-9]*)?-[0-9a-f]{8}-[0-9a-f]{12}")
EXCERPT = re.compile(r"^S&D F8 excerpt \| (Standalone|Complete|Plugin) \| revision (\S+) \| host ", re.M)
LIMIT = 65536


def identify(path):
    """Use only the support header or first journal event. Clips require human review."""
    ext = path.suffix.lower()
    if ext == ".zip":
        if path.stat().st_size > 64 * 1024**2:
            return None, "large ZIP"
        with ZipFile(path) as z:
            members = [m for m in z.infolist() if m.filename == "survey_design.log"]
            if len(members) == 1 and members[0].file_size <= LIMIT:
                with z.open(members[0]) as log:
                    header = log.read(LIMIT).decode("utf-8", "replace")
                matches = EXCERPT.findall(header)
                if len(matches) == 1:
                    return matches[0][1], "F8 " + matches[0][0]
        return None, "ZIP"
    if ext == ".jsonl":
        with path.open("rb") as stream:
            row = json.loads(stream.readline(LIMIT))
        if isinstance(row, dict) and isinstance(row.get("commit"), str):
            return row["commit"], "journal"
        return None, "journal"
    if ext in (".mp4", ".mkv", ".webm", ".avi", ".mov"):
        return None, "video"
    return None, "other"


def index(root, inbox=INBOX):
    if not inbox.is_dir():
        raise ValueError(f"Beta Evidence folder unavailable: {inbox}")
    known = {}
    for manifest in root.glob("B*/manifest.json"):
        data = json.loads(manifest.read_text("utf-8"))
        if data["beta"] == manifest.parent.name and REVISION.fullmatch(data["revision"]):
            known[data["revision"]] = data["beta"]
    rows = []
    for path in sorted(inbox.iterdir()):
        if not path.is_file() or path.is_symlink() or path.name.startswith((".", "~")):
            continue
        try:
            revision, kind = identify(path)
        except (BadZipFile, ValueError, OSError, RuntimeError, EOFError, RecursionError, zlib.error):
            revision, kind = None, "unreadable or incomplete"
        rows.append(dict(file=path.name, kind=kind, build_hint=known.get(revision)))
    # Local paths and filenames can identify players. Keep these out of the printout.
    dest = root / "inbox.json"
    dest.write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
    print(f"{len(rows)} private files. Index written to {dest}")
    for key, count in sorted(Counter(row["build_hint"] or "Needs review" for row in rows).items()):
        print(key, count)
    return rows

"""Local index for optional volunteer uploads. Never extract, upload or alter submissions."""
from collections import Counter
from io import BytesIO
import json
from pathlib import Path
import re
from zipfile import BadZipFile, ZipFile
import zlib

INBOX = Path.home() / "Dropbox/File requests/Survey and Design - Beta Evidence"
REPORTS = Path.home() / "Dropbox/sd-bug-reports"
REVISION = re.compile(r"B[0-9]{3,}(?:\.[1-9][0-9]*)?-[0-9a-f]{8}-[0-9a-f]{12}")
EXCERPT = re.compile(r"^S&D F8 excerpt \| (Standalone|Complete|Plugin) \| revision (\S+) \| host ", re.M)
LIMIT = 65536
ARCHIVE_LIMIT = 64 * 1024**2
ROW_LIMIT = 1024**2


def excerpt(z):
    logs = [m for m in z.infolist() if m.filename == "survey_design.log"]
    if len(logs) != 1 or logs[0].file_size > LIMIT:
        return ""
    with z.open(logs[0]) as log:
        return log.read(LIMIT).decode("utf-8", "replace").replace("\r", "")


def journal_matches(z, member, request, revision):
    if member.file_size > ARCHIVE_LIMIT:
        return False
    with z.open(member) as stream:
        first = json.loads(stream.readline(LIMIT))
        if (not isinstance(first, dict) or first.get("event") != "debug_start" or
                first.get("commit") != revision or not first.get("session")):
            return False
        matches = 0
        while line := stream.readline(ROW_LIMIT + 1):
            if len(line) > ROW_LIMIT:
                return False
            if b"debug_bookmark" not in line:
                continue
            row = json.loads(line)
            if (isinstance(row, dict) and row.get("event") == "debug_bookmark" and
                    row.get("reason") == "external" and row.get("request_id") == request and
                    row.get("session") == first["session"] and row.get("commit") == revision):
                matches += 1
        return matches == 1


def identify_report(z):
    """A later manual dump may be included even when the helper was blocked."""
    reports = [m for m in z.infolist() if m.filename == "report.json"]
    journals = [m for m in z.infolist() if m.filename.lower().endswith(".jsonl")]
    dumps = [m for m in z.infolist() if m.filename.lower().endswith(".zip")]
    review = (None, "report: supplemental F8" if dumps else "report: unconfirmed")
    if len(reports) != 1 or reports[0].file_size > LIMIT or len(journals) != 1:
        return review
    with z.open(reports[0]) as stream:
        report = json.loads(stream.read(LIMIT))
    if not isinstance(report, dict):
        return review
    status, result = report.get("status"), report.get("result")
    if not isinstance(status, dict) or not isinstance(result, dict):
        return review
    request, revision = status.get("request_id"), status.get("revision")
    if (status.get("schema") != 1 or result.get("schema") != 1 or
            not isinstance(request, str) or not request or result.get("request_id") != request or
            not isinstance(revision, str) or not REVISION.fullmatch(revision) or
            not journal_matches(z, journals[0], request, revision)):
        return review
    if not dumps:
        return revision, "report: journal only"
    suffix = result.get("zip_suffix")
    if (result.get("dump") != "complete" or len(dumps) != 1 or dumps[0].file_size > ARCHIVE_LIMIT or
            not isinstance(suffix, str) or not suffix or not dumps[0].filename.endswith(suffix)):
        return review
    with z.open(dumps[0]) as stream, ZipFile(BytesIO(stream.read(ARCHIVE_LIMIT))) as nested:
        log = excerpt(nested)
    edition = status.get("edition")
    if (EXCERPT.findall(log) != [(edition, revision)] or
            re.findall(r"^External bookmark: (.*)$", log, re.M) != [request]):
        return review
    return revision, "report: matched F8 " + edition


def identify(path):
    """Use internal evidence for build hints. Clips require human review."""
    ext = path.suffix.lower()
    if ext == ".zip":
        if path.stat().st_size > ARCHIVE_LIMIT:
            return None, "large ZIP"
        with ZipFile(path) as z:
            if "report.json" in z.namelist():
                return identify_report(z)
            matches = EXCERPT.findall(excerpt(z))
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


def index(root, inbox=None):
    sources = [("Beta Evidence", INBOX), ("sd-bug-reports", REPORTS)] if inbox is None else [("custom", inbox)]
    if not any(folder.is_dir() for _, folder in sources):
        raise ValueError("No private evidence folder available")
    known = {}
    for manifest in root.glob("B*/manifest.json"):
        data = json.loads(manifest.read_text("utf-8"))
        if data["beta"] == manifest.parent.name and REVISION.fullmatch(data["revision"]):
            known[data["revision"]] = data["beta"]
    rows = []
    paths = ((source, path) for source, folder in sources if folder.is_dir()
             for path in sorted(folder.iterdir()))
    for source, path in paths:
        if source == "sd-bug-reports" and path.suffix.lower() != ".zip":
            continue
        if not path.is_file() or path.is_symlink() or path.name.startswith((".", "~")):
            continue
        try:
            revision, kind = identify(path)
        except (BadZipFile, ValueError, OSError, RuntimeError, EOFError, RecursionError, zlib.error):
            revision, kind = None, "unreadable or incomplete"
        rows.append(dict(source=source, file=path.name, kind=kind, build_hint=known.get(revision)))
    # Local paths and filenames can identify players. Keep these out of the printout.
    dest = root / "inbox.json"
    dest.write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
    print(f"{len(rows)} private files. Index written to {dest}")
    for key, count in sorted(Counter(row["build_hint"] or "Needs review" for row in rows).items()):
        print(key, count)
    return rows

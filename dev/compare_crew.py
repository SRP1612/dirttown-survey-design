"""Compare two selected survey_design.log F8 excerpts locally."""

import argparse
import json
from pathlib import Path
import re
import sys
import zipfile
import zlib


SCHEMA = "dirt-town.crew-comparison.v1"
MAX_BYTES = 65_536  # Attachment limit in dump_log::Insert.
# The final insertion may be a 1 MiB machine report after the S&D log.
MAX_ZIP_BYTES = 129 * 1024 * 1024 + 1024
DESIGN_KEYS = ("stakes", "settings", "overrides", "geometry")
CHECK_KEYS = ("game_build", "mod_version", "revision", *DESIGN_KEYS, "ground")
# Status() can append an old revision even while a new export is failing.
# Compare revision numbers only when both excerpts describe usable views.
PUBLISHED = {
    "Exported", "Sharing host design", "Waiting for S&D guests",
    "Sharing design. Preparing survey", "Survey unavailable",
}
VIEWING = {
    "Synced", "Host snapshot", "Design synced. Receiving survey",
    "Survey rejected. Quantities LOCAL",
}


class InvalidExcerpt(ValueError):
    """An excerpt cannot establish an unambiguous host or guest sample."""


def read_bytes(path):
    if not path.is_file():
        raise InvalidExcerpt("expected a support excerpt or F8 ZIP file")
    with path.open("rb") as file:
        signature = file.read(4)
        file.seek(0)
        if path.suffix.lower() != ".zip" and signature[:2] != b"PK":
            return file.read(MAX_BYTES + 1)
        if file.seek(0, 2) > MAX_ZIP_BYTES:
            raise InvalidExcerpt("F8 ZIP exceeds the size limit")
        file.seek(0)
        try:
            with zipfile.ZipFile(file) as archive:
                entries = [entry for entry in archive.infolist()
                           if entry.filename == "survey_design.log"]
                if len(entries) != 1 or entries[0].orig_filename != "survey_design.log":
                    raise InvalidExcerpt("expected one root survey_design.log entry")
                entry = entries[0]
                if entry.file_size > MAX_BYTES:
                    raise InvalidExcerpt("excerpt exceeds 64 KiB")
                if entry.compress_type not in {zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED}:
                    raise InvalidExcerpt("unsupported excerpt compression")
                with archive.open(entry) as excerpt:
                    return excerpt.read(MAX_BYTES + 1)
        except (EOFError, RuntimeError, zipfile.BadZipFile, zlib.error):
            raise InvalidExcerpt("invalid F8 ZIP") from None


def read_excerpt(path, role):
    data = read_bytes(path)
    if len(data) > MAX_BYTES:
        raise InvalidExcerpt("excerpt exceeds 64 KiB")
    report = data.decode("utf-8-sig")
    if any(ord(char) < 32 and char not in "\t\r\n" for char in report):
        raise InvalidExcerpt("expected plain text")

    prefixes = (
        "S&D F8 excerpt", "survey_design ", "Session:", "Design sync:", "Design checks:"
    )
    records = {}
    for line in report.splitlines():
        for prefix in prefixes:
            if line.startswith(prefix):
                if prefix in records:
                    raise InvalidExcerpt("duplicate report record")
                records[prefix] = line[len(prefix):].strip()
                break

    header = records.get("S&D F8 excerpt", "")
    if not re.fullmatch(r"\| [^|]+ \| revision [^|]+ \| host .+", header):
        raise InvalidExcerpt("missing or invalid F8 excerpt header")
    session = re.fullmatch(
        r"(host|guest) player=(0|[1-9][0-9]{0,9}) planting=[01]",
        records.get("Session:", ""),
    )
    if not session or session[1] != role or (session[2] == "0") != (role == "host"):
        raise InvalidExcerpt("missing or conflicting multiplayer role")

    values = {}
    if "survey_design " in records:
        build = re.fullmatch(
            r"([0-9]+(?:\.[0-9]+)+) on game build (\(unknown\)|[A-Za-z0-9_.-]+)",
            records["survey_design "],
        )
        if not build:
            raise InvalidExcerpt("invalid build record")
        values["mod_version"] = build[1]
        if build[2] != "(unknown)":
            values["game_build"] = build[2]

    if "Design sync:" in records:
        sync = re.fullmatch(r"(.*)\boverlay=([01])", records["Design sync:"])
        if not sync or "overlay=" in sync[1]:
            raise InvalidExcerpt("invalid overlay record")
        status = sync[1].rstrip()
        revisions = re.findall(r"  r([0-9]+)(?= |$)", status)
        revision = re.fullmatch(r"(.*?)  r([1-9][0-9]{0,19})", status)
        if revisions and (len(revisions) != 1 or not revision):
            raise InvalidExcerpt("invalid share revision record")
        if sync[2] == "1" and (role == "host" or status == "off"):
            raise InvalidExcerpt("conflicting overlay state")
        values["overlay"] = sync[2] == "1"
        if revision:
            status = revision[1]
            if status in (PUBLISHED if role == "host" else VIEWING):
                values["revision"] = revision[2]

    checks = records.get("Design checks:", "")
    if checks != "no valid layout":
        fields = set()
        for item in checks.split():
            name, _, value = item.partition("=")
            if name in fields:
                raise InvalidExcerpt("duplicate design check field")
            fields.add(name)
            if name in (*DESIGN_KEYS, "ground", "inputs"):
                width = 8 if name == "inputs" else 16
                if not re.fullmatch(r"[0-9A-Fa-f]{%d}" % width, value):
                    raise InvalidExcerpt("invalid design check fingerprint")
                if name != "inputs" and int(value, 16):
                    values[name] = value.lower()
            elif name == "source" and value in {"host", "local", "none"}:
                values[name] = value
            else:
                raise InvalidExcerpt("invalid design check field")
    return values


def compare(host, guest):
    checks = {}
    for key in CHECK_KEYS:
        status = "unknown"
        if key in host and key in guest:
            status = "match" if host[key] == guest[key] else "different"
        if key not in ("game_build", "mod_version") and not guest.get("overlay"):
            status = "unknown"
        if key == "ground" and not (host.get("source") == guest.get("source") == "host"):
            status = "unknown"
        checks[key] = status
    return {"schema": SCHEMA, "checks": checks}


class ArgumentParser(argparse.ArgumentParser):
    def error(self, message):
        super().error("expected HOST GUEST with optional --json")


def main():
    parser = ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("host", metavar="HOST", type=Path, help="plain excerpt or F8 ZIP")
    parser.add_argument("guest", metavar="GUEST", type=Path, help="plain excerpt or F8 ZIP")
    parser.add_argument("--json", action="store_true", help="emit the v1 summary")
    args = parser.parse_args()

    reports = []
    for role in ("host", "guest"):
        try:
            reports.append(read_excerpt(getattr(args, role), role))
        except InvalidExcerpt as error:
            print(f"{role} excerpt: {error}", file=sys.stderr)
            return 2
        except (OSError, UnicodeError, ValueError):
            print(f"{role} excerpt: could not read plain UTF-8 text", file=sys.stderr)
            return 2

    summary = compare(*reports)
    if args.json:
        print(json.dumps(summary))
    else:
        print("Dirt Town crew comparison")
        for key, status in summary["checks"].items():
            print(f"{key.replace('_', ' ').capitalize()}: {status}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

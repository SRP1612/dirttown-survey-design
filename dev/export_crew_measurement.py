"""Export one whole road or pad measurement from a host's S&D F8 excerpt."""

import argparse
import json
import os
from pathlib import Path
import re
import sys
import tempfile

# Isolated Python excludes the script directory from sys.path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare_crew import InvalidExcerpt, MAX_BYTES, PUBLISHED, read_bytes


SCHEMA = "dirt-town.crew-measurement.v2"
OLD_SCHEMA = "dirt-town.crew-measurement.v1"
COLOURS = ("Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan")
MEASUREMENT = "Crew measurement:"
COUNTS = ("cells", "missing", "on_grade", "missing_band", "clipped")
METRICS = ("tolerance_m", "max_error_m", "cut_m3", "fill_m3")
FIELDS = {
    "schema", "site", "design", "element", "limits", "fingerprint", "revision", "colour",
    "source", "started_ms", *COUNTS, *METRICS,
}
MAX_SAFE_INTEGER = (1 << 53) - 1


def _unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise InvalidExcerpt("duplicate measurement field")
        result[key] = value
    return result


def _matches(value, pattern):
    return isinstance(value, str) and re.fullmatch(pattern, value)


def _finite_nonnegative(value):
    return type(value) in (int, float) and 0 <= value <= sys.float_info.max


def _parse_measurement(raw, revision):
    try:
        row = json.loads(raw, object_pairs_hook=_unique_object)
    except (json.JSONDecodeError, RecursionError):
        raise InvalidExcerpt("invalid measurement JSON") from None
    if isinstance(row, dict) and row.get("schema") == OLD_SCHEMA:
        raise InvalidExcerpt("this S&D build predates road fingerprints. Capture again with a current build")
    if not isinstance(row, dict) or row.keys() != FIELDS or row["schema"] != SCHEMA:
        raise InvalidExcerpt("invalid measurement fields")
    if (not _matches(row["site"], r"[0-9a-f]{16}") or row["site"] == "0" * 16
            or not _matches(row["design"], r"[0-9]{8}") or row["revision"] != revision):
        raise InvalidExcerpt("invalid site, design or published revision")
    if not _matches(row["fingerprint"], r"[0-9a-f]{16}") or row["fingerprint"] == "0" * 16:
        raise InvalidExcerpt("invalid road or pad fingerprint")
    colour = row["colour"]
    if (colour not in COLOURS or row["element"] not in (f"road:{colour}", f"pad:{colour}")
            or row["limits"] != "whole" or row["source"] != "remaining"):
        raise InvalidExcerpt("expected a whole road or pad Remaining measurement")
    if type(row["started_ms"]) is not int or not 0 < row["started_ms"] <= MAX_SAFE_INTEGER:
        raise InvalidExcerpt("invalid measurement start time")
    if any(type(row[key]) is not int or not 0 <= row[key] <= MAX_SAFE_INTEGER for key in COUNTS):
        raise InvalidExcerpt("invalid measurement cell count")
    measured = row["cells"] - row["missing"]
    if measured <= 0 or row["on_grade"] > measured:
        raise InvalidExcerpt("no usable readings or inconsistent cell counts")
    if any(not _finite_nonnegative(row[key]) for key in METRICS):
        raise InvalidExcerpt("expected finite nonnegative measurements")
    if (not 0.01 <= row["tolerance_m"] <= 0.50
            or (row["on_grade"] == measured) != (row["max_error_m"] <= row["tolerance_m"])):
        raise InvalidExcerpt("inconsistent grade measurements or tolerance")
    return row


def extract(path, colour):
    """Read one bounded F8 excerpt and return the selected measurement."""
    raw = read_bytes(path)
    if len(raw) > MAX_BYTES:
        raise InvalidExcerpt("excerpt exceeds 64 KiB")
    report = raw.decode("utf-8-sig")
    if any(ord(char) < 32 and char not in "\t\r\n" for char in report):
        raise InvalidExcerpt("expected plain text")

    envelope = {}
    measurements = []
    for line in report.splitlines():
        for prefix in ("S&D F8 excerpt", "Session:", "Design sync:"):
            if line.startswith(prefix):
                if prefix in envelope:
                    raise InvalidExcerpt("duplicate host excerpt record")
                envelope[prefix] = line[len(prefix):].strip()
                break
        if line.startswith(MEASUREMENT):
            if not line.startswith(MEASUREMENT + " "):
                raise InvalidExcerpt("invalid measurement line")
            measurements.append(line[len(MEASUREMENT) + 1:])
            if len(measurements) > len(COLOURS):
                raise InvalidExcerpt("too many measurements in one host capture")

    if not _matches(envelope.get("S&D F8 excerpt"), r"\| [^|]+ \| revision [^|]+ \| host .+"):
        raise InvalidExcerpt("missing or invalid F8 excerpt header")
    if envelope.get("Session:") != "host player=0 planting=0":
        raise InvalidExcerpt("expected a host capture without planting")
    sync = re.fullmatch(r"(.*?)  (r[1-9][0-9]{0,19}) overlay=0", envelope.get("Design sync:", ""))
    if not sync or sync[1] not in PUBLISHED or int(sync[2][1:]) >= 1 << 64:
        raise InvalidExcerpt("expected a current published design revision")

    rows = {}
    capture = None
    for measurement in measurements:
        row = _parse_measurement(measurement, sync[2])
        identity = tuple(row[field] for field in ("site", "design", "started_ms", "tolerance_m"))
        if row["colour"] in rows or capture is not None and capture != identity:
            raise InvalidExcerpt("ambiguous measurement rows in host capture")
        rows[row["colour"]] = row
        capture = identity
    if colour not in rows:
        raise InvalidExcerpt("no current measurement for the selected colour")
    return rows[colour]


def _write_new(path, row):
    """Publish a complete file without replacing an existing target."""
    temp_path = None
    try:
        with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", newline="\n",
                                         dir=path.parent, prefix=".crew-measurement-",
                                         suffix=".tmp", delete=False) as temp:
            temp_path = Path(temp.name)
            json.dump(row, temp, separators=(",", ":"), allow_nan=False)
            temp.write("\n")
            temp.flush()
            os.fsync(temp.fileno())
        if os.name == "nt":
            # Windows rename to an existing target fails.
            temp_path.rename(path)
        else:
            # POSIX rename replaces existing files. Link publishes exclusively.
            os.link(temp_path, path)
    finally:
        if temp_path is not None:
            temp_path.unlink(missing_ok=True)


class ArgumentParser(argparse.ArgumentParser):
    def error(self, message):
        super().error("expected HOST --colour COLOUR --out NEW_FILE")


def main(args=None):
    parser = ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("host", metavar="HOST", type=Path, help="plain excerpt or F8 ZIP")
    parser.add_argument("--colour", required=True, choices=COLOURS)
    parser.add_argument("--out", required=True, type=Path, help="new measurement JSON file")
    args = parser.parse_args(args)
    try:
        row = extract(args.host, args.colour)
    except InvalidExcerpt as error:
        print(f"Host excerpt rejected. {error}.", file=sys.stderr)
        return 2
    except (OSError, UnicodeError, ValueError):
        print("Could not read the host excerpt.", file=sys.stderr)
        return 2
    try:
        _write_new(args.out, row)
    except FileExistsError:
        print("Output already exists. Choose a new file.", file=sys.stderr)
        return 2
    except OSError:
        print("Could not write the measurement.", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())

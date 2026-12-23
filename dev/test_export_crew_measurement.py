"""Exercise host capture validation, file publication and private-data filtering."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import export_crew_measurement as export


SCRIPT = Path(__file__).with_name("export_crew_measurement.py")
PRIVATE = "SYNTHETIC_PRIVATE"
HEADER = (
    f"S&D F8 excerpt | Complete | revision {PRIVATE} | host {PRIVATE}\n"
    "survey_design 1.0.0.2 on game build 8bc760ee0dcf\n"
    "Session: host player=0 planting=0\n"
    "Design sync: Sharing host design  r2 overlay=0\n"
)


def measurement(**changes):
    values = {
        "schema": export.SCHEMA, "site": "1234567890abcdef", "design": "12345678",
        "element": "road:Blue", "limits": "whole", "fingerprint": "fedcba9876543210", "revision": "r2", "colour": "Blue",
        "source": "remaining", "started_ms": 1798000000000, "cells": 100,
        "missing": 0, "on_grade": 95, "missing_band": 0, "clipped": 0,
        "tolerance_m": 0.05, "max_error_m": 0.1, "cut_m3": 0.5, "fill_m3": 0.25,
    }
    values.update(changes)
    return values


def capture(*rows, header=HEADER):
    return header + "".join("Crew measurement: " + json.dumps(row) + "\n" for row in rows)


class ExportTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.host = Path(directory.name) / f"{PRIVATE}_HOST.txt"
        self.dest = self.host.with_name("measurement.json")

    def cli(self, colour="Blue"):
        result = subprocess.run(
            [sys.executable, "-I", str(SCRIPT), str(self.host),
             "--colour", colour, "--out", str(self.dest)],
            capture_output=True, text=True, timeout=10,
        )
        self.assertNotIn(PRIVATE, result.stdout + result.stderr)
        self.assertEqual(result.stdout, "")
        return result

    def write(self, body):
        self.host.write_text(body, encoding="utf-8-sig")

    def reject(self, body):
        self.write(body)
        with self.assertRaises(export.InvalidExcerpt):
            export.extract(self.host, "Blue")
        self.assertFalse(self.dest.exists())

    def test_plain_excerpt_selects_one_colour_and_preserves_gaps(self):
        row = measurement(missing=2, missing_band=4, clipped=1)
        other = measurement(colour="Red", element="pad:Red")
        self.write(capture(other, row) + f"Current keys: {PRIVATE}\n")
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn(PRIVATE, self.dest.read_text(encoding="utf-8"))
        self.assertEqual(json.loads(self.dest.read_bytes()), row)
        self.assertEqual(set(self.host.parent.iterdir()), {self.host, self.dest})

    def test_zip_selects_only_root_excerpt(self):
        self.host = self.host.with_suffix(".zip")
        with zipfile.ZipFile(self.host, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("survey_design.log", capture(measurement()))
            archive.writestr("nested/survey_design.log", PRIVATE)
            archive.writestr("state.txt", PRIVATE)
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(self.dest.read_bytes()), measurement())
        self.assertEqual(set(self.host.parent.iterdir()), {self.host, self.dest})

    def test_requires_current_published_host(self):
        for old, new in (
            ("Sharing host design", "Design changed. Export again."),
            ("Sharing host design", "Export failed. Check the share folder."),
            ("Sharing host design", "Updating design"),
            ("overlay=0", "overlay=1"),
            ("r2 overlay", "r02 overlay"),
            ("r2 overlay", "r18446744073709551616 overlay"),
            ("r2 overlay", "r7 overlay"),
            ("host player=0", "guest player=1"),
            ("planting=0", "planting=1"),
        ):
            with self.subTest(new=new):
                self.reject(capture(measurement(), header=HEADER.replace(old, new)))
        self.reject(capture(measurement(), header=HEADER + HEADER))
        self.reject(capture(measurement(), header=HEADER.split("\n", 1)[1]))

    def test_rejects_mixed_captures_and_duplicate_colours(self):
        self.reject(capture(measurement(), measurement()))
        for changes in ({"site": "0123456789abcdef"}, {"design": "98765432"},
                        {"started_ms": 1798000000001}, {"tolerance_m": 0.02}):
            self.reject(capture(measurement(), measurement(colour="Red", element="pad:Red", **changes)))

    def test_rejects_inconsistent_or_unusable_measurements(self):
        for changes in (
            {"site": "0" * 16}, {"design": "１２３４５６７８"}, {"limits": "partial"},
            {"source": "original"}, {"revision": "r1"}, {"element": "pad:Red"},
            {"missing": 100}, {"missing": 6}, {"cells": True}, {"cells": 1 << 53},
            {"on_grade": -1}, {"on_grade": 100}, {"started_ms": 0},
            {"started_ms": True}, {"started_ms": 1 << 53}, {"max_error_m": 0.04},
            {"max_error_m": float("nan")},
            {"fill_m3": float("inf")}, {"cut_m3": -0.1}, {"tolerance_m": 0.005},
            {"extra_field": PRIVATE}, {"schema": export.OLD_SCHEMA},
            {"fingerprint": "0" * 16}, {"fingerprint": "FEDCBA9876543210"}, {"fingerprint": None},
        ):
            with self.subTest(changes=changes):
                self.reject(capture(measurement(**changes)))
        missing = measurement()
        del missing["missing_band"]
        self.reject(capture(missing))
        self.reject(capture(measurement()).replace('"missing":', '"missing": 0, "missing":'))
        self.reject(capture(measurement()) + "Crew measurement: {}\n")

    def test_accepts_on_grade_at_tolerance(self):
        row = measurement(on_grade=100, max_error_m=0.05)
        self.write(capture(row))
        self.assertEqual(export.extract(self.host, "Blue"), row)

    def test_bad_or_absent_selection_leaves_no_output(self):
        for body in (HEADER, capture(measurement()) + " " * export.MAX_BYTES,
                     capture(measurement(colour="Red", element="pad:Red"))):
            self.reject(body)
            result = self.cli()
            self.assertGreater(result.returncode, 0)
            self.assertTrue(result.stderr)
            self.assertFalse(self.dest.exists())

    def test_existing_output_and_same_as_input_are_untouched(self):
        self.write(capture(measurement()))
        original = self.host.read_bytes()
        self.dest = self.host
        result = self.cli()
        self.assertGreater(result.returncode, 0)
        self.assertEqual(self.host.read_bytes(), original)
        self.assertEqual(set(self.host.parent.iterdir()), {self.host})

    def test_interrupted_write_leaves_no_partial_file(self):
        self.write(capture(measurement()))
        with patch.object(export.os, "fsync", side_effect=OSError("failed write")):
            with self.assertRaises(OSError):
                export._write_new(self.dest, measurement())
        self.assertEqual(set(self.host.parent.iterdir()), {self.host})


if __name__ == "__main__":
    unittest.main()

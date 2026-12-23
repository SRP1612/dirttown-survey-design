"""Exercise the CLI with synthetic support excerpts and F8 ZIPs."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import warnings
import zipfile


SCRIPT = Path(__file__).with_name("compare_crew.py")
KEYS = "game_build mod_version revision stakes settings overrides geometry ground".split()
PRIVATE = "SYNTHETIC_PRIVATE"


def report(role):
    host = role == "host"
    return "\n".join((
        f"S&D F8 excerpt | Complete | revision {PRIVATE}_{role} | host {PRIVATE}",
        "survey_design 1.0.0.2 on game build 8bc760ee0dcf",
        f"Session: {role} player={0 if host else 1} planting=0",
        f"Design sync: {'Sharing host design' if host else 'Synced'}  r7 overlay={int(not host)}",
        "Design checks: stakes=0000000000000001 settings=0000000000000002 "
        "overrides=0000000000000003 geometry=0000000000000004 "
        "ground=0000000000000005 source=host inputs=00000001",
        "S&D frame active. F8: map_open=1 hud=1 independent=0 tracking=0",
        f"Current keys: {PRIVATE}",
        "",
    ))


class CompareCrewTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.host = Path(directory.name) / f"{PRIVATE}_HOST.txt"
        self.guest = Path(directory.name) / f"{PRIVATE}_GUEST.txt"
        self.host.write_text(report("host"), encoding="utf-8")
        self.guest.write_text(report("guest"), encoding="utf-8-sig")

    def cli(self, *args):
        result = subprocess.run(
            [sys.executable, "-I", str(SCRIPT), str(self.host), str(self.guest), *args],
            capture_output=True, text=True, timeout=10,
        )
        self.assertNotIn(PRIVATE, result.stdout + result.stderr)
        return result

    def summary(self):
        result = self.cli("--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, "")
        summary = json.loads(result.stdout)
        self.assertEqual(set(summary), {"schema", "checks"})
        self.assertEqual(summary["schema"], "dirt-town.crew-comparison.v1")
        self.assertEqual(set(summary["checks"]), set(KEYS))
        for private in ("0000000000000001", "8bc760ee0dcf", "1.0.0.2", "r7"):
            self.assertNotIn(private, result.stdout)
        return summary["checks"]

    def invalid(self):
        result = self.cli("--json")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertTrue(result.stderr)

    def test_match_and_human_summary(self):
        self.assertEqual(self.summary(), dict.fromkeys(KEYS, "match"))
        result = self.cli()
        self.assertEqual(result.returncode, 0)
        self.assertIn("Revision: match", result.stdout)
        self.assertNotIn("8bc760ee0dcf", result.stdout)

    def test_different_unknown_and_local_ground(self):
        self.guest.write_text(report("guest").replace("r7", "r8").replace(
            "8bc760ee0dcf", "(unknown)"
        ).replace("settings=0000000000000002 ", "").replace(
            "overrides=0000000000000003", "overrides=0000000000000009"
        ).replace("source=host", "source=local"), encoding="utf-8")
        expected = dict.fromkeys(KEYS, "match")
        expected.update(game_build="unknown", settings="unknown", ground="unknown",
                        revision="different", overrides="different")
        self.assertEqual(self.summary(), expected)

    def test_inactive_overlay_and_missing_evidence(self):
        self.guest.write_text(report("guest").replace("overlay=1", "overlay=0"),
                              encoding="utf-8")
        expected = dict.fromkeys(KEYS, "unknown")
        expected.update(game_build="match", mod_version="match")
        self.assertEqual(self.summary(), expected)
        self.guest.write_text("\n".join(report("guest").splitlines()[:3]), encoding="utf-8")
        self.assertEqual(self.summary(), expected)

    def test_stale_host_revision(self):
        for status in ("Design changed. Export again.", "Export failed. Check the share folder.",
                       "Updating design", "Unknown status"):
            with self.subTest(status=status):
                self.host.write_text(report("host").replace("Sharing host design", status),
                                     encoding="utf-8")
                self.assertEqual(self.summary()["revision"], "unknown")
        self.host.write_text(report("host"), encoding="utf-8")
        self.guest.write_text(report("guest").replace("Synced", "Design differs. Check F8."),
                              encoding="utf-8")
        self.assertEqual(self.summary()["revision"], "unknown")

    def test_unavailable_and_zero_design_checks(self):
        lines = report("guest").splitlines()
        lines[4] = "Design checks: no valid layout"
        self.guest.write_text("\n".join(lines), encoding="utf-8")
        expected = dict.fromkeys(KEYS, "unknown")
        expected.update(game_build="match", mod_version="match", revision="match")
        self.assertEqual(self.summary(), expected)
        self.guest.write_text(report("guest").replace(
            "ground=0000000000000005", "ground=0000000000000000"
        ), encoding="utf-8")
        self.assertEqual(self.summary()["ground"], "unknown")

    def test_rejects_ambiguity_invalid_roles_and_large_reports(self):
        guest = report("guest")
        for body in (guest * 2, report("host"), guest.replace("player=1", "player=0"),
                     guest.replace("Session: guest player=1 planting=0", "Session: solo"),
                     guest.replace("r7 overlay=1", "r7  r8 overlay=1"),
                     guest.replace("Synced  r7 overlay=1", "off overlay=1"),
                     guest.replace("source=host", "source=host source=host"),
                     guest.replace("geometry=0000000000000004", f"geometry={PRIVATE}"),
                     guest + " " * 65_536):
            with self.subTest(case=body[:70]):
                self.guest.write_text(body, encoding="utf-8")
                self.invalid()
        self.invalid_argument()

    def invalid_argument(self):
        result = self.cli(f"--{PRIVATE}")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_f8_zip_with_exact_root_excerpt(self):
        original = self.guest
        self.guest = original.with_suffix(".zip")
        with zipfile.ZipFile(self.guest, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("survey_design.log", report("guest"))
            archive.writestr("nested/survey_design.log", report("host"))
            archive.writestr("state.txt", PRIVATE)
        self.assertEqual(self.summary(), dict.fromkeys(KEYS, "match"))
        self.assertFalse(original.with_name("survey_design.log").exists())

    def test_rejects_missing_duplicate_and_malformed_zip(self):
        self.guest = self.guest.with_suffix(".zip")
        with zipfile.ZipFile(self.guest, "w") as archive:
            archive.writestr("nested/survey_design.log", report("guest"))
        self.invalid()
        with zipfile.ZipFile(self.guest, "w") as archive:
            archive.writestr("survey_design.log", report("guest"))
            with warnings.catch_warnings():
                warnings.simplefilter("ignore", UserWarning)
                archive.writestr("survey_design.log", report("guest"))
        self.invalid()
        with zipfile.ZipFile(self.guest, "w") as archive:
            archive.writestr("survey_design.log", b" " * 65_537)
        self.invalid()
        self.guest.write_bytes(b"PK\x03\x04" + PRIVATE.encode())
        self.invalid()


if __name__ == "__main__":
    unittest.main()

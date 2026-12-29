"""Offline release organization and failure paths on disposable files."""
from datetime import date
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch
from urllib.parse import unquote

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release
import release_organizer as org
import release_policy as policy


class Organizer(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())) / "checkout"
        self.enterContext(patch.object(policy, "ROOT", root))
        self.enterContext(patch("builtins.print"))
        self.plan = policy.Plan("1.4.0.1", "1.4.0.0", "hotfix", "1.4.0.0", [])
        self.folder = self.plan.folder
        self.out = root / "dist/Releases" / self.plan.version
        self.record = root / "dev/releases/1.4.0.1-staging.md"
        self.record.parent.mkdir(parents=True)
        self.folder.mkdir(parents=True)
        for archive in self.plan.archives:
            archive.write_bytes(archive.name.encode())
        lines = policy.checksums(self.plan.archives)
        (self.folder / "SHA256SUMS").write_text("\n".join(lines))
        (self.folder / "gate-pass.json").write_text(json.dumps({"archives": lines}))
        self.port = self.folder / "staging/staging4/survey_design-plugin-1.4.0.1-staging4-123.zip"
        self.port.parent.mkdir(parents=True)
        self.port.write_bytes(b"port")
        self.record.write_text(policy.checksums([self.port])[0])
        self.scan = self.folder / "download-scan.json"
        self.proof = dict(version=self.plan.version, result="pass", date=str(date.today()), signature="1.2.3",
                          hashes={p.name: org.digest(p) for p in self.plan.archives + [self.port]})
        self.scan.write_text(json.dumps(self.proof))

    def test_only_reviewed_archives_and_all_links_work_after_refresh(self):
        excluded = self.port.with_name(self.port.name.replace("plugin", "standalone"))
        excluded.write_bytes(b"excluded")
        (excluded.parent / "SHA256SUMS").write_text(policy.checksums([excluded])[0])
        (self.folder.parent / "release-1.4.0.0").mkdir()
        (self.folder / "publishing").mkdir()
        (self.folder / "publishing/notes #2.md").write_text("draft")
        media = policy.ROOT.parent / "Nexus Upload" / self.plan.version
        media.mkdir(parents=True)
        (media / "a & b.jpg").write_bytes(b"image")
        for _ in range(2):
            with patch.object(sys, "argv", ["release.py", "organize"]), \
                    patch.object(policy, "load", return_value=self.plan), \
                    patch.object(release, "publish") as publish, patch.object(release.packet, "generate") as generate:
                self.assertEqual(release.main(), 0)
                publish.assert_not_called()
                generate.assert_not_called()
            self.assertEqual({p.name: org.digest(p) for p in self.out.rglob("*.zip")}, self.proof["hashes"])
            self.assertEqual(excluded.read_bytes(), b"excluded")
            self.assertIn(excluded.name, org.read(self.out / "index.html"))
            for page in self.out.parent.rglob("*.html"):
                for href in re.findall('href="([^"]+)"', org.read(page)):
                    self.assertTrue((page.parent / unquote(href)).exists(), href)
                    self.assertNotIn(excluded.name, href)

    def test_scan_must_be_a_pass_for_current_version_and_exact_bytes(self):
        org.refresh(self.plan)
        for changes in (dict(result="failed"), dict(version="1.0.0.0"), dict(date=""), dict(signature=""),
                        dict(hashes={}), dict(result="pending")):
            self.scan.write_text(json.dumps(self.proof | changes))
            self.assertEqual(org.refresh(self.plan), 1)
            self.assertFalse(list(self.out.rglob("*.zip")))
        self.scan.unlink()
        self.assertEqual(org.refresh(self.plan), 1)
        self.assertFalse(list(self.out.rglob("*.zip")))

    def test_preview_reuses_zips_and_staging_does_not_carry_forward(self):
        org.refresh(self.plan)
        self.record.unlink()
        with patch.object(sys, "argv", ["release.py", "preview"]), \
                patch.object(policy, "load", return_value=self.plan), patch.object(release, "run"), \
                patch.object(release.packet, "publishing"), patch.object(org.shutil, "copyfile") as copy:
            self.assertEqual(release.main(), 0)
            copy.assert_not_called()
        self.assertEqual(len(list(self.out.rglob("*.zip"))), 5)
        self.assertTrue(self.port.is_file())
        self.assertFalse((self.out / "Staging4" / self.port.name).exists())

    def test_copy_changed_in_transit_is_never_exposed(self):
        def changed(source, target):
            target.write_bytes(b"changed")

        with patch.object(org.shutil, "copyfile", side_effect=changed), self.assertRaises(ValueError):
            org.refresh(self.plan)
        self.assertFalse(list(self.out.rglob("*.zip")))
        self.assertEqual(org.refresh(self.plan), 0)

    def test_missing_or_changed_base_withholds_set_and_replaces_stale_copies(self):
        org.refresh(self.plan)
        self.plan.archives[0].write_bytes(b"new")
        self.assertEqual(org.refresh(self.plan), 1)
        self.assertFalse(list(self.out.rglob("*.zip")))
        self.plan.archives[1].unlink()
        self.assertIn("Missing", [r.status for r in org.inventory(self.plan)])

    def test_gate_and_port_hash_are_independent_checks(self):
        self.port.write_bytes(b"changed")
        self.assertEqual(org.refresh(self.plan), 1)
        self.assertEqual(len(list(self.out.rglob("*.zip"))), 5)
        (self.folder / "gate-pass.json").unlink()
        self.assertEqual(org.refresh(self.plan), 1)
        self.assertFalse(list(self.out.rglob("*.zip")))

    def test_unmanaged_or_modified_output_is_preserved(self):
        self.out.mkdir(parents=True)
        with self.assertRaises(ValueError):
            org.refresh(self.plan)
        self.out.rmdir()
        org.refresh(self.plan)
        extra = self.out / "keep.txt"
        extra.write_text("private")
        with self.assertRaises(ValueError):
            org.refresh(self.plan)
        self.assertEqual(extra.read_text(), "private")

    def test_listings_are_distinct_from_local_scan_and_github_verification(self):
        first = self.plan.archives[0]
        (self.folder / "verified.md").write_text("- " + policy.checksums([first])[0])
        receipt = dict(version=self.plan.version, stable=[first.name + " · main · scan cleared"],
                       staging={"123": [self.port.name, "345", "unverified"]})
        (self.folder / "nexus-listing-check.json").write_text(json.dumps(receipt))
        rows = org.inventory(self.plan)
        self.assertEqual((rows[0].github, rows[0].nexus), ("Verified", "Scan cleared"))
        self.assertEqual(rows[1].github, "No receipt")
        self.assertEqual((rows[-1].status, rows[-1].nexus), ("Matched", "Scan unverified"))
        receipt["staging"]["123"][2] = "cleared"
        (self.folder / "verified-nexus.json").write_text(json.dumps(receipt))
        self.assertEqual(org.inventory(self.plan)[-1].nexus, "Scan cleared")
        self.record.unlink()
        self.assertEqual(len(org.inventory(self.plan)), 5)

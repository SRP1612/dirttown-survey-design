"""Exercise quick candidates, promotional review and Nexus receipts entirely offline."""
import sys
import tempfile
import tomllib
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import nexus
import release
import release_gate as gate
import release_media as media
import release_policy as policy


class Candidate(unittest.TestCase):
    def setUp(self):
        tmp = self.enterContext(tempfile.TemporaryDirectory())
        self.root = Path(tmp) / "checkout"
        self.enterContext(patch.object(policy, "ROOT", self.root))
        self.enterContext(patch.object(policy, "tags", return_value=["1.1.0.0"]))
        self.enterContext(patch.object(gate, "SIGNOFF_DIR", self.root / "dev/signoff"))
        self.enterContext(patch("builtins.print"))
        (self.root / "dev/releases").mkdir(parents=True)
        (self.root / "dev/nexus.toml").write_text('last_release = "1.1.0.0"')
        self.cfg = tomllib.loads(gate.CFG_PATH.read_text("utf8"))
        self.minor = policy.load("1.2.0.0")

    def test_quick_and_simple_are_local_preflight_only(self):
        (self.root / "mod").mkdir()
        (self.root / "mod/mod.toml").write_text('version="1.2.0.0"')
        path = self.root / "dev/releases/1.2.0.0.toml"
        path.write_text('[[finding]]\nid="Q1"\n')
        for alias in ("quick", "simple"):
            with patch.object(sys, "argv", ["release.py", alias]), patch.object(release.packet, "generate"), \
                 patch.object(release, "check", return_value=1) as check, patch.object(release, "publish") as pub:
                self.assertEqual(release.main(), 1)
                plan = policy.load()
                self.assertTrue(plan.quick)
                self.assertEqual(plan.findings, [{"id": "Q1"}])
                self.assertTrue(list(policy.finding_errors(plan.findings)))
                check.assert_called_once_with(plan, partial=True)
                pub.assert_not_called()
        self.assertEqual(path.read_text().count("quick = true"), 1)

    def test_quick_respects_major_and_tagged_releases(self):
        with self.assertRaises(ValueError):
            policy.enable_quick(policy.load("2.0.0.0"))
        with patch.object(policy, "tags", return_value=["1.1.0.0", "1.2.0.0"]), self.assertRaises(ValueError):
            policy.enable_quick(self.minor)
        self.assertFalse(list((self.root / "dev/releases").iterdir()))
        for value in ("true", '"true"'):
            (self.root / "dev/releases/2.0.0.0.toml").write_text("quick = " + value)
            with self.assertRaises(ValueError):
                policy.load("2.0.0.0")

    def test_review_selection_follows_channel(self):
        (self.root / "dev/releases/1.1.0.1.toml").write_text('nexus_hotfix = true')
        hotfix = policy.enable_quick(policy.load("1.1.0.1"))
        quick = policy.enable_quick(self.minor)
        for plan in [hotfix, quick, self.minor, policy.load("2.0.0.0")]:
            rows = dict(gate.review_rows(plan, self.cfg, "abc"))
            self.assertIn("review:nexus-media-abc", rows)
            self.assertIn("review:nexus-history", rows)
            self.assertEqual("review:quick-tests" in rows, plan.quick)
            self.assertEqual("review:full-tour" in rows, plan == self.minor)
        github = policy.enable_quick(policy.load("1.1.1.0"))
        self.assertFalse(any("nexus-" in k for k, _ in gate.review_rows(github, self.cfg, None)))

    def test_new_evidence_and_changed_images_reopen(self):
        def generate(key):
            return gate.write_signoff("1.2.0.0", "123456abcdef", [
                ("Checks", [("review:quick-tests", "Workflows"), ("review:nexus-media-" + key, "Preview")])])
        path, _, _ = generate("before")
        path.write_text("- [x] `review:quick-tests` Workflows\n")
        self.assertEqual(generate("before")[1], 0)
        lines = [line.replace("[ ]", "[x]") + " evidence: run-12" if line.startswith("- [ ]") else line
                 for line in path.read_text("utf8").splitlines()]
        path.write_text("\n".join(lines), encoding="utf8")
        self.assertEqual(generate("before")[1:], (2, 2))
        self.assertEqual(generate("after")[1:], (1, 2))

    def test_gallery_previews_stages_and_protects_existing_files(self):
        version = self.minor.version
        description = "[img]https://srp1612.github.io/dirttown-survey-design/images/road.jpg[/img]"
        images = self.root / "docs/images"
        images.mkdir(parents=True)
        for name in ("road.jpg", "site.jpg", "hero_main.jpg", "header_1300x372.jpg"):
            (images / name).write_bytes(name.encode())
        path = self.root / "dev/nexus/gallery-1.2.0.0.toml"
        path.parent.mkdir()
        with self.assertRaises(ValueError):
            media.gallery(version, description)
        cfg = 'thumbnail=1\n[[image]]\nfile="site.jpg"\ncaption="Cut & fill"'
        for bad in (cfg.replace("=1", "=2"), cfg.replace("site", "../private"),
                    cfg.replace("Cut & fill", " "), cfg + '\n[[image]]\nfile="site.jpg"\ncaption="Again"'):
            path.write_text(bad)
            with self.assertRaises(ValueError):
                media.gallery(version, description)
        path.write_text(cfg)
        gallery = media.gallery(version, description)
        self.assertIn("Cut &amp; fill", gallery.preview())
        out = gallery.stage()
        self.assertEqual(gallery.stage(), out)
        self.assertEqual((out / "01-site.jpg").read_bytes(), b"site.jpg")
        self.assertTrue((out / "Main and header/hero_main.jpg").exists())
        (images / "road.jpg").write_bytes(b"changed inline")
        self.assertNotEqual(gallery.fingerprint, media.gallery(version, description).fingerprint)
        (out / "01-site.jpg").write_bytes(b"private changes")
        with self.assertRaises(ValueError):
            gallery.stage()
        self.assertEqual((out / "01-site.jpg").read_bytes(), b"private changes")

    def test_verify_uses_current_listings_and_stops_on_discrepancies(self):
        plan = self.minor
        plan.folder.mkdir(parents=True)
        for archive in plan.archives:
            archive.write_bytes(b"zip")
        self.enterContext(patch.object(nexus, "DIST", self.root / "dist"))
        self.enterContext(patch.object(release, "verify_github", return_value="github"))
        self.enterContext(patch.object(nexus, "api_key", return_value="fixture"))
        self.enterContext(patch.object(nexus, "find_mod", return_value=dict(id="1", version=plan.version)))
        entries = nexus.load_cfg()["file"]
        files = [dict(id=e.get("file_id", "new-guide"), name=e["name"]) for e in entries]
        self.enterContext(patch.object(nexus, "mod_files", return_value=files))
        statuses = {f["id"]: dict(version=plan.version, category=e["category"], security_scan_status="clear")
                    for f, e in zip(files, entries)}
        self.enterContext(patch.object(nexus, "file_versions", side_effect=lambda fid, key: [statuses[fid]]))
        self.enterContext(patch.object(nexus, "request", side_effect=AssertionError("unexpected network")))
        proof = plan.folder / "verified.md"
        first = next(iter(statuses.values()))
        with patch.object(release, "confirm", return_value=True) as confirm:
            for change in [dict(version="old"), dict(category="archived"), dict(size_bytes=12),
                           dict(sha256="wrong"), dict(security_scan_status="quarantined"),
                           dict(security_scan_status="pending")]:
                with patch.dict(first, change), self.assertRaises(nexus.NexusError):
                    release.verify(plan)
                self.assertFalse(proof.exists())
                confirm.assert_not_called()
            release.verify(plan)
            confirm.assert_called_once()
        self.assertIn("live listings", proof.read_text("utf8"))
        self.assertEqual(proof.read_text("utf8").count("scan clear"), 5)


if __name__ == "__main__":
    unittest.main()

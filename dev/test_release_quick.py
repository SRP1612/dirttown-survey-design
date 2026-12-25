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

    def test_express_preflight_generates_only_public_materials(self):
        (self.root / "mod").mkdir()
        (self.root / "mod/mod.toml").write_text('version="1.2.0.0"')
        path = self.root / "dev/releases/1.2.0.0.toml"
        path.write_text('[[finding]]\nid="E1"\n')
        log = "## 1.2.0.0 (2026-12-23)\n- Updated roads\n## 1.1.0.0 (2026-12-22)\n- Prior release\n"
        read = gate.read
        with patch.object(sys, "argv", ["release.py", "express"]), \
             patch.object(gate, "read", side_effect=lambda p: log if p == "CHANGELOG.md" else read(p)), \
             patch.object(policy, "git", return_value=""), patch.object(release.packet, "inventory", return_value=([], [], [])), \
             patch.object(release, "check", return_value=1) as check, patch.object(release, "publish") as pub:
            for _ in range(2):
                self.assertEqual(release.main(), 1)
                plan = policy.load()
                self.assertTrue(plan.express)
                self.assertTrue(list(policy.finding_errors(plan.findings)))
                check.assert_called_with(plan, partial=True)
                pub.assert_not_called()
        self.assertEqual(path.read_text().count("express = true"), 1)
        self.assertFalse((plan.folder / "testing").exists())
        self.assertFalse((plan.folder / "documentation").exists())
        self.assertEqual({p.name for p in (plan.folder / "publishing").iterdir()},
                         {"github-release.md", "nexus-changelog.txt", "nexus-description.bbcode", "nexus-files.txt"})
        packet = (plan.folder / "release-plan.md").read_text("utf8")
        self.assertIn("Keep the live header and main image", packet)
        for archive in plan.archives:
            self.assertIn(archive.name, packet)

    def test_express_channels_and_restrictions(self):
        for version in ("1.2.0.0", "1.1.1.0", "1.1.0.1"):
            plan = policy.enable_review(policy.load(version), "express")
            self.assertEqual(plan.nexus_base, "1.1.0.0")
            self.assertEqual(set(dict(gate.review_rows(plan, self.cfg, "abc"))),
                             {"review:changelog", "review:showcase", "review:nexus-page",
                              "review:nexus-media-abc", "review:github-release", "review:nexus-history"})
            with self.assertRaises(ValueError):
                policy.enable_quick(plan)
        with self.assertRaises(ValueError):
            policy.enable_review(policy.load("2.0.0.0"), "express")
        with patch.object(policy, "tags", return_value=["1.1.0.0", "1.2.0.0"]), self.assertRaises(ValueError):
            policy.enable_review(self.minor, "express")
        path = self.root / "dev/releases/1.2.0.0.toml"
        for bad in ('express = "yes"', 'quick = true', 'express = false', 'quick = true\nexpress = true'):
            path.write_text(bad)
            with self.assertRaises(ValueError):
                policy.enable_review(policy.load(self.minor.version), "express")
            self.assertEqual(path.read_text(), bad)

    def test_express_gate_records_omissions_and_reopens_changed_archives(self):
        plan = policy.enable_review(self.minor, "express")
        self.enterContext(patch.object(sys, "argv", ["release_gate.py"]))
        self.enterContext(patch.object(gate, "REPO", self.root))
        self.enterContext(patch.object(gate, "check_versions", return_value=(plan.version, [])))
        self.enterContext(patch.object(gate, "read", return_value=f"## {plan.version} (2026-12-23)\n- New"))
        self.enterContext(patch.object(gate, "check_nexus", return_value="abc"))
        self.enterContext(patch.object(gate, "check_images", return_value=[("img:guide", "Guide picture")]))
        checks = {name: self.enterContext(patch.object(gate, "check_" + name))
                  for name in ("game_loader", "keys_settings", "links", "wording", "git", "tests", "dist", "testing")}
        (self.root / "dist").mkdir()
        for archive in plan.archives:
            archive.write_bytes(b"fixture")
        self.assertEqual(gate.main(), 1)
        checks["testing"].assert_not_called()
        checks["dist"].assert_called_once()
        self.assertTrue(checks["tests"].call_args.kwargs["express"])
        path = gate.SIGNOFF_DIR / f"{plan.version}.md"
        record = path.read_text("utf8")
        self.assertIn("Express review scope", record)
        self.assertNotIn("img:guide", record)
        self.assertNotIn("In-game tests that gated", record)
        lines = [line.replace("[ ]", "[x]") + (" evidence: fixture" if "review:nexus-media-" in line else "")
                 for line in record.splitlines()]
        path.write_text("\n".join(lines), encoding="utf8")
        self.assertEqual(gate.main(), 0)
        plan.archives[0].write_bytes(b"changed")
        self.assertEqual(gate.main(), 1)
        self.assertIn("- [ ] `review:archives-", path.read_text("utf8"))

    def test_express_smoke_failure_blocks(self):
        report = gate.Report()
        with patch.object(gate.sys, "platform", "win32"), patch.object(gate.subprocess, "run") as run:
            run.side_effect = [gate.subprocess.CompletedProcess([], rc, "", "") for rc in (1, 0)]
            gate.check_tests(report, express=True)
            self.assertEqual([Path(call.args[0][-1]).name for call in run.call_args_list],
                             ["standalone_smoke.bat", "complete_smoke.bat"])
        self.assertEqual(report.count("fail"), 1)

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
        express = media.gallery(version, description, preserve_art=True)
        self.assertNotEqual(gallery.fingerprint, express.fingerprint)
        self.assertIn("Keep the live Nexus header", express.preview())
        self.assertNotIn("hero_main.jpg", express.preview())
        self.assertEqual([p.name for p in express.stage().iterdir()], ["01-site.jpg"])
        for name in ("hero_main.jpg", "header_1300x372.jpg"):
            path.write_text(cfg.replace("site.jpg", name))
            with self.assertRaises(ValueError):
                media.gallery(version, description, preserve_art=True)
        path.write_text(cfg)
        self.assertIn("Cut &amp; fill", gallery.preview())
        out = gallery.stage()
        self.assertEqual(gallery.stage(), out)
        self.assertEqual((out / "01-site.jpg").read_bytes(), b"site.jpg")
        self.assertTrue((out / "Main and header/hero_main.jpg").exists())
        with self.assertRaises(ValueError):
            express.stage()  # A mixed upload folder must be reconciled first.
        (images / "road.jpg").write_bytes(b"changed inline")
        self.assertNotEqual(gallery.fingerprint, media.gallery(version, description).fingerprint)
        (out / "01-site.jpg").write_bytes(b"private changes")
        with self.assertRaises(ValueError):
            gallery.stage()
        self.assertEqual((out / "01-site.jpg").read_bytes(), b"private changes")

    def test_inline_starter_gifs_are_reviewed_but_not_staged(self):
        version = self.minor.version
        gallery = self.root / "dev/nexus/gallery-1.2.0.0.toml"
        gallery.parent.mkdir()
        gallery.write_text('thumbnail=1\n[[image]]\nfile="site.jpg"\ncaption="Site"')
        photo = self.root / "docs/images/site.jpg"
        photo.parent.mkdir(parents=True)
        photo.write_bytes(b"photo")
        clip = self.root / "docs/media/start-road.gif"
        clip.parent.mkdir()
        clip.write_bytes(b"first")
        site = "https://srp1612.github.io/dirttown-survey-design/"

        def render(url):
            return media.gallery(version, f"[img]{url}[/img]", preserve_art=True)

        url = site + "media/start-road.gif"
        first = render(url)
        self.assertEqual([p.name for p in first.stage().iterdir()], ["01-site.jpg"])
        clip.write_bytes(b"revised")
        self.assertNotEqual(first.fingerprint, render(url).fingerprint)
        for path in ("other.gif", "start-road.mp4"):
            (clip.parent / path).write_bytes(b"not a starter gif")
        for invalid in ("other.gif", "start-road.mp4", "../media/start-road.gif", "start-missing.gif"):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                render(site + "media/" + invalid)
        with self.assertRaises(ValueError):
            render("https://example.org/media/start-road.gif")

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

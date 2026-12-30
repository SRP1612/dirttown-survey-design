"""Offline policy, packet and publication tests. Never contact a remote or operate the game."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch, Mock
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release
import nexus
import release_gate as gate
import release_policy as policy
import release_packet as packet

LOG = """## 1.0.0.0 (2026-12-19)
- New controls
## 0.9.4.0-staging3 (2026-12-18)
- Wrong branch
## 0.9.4.0 (2026-12-18)
- Intermediate
## 0.9.3.3 (2026-12-17)
- Already shipped
"""
CFG = dict(game_version="0.2", game_build="abcd", loader="4")
MAJOR = policy.Plan("1.0.0.0", "0.9.4.0", "major", "0.9.3.3", [])
PATCH = policy.Plan("0.9.4.0", "0.9.3.3", "patch", None, [])


class Policy(unittest.TestCase):
    def test_launch_checks_are_major_only(self):
        self.assertEqual(set(MAJOR.launch_reviews()), {
            "guide", "nexus-page", "showcase", "gifs", "migration", "discord", "regression", "exploratory",
        })
        self.assertIn(MAJOR.nexus_base, MAJOR.launch_reviews()["migration"])
        self.assertFalse(set(dict(MAJOR.reviews())) & set(MAJOR.launch_reviews()))
        for kind in ("minor", "patch", "hotfix"):
            plan = policy.Plan("1.1.0.0", "1.0.0.0", kind, "1.0.0.0" if kind == "minor" else None, [])
            self.assertFalse(plan.launch_reviews())
            self.assertIn("discord", dict(plan.reviews()))
            self.assertIn("regression", dict(plan.reviews()))
            self.assertEqual("full-tour" in dict(plan.reviews()), kind == "minor")

    def test_launch_signoff_requires_evidence_and_preserves_waivers(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(gate, "SIGNOFF_DIR", Path(tmp)):
            groups = [("Major launch", [(f"launch:{k}", v) for k, v in MAJOR.launch_reviews().items()])]
            def generate():
                report = gate.Report()
                path, done, total = gate.write_signoff(MAJOR.version, "25c710534b58", groups, report=report)
                self.assertEqual(report.count("fail"), int(done < total))
                return path, done, total

            path, done, total = generate()
            self.assertEqual((done, total), (0, 8))
            path.write_text(
                "- [x] `launch:guide` Reviewed evidence: docs/GUIDE.html\n"
                "- [x] `launch:gifs` Reviewed evidence: TBD\n"
                "- [x] `launch:regression` Reviewed\n"
                "- [-] `launch:discord` Draft waived: Owner deferred announcement\n"
                "- [-] `launch:migration` Draft waived:   \n"
                "## Notes\n- [x] `launch:exploratory` Example evidence: run-42\n", encoding="utf-8")
            for _ in range(2):
                self.assertEqual(generate()[1:], (2, 8))
                text = path.read_text(encoding="utf-8")
                self.assertIn("evidence: docs/GUIDE.html", text)
                self.assertIn("waived: Owner deferred announcement", text)
                self.assertIn("- [ ] `launch:exploratory`", text)
            path.write_text("\n".join(f"- [x] `launch:{key}` Reviewed evidence: run-{key}"
                                      for key in MAJOR.launch_reviews()), encoding="utf-8")
            self.assertEqual(generate()[1:], (8, 8))
            self.assertEqual(generate()[1:], (8, 8))

    def test_numbers(self):
        for kind, v in zip(policy.KINDS, ["1.0.0.0", "0.10.0.0", "0.9.4.0", "0.9.3.4"]):
            self.assertEqual(policy.bump("0.9.3.3", kind), v)
            self.assertEqual(policy.classify("0.9.3.3", v), kind)
        self.assertEqual(policy.classify("0.9.3", "0.9.3.1"), "hotfix")
        for bad in ["0.9.3.0", "0.9.2", "0.10.1.0", "0.9.4-beta", "0.09.4"]:
            with self.assertRaises(ValueError):
                policy.classify("0.9.3", bad)

    def test_exact_sections_and_rollup(self):
        self.assertEqual(policy.notes(LOG, MAJOR.version), "- New controls")
        self.assertEqual(policy.notes(LOG, MAJOR.version, MAJOR.nexus_base), "- New controls\n\n- Intermediate")
        with self.assertRaises(ValueError):
            policy.notes(LOG, MAJOR.version, MAJOR.nexus_base, ["0.9.5.0"])
        with self.assertRaises(ValueError):
            policy.notes(LOG + LOG, MAJOR.version)
        self.assertFalse(policy.dated("(2026-02-30)"))

    def test_findings(self):
        f = dict(id="A", steps="select", expected="one", actual="two", evidence="F8",
                 status="deferred", reason="owner decision", severity="critical", approved_by="owner")
        self.assertTrue(list(policy.finding_errors([f])))
        f.update(severity="high")
        self.assertFalse(list(policy.finding_errors([f])))
        f.pop("approved_by")
        self.assertTrue(list(policy.finding_errors([f])))
        f.update(status="verified", fix="123abc")
        self.assertTrue(list(policy.finding_errors([f])))
        f.update(retest="F8-22")
        self.assertFalse(list(policy.finding_errors([f])))
        self.assertTrue(list(policy.finding_errors([f, f])))

    def test_discord_channels_and_limits(self):
        patch_text = packet.discord(PATCH, CFG, "- Fixed")
        self.assertNotIn("Nexus", patch_text)
        self.assertIn("v0.9.4.0", patch_text)
        major = packet.discord(MAJOR, CFG, "- Changed\n- " + "😀" * 900)
        self.assertIn("Nexus", major)
        self.assertLessEqual(len(major.encode("utf-16-le")), 4000)
        self.assertIn("Back up", major)
        minor = packet.discord(policy.Plan("1.1.0.0", "1.0.0.1", "minor", "0.9.3.3", []), CFG, "- Changed")
        self.assertIn("Back up", minor)
        self.assertIn("mods/397?tab=files", minor)
        self.assertIn("#f8-debug-dumps-and-bug-reporting", minor)
        self.assertNotIn("/releases/tag/", minor)

    def test_defaults(self):
        conf = '[[setting]]\nname="key"\ndefault="Ctrl+K"'
        self.assertEqual(packet.settings_changes(conf, conf.replace("K", "T")), ["key: Ctrl+K → Ctrl+T"])

    def test_selected_scope(self):
        text = ("## Release 1.0.0.0 check\n- [ ] ROAD-WIDTH-1. Edit width\n- [ ] MAN-1. Reset\n"
                "Gate: G3\n## Earlier\n- [ ] G3. Drive a vehicle\n")
        with patch.object(gate, "read", return_value=text):
            auto, manual, gaps = packet.tasks(MAJOR, "playtest", None)
            self.assertEqual((len(auto), len(manual), gaps), (1, 2, []))
            self.assertEqual(packet.tasks(MAJOR, "bughunt", "road-width"), (auto, [], []))
            with self.assertRaises(ValueError):
                packet.tasks(MAJOR, "retest", None)

    def test_malformed_check_cannot_silently_pass(self):
        text = "## Release 1.0.0.0 check\n- [x] OK-1. Passed\n- [ ] Missing ID\nGate: ???\n"
        with patch.object(gate, "read", return_value=text):
            rep = gate.Report()
            gate.check_testing(rep, MAJOR.version)
            self.assertEqual(rep.count("fail"), 2)

    def test_retest(self):
        plan = policy.Plan("1.0.0.0", "0.9.4", "major", "0.9.3", [
            dict(id="R-1", status="fixed", steps="Undo", expected="one", actual="two", evidence="E1", fix="a1"),
            dict(id="R-2", status="verified")])
        with patch.object(gate, "selected_tests", return_value=({}, [])):
            auto, manual, _ = packet.tasks(plan, "retest", None)
            self.assertIn("Fix: a1", auto[0])
            self.assertEqual(len(auto + manual), 1)

    def test_player_retests_by_model_family_and_manual_reference(self):
        plan = policy.Plan("1.0.0.0", "0.9.3.3", "major", "0.9.3.3", [
            dict(id=key, status="deferred", steps="Seat the PC900", expected="Fixed bucket",
                 actual="Ready", evidence="E1", fix="abc123")
            for key in ("CAL-FIXED-1", "EXC-RETURN-1")])
        plan.findings.append(dict(id="KEYS-LAYER-1", status="deferred", steps="Check card",
                                  reason="Retest MAN-KEYS-1 per checklist.", expected="Visible",
                                  actual="Hidden", evidence="E2", fix="abc124"))
        with patch.object(gate, "selected_tests", return_value=({}, [])):
            auto, manual, _ = packet.tasks(plan, "retest", None)
            self.assertEqual(auto, [])
            self.assertEqual([line.split()[0] for line in manual],
                             ["CAL-FIXED-1", "EXC-RETURN-1", "KEYS-LAYER-1"])


class Publication(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch("builtins.print"))
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.enterContext(patch.object(policy, "ROOT", self.root))
        self.enterContext(patch.object(policy, "tags", return_value=["0.9.3.3"]))
        (self.root / "dev/releases").mkdir(parents=True)
        (self.root / "dev/nexus.toml").write_text('last_release="0.9.3.3"')

    def test_channels_and_hotfix_exception(self):
        self.assertIsNone(policy.load("0.9.4.0").nexus_base)
        self.assertIsNone(policy.load("0.9.3.4").nexus_base)
        self.assertTrue(policy.load("0.10.0.0").nexus_base)
        (self.root / "dev/releases/0.9.3.4.toml").write_text("nexus_hotfix=true")
        self.assertTrue(policy.load("0.9.3.4").nexus_base)
        (self.root / "dev/releases/0.9.4.0.toml").write_text("nexus_hotfix=true")
        with self.assertRaises(ValueError):
            policy.load("0.9.4.0")

    def test_unverified_live_release_is_not_a_verified_download(self):
        path = self.root / "dev/releases/1.0.0.1.toml"
        path.write_text('nexus_hotfix=true\nnexus_live_base="1.0.0.0"')
        with self.assertRaises(ValueError):  # missing prior tag
            policy.load("1.0.0.1")
        with patch.object(policy, "tags", return_value=["0.9.3.3", "1.0.0.0"]):
            plan = policy.load("1.0.0.1")
            self.assertEqual(plan.nexus_base, "0.9.3.3")
            self.assertEqual(plan.nexus_live_base, "1.0.0.0")
            path.write_text('nexus_live_base="1.0.0.0"')
            with self.assertRaises(ValueError):
                policy.load("1.0.0.1")

    def test_hotfix_checks_every_existing_file_before_upload(self):
        cfg = nexus.load_cfg()
        version = "1.0.0.1"
        dist = self.root / "dist"
        dist.mkdir()
        for name in policy.archive_names(version).values():
            (dist / name).write_bytes(b"fixture")
        targets = [(entry, dict(id=str(i))) for i, entry in enumerate(cfg["file"])]
        histories = {f["id"]: [dict(version="1.0.0.0", category=e["category"])] for e, f in targets}
        self.enterContext(patch.object(nexus, "DIST", dist))
        self.enterContext(patch.object(nexus, "find_mod", return_value=dict(id="123", version="1.0.0.0")))
        self.enterContext(patch.object(nexus, "resolve_files", return_value=targets))
        self.enterContext(patch.object(nexus, "file_versions", side_effect=lambda fid, key: histories[fid]))
        self.enterContext(patch.object(nexus, "changelog_text", return_value="notes"))
        upload = self.enterContext(patch.object(nexus, "upload_zip"))
        self.enterContext(patch.object(nexus, "call", return_value={"data": []}))
        last = histories["3"][0]
        for field, wrong in (("version", "0.9.3.3"), ("category", "main")):
            with patch.dict(last, {field: wrong}), self.assertRaises(nexus.NexusError):
                nexus.cmd_upload(cfg, version, "test", False, live_base="1.0.0.0")
        nexus.cmd_upload(cfg, version, "test", True, live_base="1.0.0.0")
        upload.assert_not_called()

    def test_routine_packet_keeps_checklists_without_skydive(self):
        with patch.object(packet, "tasks", return_value=(["MAP-1 — Inspect"], ["MAN-1 — Drive"], [])):
            packet.prompts(PATCH, CFG, "fixture", [], "playtest", None, include_skydive=False)
        folder = PATCH.folder / "testing"
        self.assertFalse((folder / "short").exists())
        self.assertFalse((folder / "skydive-prompt.md").exists())
        agent = (folder / "agent-prompt.md").read_text("utf-8")
        self.assertIn("playtest mode = debug", agent)
        self.assertIn("Alt+End", agent)
        self.assertIn("MAN-1", (folder / "manual-tests.md").read_text("utf-8"))
        self.assertIn("MAP-1", (folder / "regression-checklist.md").read_text("utf-8"))

    def test_ini_only_defaults_stay_with_player(self):
        settings = ["debug limit mb: (new) → 64", "debug sample hz: (new) → 5", "debug bookmark: (new) → Alt+End"]
        with patch.object(packet, "tasks", return_value=(["MAP-1 — Inspect map"], [], [])):
            packet.prompts(PATCH, CFG, "fixture", settings, "playtest", None)
        folder = PATCH.folder / "testing"
        manual = (folder / "manual-tests.md").read_text("utf-8")
        short = (folder / "short/START.md").read_text("utf-8")
        for setting in settings[:2]:
            self.assertIn(setting, manual)
            self.assertNotIn(setting, short)
        self.assertIn(settings[2], short)

    def test_github_only_packet(self):
        with patch.object(gate, "read", return_value=LOG):
            packet.publishing(PATCH, CFG)
        folder = PATCH.folder / "publishing"
        draft = (folder / "github-release.md").read_text("utf-8")
        self.assertTrue(draft.startswith("- Intermediate"))
        for archive in PATCH.archives:
            self.assertIn(archive.name, draft)
        self.assertIn("Simplified Chinese guide", draft.split("### Optional downloads")[1])
        self.assertFalse(list(folder.glob("nexus*")))

    def test_nexus_summary_matches_upload_without_replacing_other_notes(self):
        with patch.object(gate, "read", return_value=LOG):
            packet.publishing(MAJOR, CFG)
            folder = MAJOR.folder / "publishing"
            notes = folder / "nexus-changelog.txt"
            self.assertEqual(notes.read_text().strip(), "- New controls\n- Intermediate")
            drafts = [folder / f for f in ("github-release.md", "discord-announcement.md")]
            original = [p.read_bytes() for p in drafts]
            with patch.object(nexus, "curated_changelog", return_value="- Short version"):
                packet.publishing(MAJOR, CFG)
                self.assertEqual(notes.read_text().strip(), nexus.changelog_text(MAJOR.version))
            self.assertEqual(original, [p.read_bytes() for p in drafts])

    def test_curated_nexus_changelog_renders_and_rejects_bad_drafts(self):
        folder = self.root / "dev/nexus"
        folder.mkdir()
        (folder.parent / "release_gate.toml").write_text('game_version="0.2"\ngame_build="abcd"\nloader="4"\n')
        draft = folder / f"changelog-{MAJOR.version}.txt"
        with patch.object(nexus, "REPO", self.root):
            self.assertIsNone(nexus.curated_changelog(MAJOR.version))
            draft.write_text("- **Fixed** in {{version}}\n  for {{game_version}}")
            expected = f"- Fixed in {MAJOR.version} for 0.2"
            self.assertEqual(nexus.changelog_text(MAJOR.version), expected)
            for invalid in ("  ", "- {{typo}}"):
                draft.write_text(invalid)
                with self.assertRaises(nexus.NexusError):
                    nexus.changelog_text(MAJOR.version)

    def test_published_nexus_preview_keeps_recorded_notes(self):
        plan = policy.Plan("1.0.0.0", "0.9.4.0", "major", "1.0.0.0", [])
        folder = plan.folder / "publishing"
        packet.save(folder, "nexus-changelog.txt", "Published rollup")
        with patch.object(sys, "argv", ["release.py", "preview"]), \
             patch.object(policy, "load", return_value=plan), patch.object(policy, "tags", return_value=[plan.version]), \
             patch.object(release, "run"), patch.object(release.organizer, "refresh"):
            self.assertEqual(release.main(), 0)
        self.assertEqual((folder / "nexus-changelog.txt").read_text().strip(), "Published rollup")
        self.assertTrue((folder / "nexus-description.bbcode").exists())
        self.assertFalse((folder / "discord-announcement.md").exists())

    def test_nexus_preview_demos(self):
        import runpy
        render = runpy.run_path(str(release.REPO / ".agents/skills/survey-design-documentation/scripts/nexus_preview.py"))["render"]
        page = render("[youtube]nxn1pbhEuHc[/youtube]\n[spoiler]\nDemo\n[/spoiler]", MAJOR.version)
        self.assertIn("https://www.youtube.com/watch?v=nxn1pbhEuHc", page)
        self.assertIn("<details>", page)
        self.assertIn("</details>", page)
        for invalid in ("[spoiler]", "[/spoiler]", "[youtube]bad link[/youtube]"):
            with self.assertRaises(ValueError):
                render(invalid, MAJOR.version)

    def test_private_dump_link_in_release_drafts(self):
        with patch.object(gate, "read", return_value=LOG):
            packet.publishing(MAJOR, CFG)
        listing = (MAJOR.folder / "publishing/nexus-files.txt").read_text("utf-8")
        self.assertIn("optional · Survey Design Simplified Chinese Guide · survey_design-guide-zh-CN-", listing)
        for name in ("github-release.md", "nexus-description.bbcode"):
            with self.subTest(name=name):
                draft = (MAJOR.folder / "publishing" / name).read_text("utf-8")
                self.assertIn("stickypow_2821", draft)
                self.assertNotIn("dropbox.com/request", draft)
                self.assertIn("OPEN DUMPS FOLDER", draft)

    def test_release_archives_and_first_nexus_upload(self):
        cfg = nexus.load_cfg()
        plan = policy.Plan("1.2.0.0", "1.1.0.0", "minor", "1.1.0.0", [])
        version = plan.version
        cfg["last_release"] = plan.previous
        self.assertFalse(nexus.cmd_check(cfg, version))
        self.assertEqual({p.name for p in plan.archives}, {
            f"survey_design-{suffix}{version}.zip" for suffix in ("", "standalone-", "complete-", "tools-", "guide-zh-CN-")
        })
        # Exercise initial creation even once the production config has pinned the IDs.
        for entry in cfg["file"]:
            if entry["zip"].startswith("survey_design-guide-zh-CN-"):
                entry.pop("file_id", None)
                entry["create_after"] = plan.previous
            elif entry["category"] == "main":
                entry.pop("file_id", None)
                entry["create_for"] = version
        files = [dict(id=e["file_id"], name=e["name"]) for e in cfg["file"] if e.get("file_id")]
        files.append(dict(id="stage", name="Survey Design (staging3)"))
        plan.folder.mkdir(parents=True)
        for p in plan.archives:
            p.write_bytes(b"reviewed")
        self.enterContext(patch.object(nexus, "find_mod", return_value=dict(id="123", version=cfg["last_release"])))
        self.enterContext(patch.object(nexus, "mod_files", return_value=files))
        versions = self.enterContext(patch.object(nexus, "file_versions", return_value=[]))
        self.enterContext(patch.object(nexus, "changelog_text", return_value="notes"))
        self.enterContext(patch.object(nexus, "upload_zip", return_value="token"))
        calls = self.enterContext(patch.object(nexus, "call", return_value={"data": [{"version": version}]}))
        self.enterContext(patch.object(nexus, "DIST", self.root / "dist"))
        nexus.cmd_upload(cfg, version, "test", True)
        self.assertTrue(all(c.args[0] == "GET" for c in calls.call_args_list))
        nexus.cmd_upload(cfg, version, "test", False)
        posts = [c.args for c in calls.call_args_list if c.args[0] == "POST"]
        self.assertEqual(len(posts), 5)
        created = [c[3] for c in posts if c[1] == "/mod-files"]
        self.assertEqual({f["name"] for f in created}, {
            "Survey Design Standalone", "Survey Design Complete", "Survey Design Simplified Chinese Guide"})
        self.assertEqual(sum(c[3]["update_mod_version"] for c in posts), 1)
        for f in created:
            category = "optional" if f["name"] == "Survey Design Simplified Chinese Guide" else "main"
            self.assertEqual((f["mod_id"], f["file_category"], f["allow_mod_manager_download"]), ("123", category, False))
            self.assertNotIn("archive_existing_file", f)
            files.append(dict(id=f["name"], name=f["name"]))
        self.assertFalse(any("stage" in c[1] for c in posts))
        versions.return_value = [dict(version=version, category="optional")]
        calls.reset_mock()
        nexus.cmd_upload(cfg, version, "test", False)
        self.assertTrue(all(c.args[0] == "GET" for c in calls.call_args_list))

    def test_guide_creation_is_limited_to_the_first_nexus_release(self):
        cfg = nexus.load_cfg()
        entry = next(f for f in cfg["file"] if "guide-zh-CN" in f["zip"])
        cfg = dict(file=[dict(name=entry["name"], zip=entry["zip"], create_after="1.1.0.0")],
                   last_release="1.1.0.0")
        with patch.object(nexus, "mod_files", return_value=[]):
            for version in ("1.1.0.1", "1.2.0.0", "2.0.0.0"):
                self.assertIsNone(nexus.resolve_files(cfg, "mod", "key", version)[0][1])
            with self.assertRaises(nexus.NexusError):
                nexus.resolve_files(cfg, "mod", "key", "1.1.0.0")
            cfg["last_release"] = "1.2.0.0"
            with self.assertRaises(nexus.NexusError):
                nexus.resolve_files(cfg, "mod", "key", "1.3.0.0")

    def test_guide_stays_a_manual_optional_download(self):
        cfg = nexus.load_cfg()
        entry = next(f for f in cfg["file"] if "guide-zh-CN" in f["zip"])
        for setting in (dict(category="main"), dict(update_mod_version=True), dict(allow_mod_manager_download=True)):
            with patch.dict(entry, setting):
                self.assertTrue(any("manual optional" in p for p in nexus.cmd_check(cfg, "1.2.0.0")))

    def test_download_set_is_required(self):
        cfg = nexus.load_cfg()
        cfg["file"].pop()
        self.assertTrue(any("archive set" in msg for msg in nexus.cmd_check(cfg, MAJOR.version)))

    def test_no_new_nexus_destination_on_ambiguous_or_later_release(self):
        entry = dict(create_for="1.0.0.0", name="Survey Design Complete", zip="test.zip")
        existing = dict(id="1", name=entry["name"])
        for files, version in (([], "1.1.0.0"), ([existing, existing], "1.0.0.0"),
                               ([dict(existing, is_active=False)], "1.0.0.0")):
            with patch.object(nexus, "mod_files", return_value=files), self.assertRaises(nexus.NexusError):
                nexus.resolve_files({"file": [entry]}, "123", "test", version)

    def test_gate_failure_stops_publish(self):
        with patch.object(sys, "argv", ["release.py", "publish", "--yes"]), \
             patch.object(policy, "load", return_value=PATCH), patch.object(packet, "generate"), \
             patch.object(release, "check", return_value=1), patch.object(release, "publish") as publish:
            self.assertEqual(release.main(), 1)
            publish.assert_not_called()

    def test_gate_pass_is_reused_only_for_the_same_commit_tree_and_archives(self):
        PATCH.folder.mkdir(parents=True)
        for p in PATCH.archives:
            p.write_bytes(b"reviewed")
        state = {"rev-parse": "abc", "status": ""}
        code = Mock(returncode=0, stdout="READY", stderr="")
        with patch.object(policy, "git", side_effect=lambda *a: state[a[0]]), \
             patch.object(release.subprocess, "run", return_value=code):
            self.assertFalse(release.gate_passed(PATCH))
            release.check(PATCH, partial=True)
            self.assertFalse(release.gate_passed(PATCH))
            release.check(PATCH)
            self.assertTrue(release.gate_passed(PATCH))
            with patch.object(sys, "argv", ["release.py", "publish", "--yes"]), patch.object(policy, "load", return_value=PATCH), \
                 patch.object(packet, "generate"), patch.object(release, "check") as check, \
                 patch.object(release, "publish", return_value=0) as publish:
                self.assertEqual(release.main(), 0)
                check.assert_not_called()
                publish.assert_called_once()
            for key, value in (("rev-parse", "def"), ("status", " M README.md")):
                with patch.dict(state, {key: value}):
                    self.assertFalse(release.gate_passed(PATCH))
            PATCH.archives[0].write_bytes(b"changed")
            self.assertFalse(release.gate_passed(PATCH))
            PATCH.archives[0].write_bytes(b"reviewed")
            self.assertTrue(release.gate_passed(PATCH))
            code.returncode = 1
            release.check(PATCH)
            self.assertFalse(release.gate_passed(PATCH))

    def assert_download_rejected(self, digest, reason):
        assets = [dict(name=p.name, digest=digest(p)) for p in PATCH.archives]
        with patch.object(policy, "require_tag"), patch.object(policy, "git", side_effect=["abc refs/tags/v0.9.4.0", "abc"]), \
             patch.object(release.subprocess, "check_output", return_value=json.dumps(
                 dict(isDraft=False, isPrerelease=False, url=packet.GITHUB + "/releases/tag/v0.9.4.0", assets=assets))):
            with self.assertRaisesRegex(ValueError, reason):
                release.verify(PATCH)
        self.assertFalse((PATCH.folder / "verified.md").exists())

    def test_github_mismatch_blocks_verification(self):
        PATCH.folder.mkdir(parents=True)
        for p in PATCH.archives:
            p.write_bytes(b"reviewed")
        self.assert_download_rejected(lambda p: "sha256:" + "0" * 64, "checksum mismatch")
        self.assert_download_rejected(lambda p: None, "no SHA-256")

    def test_matching_download_hashes_cannot_certify_a_private_build(self):
        PATCH.folder.mkdir(parents=True)
        for edition, name in policy.archive_names(PATCH.version).items():
            with ZipFile(self.root / "dist" / name, "w") as z:
                if edition == "tools":
                    z.writestr("tools/README.txt", b"tools")
                elif edition == "plugin":
                    z.writestr("mods/survey_design/survey_design.dll", b"0.9.4.0\0KEYS  |  BETA B007\0")
                else:
                    folder = f"SurveyDesign-{edition.title()}-test/"
                    z.writestr(folder + "version.dll", b"0.9.4.0\0KEYS\0KEYS - S&D POINTS\0")
                    z.writestr(folder + "README.txt", b"readme")

        self.assert_download_rejected(lambda p: "sha256:" + policy.checksums([p])[0].split()[0], "private beta identity")

    def test_discord_requires_proof_confirmation_and_single_delivery(self):
        PATCH.folder.mkdir(parents=True)
        for p in PATCH.archives:
            p.write_bytes(b"test")
        conn = Mock()
        conn.getresponse.return_value.status = 200
        conn.getresponse.return_value.read.return_value = b'{"id":"42"}'
        with patch.object(policy, "require_tag"), patch.object(release.http.client, "HTTPSConnection", return_value=conn), \
             patch.dict(release.os.environ, SURVEY_DESIGN_DISCORD_WEBHOOK="https://discord.com/api/webhooks/123/test"), \
             patch.object(release, "confirm", side_effect=[False, True]):
            with self.assertRaises(ValueError):
                release.send_discord(PATCH, "hello")
            packet.save(PATCH.folder, "verified.md", packet.bullets(policy.checksums(PATCH.archives)))
            self.assertEqual(release.send_discord(PATCH, "hello"), 1)
            conn.request.assert_not_called()
            self.assertEqual(release.send_discord(PATCH, "@everyone"), 0)
            self.assertEqual(json.loads(conn.request.call_args.args[2])["allowed_mentions"]["parse"], [])
            with self.assertRaises(ValueError):
                release.send_discord(PATCH, "again")
            conn.request.assert_called_once()


if __name__ == "__main__":
    unittest.main()

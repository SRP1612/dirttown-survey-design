"""Offline policy, packet and publication tests. Never contact a remote or operate the game."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch, Mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release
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

    def test_github_only_packet(self):
        with patch.object(gate, "read", return_value=LOG):
            packet.publishing(PATCH, CFG)
        folder = PATCH.folder / "publishing"
        self.assertEqual((folder / "github-release.md").read_text().strip(), "- Intermediate")
        self.assertFalse(list(folder.glob("nexus*")))

    def test_gate_failure_stops_publish(self):
        with patch.object(sys, "argv", ["release.py", "publish", "--yes"]), \
             patch.object(policy, "load", return_value=PATCH), patch.object(packet, "generate"), \
             patch.object(release, "check", return_value=1), patch.object(release, "publish") as publish:
            self.assertEqual(release.main(), 1)
            publish.assert_not_called()

    def test_github_mismatch_blocks_verification(self):
        PATCH.folder.mkdir(parents=True)
        for p in PATCH.archives:
            p.write_bytes(b"reviewed")
        def download(*args):
            (Path(args[-1]) / args[-3]).write_bytes(b"changed")
        with patch.object(policy, "require_tag"), patch.object(policy, "git", side_effect=["abc refs/tags/v0.9.4.0", "abc"]), \
             patch.object(release.subprocess, "check_output", return_value=json.dumps(
                 dict(isDraft=False, isPrerelease=False, url=packet.GITHUB + "/releases/tag/v0.9.4.0"))), \
             patch.object(release, "run", side_effect=download):
            with self.assertRaisesRegex(ValueError, "checksum mismatch"):
                release.verify(PATCH)
        self.assertFalse((PATCH.folder / "verified.md").exists())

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

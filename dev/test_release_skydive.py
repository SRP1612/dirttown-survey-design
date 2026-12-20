"""Offline checks for the Skydive handoff created by every release packet."""
from html import unescape
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_gate as gate
import release_packet as packet
import release_policy as policy
import release_skydive as sky


class Skydive(unittest.TestCase):
    def setUp(self):
        root = self.enterContext(tempfile.TemporaryDirectory())
        self.enterContext(patch.object(policy, "ROOT", Path(root)))
        self.plan = policy.Plan("1.0.0.0", "0.9.3.3", "major", "0.9.3.3", [
            dict(id="BUG-4", steps="Retry the bend", expected="Auto", actual="Manual",
                 severity="low", status="fixed", evidence="session #123", fix="abc123"),
            dict(id="BUG-5", severity="low", status="verified", actual="Old failure")])
        self.folder = self.plan.folder / "testing"
        self.short = self.folder / "short"
        self.cfg = dict(game_version="0.2", game_build="abcd", loader="4")

    def read_parts(self):
        files = sorted(self.short.glob("[0-9]*.txt"), key=lambda p: int(p.stem))
        parts = [p.read_text(encoding="utf-8") for p in files]
        html = (self.short / "copy-prompt.html").read_text(encoding="utf-8")
        index = (self.short / "START.md").read_text(encoding="utf-8")
        self.assertEqual(parts, [unescape(s) for s in re.findall(
            r"<textarea readonly hidden>(.*?)</textarea>", html, re.S)])
        self.assertEqual(html.count("<option>"), len(parts))
        self.assertEqual(html.count("<script>"), 1)
        for n, part in enumerate(parts, 1):
            self.assertTrue(part.startswith(f"{n:02}/{len(parts):02} "))
            self.assertLess(len(part.encode("utf-16-le")), 1600)
            self.assertIn(f"]({n:02}.txt)", index)
            self.assertIn("\n" + part + "\n", index)
        return parts

    def generate(self, mode, feature=None):
        rows = {"MAP-1": (0, 0, 0, "Pan the view"), "MAP-2": (0, 0, 0, "Check labels"),
                "MAN-2": (0, 0, 0, "Restore backup"), "MP-1": (0, 0, 0, "Check host")}
        with patch.object(gate, "selected_tests", return_value=(rows, list(rows))):
            packet.prompts(self.plan, self.cfg, "abc123-dirty", ["key change"], mode, feature)
        return self.read_parts()

    def test_mode_and_assignment_parity(self):
        for mode, goal in packet.MODES.items():
            with self.subTest(mode=mode):
                parts = self.generate(mode)
                text = "\n".join(parts)
                self.assertIn("abc123-dirty", parts[0])
                self.assertIn(goal, text)
                self.assertIn("Final report", parts[-1])
                self.assertIn("F8", parts[2])
                self.assertNotIn("Restore backup", text)
                self.assertNotIn("Check host", text)
                self.assertNotIn("BUG-5", text)
                if mode == "retest":
                    self.assertIn("BUG-4", text)
                    self.assertIn("session #123", text)
                    self.assertIn("Fix: abc123", text)
                    self.assertNotIn("MAP-1", text)
                    self.assertNotIn("Capture route", text)
                else:
                    for token in ("MAP-1", "MAP-2", "DEFAULT-1", "Capture route", "A1", "E3", "V11"):
                        self.assertIn(token, text)
                    self.assertNotIn("BUG-4", text)
                for name in ("agent-prompt", "manual-tests", "capture-list", "skydive-prompt"):
                    self.assertTrue((self.folder / (name + ".md")).is_file())

    def test_narrow_then_player_only_removes_old_prompts(self):
        self.generate("playtest")
        note = self.short / "notes.txt"
        note.write_text("keep this")
        text = "\n".join(self.generate("documentation", "map-2"))
        self.assertIn("MAP-2", text)
        for unrelated in ("MAP-1", "DEFAULT-1", "Capture route"):
            self.assertNotIn(unrelated, text)
        parts = self.generate("playtest", "MAN-2")
        self.assertEqual(len(parts), 1)
        self.assertIn("Do not send input", parts[0])
        self.assertEqual(note.read_text(), "keep this")

    def test_long_task_and_untrusted_markup(self):
        marker = "</textarea><script>alert(1)</script> & \"quotes\""
        task = "BUG-2 — " + marker + " " + "🚧" * 1100 + " Last evidence."
        sky.write(self.short, sky.grouped([task]))
        parts = self.read_parts()
        self.assertGreater(len(parts), 2)
        self.assertIn(marker, parts[0])
        self.assertEqual(sum(p.count("🚧") for p in parts), 1100)
        self.assertTrue(all("Wait for more" in p for p in parts[:-1]))
        self.assertIn("Last evidence.", parts[-1])
        self.assertIn(sky.CAPTURE, parts[-1])


if __name__ == "__main__":
    unittest.main()

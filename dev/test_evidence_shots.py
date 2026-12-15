"""Run with python -I dev/test_evidence_shots.py. No game data required."""
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import evidence_shots as shots


def frame(name, text, **kwargs):
    cap = shots.Capture(Path(name + ".zip"), Path(name), "2026-12-14T22:00:00", text=text, **kwargs)
    cap.scene = shots._scene(cap)
    return cap


def rank(number, captures):
    target = next(t for t in shots._TARGETS if t[0] == number)
    return shots._rank(target, captures)


class GalleryTests(unittest.TestCase):
    def test_toolbar_alone_does_not_prove_a_range(self):
        toolbar = frame("a", "survey map ramp from ramp to clear")
        marked = frame("b", "survey map ramp from b2 to b4 grades the sticks")
        rows = rank("36", [toolbar, marked])
        self.assertEqual([(row[0], row[3].key) for row in rows], [("Strong", "b")])
        self.assertFalse(rank("37", [marked]))

    def test_reuse_and_old_ui(self):
        text = "survey map bank diagram superelevation left edge right edge cut / fill"
        old = frame("a", text, version="0.8.1")
        new = frame("b", text, version="0.8.2")
        self.assertEqual([r[0] for r in rank("16", [old, new])], ["Strong", "Check older UI"])
        self.assertEqual(rank("40", [new])[0][0], "Strong")
        self.assertEqual(new.targets, ["16", "40"])

    def test_camera_and_session_required_for_motion_hint(self):
        def moving(name, x, session="A"):
            return frame(name, "survey map", signature="0"*64, camera="eye 1 2 3",
                         session=session, sticks=[("0", x, "3", "4")])
        before, after, other = moving("a", "1"), moving("b", "2"), moving("c", "3", "B")
        shots._group([before, after, other])
        self.assertEqual(after.duplicate, before.key)
        self.assertEqual((after.pair, before.pair, other.pair), ("a", "b", ""))
        self.assertEqual(rank("38", [before, after])[0][0], "Partial")
        self.assertEqual(rank("39", [before, after])[0][3].key, "b")

    def test_duplicate_frames_keep_one_pick_and_both_sheet_entries(self):
        caps = [frame(n, "survey map move all ramp clear all selected", signature="1"*64)
                for n in ("a", "b")]
        shots._group(caps)
        self.assertEqual(len(rank("32", caps)), 1)
        self.assertEqual(caps[1].duplicate, "a")

    def test_small_undo_is_only_partial(self):
        self.assertEqual(rank("44", [frame("a", "survey map undone 1 stick back")])[0][0], "Partial")

    def test_snapshot_disambiguates_visible_but_inactive_toolbar(self):
        off = frame("a", "vehicle pinned too tight", snapshot={"map_open": True, "layers": {"vehicle": False}})
        on = frame("b", "", snapshot={"map_open": True, "layers": {"vehicle": True}})
        self.assertFalse(rank("41", [off]))
        self.assertEqual(rank("41", [on])[0][0], "Partial")

    @patch.object(shots, "_render")
    def test_extract_fixed_members_only_and_repeat_safely(self, _render):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "mark_12345678-20261214-221428_t1.zip"
            bad = root / "bad&bad.zip"
            bad.write_bytes(b"unfinished")
            with zipfile.ZipFile(path, "w") as archive:
                archive.writestr("shot_ui.jpg", b"\xff\xd8UI")
                archive.writestr("shot.jpg", b"\xff\xd8clean")
                archive.writestr("../outside", "outside")
                archive.writestr("log.txt", "Dirt Town 0.2.0 (123abcd)")
            original = path.read_bytes()
            out = root / "gallery"
            snapshots = {path.stem: {"mod_version": "0.8.2"}}
            observations = {}
            html = shots.generate([path, path, bad], out, snapshots=snapshots, observations=observations)
            self.assertEqual(observations, {path.stem: ""})
            self.assertEqual(html, shots.generate([path, bad], out, snapshots=snapshots))
            self.assertIn("1 captures", html)
            self.assertIn("bad&amp;bad.zip", html)
            self.assertIn("2026-12-14T22:14:28", html)
            self.assertIn("Game 123abcd", html)
            self.assertIn("Mod 0.8.2", html)
            self.assertIn("OCR unavailable", html)
            self.assertEqual(path.read_bytes(), original)
            self.assertEqual({p.name for p in out.rglob("*") if p.is_file()}, {"shot_ui.jpg", "shot.jpg"})
            self.assertFalse((root / "outside").exists())


if __name__ == "__main__":
    unittest.main()

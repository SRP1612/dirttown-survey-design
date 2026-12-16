"""Run with python -I dev/test_playtest.py. No live input."""
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import time
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest as pt


class Playtest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.session = "123_456"
        self.rows = [dict(schema=1, session=self.session, seq=i, event=event,
                          timestamp=f"2026-12-16T10:00:0{i}", unix_ms=int(time.time()*1000)-8000,
                          live=True, map_open=True, edit=False, open=True, bindings={"show map":"Ctrl+M"})
                     for i, event in enumerate(("map", "capture"), 1)]
        for obj, name, value in [(pt.ev, "EVIDENCE", self.root), (pt, "OUT", self.root),
                                 (pt, "archives", lambda: set(self.root.glob("*.zip")))]:
            mock = patch.object(obj, name, value)
            mock.start()
            self.addCleanup(mock.stop)
        self.write_records()
        self.archive("one")

    def write_records(self):
        (self.root / "123_456.jsonl").write_text("".join(json.dumps(r)+"\n" for r in self.rows))

    def archive(self, name):
        with ZipFile(self.root / (name + "_20261216-100002.zip"), "w") as z:
            z.writestr("shot_ui.jpg", b"\xff\xd8test\xff\xd9")

    def test_bundle(self):
        with contextlib.redirect_stdout(io.StringIO()):
            pt.bundle(self.session, 2, "map", 0, pt.archives())
        folder = self.root / self.session / "2"
        self.assertTrue(json.loads((folder / "map.json").read_text())["map_event_matches"])
        self.assertTrue((folder / "shot_ui.jpg").exists())

    def test_old_ambiguous_and_missing(self):
        with self.assertRaises(ValueError):
            pt.bundle(self.session, 2, fresh=set())
        self.archive("two")
        with self.assertRaises(ValueError):
            pt.bundle(self.session, 2)
        with self.assertRaises(ValueError):
            pt.bundle(self.session, 3)

    def test_no_map_event(self):
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(ValueError, "Inconclusive"):
            pt.bundle(self.session, 2, "map", 1)

    def test_scene(self):
        pt.validate_scene(self.rows, "click", 2)
        pt.validate_scene(self.rows, "map", 2)
        for change in (dict(edit=True), dict(map_open=False), dict(live=False), dict(unix_ms=0)):
            with self.assertRaises(ValueError):
                pt.validate_scene([dict(self.rows[-1], **change)], "click", 2)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows, "map", 1)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows, "world", 2)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows + [dict(seq=3, event="save")], "map", 2)

    def test_edit_click_requires_edit(self):
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows, "edit-click", 2)
        pt.validate_scene(self.rows, "right-click", 2)
        self.rows[-1]["edit"] = True
        pt.validate_scene(self.rows, "edit-click", 2)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows, "right-click", 2)

    def test_focus_loss_sends_nothing(self):
        with patch.object(pt, "foreground", side_effect=ValueError), patch.object(pt.ct, "windll") as dll:
            with self.assertRaises(ValueError):
                pt.tap(456, 77, True)
            dll.user32.keybd_event.assert_not_called()

    def test_selection_requires_open_map_and_edit_off(self):
        for action in ("ctrl-click", "box"):
            pt.validate_scene(self.rows, action, 2)
            for change in (dict(map_open=False), dict(edit=True)):
                with self.assertRaises(ValueError):
                    pt.validate_scene([dict(self.rows[-1], **change)], action, 2)


if __name__ == "__main__":
    unittest.main()

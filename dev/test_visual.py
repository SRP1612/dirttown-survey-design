"""The visual check must catch small changes, keep its evidence, and never refresh a reference by accident."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "mod/tests/visual"))
import visual

W, H = 20, 10


def picture(changed=0, by=255):
    rgb = bytearray(b"\x10" * (W * H * 3))
    for i in range(changed):
        rgb[i * 3] = min(255, 0x10 + by)
    return W, H, bytes(rgb)


class Visual(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch("builtins.print"))
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.out, self.references = root / "out", root / "references"
        self.references.mkdir()
        self.enterContext(patch.multiple(visual, OUT=self.out, REFERENCES=self.references))
        self.fonts = {"arial.ttf": "1"}
        self.enterContext(patch.object(visual, "font_hashes", lambda: (root, self.fonts)))

    def reference(self, name="map", image=None):
        visual.write_png(self.references / f"{name}.png", image or picture())

    def files(self, name="map"):
        return {p.stem for p in (self.out / "cases" / name).iterdir()}

    def test_png_round_trip(self):
        self.reference(image=picture(7))
        self.assertEqual(visual.read_png(self.references / "map.png"), picture(7))

    def test_identical(self):
        self.reference()
        self.assertEqual(visual.check("map", picture())["status"], "match")

    def test_tolerance_limits(self):
        self.reference()
        self.assertEqual(visual.check("map", picture(W * H, visual.CHANNEL))["status"], "match")
        self.reference("few")
        self.assertEqual(visual.check("few", picture(visual.PIXELS))["status"], "match")
        self.reference("many")
        self.assertEqual(visual.check("many", picture(visual.PIXELS + 1))["status"], "changed")

    def test_change_keeps_three_pictures(self):
        self.reference()
        visual.check("map", picture(50))
        self.assertEqual(self.files(), {"reference", "current", "difference"})
        shown = visual.read_png(self.out / "cases/map/difference.png")[2]
        self.assertEqual([i for i in range(W * H) if shown[i * 3:i * 3 + 3] == b"\xe0\x00\x20"], list(range(50)))

    def test_new_case_and_new_size_fail(self):
        self.assertEqual(visual.check("map", picture())["status"], "new")
        self.reference("small", (1, 1, b"\0\0\0"))
        self.assertEqual(visual.check("small", picture())["status"], "changed")

    def test_accept_needs_the_reviewed_picture(self):
        self.reference()
        row = visual.check("map", picture(50))
        before = (self.references / "map.png").read_bytes()
        for args in ([], ["map"], ["map="], ["map=000000000000"], ["other=" + row["id"]]):
            self.assertEqual(visual.main(["accept", *args]), 2)
        self.assertEqual((self.references / "map.png").read_bytes(), before)
        self.assertEqual(visual.main(["accept", "map=" + row["id"]]), 0)
        self.assertEqual(visual.read_png(self.references / "map.png"), picture(50))

    def test_new_fonts_need_every_case(self):
        rows = [visual.check(name, picture()) for name in ("one", "two")]
        pairs = [f"{row['case']}={row['id']}" for row in rows]
        self.assertEqual(visual.main(["accept", *pairs]), 0)
        self.fonts = {"arial.ttf": "2"}
        self.assertEqual(visual.main(["accept", pairs[0]]), 2)
        self.assertEqual(visual.main(["accept", *pairs]), 0)
        self.assertEqual(json.loads((self.references / "fonts.json").read_text("utf-8")), self.fonts)


if __name__ == "__main__":
    unittest.main()

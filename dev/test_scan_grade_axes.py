import math
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from scan_grade_axes import angles, scan


class GradeAxesTest(unittest.TestCase):
    def test_lift_compensation(self):
        link = dict(name="lift", kind="hinge", parent="base", child="arm", axis=[-1, 0, 0])
        mount = dict(name="blade", kind="gimbal", parent="arm", child="tool", axes=[
            dict(name="level", axis=[1, 0, 0], set=True, reads="lift"),
            dict(name="angle", axis=[0, 1, 0]), dict(name="tilt", axis=[0, 0, -1]),
            dict(name="pitch", axis=[-1, 0, 0])])
        s, c = math.sin(math.radians(5)), math.cos(math.radians(5))
        pose = dict(base=(0, 0, 0, 1), arm=(-s, 0, 0, c), tool=(0, 0, -s, c))
        self.assertAlmostEqual(angles(link, pose, {})["lift"], 10)
        result = angles(mount, pose, {"lift": link})
        self.assertAlmostEqual(result["blade.tilt"], 10)
        self.assertAlmostEqual(result["blade.pitch"], 0)
        self.assertAlmostEqual(result["blade.angle"], 0)
        mount["axes"][2]["axis"] = [0, 0, 1]
        self.assertEqual(angles(mount, pose, {"lift": link}), {})

    def test_bucket_range_and_version(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root)/"ex.toml"
            path.with_name("mod.toml").write_text('id="kit"\nversion=1\n[[item]]\nid="ex"\nfile="ex.toml"')
            path.write_text('''
body=[{name="arm"},{name="bucket"}]
grade_hold=[{edge={body="bucket",width=1.2}}]
ram=[{joint="curl",ask="curl.value"}]
[[joint]]
kind="hinge"
name="curl"
parent="arm"
child="bucket"
axis=[1,0,0]
min_deg=-40
max_deg=128
''')
            dump = path.with_suffix(".zip")

            def capture(version, seated):
                with zipfile.ZipFile(dump, "w") as z:
                    z.writestr("log.txt", f"mod: loaded 'kit' {version} from mods/kit\n")
                    z.writestr("state.txt", f"[machine 2 delivered_ex]\nseated {seated}\n"
                               "body 0 id 1 rotation 0 0 0 1 velocity 0 0 0\n"
                               "body 1 id 2 rotation 0.5 0 0 0.8660254 velocity 0 0 0\n")
            capture(1, 0)
            self.assertIsNone(scan(path, [dump])["axes"]["curl"]["observed"])
            capture(1, 1)
            curl = scan(path, [dump])["axes"]["curl"]
            self.assertEqual(curl["declared"], [-40, 128])
            self.assertEqual(curl["observed"], [60, 60])
            capture(2, 1)
            with self.assertRaisesRegex(ValueError, "version"):
                scan(path, [dump])


if __name__ == "__main__":
    unittest.main()

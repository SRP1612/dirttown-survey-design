"""Exercise the real C++ probe with disposable Workshop data only."""
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import vehicle_suite as suite


MANIFEST = """format = 2
id = "kit"
version = 7
[[item]]
id = "hoe"
file = "hoe.toml"
"""
DEFINITION = """[scripts]
step = "step.luau"
[[grade_hold]]
name = "hold"
edge = {body="bucket", across=[1,0,0], width=2.15}
[[body]]
name = "boom"
[[body]]
name = "bucket"
[[joint]]
name = "raise"
kind = "hinge"
child = "boom"
min_deg = -40
max_deg = 50
[[ram]]
joint = "raise"
ask = "boom.value"
[[control]]
name = "boom"
kind = "axis"
ends = ["up","down"]
"""
STEP = """local h = machine.grade("hold")
function step(dt)
if machine.lever("boom") > 0 then h:let_go() end
if h:engaged() then ram:ask(h:error()) end
end
"""


class VehicleSuiteTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        suite.compile_probe()

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / "workshop-mods"
        self.store = Path(temp.name) / "private"
        self.folder = self.root / "123"
        self.folder.mkdir(parents=True)
        for filename, text in [("mod.toml", MANIFEST), ("hoe.toml", DEFINITION), ("step.luau", STEP)]:
            (self.folder / filename).write_bytes(text.replace("\n", "\r\n").encode())
        (self.folder / "unrelated.luau").write_bytes(b"\xff")

    def scan(self, **options):
        with contextlib.redirect_stdout(io.StringIO()):
            return suite.run(self.store, self.root, **options)

    def read(self, key):
        return json.loads((self.store / (key + ".json")).read_text("utf-8"))

    def test_reviewed_pack_name_alone_cannot_enable_grade(self):
        manifest = MANIFEST.replace('id = "hoe"', 'id = "cat24m"')
        (self.folder / "mod.toml").write_text(manifest)
        self.assertEqual(self.scan(), 0)
        row = self.read("report")["items"]["cat24m"]
        self.assertEqual(row["mode"], "guidance")
        self.assertIn("blade controls changed", row["reason"])
        self.assertNotIn("reviewed_grade", row)

    def test_real_profile_and_script_regression(self):
        self.assertEqual(self.scan(accept=True), 0)
        before = self.read("baseline")
        row = before["items"]["hoe"]
        self.assertEqual(row["mode"], "elevation")
        self.assertEqual(row["axis.raise"], "boom boom reversed -40..50deg")
        self.assertEqual(row["boom_probe"], "1")
        files = suite.load_snapshot(self.store, before["snapshot"])
        self.assertEqual(len(files), 3)
        self.assertIn("\r\n", files["123/step.luau"])
        (self.folder / "step.luau").write_text("-- removed override\n")
        self.assertEqual(self.scan(), 1)
        report = self.read("report")
        self.assertTrue(report["updates"])
        self.assertFalse(report["reader_changes"])
        self.assertIn("hoe mode  elevation -> guidance", report["mod_changes"])
        self.assertEqual(self.read("baseline"), before)
        (self.folder / "step.luau").unlink()
        self.assertEqual(self.scan(replay=True), 0)
        self.assertEqual(self.read("replay")["items"], before["items"])
        with self.assertRaisesRegex(ValueError, "Missing"):
            self.scan(accept=True)
        self.assertEqual(self.read("baseline"), before)

    def test_reader_regression_and_integrity(self):
        self.scan(accept=True)
        baseline = self.read("baseline")
        baseline["items"]["hoe"]["preset.none"] = "2.15"
        suite.write(self.store / "baseline.json", baseline)
        self.assertEqual(self.scan(), 1)
        self.assertIn("hoe preset.none  2.15 -> -", self.read("report")["reader_changes"])
        self.assertFalse(self.read("report")["mod_changes"])
        suite.write(self.store / "snapshots" / (baseline["snapshot"] + ".json"), {})
        with self.assertRaisesRegex(ValueError, "integrity"):
            self.scan(replay=True)

    def test_version_only_update_and_conflicting_mod(self):
        self.scan(accept=True)
        (self.folder / "mod.toml").write_text(MANIFEST.replace("version = 7", "version = 8"))
        self.assertEqual(self.scan(), 0)
        self.assertEqual(len(self.read("report")["updates"]), 1)
        other = self.root / "456"
        other.mkdir()
        for filename in ("mod.toml", "hoe.toml", "step.luau"):
            (other / filename).write_bytes((self.folder / filename).read_bytes())
        self.assertEqual(self.scan(accept=True), 1)
        self.assertEqual(self.read("report")["errors"], ["hoe duplicate item"])
        self.assertEqual(self.read("baseline")["packs"]["123"]["version"], 7)

    def test_tool_change_and_replay_of_previous_acceptance(self):
        self.scan(accept=True)
        first = self.read("baseline")
        path = self.folder / "hoe.toml"
        path.write_text(DEFINITION.replace('{body="bucket", across=[1,0,0], width=2.15}', '"pinned"'))
        self.assertEqual(self.scan(), 1)
        item = self.read("report")["items"]["hoe"]
        self.assertEqual(item["edge"], "pinned")
        self.assertEqual(item["boom_probe"], "0")
        self.assertTrue(item["axis.raise"].startswith("- "))
        self.assertEqual(self.scan(accept=True), 0)
        self.assertEqual(self.scan(replay=suite.digest(first)), 0)
        self.assertEqual(self.read("replay")["items"], first["items"])
        self.assertEqual(self.read("baseline")["items"]["hoe"]["edge"], "pinned")

    def test_manual_roots_and_old_baseline(self):
        self.assertEqual(self.scan(accept=True), 0)
        old = self.read("baseline")
        # Simulate a baseline written before source fields existed.
        for pack in old["packs"].values():
            pack.pop("source", None)
        for row in old["items"].values():
            row.pop("sources", None)
        suite.write(self.store / "baseline.json", old)
        self.assertEqual(self.scan(), 0)
        self.assertFalse(self.read("report")["reader_changes"])
        manual = self.root.parent / "manual"
        pack = manual / "nexus-pack"
        pack.mkdir(parents=True)
        for filename in ("mod.toml", "hoe.toml", "step.luau"):
            (pack / filename).write_bytes((self.folder / filename).read_bytes())
        self.assertEqual(self.scan(manual_roots=[manual]), 1)
        row = self.read("report")["items"]["hoe"]
        self.assertEqual(row["revision"], "ambiguous")
        self.assertEqual(set(row["sources"]), {"manual", "workshop"})
        (pack / "mod.toml").write_text(MANIFEST.replace('id = "hoe"', 'id = "other"'))
        self.assertEqual(self.scan(manual_roots=[manual]), 1)
        self.assertEqual(self.read("report")["items"]["other"]["sources"], ["manual"])
        # A manual-only collection can use an empty Workshop folder.
        empty = self.root.parent / "empty"
        empty.mkdir()
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(suite.run(self.root.parent / "manual-store", empty, manual_roots=[manual]), 0)
        (pack / "step.luau").unlink()
        with self.assertRaisesRegex(ValueError, "Missing"):
            self.scan(manual_roots=[manual])

    def test_removed_pack_and_changed_revision(self):
        self.scan(accept=True)
        (self.folder / "mod.toml").write_text(MANIFEST.replace("version = 7", "version = 9"))
        self.assertEqual(self.scan(), 0)
        self.assertEqual(len(self.read("report")["updates"]), 1)
        import shutil
        other = self.root / "456"
        shutil.copytree(self.folder, other)
        (other / "mod.toml").write_text(MANIFEST.replace('id = "hoe"', 'id = "other"'))
        shutil.rmtree(self.folder)
        self.assertEqual(self.scan(), 1)
        self.assertIn("hoe removed", self.read("report")["mod_changes"])
        self.assertIn("other added", self.read("report")["mod_changes"])
        shutil.rmtree(other)
        with self.assertRaisesRegex(ValueError, "No item definitions"):
            self.scan()

    def test_missing_reviewed_attachment(self):
        """Presets match exact private revisions, so supply the probe's missing-tool field."""
        self.assertEqual(self.scan(accept=True), 0)
        real = suite.probe

        def missing(files):
            result = real(files)
            result["items"]["hoe"]["attachment_unresolved.bucket"] = "missing"
            return result

        suite.probe = missing
        try:
            self.assertEqual(self.scan(accept=True), 1)
        finally:
            suite.probe = real
        self.assertEqual(self.read("report")["errors"], ["hoe attachment bucket: missing"])
        self.assertNotIn("attachment_unresolved.bucket", self.read("baseline")["items"]["hoe"])

    def test_bounds_and_paths(self):
        for file in ("../outside.toml", r"C:/vehicle.toml", "tool.dll", "NUL.toml"):
            (self.folder / "mod.toml").write_text(MANIFEST.replace("hoe.toml", file))
            with self.assertRaises(ValueError):
                self.scan()
        (self.folder / "mod.toml").write_text(MANIFEST)
        (self.folder / "step.luau").write_bytes(b"x"*65536)
        with self.assertRaisesRegex(ValueError, "65535"):
            self.scan()
        self.assertFalse(self.store.exists())


if __name__ == "__main__":
    unittest.main()

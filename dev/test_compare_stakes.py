"""Run with python -I dev/test_compare_stakes.py. All inputs are synthetic."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import warnings
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import compare_stakes as cs


BODY = (b"[[stick]]\r\narea = 0\r\nx = 5.5\r\ny = 4.0\r\nz = 7.0\r\n"
        b"[[stick_edit]]\r\narea = 0\r\nop = \"road\"\r\n")


class CompareStakes(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="private-comparison-")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.refs = ["123_456:2", "789_920:5"]
        self.paths = [self.root / f"mark_12345678-20261219-23000{i}_t{20 + i}.zip" for i in range(2)]
        self.frame(0)
        self.frame(1)

    def folder(self, i):
        return self.root.joinpath(*self.refs[i].split(":"))

    def frame(self, i, *, snapshot=None, action=None, body=BODY, header=None, omit="", duplicate=""):
        session, seq = self.refs[i].split(":")
        folder = self.folder(i)
        folder.mkdir(parents=True, exist_ok=True)
        common = dict(session=session, seq=int(seq), timestamp=f"2026-12-19T23:00:0{i}.200",
                      site="flower_hill", save="flower_hill_13", game_build="25c710534b58",
                      mod_version="1.0.0.0" if i else "0.9.3.3", live=not i)
        if i:
            common["independent"] = True
        row = dict(common, schema=1, event="capture", capture_id=f"{session}_{seq}",
                   dropped=0, sticks=[] if i else [dict(area=0, x=5.5, y=4, z=7)])
        paired = dict(common, action="capture", incomplete=False, archive=self.paths[i].name,
                      events=[[int(seq), "capture"]])
        paired.setdefault("independent", None)  # Old versions omit this field in snapshots.
        row.update(snapshot or {})
        paired.update(action or {})
        (folder / "snapshot.json").write_text(json.dumps(row), encoding="utf-8")
        (folder / "capture.json").write_text(json.dumps(paired), encoding="utf-8")
        jpeg = b"\xff\xd8test" + bytes([i]) + b"\xff\xd9"
        (folder / "shot_ui.jpg").write_bytes(jpeg)
        if header is None:
            header = f"# grade sticks at tick {20 + i}, player 0, mark anchor (-1.20, 2.00)\r\n".encode()
        with ZipFile(self.paths[i], "w") as z, warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)  # Deliberate duplicate ZIP entries.
            for key, contents in (("shot_ui.jpg", jpeg), ("sticks.toml", header + body)):
                if key != omit:
                    z.writestr(key, contents)
                if key == duplicate:
                    z.writestr(key, contents)

    def compare(self, refs=None, paths=None):
        with redirect_stdout(StringIO()) as output:
            cs.compare(self.root, paths or self.paths, refs or self.refs)
        return output.getvalue()

    def reject(self, **kwargs):
        with self.assertRaises(ValueError) as exc:
            self.compare(**kwargs)
        self.assertNotIn(str(self.root), str(exc.exception))
        self.assertNotIn("PRIVATE", str(exc.exception))

    def test_legacy_game_to_empty_project(self):
        result = self.compare()
        self.assertIn("Game 1 displayed, 1 native", result)
        self.assertIn("S&D 0 displayed, 1 native", result)
        self.assertIn("Identical native records", result)

    def test_changed_record_edit_or_formatting(self):
        for body in (BODY.replace(b"5.5", b"7.2"), BODY.replace(b"road", b"pad"),
                     BODY.replace(b"\r\n", b"\n")):
            with self.subTest(body=body):
                self.frame(1, body=body)
                self.reject()

    def test_mismatched_snapshot_or_missing_capture_marker(self):
        for row in (dict(session="777_777"), dict(seq=9), dict(event="guide"),
                    dict(capture_id="789_920_4"), dict(sticks=None), dict(dropped=1),
                    dict(schema=True), dict(snapshot_missing=True), dict(live=True), dict(game_build="PRIVATE/other")):
            with self.subTest(row=row):
                self.frame(1, snapshot=row)
                self.reject()

    def test_wrong_or_incomplete_action(self):
        for change in (dict(session="777_777"), dict(seq=4), dict(incomplete=True), dict(incomplete=0),
                       dict(events=[[4, "capture"]]), dict(save="other"), dict(site="other"),
                       dict(archive="../PRIVATE.zip"), dict(archive=[])):
            with self.subTest(change=change):
                self.frame(1, action=change)
                self.reject()

    def test_different_slots_sites_or_builds(self):
        for change in (dict(save="other_slot"), dict(save=""), dict(site="other_site"),
                       dict(site="site"), dict(game_build="other_build")):
            with self.subTest(change=change):
                self.frame(1, snapshot=change, action=change)
                self.reject()

    def test_encoded_solo_keys(self):
        # The producer can cut a percent escape partway through at byte 111.
        for key in ("~slot~flower_hill_13", "~slot~my%20valley", "~slot~workshop%2e123",
                    "~slot~" + "a" * 105 + "~123abc", "~slot~" + "a" * 104 + "%~123abc",
                    "~slot~" + "a" * 103 + "%2~123abc"):
            with self.subTest(key=key):
                for i in range(2):
                    self.frame(i, snapshot=dict(save=key), action=dict(save=key))
                self.assertIn("Identical native records", self.compare())

    def test_invalid_encoded_keys_even_when_both_frames_match(self):
        for key in ("~slot~", "~slot~bad%2", "~slot~bad%zz", "~slot~%61", "~slot~bad~123",
                    "~slot~bad/path", "~slot~bad%2fpath", "~slot~bad%5cpath", "~slot~%00",
                    "~slot~" + "a" * 105 + "~0123", "~slot~" + "a" * 123):
            with self.subTest(key=key):
                for i in range(2):
                    self.frame(i, snapshot=dict(save=key), action=dict(save=key))
                with self.assertRaisesRegex(ValueError, "missing or invalid site, save or version"):
                    self.compare()

    def test_distinct_encoded_slots(self):
        for i, key in enumerate(("~slot~my%20valley%2e1", "~slot~my%20valley%2e2")):
            self.frame(i, snapshot=dict(save=key), action=dict(save=key))
        with self.assertRaisesRegex(ValueError, "Different save keys"):
            self.compare()

    def test_encoded_slot_missing_native_file(self):
        key = "~slot~my%20valley"
        self.frame(0, snapshot=dict(save=key), action=dict(save=key))
        self.frame(1, snapshot=dict(save=key), action=dict(save=key), omit="sticks.toml")
        with self.assertRaisesRegex(ValueError, "lacks a unique sticks"):
            self.compare()

    def test_unnamed_frames_are_not_verified_slots(self):
        for i in range(2):
            self.frame(i, snapshot=dict(save=""), action=dict(save=""))
        self.assertIn("slot identity", self.compare())

    def test_ambiguous_dumps_actions_and_repeated_frames(self):
        self.reject(refs=[self.refs[0]] * 2)
        self.reject(paths=self.paths[:1])
        self.reject(paths=self.paths + [self.paths[0]])
        another = self.folder(1) / "review.json"
        paired = json.loads((self.folder(1) / "capture.json").read_text())
        paired["action"] = "review"
        another.write_text(json.dumps(paired))
        self.assertIn("Identical native records", self.compare())
        paired["archive"] = self.paths[0].name
        another.write_text(json.dumps(paired))
        self.reject()

    def test_original_archive_must_be_distinct_for_each_frame(self):
        self.frame(1, action=dict(archive=self.paths[0].name))
        (self.folder(1) / "shot_ui.jpg").write_bytes((self.folder(0) / "shot_ui.jpg").read_bytes())
        self.reject()

    def test_only_original_screenshot_and_single_zip_members(self):
        (self.folder(1) / "shot_ui.jpg").write_bytes(b"wrong")
        self.reject()
        for key in ("shot_ui.jpg", "sticks.toml"):
            for option in ("duplicate", "omit"):
                with self.subTest(key=key, option=option):
                    self.frame(1, **{option: key})
                    self.reject()

    def test_missing_or_malformed_native_records(self):
        for body in (b"", b"[[stick_edit]]\narea=0\nop='road'\n", b"stick=[{area=0,x=1,y=2,z=3}]\n",
                     b"stick=[1]\n", b"stick='PRIVATE'\n",
                     BODY.replace(b"x = 5.5", b"x = nan"), BODY.replace(b"area = 0", b"area = false"),
                     BODY.replace(b"y = 4.0", b"y = 'PRIVATE'"), BODY.replace(b"op = \"road\"", b"op = 1"),
                     b"[[stick]]\narea=0\nx=1\ny=2\n", b"[[stick]\nPRIVATE = 1\n"):
            with self.subTest(body=body):
                for i in range(2):
                    self.frame(i, body=body)
                self.reject()

    def test_header_tick_and_capture_time_match_mark(self):
        self.frame(1, header=b"# grade sticks at tick 999, player 0, mark anchor (1, 2)\n")
        self.reject()
        late = dict(timestamp="2026-12-19T23:09:01")
        self.frame(1, snapshot=late, action=late)
        self.reject()

    def test_sanitized_errors_for_malformed_files(self):
        for raw in (b"null", b"[]", b"{", b"\xffPRIVATE", b'{"seq":5,"seq":5}'):
            with self.subTest(raw=raw):
                (self.folder(1) / "snapshot.json").write_bytes(raw)
                self.reject()
        self.frame(1)
        self.paths[1].write_bytes(b"not a zip PRIVATE")
        self.reject()
        self.frame(1)
        (self.folder(1) / "shot_ui.jpg").unlink()
        self.reject()

    def test_missing_capture_and_duplicate_identity_fields(self):
        path = self.folder(1) / "snapshot.json"
        contents = path.read_text()
        path.write_text(contents.replace('{"session":', '{"session":"PRIVATE","session":'))
        self.reject()
        for key in ("save", "capture_id", "sticks"):
            with self.subTest(key=key):
                data = json.loads(contents)
                del data[key]
                path.write_text(json.dumps(data))
                self.reject()
        path.unlink()
        self.reject()

    def test_command_line_never_prints_private_paths(self):
        # Copy the one-file CLI under an empty repo root, isolated from real playtests.
        script = self.root / "dev" / "compare_stakes.py"
        script.parent.mkdir()
        script.write_bytes(Path(cs.__file__).read_bytes())
        result = subprocess.run([sys.executable, "-I", str(script), "--dumps", str(self.root), *self.refs],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("capture evidence", result.stderr)
        self.assertNotIn("private-comparison", result.stderr)
        self.assertNotIn("Traceback", result.stderr)


if __name__ == "__main__":
    unittest.main()

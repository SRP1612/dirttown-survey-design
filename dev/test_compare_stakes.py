"""Run with python -I dev/test_compare_stakes.py. All inputs are synthetic."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import warnings
from zipfile import ZIP_BZIP2, ZIP_DEFLATED, ZipFile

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


RED = [(1.5, -4.25, 7.02)]
PAD = [(10, 20, 3), (10.1000004, 26, 3.05999994), (30, 20, 3.5), (30, 26, 3.55999994)]


def native(groups, player, tick=500, anchor="(1.00, 2.00)"):
    """Write what the game writes: all stakes by group, then one mode per occupied group."""
    text = f"# grade sticks at tick {tick}, player {player}, mark anchor {anchor}\n"
    for area, (_, rows) in groups.items():
        text += "".join(f"[[stick]]\narea = {area}\nx = {x:.9g}\nz = {z:.9g}\ny = {y:.9g}\n" for x, z, y in rows)
    text += "".join(f'[[stick_edit]]\narea = {area}\nop = "{mode}"\n' for area, (mode, _) in groups.items())
    return text.replace("\n", "\r\n").encode()


class CompareRaw(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="PRIVATE-raw-")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.good = {0: ("road", RED), 3: ("pad", PAD)}
        self.captures = [(role, self.root / f"PRIVATE_{i}.zip") for i, role in enumerate(("Host", "Guest", "Observer 1"))]
        for i in range(3):
            self.dump(i)

    def dump(self, i, groups=None, *, sticks=None, state=None, omit=(), extra=(), compression=ZIP_DEFLATED, **header):
        # Player, tick and anchor all differ between PCs.
        header = dict(dict(player=i, tick=500 + 7 * i, anchor=f"({i}.00, -2.00)"), **header)
        if state is None:
            state = (f"[world]\ntick {900 + i}\nsite PRIVATE_site\nplayer {header['player']}\n"
                     f"net_active 1\nsettling 0\n[camera]\n").encode()
        if sticks is None:
            sticks = native(self.good if groups is None else groups, **header)
        members = [("log.txt", b"PRIVATE"), ("state.txt", state), ("sticks.toml", sticks), *extra]
        with ZipFile(self.captures[i][1], "w", compression) as z, warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)
            for name, contents in members:
                if name not in omit:
                    z.writestr(name, contents)

    def compare(self, captures=None):
        before = sorted(self.root.rglob("*"))
        with redirect_stdout(StringIO()) as output:
            code = cs.compare_raw(captures or self.captures)
        self.assertNotIn("PRIVATE", output.getvalue())
        self.assertNotIn("player", output.getvalue().lower())
        self.assertEqual(before, sorted(self.root.rglob("*")))  # Nothing extracted.
        return code, output.getvalue()

    def reject(self, reason="", captures=None):
        with redirect_stdout(StringIO()) as output, self.assertRaises(cs.EvidenceError) as exc:
            cs.compare_raw(captures or self.captures)
        self.assertEqual("", output.getvalue())
        self.assertNotIn("PRIVATE", str(exc.exception))
        self.assertIn(reason, str(exc.exception))

    def test_agreement_ignores_tick_player_and_anchor(self):
        code, text = self.compare()
        self.assertEqual(0, code)
        self.assertIn("Observer 1: Red 1 stake road, Green 4 stakes pad", text)
        self.assertIn("RESULT: AGREEMENT", text)
        self.assertIn("UNKNOWN: stake IDs", text)
        self.assertEqual(0, self.compare(self.captures[:2])[0])

    def test_each_mismatch_is_named_without_coordinates(self):
        moved = [(11, 20, 3), *PAD[1:]]
        raised = [(10, 20, 3.02), *PAD[1:]]
        for pad, expected in (
                (("road", PAD), "Green is pad on Host and road on Observer 1"),
                (("pad", moved), "Green positions differ, 1 only on Host and 1 only on Observer 1"),
                (("pad", PAD[:3]), "Green positions differ, 1 only on Host and 0 only"),
                (("pad", raised), "Green heights differ at 1 shared position, by up to 0.02 m"),
                (("pad", PAD[::-1]), "Green stakes are in a different order")):
            with self.subTest(expected=expected):
                self.dump(2, {0: ("road", RED), 3: pad})
                code, text = self.compare()
                self.assertEqual(1, code)
                self.assertIn(expected, text)
                self.assertIn("MATCH: Guest and Host", text)
                self.assertEqual(1, text.count("DIFFERENT:"))

    def test_missing_or_recoloured_group(self):
        self.dump(2, {0: ("road", RED)})
        code, text = self.compare()
        self.assertEqual(1, code)
        self.assertIn("Green has 4 stakes on Host and none on Observer 1", text)
        self.dump(2, {0: ("road", RED), 4: ("pad", PAD)})
        self.assertEqual(2, self.compare()[1].count("DIFFERENT:"))

    def test_smallest_float_change_is_a_mismatch(self):
        self.dump(1, {0: ("road", [(1.5, -4.25, 7.02000046)]), 3: ("pad", PAD)})
        self.assertEqual(1, self.compare()[0])

    def test_missing_stake_file_is_unknown_not_empty(self):
        for missing in range(3):
            with self.subTest(missing=missing):
                for i in range(3):
                    self.dump(i, omit=("sticks.toml",) if i == missing else ())
                code, text = self.compare()
                self.assertEqual(2, code)
                self.assertIn("INCONCLUSIVE", text)
                self.assertIn("UNKNOWN. No sticks.toml", text)
        for i in range(3):
            self.dump(i, omit=("sticks.toml",))
        self.assertEqual(2, self.compare()[0])

    def test_mismatch_outranks_a_missing_file(self):
        self.dump(1, {0: ("road", RED)})
        self.dump(2, omit=("sticks.toml",))
        self.assertEqual(1, self.compare()[0])

    def test_roles_sites_and_sessions(self):
        for change in (dict(player=0), dict(player=1)):
            self.dump(2, **change)
            self.reject()
        self.reject(captures=[("Host", self.captures[1][1]), ("Guest", self.captures[0][1])])
        good = b"[world]\ntick 1\nsite PRIVATE_site\nplayer 2\nnet_active 1\nsettling 0\n"
        for state, reason in ((good.replace(b"PRIVATE_site", b"PRIVATE_other"), "Site names differ"),
                              (good.replace(b"active 1", b"active 0"), "multiplayer session"),
                              (good.replace(b"player 2", b"player 3"), "disagree"),
                              (good * 2, "world record"), (b"PRIVATE", "world record")):
            with self.subTest(reason=reason):
                self.dump(2, state=state)
                self.reject(reason)
        self.dump(2, omit=("state.txt",))
        self.reject("no state.txt")

    def test_malformed_stake_records(self):
        text = native(self.good, 2)
        cut = text.rindex(b"[[stick_edit]]")
        for bad in (b"", b"PRIVATE", text.split(b"\n", 1)[1], text[:cut], text[:text.index(b"[[stick_edit]]")], text[:-6],
                    text + b'[[stick_edit]]\narea = 3\nop = "road"\n', text + b'[[stick_edit]]\narea = 5\nop = "pad"\n',
                    text.replace(b'"pad"', b'"PRIVATE"'), text.replace(b"area = 3", b"area = 8"),
                    text.replace(b"area = 0", b"area = false"), text.replace(b"x = 1.5", b"x = nan"),
                    text.replace(b"x = 1.5", b"x = 1e9"), text.replace(b"x = 1.5", b"x = '1.5'"),
                    text.replace(b"x = 1.5", b"x = 1.5\nx = 1.5"), text.replace(b"x = 1.5", b"x = 1.5\nid = 4"),
                    text.replace(b"x = 1.5\r\n", b""), text + b"PRIVATE = 1\n", text.replace(b"x = 1.5", b"x = \xff"),
                    text.replace(b"x = 1.5", b"x = " + b"[" * 5000), text.replace(b"x = 1.5", b"x = " + b"9" * 5000),
                    text.replace(b"player 2", b"player " + b"2" * 5000)):
            with self.subTest(bad=bad[:40]):
                self.dump(2, sticks=bad)
                self.reject()
        self.dump(2, {0: ("road", RED), 3: ("pad", PAD + [PAD[0]])})
        self.reject("repeats a stake position")
        self.dump(2, {0: ("road", [(i, 0, 0) for i in range(257)])})
        self.reject("overfull")

    def test_ambiguous_members(self):
        for name in ("sticks.toml", "copy/sticks.toml", "copy\\STICKS.TOML", "state.txt"):
            with self.subTest(name=name):
                self.dump(2, extra=((name, b"PRIVATE"),))
                self.reject("ambiguous")
        self.dump(2, omit=("sticks.toml",), extra=(("../sticks.toml", native(self.good, 2)),))
        self.reject("ambiguous")

    def test_oversized_and_unsupported_archives(self):
        self.dump(2, sticks=b" " * (cs.MAX_STICKS + 1))
        self.reject("size limit")
        self.dump(2, state=b" " * (cs.MAX_STATE + 1))
        self.reject("size limit")
        self.dump(2, extra=[(f"{i}", b"") for i in range(cs.MAX_ENTRIES)])
        self.reject("too many entries")
        self.dump(2, compression=ZIP_BZIP2)
        self.reject("unsupported compression")
        self.dump(2)
        with mock.patch.object(cs, "MAX_ZIP", 100):
            self.reject("size limit")
        data = self.captures[2][1].read_bytes()
        end = data.rindex(b"PK\5\6")
        self.captures[2][1].write_bytes(data[:end] + b"PK\6\7" + bytes(16) + data[end:])
        self.reject("unsupported directory")

    def test_understated_size_and_corruption(self):
        path = self.captures[2][1]
        data = path.read_bytes()
        entry = data.rindex(b"PK\1\2")  # sticks.toml is written last.
        path.write_bytes(data[:entry + 24] + (50).to_bytes(4, "little") + data[entry + 28:])
        self.reject("Observer 1")
        at = data.index(b"sticks.toml") + 40
        path.write_bytes(data[:at] + bytes([data[at] ^ 255]) + data[at + 1:])
        self.reject("Observer 1")
        for bad in (b"", b"PRIVATE", data[:-30], data[:len(data) // 2]):
            path.write_bytes(bad)
            self.reject("Observer 1")
        path.unlink()
        self.reject("missing")
        path.mkdir()
        self.reject("missing")

    def cli(self, *args):
        env = dict(os.environ, PYTHONIOENCODING="utf-8")
        result = subprocess.run([sys.executable, "-I", cs.__file__, *map(str, args)], capture_output=True, text=True, env=env)
        for text in (result.stdout, result.stderr):
            self.assertNotIn("PRIVATE", text)
            self.assertNotIn("Traceback", text)
        return result

    def test_command_line(self):
        host, guest, observer = (path for _, path in self.captures)
        args = ("--host", host, "--guest", guest, "--observer", observer)
        result = self.cli(*args)
        self.assertEqual((0, ""), (result.returncode, result.stderr))
        self.dump(2, {0: ("road", RED)})
        self.assertEqual(1, self.cli(*args).returncode)
        observer.write_bytes(b"PRIVATE")
        result = self.cli(*args)
        self.assertEqual((2, ""), (result.returncode, result.stdout))
        self.assertIn("INCONCLUSIVE", result.stderr)
        for bad in (("--host", host), ("--guest", guest), (*args, "123_456:2"), (*args, "--dumps", self.root),
                    (*args, f"--PRIVATE={host}"), ("--host",)):
            with self.subTest(bad=len(bad)):
                self.assertEqual(2, self.cli(*bad).returncode)
        self.assertEqual(1, self.cli("--dumps", self.root, host, guest).returncode)
        self.assertEqual(1, self.cli("--dumps", self.root).returncode)


if __name__ == "__main__":
    unittest.main()

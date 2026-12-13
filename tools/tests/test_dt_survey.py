"""Tests for dt_survey.py with a made-up game folder (no game needed):  python -m unittest discover -s tools/tests"""
import argparse
import contextlib
import io
import os
import struct
import sys
import tempfile
import threading
import time
import unittest
import xml.etree.ElementTree as ET
from datetime import datetime
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dt_survey as D  # noqa: E402


class Base(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.dir = t.name
        self.out = io.StringIO()
        r = contextlib.redirect_stdout(self.out)
        r.__enter__()
        self.addCleanup(r.__exit__, None, None, None)

    def path(self, *names):
        return os.path.join(self.dir, *names)

    def write(self, name, data, mode="wb"):
        with open(self.path(name), mode) as f:
            f.write(data.encode("utf-8") if isinstance(data, str) else data)
        return self.path(name)


class Heights(unittest.TestCase):
    def test_every_msvc_no_ground_spelling(self):
        for text in ("nan", "-nan", "-nan(ind)", "nan(snan)", "inf", "-inf", "12.500", "-3.000"):
            m = D.LINE.search(f"cmd: ground at (1.00, -2.00) is {text}\n")
            self.assertEqual(m.group(3), text)
            self.assertEqual(D.height(m.group(3)), float(text) if text[-1].isdigit() else None)


class Outputs(Base):
    def grid(self, ys, xs=(0.0, 2.0), zs=(0.0, 2.0)):
        return [("EG", x, z, ys[j * len(xs) + i]) for j, z in enumerate(zs) for i, x in enumerate(xs)]

    def test_surface_name_is_escaped_and_utf8(self):
        name = self.path('site&"1\' é')
        if os.name == "nt":
            name = self.path("site&1' é")                       # no quote in a Windows file name
        D.write_outputs(name, self.grid([1.0, 2.0, 3.0, None]), ([0.0, 2.0], [0.0, 2.0]), (100.0, 200.0))
        root = ET.parse(name + ".xml").getroot()
        surf = root.find(".//{http://www.landxml.org/schema/LandXML-1.2}Surface")
        self.assertEqual(surf.get("name"), "EG_" + os.path.basename(name))
        for ext in (".asc", ".png", ".csv", ".game.csv"):
            self.assertTrue(os.path.getsize(name + ext))
        with open(name + ".png", "rb") as f:
            self.assertEqual(struct.unpack(">II", f.read()[16:24]), (2, 2))

    def test_no_heights_or_one_column_does_not_crash(self):
        D.write_outputs(self.path("a"), self.grid([None] * 4), ([0.0, 2.0], [0.0, 2.0]), (0, 0))
        D.write_outputs(self.path("b"), self.grid([1.0, 2.0], xs=(0.0,)), ([0.0], [0.0, 2.0]), (0, 0))
        for n in ("a", "b"):
            self.assertTrue(os.path.exists(self.path(n + ".game.csv")))
            self.assertFalse(os.path.exists(self.path(n + ".xml")))

    def test_shots_csv_with_a_bom(self):
        p = self.write("s.csv", "﻿easting,northing,desc\n101,198,pin é\n")
        self.assertEqual(D.read_shots(p, (100.0, 200.0)), [("pin é", 1.0, 2.0)])
        p = self.write("t.csv", "﻿x,z\n1,2\n")
        self.assertEqual(D.read_shots(p, (0.0, 0.0)), [("SHOT1", 1.0, 2.0)])
        p = self.write("u.csv", "x,z,desc\n1,2,café\n".encode("cp1252"))
        self.assertEqual(D.read_shots(p, (0.0, 0.0))[0][0], "café")
        for bad in ("x,z\nnan,2\n", "x,z\n1,two\n", "a,b\n1,2\n"):
            with self.assertRaises(SystemExit):
                D.read_shots(self.write("v.csv", bad), (0.0, 0.0))

    def test_two_runs_in_one_second_get_their_own_folders(self):
        a = argparse.Namespace(out=None, dir=self.dir, origin=(0.0, 0.0), log_dir=None)
        with mock.patch.object(D, "datetime") as dt:
            dt.now.return_value = datetime(2026, 12, 13, 1, 2, 3)
            names = [os.path.basename(D.run_prefix(a, "Flower Hill", "here_2m")) for _ in range(3)]
        self.assertEqual(names, ["flower_hill_here_2m_20261213-010203" + s for s in ("", "-2", "-3")])


class Arguments(Base):
    def run_main(self, *argv, heights=None):
        err = io.StringIO()
        with mock.patch.object(sys, "argv", ["dt_survey.py", *argv]), contextlib.redirect_stderr(err), \
                mock.patch.object(D.Game, "heights", lambda g, pts: heights(pts)), \
                self.assertRaises(SystemExit) as cm:
            D.main()
        return f"{cm.exception} {err.getvalue()}"

    def setUp(self):
        super().setUp()
        os.mkdir(self.path("mods"))
        self.write(os.path.join("mods", "modloader.log"), "")

    def test_rejected_before_anything_is_written(self):
        common = ["--game", self.dir, "--dir", self.path("surveys")]
        for bad in ("0", "-1", "nan", "inf"):
            self.assertIn("--spacing", self.run_main("area", "0", "0", "9", "9", "--spacing", bad, *common))
        self.assertIn("--batch", self.run_main("area", "0", "0", "9", "9", "--batch", "0", *common))
        self.assertIn("four numbers", self.run_main("area", "0", "0", "9", "x", *common))
        self.assertIn("four numbers", self.run_main("area", "0", "0", "9", *common))
        self.assertIn("2 x 2", self.run_main("area", "0", "0", "1", "1", "--spacing", "5", *common))
        self.assertIn("2 million", self.run_main("area", "0", "0", "9", "9", "--spacing", "1e-9", *common))
        self.assertIn("has ground", self.run_main("area", "0", "0", "9", "9", *common,
                                                  heights=lambda pts: [None] * len(pts)))
        self.assertFalse(os.path.exists(self.path("surveys")))


class FakeGame(Base):
    def setUp(self):
        super().setUp()
        os.mkdir(self.path("mods"))
        self.log = self.write(os.path.join("mods", "modloader.log"), "old\n")
        self.game = D.Game(self.dir, timeout=3)

    def append(self, text):
        with open(self.log, "a", newline="\n") as f:
            f.write(text)

    def loader(self, pieces):
        """Take the command file, then write the log a piece at a time."""
        def work():
            while not os.path.exists(self.game.cmd):
                time.sleep(0.01)
            os.remove(self.game.cmd)
            for wait, text in pieces:
                time.sleep(wait)
                self.append(text)
        t = threading.Thread(target=work, daemon=True)
        t.start()
        self.addCleanup(t.join, 5)

    def test_player_waits_for_a_late_dump(self):
        self.loader([(0.8, "cmd: dump, tick 5, seat 1, 2 machines\ncmd:   0 walker_1 (1.00, 0.00, 2.0"),
                     (0.4, "0)\ncmd:   1 dozer                    (30.00, 4.00, 50.00)\n")])
        self.assertEqual(self.game.player(), (30.0, 50.0))

    def test_player_without_an_answer(self):
        self.game.timeout = 0.5
        self.loader([])
        with self.assertRaises(SystemExit):
            self.game.player()

    def test_half_written_height_is_not_taken(self):
        self.loader([(0.0, "cmd: ground at (1.00, 2.00) is 1"), (0.8, "2.500\n")])
        self.assertEqual(self.game.heights([(1.0, 2.0)]), [12.5])

    def test_command_taken_just_as_the_wait_times_out(self):
        self.game.timeout = -1
        real = os.remove

        def taken_first(path):
            real(path)
            raise FileNotFoundError(path)
        with mock.patch.object(D.os, "remove", taken_first):
            self.assertEqual(self.game.run(["dump"]), "")


if __name__ == "__main__":
    unittest.main()

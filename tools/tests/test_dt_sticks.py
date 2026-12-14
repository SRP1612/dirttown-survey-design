"""Tests for dt_sticks.py on made-up saves (no game needed):  python -m unittest discover -s tools/tests"""
import contextlib
import io
import os
import struct
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dt_sticks as S  # noqa: E402


def section(sticks_by_colour=None):
    areas = [dict(mode="pad", next_id=2, sticks=[]) for _ in range(8)]
    for colour, n in (sticks_by_colour or {}).items():
        a = areas[S.COLOURS.index(colour)]
        a["sticks"] = [dict(x=10.0 + i, z=20.0, mark=1.0, base=1.0, steps=0, id=2 + i) for i in range(n)]
        a["next_id"] = 2 + n
    return S.build(areas)


def save(sec, before=b"", tag=b"DIGOVRLY"):
    return b"\xee" * 40 + before + sec + struct.pack("<I", 7) + tag + b"\x05" * 64


def quiet(fn, *args, **kw):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        fn(*args, **kw)
    return out.getvalue()


class Base(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.dir = t.name
        p = mock.patch.object(S, "BACKUPS", self.path("backups"))
        p.start()
        self.addCleanup(p.stop)

    def path(self, name):
        return os.path.join(self.dir, name)

    def write(self, name, data):
        with open(self.path(name), "wb") as f:
            f.write(data.encode("utf-8") if isinstance(data, str) else data)
        return self.path(name)

    def read(self, name):
        with open(self.path(name), "rb") as f:
            return f.read()


class FindSticks(unittest.TestCase):
    def test_false_hits_before_the_real_section(self):
        decoys = (section() + b"\xee" * 8) * 6                       # parse fine, but no overlay tag after them
        b = save(section({"red": 3}), before=decoys)
        start, end, areas = S.find_sticks(b)
        self.assertEqual(len(areas[0]["sticks"]), 3)
        self.assertEqual(b[end + 4:end + 12], b"DIGOVRLY")

    def test_single_candidate_still_needs_the_tag(self):
        with self.assertRaises(SystemExit):
            S.find_sticks(save(section({"red": 3}), tag=b"SOMETHIN"))
        with self.assertRaises(SystemExit):
            S.find_sticks(b"\xee" * 40 + section() + b"\xee" * 40)

    def test_empty_section(self):
        _, _, areas = S.find_sticks(save(section()))
        self.assertEqual(sum(len(a["sticks"]) for a in areas), 0)


class Import(Base):
    def setUp(self):
        super().setUp()
        self.src = self.write("in.save", save(section({"red": 2, "blue": 3})))

    def refused(self, csv_text, name="d.csv", **kw):
        dst = self.write("dst.save", b"precious")
        with self.assertRaises(SystemExit) as cm:
            quiet(S.cmd_import, self.src, self.write(name, csv_text), dst, **kw)
        self.assertEqual(self.read("dst.save"), b"precious")
        self.assertFalse(os.path.exists(dst + ".tmp"))
        self.assertFalse(os.path.exists(S.BACKUPS))
        return str(cm.exception)

    def test_bad_coordinates_write_nothing(self):
        head = "colour,mode,easting,northing,elev\n"
        self.assertIn("--origin", self.refused(head + "green,road,523400,4120500,10\n"))
        for row in ("green,road,nan,0,1", "green,road,0,inf,1", "green,road,0,0,nan", "green,road,0,0,1e9"):
            self.assertIn("line 2", self.refused(head + row + "\n"))
        self.assertIn("not a number", self.refused(head + "green,road,abc,0,1\n"))
        self.assertIn("not a number", self.refused(head + "green,road,,0,1\n"))
        self.assertIn("needs colour", self.refused("colour,mode,easting,elev\ngreen,road,1,1\n"))
        self.refused("colour,mode,x,z,elev\ngreen,road,99999.9999,0,1\n", force=True)   # rounds to 100000 as f32

    def test_too_many_of_one_colour_even_with_force(self):
        rows = "".join(f"green,road,{i % 100},0,1\n" for i in range(4097))
        self.assertIn("nothing written", self.refused("colour,mode,x,z,elev\n" + rows, force=True))

    def test_origin_makes_real_world_coordinates_fit(self):
        d = self.write("d.csv", "colour,mode,easting,northing,elev\ngreen,road,523410,4120520,10\n")
        quiet(S.cmd_import, self.src, d, self.path("out.save"), origin=(523400.0, 4120500.0))
        g = S.find_sticks(self.read("out.save"))[2][S.COLOURS.index("green")]["sticks"]
        self.assertEqual((g[0]["x"], g[0]["z"]), (10.0, -20.0))

    def test_backups_in_one_second_do_not_overwrite(self):
        dst = self.write("dst.save", self.read("in.save"))
        d = self.write("d.csv", "colour,mode,x,z,elev\ngreen,road,1,1,1\n")
        for _ in range(3):
            quiet(S.cmd_import, self.src, d, dst)
        self.assertEqual(len(os.listdir(S.BACKUPS)), 3)

    def test_free_colours_with_keep(self):
        rows = "".join(f"green,road,{i},0,1\n" for i in range(300))
        d = self.write("d.csv", "colour,mode,x,z,elev\n" + rows)
        out = io.StringIO()
        with contextlib.redirect_stdout(out), self.assertRaises(SystemExit):
            S.cmd_import(self.src, d, self.path("out.save"), keep=True)
        free = out.getvalue().split("colours with no sticks in the save: ")[1]
        self.assertEqual(free.split(")")[0], "yellow, black, purple, pink, cyan")


class Design(Base):
    def xml(self, body, name="Green"):
        return self.write("d.xml", f'<?xml version="1.0"?><LandXML><PlanFeature name="{name}">{body}'
                                   f"</PlanFeature></LandXML>")

    def line(self, a, b):
        return f"<Line><Start>{a}</Start><End>{b}</End></Line>"

    def rows(self, path):
        out = []
        quiet(lambda: out.extend(S.read_design(path, (0.0, 0.0))))
        return [r for _, r in out]

    def test_nearly_closed_is_a_pad(self):
        body = (self.line("0 0 1", "0 10 1") + self.line("0 10 1", "10 10 1")
                + self.line("10 10 1", "0.0001 0 1"))
        r = self.rows(self.xml(body))
        self.assertEqual((len(r), r[0]["mode"]), (3, "pad"))
        self.assertEqual(self.rows(self.xml(self.line("0 0 1", "0 10 1")))[0]["mode"], "road")

    def test_radius_column_is_optional(self):
        new = self.rows(self.write("n.csv", "colour,mode,x,z,elev,radius\nblack,road,0,0,1,\nblack,road,9,0,1,25\n"
                                            "black,road,20,0,1,abc\n"))
        self.assertEqual([r["radius"] for r in new], [None, 25.0, None])
        old = self.rows(self.write("o.csv", "colour,mode,x,z,elev\nblack,road,0,0,1\n"))
        self.assertEqual((old[0]["radius"], old[0]["elev"]), (None, "1"))

    def test_pad_wins_over_road(self):
        for name in ("Green Road Pad", "green pad by the road", "GreenPadRoad"):
            self.assertEqual(S.name_to_area(name), ("green", "pad"))

    def test_broken_xml_says_what_is_wrong(self):
        for body in ("<Line><End>0 0 1</End></Line>", "<Line><Start/><End>0 0 1</End></Line>",
                     self.line("a b c", "0 0 1"), self.line("0 0", "0 9"), "<PntList3D/>", "<Line>"):
            with self.assertRaises(SystemExit):
                self.rows(self.xml(body))
        r = self.rows(self.xml("<PntList3D/>" + self.line("0 0 1", "0 10 1")))
        self.assertEqual(len(r), 2)

    def test_arc_after_a_joint_takes_its_elevation(self):
        arc = '<Curve rot="ccw"><Start>0 10</Start><Center>20 10</Center><End>20 30 5</End></Curve>'
        r = self.rows(self.xml(self.line("0 0 5", "0 10 5") + arc))
        self.assertTrue(all(q["elev"] == 5 for q in r))


class CommandLine(Base):
    def fails(self, argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(out), \
                self.assertRaises(SystemExit) as cm:
            S.main(argv)
        self.assertEqual(cm.exception.code, 2)
        return out.getvalue()

    def test_argument_errors(self):
        base = ["import", "a.save", "d.csv", "b.save"]
        self.assertIn("--origin", self.fails(base + ["--origin"]))
        self.assertIn("--origin", self.fails(base + ["--origin", "1"]))
        self.assertIn("--origin", self.fails(base + ["--origin", "a", "b"]))
        for extra in (["--only"], ["--only", ""], ["--only", ","], ["--only", "mauve"]):
            self.assertIn("--only", self.fails(base + extra))
        self.assertIn("--kep", self.fails(base + ["--kep"]))
        self.assertIn("got 4", self.fails(base + ["extra"]))
        self.fails(["list"])
        self.fails(["nonsense"])

    def test_options_parse(self):
        paths, opt = S.parse_import(["--keep", "a", "b", "c", "--origin", "-5", "7", "--only", "Green,black"])
        self.assertEqual(paths, ["a", "b", "c"])
        self.assertEqual(opt, dict(keep=True, origin=(-5.0, 7.0), only=["green", "black"], force=False))


if __name__ == "__main__":
    unittest.main()

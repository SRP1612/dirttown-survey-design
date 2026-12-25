"""Build orchestration regressions without requiring MSVC or a game installation."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

MOD = Path(__file__).resolve().parents[1] / "mod"
sys.path.insert(0, str(MOD))
sys.path.insert(0, str(MOD / "tests"))
import native_build as native
import memory_tests
import native_tests


class NativeBuildTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.addCleanup(os.chdir, Path.cwd())
        os.chdir(tmp.name)
        self.root = Path.cwd()

    def test_cache_tracks_headers_flags_compiler_and_corruption(self):
        src = Path("vendor") / native.IMGUI
        src.mkdir(parents=True)
        config = Path("vendor/sdk/imconfig_game.h")
        config.parent.mkdir()
        config.write_bytes(b"config")
        header = src / "imgui.h"
        header.write_bytes(b"v1")
        for unit in native.UNITS:
            (src / (unit + ".cpp")).write_bytes(b"cpp")
        compiler = self.root / "cl.exe"
        compiler.write_bytes(b"msvc")
        out = Path("build/imgui")

        def fake_compile(*args):
            for unit in native.UNITS:
                (out / (unit + ".obj")).write_bytes(b"good")

        cache = self.root / "cache"
        with patch.dict(os.environ, SD_BUILD_CACHE=str(cache), CL="", _CL_=""), \
                patch.object(native.shutil, "which", return_value=str(compiler)), \
                patch.object(native, "run", side_effect=fake_compile) as cl:
            objects = native.imgui(out)
            objects[0].unlink()
            native.imgui(out)
            self.assertEqual(objects[0].read_bytes(), b"good")
            self.assertEqual(cl.call_count, 1)
            next(cache.glob("*.zip")).write_bytes(b"truncated")
            native.imgui(out)
            self.assertEqual(cl.call_count, 2)
            for i, path in enumerate([config, header, compiler, src / "imgui.cpp"], 3):
                path.write_bytes(b"v2")
                native.imgui(out)
                self.assertEqual(cl.call_count, i)
            native.imgui(out, flags=["/Od"])
            self.assertEqual(cl.call_count, 7)
            with patch.dict(os.environ, SD_BUILD_CACHE="off"):
                native.imgui(out)
            self.assertEqual(cl.call_count, 8)

    def test_only_all_shares_a_fresh_object(self):
        obj = Path("build/standalone/survey_design.obj")
        dest = Path("build/complete/build/v4/survey_design.obj")
        dest.parent.mkdir(parents=True)
        dest.write_bytes(b"stale")

        def record(*args):
            if "src/survey_design.cpp" in args and "/DSURVEY_STANDALONE" in args:
                obj.write_bytes(b"fresh")

        with patch.object(native, "imgui", return_value=[]), patch.object(native, "run", side_effect=record) as cmd:
            native.build("all", "abc")
            compiles = [call.args for call in cmd.call_args_list if "src/survey_design.cpp" in call.args]
            self.assertEqual(len(compiles), 2)
            self.assertEqual(sum("/DSURVEY_STANDALONE" in c for c in compiles), 1)
            self.assertEqual(dest.read_bytes(), b"fresh")
            link, = [call.args for call in cmd.call_args_list if obj in call.args]
            start = link.index(obj)
            self.assertEqual([p.name for p in link[start:start+4]],
                             ["survey_design.obj", "runtime.obj", "mod_config.obj", "proxy.obj"])
            cmd.reset_mock()
            native.build("complete", "def")
            self.assertTrue(any(f"/Fo{dest}" in c.args for c in cmd.call_args_list))

    def test_worker_failure_stops_the_build(self):
        def fail_plugin(*args):
            if "src/survey_design.cpp" in args and "/DSURVEY_STANDALONE" not in args:
                raise subprocess.CalledProcessError(1, args)

        with patch.object(native, "imgui", return_value=[]), patch.object(native, "run", side_effect=fail_plugin):
            with self.assertRaises(subprocess.CalledProcessError):
                native.build("both", "abc")

    def test_compile_or_test_failure_propagates(self):
        Path("tests").mkdir()
        Path("tests/a_test.cpp").touch()
        for stage in ("compile", "execute"):
            def fail(args, **kwargs):
                compiling = args[0] == "cl"
                if compiling:
                    native_tests.exe("a_test").touch()
                if stage == "compile":
                    self.assertTrue(compiling, "ran a stale test executable")
                return subprocess.CompletedProcess(args, int((stage == "compile") == compiling), b"")

            with self.subTest(stage=stage), patch.object(native_tests, "imgui", return_value=[]), \
                    patch.object(subprocess, "run", side_effect=fail), patch("sys.stdout", buffer=io.BytesIO()), \
                    self.assertRaisesRegex(SystemExit, "FAILED: a_test.cpp"):
                native_tests.main("a_test")

    def test_failed_compile_leaves_nothing_to_run(self):
        Path("tests/build").mkdir(parents=True)
        Path("tests/a_test.cpp").touch()
        Path("tests/mapview_test.cpp").touch()
        native_tests.exe("a_test").write_bytes(b"stale")
        broken = subprocess.CompletedProcess([], 1, b"")
        with patch.object(native_tests, "UI", ()), patch.object(native_tests, "imgui", return_value=[]), \
                patch.object(subprocess, "run", return_value=broken) as run, \
                patch("sys.stdout", buffer=io.BytesIO()):
            with self.assertRaisesRegex(SystemExit, "BUILD FAILED"):
                native_tests.main("compile")
            run.reset_mock()
            with self.assertRaisesRegex(SystemExit, "Not compiled: a_test"):
                native_tests.main("run")
            run.assert_not_called()

    def test_asserts_stay_on_in_tests_that_use_them(self):
        self.assertNotIn("/DNDEBUG", native_tests.ui_flags("#include <cassert>\n"))
        self.assertEqual(native_tests.ui_flags("#include <cstdio>\n"), native.FLAGS)

    def test_memory_check_reports_every_failure(self):
        Path("tests").mkdir()
        for name in ("a_test", "b_test", "c_test"):
            Path(f"tests/{name}.cpp").touch()
        report = b"noise\n==1==ERROR: AddressSanitizer: heap-use-after-free\n#0 main"

        def execute(args, **kwargs):
            if args[0] == "cl":
                return int("tests/b_test.cpp" in args), b"b.cpp(1): error C2065"
            self.assertNotEqual(Path(args[0]).stem, "b_test", "ran a test that did not compile")
            return int(Path(args[0]).stem == "a_test"), report

        for name, ok in ((None, False), ("a_test", False), ("c_test", True)):
            with self.subTest(name=name), patch.object(memory_tests, "WHOLE_MOD", ()), \
                    patch.object(memory_tests, "execute", side_effect=execute), \
                    redirect_stdout(io.StringIO()) as out:
                self.assertEqual(memory_tests.main(name), not ok)
            if name is None:
                self.assertIn("FAILED: a_test\n==1==ERROR: AddressSanitizer", out.getvalue())
                self.assertIn("FAILED: b_test\nb.cpp(1): error C2065", out.getvalue())

    def test_memory_check_keeps_asserts_and_instruments_everything(self):
        for flags in (memory_tests.SMALL, memory_tests.FULL):
            self.assertIn("/fsanitize=address", flags)
            self.assertNotIn("/DNDEBUG", flags)

    def test_unlisted_map_case_is_refused(self):
        source = "static void TestOne() {\n}\nstatic void TestTwo(bool on) {\n}\nCASE(TestOne),\n"
        with self.assertRaisesRegex(SystemExit, "kCases.*: TestTwo$"):
            native_tests.check_map_cases(source)
        native_tests.check_map_cases(source + "TestTwo(true);")

    def test_every_map_case_runs_and_must_report(self):
        Path("tests/build").mkdir(parents=True)
        Path("tests/a_test.cpp").touch()
        for name in ("a_test", *native_tests.UI):
            native_tests.exe(name).touch()
        cases = ["TestOne", "TestTwo(false)", "TestPenRoad"]
        for bad, code, text in ((None, 0, b""), ("TestTwo(false)", 1, b"FAIL line 1"), ("TestTwo(false)", 0, b"")):
            ran = []

            def run(args, **kwargs):
                name, case = Path(args[0]).stem, args[1] if len(args) > 1 else None
                if case == "--list":
                    return subprocess.CompletedProcess(args, 0, "\n".join(cases))
                ran.append((name, case))
                if case and case == bad:
                    return subprocess.CompletedProcess(args, code, text)
                return subprocess.CompletedProcess(args, 0, b"mapview: 2 checks, 0 failed\n")

            with self.subTest(bad=bad, code=code), patch.object(subprocess, "run", side_effect=run), \
                    redirect_stdout(io.TextIOWrapper(io.BytesIO(), write_through=True)) as out:
                if bad:
                    with self.assertRaisesRegex(SystemExit, r"FAILED: mapview_test.cpp TestTwo\(false\)"):
                        native_tests.main("run")
                    self.assertNotIn(("map_draw_perf_test", None), ran)
                else:
                    native_tests.main("run")
                    self.assertEqual({c for n, c in ran if n == "mapview_test"}, set(cases))
                    self.assertEqual(ran[-1], ("map_draw_perf_test", None))
                    self.assertEqual(len(ran), len(cases) + len(native_tests.UI))
                    self.assertIn(b"mapview: 6 checks, 0 failed (3 cases)", out.buffer.getvalue())


if __name__ == "__main__":
    unittest.main()

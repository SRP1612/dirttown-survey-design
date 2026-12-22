"""Build orchestration regressions without requiring MSVC or a game installation."""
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
                if stage == "compile":
                    self.assertTrue(compiling, "ran a stale test executable")
                return subprocess.CompletedProcess(args, int((stage == "compile") == compiling), b"")

            with self.subTest(stage=stage), patch.object(native_tests, "imgui", return_value=[]), \
                    patch.object(subprocess, "run", side_effect=fail), patch("sys.stdout", buffer=io.BytesIO()), \
                    self.assertRaisesRegex(SystemExit, "FAILED: a_test.cpp"):
                native_tests.main("a_test")


if __name__ == "__main__":
    unittest.main()

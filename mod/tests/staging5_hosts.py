"""Compare the unmodified and integrated loader in a synthetic EXE, never a game."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import tomllib

if not __debug__ or len(sys.argv) != 2:
    raise SystemExit("Pass path to the unmodified v4.1.7 source build with assertions enabled")
mod = Path(__file__).resolve().parents[1]
build = mod / "build"
clean = Path(sys.argv[1]).resolve()
manifest = tomllib.loads((mod / "mod.toml").read_text("utf-8"))
assert manifest["loader"] == "4.1.7" and manifest["game"] == ["d92831bb5c11"]
assert set(manifest["events"]) == {"frame", "tick"}
source = (clean / "tests/host.cpp").read_text()
assert source.count("abc123def456") == 2
assert 'strcmp(version(), "4.1.7")' in source

for game in ("d92831bb5c11", "b9b1e6c63227", "8bc760ee0dcf", "778e4f870e24"):
    with tempfile.TemporaryDirectory(dir=build) as folder:
        folder = Path(folder)
        cpp = source.replace("abc123def456", '" "' + game).replace("../sdk/modloader.h", "modloader.h")
        (folder / "host.cpp").write_text(cpp)
        subprocess.run(["cl", "/nologo", "/MT", "/EHsc", "/std:c++20", "/I" + str(clean / "sdk"),
                        "host.cpp"], cwd=folder, check=True)
        for kind, path in (("Plugin", clean), ("Complete", build / "complete")):
            root = folder / kind
            mods = root / "mods"
            plugin = mods / "survey_design"
            plugin.mkdir(parents=True)
            shutil.copyfile(folder / "host.exe", root / "host.exe")
            shutil.copyfile(path / "build/v4/version.dll", root / "version.dll")
            shutil.copyfile(mod / "mod.toml", plugin / "mod.toml")
            shutil.copyfile(build / "survey_design.dll", plugin / "survey_design.dll")
            (root / "check-sdk").touch()
            size = (root / "host.exe").stat().st_size
            assert size < 31951640
            # Pre-record the expected one-time loader notices in the disposable profile.
            (mods / "modloader_notices.txt").write_text(
                f"build:{size}:{game}|Survey and Design\ngame:{game}|survey_design (made for d92831bb5c11)\n")
            subprocess.run([root / "host.exe"], cwd=root, check=True, timeout=15, capture_output=True,
                           env={**os.environ, "APPDATA": str(root / "app")})
            log = (mods / "modloader.log").read_text(encoding="utf-8")
            assert "Dirt Town Mod Loader 4.1.7" in log and f"Unsupported build {game}" in log, log
            assert "starting built-in" not in log and "ready: frame" not in log and "startup stopped" not in log, log
            if kind == "Complete":
                assert "external S&D suppressed by Complete, built-in inactive" in log and "0 native plugins" in log, log
            elif game == "d92831bb5c11":
                assert "ready survey_design" in log and "1 native plugins" in log, log
                assert "Native plugins skipped" in log, log
            else:
                assert "requires game d92831bb5c11" in log and "0 native plugins" in log, log
            assert (root / "mod_configs/survey_design.ini").exists() == (game == "d92831bb5c11"), log
            print(f"PASS {kind} v4.1.7 {game} discovery and refusal at {size} bytes")

"""Exercise built-in discovery in the upstream fixture, without starting the game."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import tomllib
from zipfile import ZipFile

mod = Path(__file__).resolve().parents[1]
stage = mod / "build/complete"
manifest = tomllib.loads((mod / "mod.toml").read_text("utf-8"))
with tempfile.TemporaryDirectory(dir=stage / "build", prefix="survey-test-") as folder:
    root = Path(folder)
    # A matching id exercises discovery, but the fixture size must reject gameplay.
    # Separate the leading digit from the fixture's preceding C++ NUL escape.
    host = (stage / "tests/host.cpp").read_text().replace("abc123def456", '" "8bc760ee0dcf')
    (root / "host.cpp").write_text(host.replace("../sdk/modloader.h", "modloader.h"))
    subprocess.run(["cl", "/nologo", "/MT", "/EHsc", "/std:c++20", "/I" + str(stage / "sdk"),
                    "host.cpp"], cwd=root, check=True)
    shutil.copyfile(stage / "build/v4/version.dll", root / "version.dll")
    mods = root / "mods"
    mods.mkdir()
    size = (root / "host.exe").stat().st_size
    (mods / "modloader_notices.txt").write_text(f"build:{size}:8bc760ee0dcf|Survey and Design\n")
    configs = root / "mod_configs"

    def launch():
        subprocess.run([root / "host.exe"], cwd=root, env={**os.environ, "APPDATA": str(root / "app")},
                       check=True, timeout=15, stdout=subprocess.PIPE)
        return (mods / "modloader.log").read_text(encoding="utf-8")

    launch()
    assert (configs / "survey_design.ini").is_file()
    (configs / "survey_design.ini").write_text("show hud = F8\n")
    (configs / "mod_loader.ini").write_text("spawner = true\n")

    def check():
        log = launch()
        assert "Survey and Design Complete" in log and "veilednet" in log, log
        assert "game: Dirt Town 0.2.0 8bc760ee0dcf" in log and "survey_design.ini" in log, log
        assert "spawner on" in log and "0 native plugins" in log, log
        assert "Unsupported build" in log and "starting built-in" not in log, log
        settings = (configs / "survey_design.ini").read_text(encoding="utf-8")
        keys = [line.split("=", 1)[0].strip() for line in settings.splitlines()
                if "=" in line and not line.startswith("#")]
        assert all(keys.count(item["name"]) == 1 for item in manifest["setting"]), settings
        assert "show hud = F8" in settings
        for binding in ("show keys = Ctrl+End", "world detail = Ctrl+F2", "show in world = Ctrl+F3",
                        "area survey = Ctrl+F4", "import design = Ctrl+Insert"):
            assert binding in settings.splitlines(), binding
        return log

    check()
    with ZipFile(mods / "extra.zip", "w") as z:
        z.writestr("mods/survey_design/mod.toml", 'name="Duplicate"')
        z.writestr("mods/survey_design/survey_design.dll", "dummy")
    dependent = mods / "dependent"
    dependent.mkdir()
    (dependent / "mod.toml").write_text('name="Dependent"\nrequires=["survey_design"]\n')
    log = check()
    assert "Survey and Design is built into Complete" in log and "ready dependent" in log, log
    (mods / "extra.zip").unlink()
    renamed = mods / "renamed"
    renamed.mkdir()
    (renamed / "survey_design.dll").write_bytes(b"dummy")
    (renamed / "mod.toml").write_text('name="Duplicate"')
    assert "Survey and Design is built into Complete" in check()
    print("PASS first launch, embedded settings, duplicate suppression, dependencies, spawner option and game build guard")

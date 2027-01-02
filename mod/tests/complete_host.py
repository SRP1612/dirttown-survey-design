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


def check_host(folder, game_id, supported):
    root = Path(folder)
    # A matching id exercises discovery, but the fixture size must reject gameplay.
    # Separate the leading digit from the fixture's preceding C++ NUL escape.
    host = (stage / "tests/host.cpp").read_text().replace("abc123def456", '" "' + game_id)
    (root / "host.cpp").write_text(host.replace("../sdk/modloader.h", "modloader.h"))
    subprocess.run(["cl", "/nologo", "/MT", "/EHsc", "/std:c++20", "/I" + str(stage / "sdk"),
                    "host.cpp"], cwd=root, check=True)
    shutil.copyfile(stage / "build/v4/version.dll", root / "version.dll")
    mods = root / "mods"
    mods.mkdir()
    size = (root / "host.exe").stat().st_size
    (mods / "modloader_notices.txt").write_text(f"build:{size}:{game_id}|Survey and Design\nnewer|future@4.1.8\n")
    configs = root / "mod_configs"

    def launch():
        subprocess.run([root / "host.exe"], cwd=root, env={**os.environ, "APPDATA": str(root / "app")},
                       check=True, timeout=15, stdout=subprocess.PIPE)
        return (mods / "modloader.log").read_text(encoding="utf-8")

    loader_ini = configs / "mod_loader.ini"
    first = launch()
    assert f"game: Dirt Town 0.2.0 {game_id}" in first and "starting built-in" not in first, first
    if not supported:
        assert not (configs / "survey_design.ini").exists(), first
        print("PASS no built-in S&D declared for", game_id)
        return
    assert "spawner on" in first
    assert "spawner = true" in loader_ini.read_text()
    survey_ini = configs / "survey_design.ini"
    mode = next(s["default"] for s in manifest["setting"] if s["name"] == "playtest mode")
    assert f"playtest mode = {mode}" in survey_ini.read_text(encoding="utf-8").splitlines()
    assert "experimental guest bake" not in survey_ini.read_text(encoding="utf-8")
    survey_ini.write_text("show hud = F8\n")
    loader_ini.write_text("spawner = false\n")

    def check(recorder="off"):
        log = launch()
        assert "Survey and Design Complete" in log and "Dirt Town Mod Loader 4.1.7" in log and "veilednet" in log, log
        assert f"game: Dirt Town 0.2.0 {game_id}" in log and "survey_design.ini" in log, log
        assert "spawner off" in log and "spawner = false" in loader_ini.read_text() and "0 native plugins" in log, log
        assert "Unsupported build" in log and "starting built-in" not in log, log
        settings = survey_ini.read_text(encoding="utf-8")
        keys = [line.split("=", 1)[0].strip() for line in settings.splitlines()
                if "=" in line and not line.startswith("#")]
        assert all(keys.count(item["name"]) == 1 for item in manifest["setting"]), settings
        assert "show hud = F8" in settings
        assert "async save io = off" in settings.splitlines()
        assert "external diagnostics = off" in settings.splitlines()
        for binding in ("debug bookmark = Alt+End", f"playtest mode = {recorder}", "debug sample hz = 5", "debug limit mb = 64",
                        "show keys = Ctrl+End", "cycle slip = Ctrl+Shift+Home", "world detail = Ctrl+F2", "show in world = Ctrl+F3",
                        "add point here = Alt+Insert", "cycle limiter = Alt+F5", "zero stake road = Ctrl+F1",
                        "area survey = Ctrl+F4", "machine inspector = Alt+I", "choose machine = Alt+V", "return to machine = Alt+Home",
                        "cycle machine forward = Alt+PageDown", "cycle machine backward = Alt+PageUp", "import design = Ctrl+Insert"):
            assert binding in settings.splitlines(), binding
        return log

    check(recorder=mode)
    survey_ini.write_text("show hud = F8\nexperimental guest bake = off\nplaytest mode = off\n")
    with ZipFile(mods / "extra.zip", "w") as z:
        z.writestr("mods/survey_design/mod.toml", 'name="Duplicate"')
        z.writestr("mods/survey_design/survey_design.dll", "dummy")
    dependent = mods / "dependent"
    dependent.mkdir()
    (dependent / "mod.toml").write_text('name="Dependent"\nloader="4.1.7"\nrequires=["survey_design"]\n')
    future = mods / "future"
    future.mkdir()
    (future / "mod.toml").write_text('name="Future"\nloader="4.1.8"\n')
    log = check()
    assert "skip future: needs loader 4.1.8" in log and "ready future" not in log, log
    assert "Survey and Design is built into Complete" in log and "ready dependent" in log, log
    (mods / "extra.zip").unlink()
    renamed = mods / "renamed"
    renamed.mkdir()
    (renamed / "survey_design.dll").write_bytes(b"dummy")
    (renamed / "mod.toml").write_text('name="Duplicate"')
    assert "Survey and Design is built into Complete" in check()
    print("PASS", game_id, "first launch, embedded settings, duplicate suppression, dependencies, 4.1.7 version gate, F10 default and opt-out and game build guard")


for game_id in ("8bc760ee0dcf", "d92831bb5c11", "778e4f870e24", "abc123def456"):
    with tempfile.TemporaryDirectory(dir=stage / "build", prefix="survey-test-") as folder:
        check_host(folder, game_id, game_id in ("8bc760ee0dcf", "d92831bb5c11"))

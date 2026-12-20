"""Exercise both downloads on a disposable copy of the public executable."""
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile

builder = runpy.run_path(str(Path(__file__).resolve().parents[1] / "complete/package.py"))
exe = Path(sys.argv[1] if len(sys.argv) > 1 else
           r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe")


def run(folder, message, success=False, action='Install'):
    result = subprocess.run(["cmd.exe", "/d", "/c", ".\\" + action + ".cmd"], cwd=folder, input="\n",
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
    if (result.returncode == 0) != success or message not in result.stdout:
        raise AssertionError(result.stdout)


with TemporaryDirectory(prefix="S&D Complete [test] ") as tmp:
    root = Path(tmp)
    complete, plugin = builder["package"](root / "downloads")
    game = root / "Dirt Town"
    game.mkdir()
    dll = game / "version.dll"
    dll.write_bytes(b"someone else's loader")
    with ZipFile(plugin) as z:
        assert all(n.startswith("mods/survey_design/") for n in z.namelist())
        assert [n for n in z.namelist() if n.endswith(".dll")] == ["mods/survey_design/survey_design.dll"]
        assert b"veilednet" in z.read("mods/survey_design/docs/LICENSE.txt")
        assert z.testzip() is None
    with ZipFile(complete) as z:
        assert all(n.startswith("SurveyDesign-Complete-") and ".." not in Path(n).parts for n in z.namelist())
        z.extractall(game)
    folder, = game.glob("SurveyDesign-Complete-*")
    assert not list(folder.rglob("*.dll")) and not list(folder.rglob("*.zip"))
    assert b"Copyright (c) 2026 veilednet" in (folder / "licenses/Dirt Town Mod Loader.txt").read_bytes()
    assert (folder / "licenses/Dear ImGui.txt").is_file()
    assert b"veilednet" in (folder / "INSTALL.txt").read_bytes()
    payload = folder / "Complete.bin"
    data = payload.read_bytes()
    assert data == builder["DLL"].read_bytes()
    assert b"starting built-in survey_design" in data and b"ready: frame %d" in data
    assert b"ModLoaderApi" in data and b"spawner menu" in data
    mods = game / "mods"
    run(folder, "Extract the full ZIP")
    (game / "dirttown.exe").write_bytes(b"wrong game")
    run(folder, "Existing version.dll")
    run(folder, "No matching Complete", action="Disable")
    assert dll.read_bytes() == b"someone else's loader" and not mods.exists()
    dll.unlink()
    run(folder, "requires public build")
    shutil.copyfile(exe, game / "dirttown.exe")
    payload.write_bytes(b"broken")
    run(folder, "Package mismatch")
    assert not dll.exists() and not mods.exists()
    payload.write_bytes(data)
    run(folder, "Installed Survey and Design", True)
    assert dll.read_bytes() == data and not mods.exists()
    run(folder, "Complete disabled", True, "Disable")
    assert not dll.exists() and next(folder.glob("Disabled-*.bin")).read_bytes() == data
    mods.mkdir()
    (mods / "survey_design").mkdir()
    run(folder, "Existing S&D plugin")
    (mods / "survey_design").rmdir()
    shutil.copyfile(plugin, mods / "renamed.zip")
    run(folder, "Existing S&D plugin")
    assert not dll.exists()
    (mods / "renamed.zip").rename(mods / "_disabled.zip")
    with ZipFile(mods / "another.zip", "w") as z:
        z.writestr("mods/other/mod.toml", 'name = "Other"')
    configs = game / "mod_configs"
    configs.mkdir()
    ini = configs / "mod_loader.ini"
    ini.write_bytes(b"spawner = true")
    run(folder, "Installed Survey and Design", True)
    run(folder, "Existing version.dll")
    assert ini.read_bytes() == b"spawner = true"
    assert dll.read_bytes() == data and not (mods / plugin.name).exists()
    assert (mods / "_disabled.zip").read_bytes() == plugin.read_bytes()
    assert (mods / "another.zip").exists()
    run(folder, "Complete disabled", True, "Disable")
    assert not dll.exists() and ini.read_bytes() == b"spawner = true"
    print("PASS single integrated DLL, separate plugin, licenses, conflicts, integrity, install, retry and disable")

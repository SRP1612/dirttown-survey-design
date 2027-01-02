"""Exercise the player ZIPs and manual copy/removal in a disposable game folder."""
from hashlib import sha256
from pathlib import Path
import runpy
import shutil
import tempfile
import tomllib
from zipfile import ZipFile

MOD = Path(__file__).resolve().parents[1]
archives = runpy.run_path(str(MOD.parent / "dev/release_archives.py"))


def check(edition, beta=False):
    version = tomllib.loads((MOD / "mod.toml").read_text("utf-8"))["version"]
    with tempfile.TemporaryDirectory(prefix="S&D [manual install] ") as tmp:
        root = Path(tmp)
        plugin = root / "plugin.zip"
        archives["standalone"]["write_plugin"](plugin, beta=beta)
        with ZipFile(plugin) as z:
            archives["check_contents"](z.namelist(), "plugin", beta=beta)
            assert [p for p in z.namelist() if p.endswith(".dll")] == ["mods/survey_design/survey_design.dll"]
            assert all(p.startswith("mods/survey_design/") for p in z.namelist())
            assert b"veilednet" in z.read("mods/survey_design/docs/LICENSE.txt")
            plugin_readme = z.read("mods/survey_design/README.txt").replace(b"**", b"")
            if beta:
                readme = plugin_readme
                assert archives["standalone"]["ONLINE_GUIDE"].encode() in readme
                assert b"GUIDE.pdf" not in readme
            assert z.testzip() is None

        archive = root / f"{edition}.zip"
        archives["EDITIONS"][edition](archive, version, beta=beta)
        archives["check_edition"](archive, edition, version, beta=beta)
        game = root / "Dirt Town"
        game.mkdir()
        (game / "dirttown.exe").touch()
        dll = game / "version.dll"
        dll.write_bytes(b"existing loader")
        with ZipFile(archive) as z:
            assert z.testzip() is None
            assert all(".." not in Path(p).parts for p in z.namelist())
            z.extractall(game)  # Even accidental extraction here leaves another loader alone.
        assert dll.read_bytes() == b"existing loader"
        folder, = game.glob(f"SurveyDesign-{edition.title()}-{version}-*")
        payload = folder / "version.dll"
        data = payload.read_bytes()
        readme = (folder / "README.txt").read_text("utf-8")
        if beta:
            assert archives["standalone"]["ONLINE_GUIDE"] in readme and "GUIDE.pdf" not in readme
        for target in ("public 27535554", "staging5", "27700264"):
            assert target in readme and target.encode() in plugin_readme, target
        assert "Never overwrite" in readme and "dirttown.exe" in readme
        assert sha256(data).hexdigest() in readme and ".cmd" not in readme.lower()
        assert ("Survey and Design " + edition.title()).encode("utf-16le") in data
        assert b"veilednet" in (folder / "LICENSE.txt").read_bytes()
        if edition == "complete":
            assert data == archives["complete"]["DLL"].read_bytes()
            assert b"starting built-in survey_design" in data and b"ready: frame %d" in data
            assert b"ModLoaderApi" in data and b"spawner menu" in data
            license_text = (folder / "licenses/Dirt Town Mod Loader.txt").read_bytes()
            assert b"Copyright (c) 2026 veilednet" in license_text
            assert license_text == (archives["complete"]["STAGE"] / "LICENSE").read_bytes()
            assert b"DT-MOD-LOADER-VERSION=4.1.7;" in data and "4.1.7" in readme
            assert (folder / "licenses/Dear ImGui.txt").is_file()
        else:
            assert data == (MOD / "build/standalone/version.dll").read_bytes()

        dll.rename(root / "old-loader.dll")
        shutil.copyfile(payload, dll)
        assert dll.read_bytes() == data and not (game / "mods").exists()
        ini = game / "mod_configs/survey_design.ini"
        ini.parent.mkdir()
        ini.write_bytes(b"show map = Alt+M")
        dll.rename(root / "version.dll")
        assert not dll.exists() and ini.read_bytes() == b"show map = Alt+M"
        assert (root / "old-loader.dll").read_bytes() == b"existing loader"
        print(f"PASS {edition} ZIP, DLL identity, checksum, notices, extraction, copy and removal")

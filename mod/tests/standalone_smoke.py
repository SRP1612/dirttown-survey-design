"""Offline checks with an installed staging5 game as read-only data. Never start Dirt Town."""
from pathlib import Path
import hashlib
import json
import os
import zipfile
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib

# SD_GAME_EXE points at a saved copy of the staging5 executable while Steam stays on public. The digest below still applies.
game = Path(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("SD_GAME_EXE") or r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe").resolve()
image = game.read_bytes()
digest = hashlib.sha256(image).hexdigest()
ids = sorted(set(re.findall(rb"([0-9a-f]{12})\x00(\d+\.\d+\.\d+)\x00", image)))
print(f"Game {len(image)} bytes, SHA-256 {digest}", flush=True)
for build_id, version in ids:
    print(f"Embedded build {build_id.decode()} ({version.decode()})", flush=True)
del image
if digest != "e657244cd510d797dbb0f9dce853051fdbb509ecb1f228be1060a4d8a7b14dcc":
    sys.exit("Requires an unmodified staging5 d92831bb5c11 executable")
build = Path(__file__).resolve().parents[1] / "build"
out = build / "standalone"
settings = tomllib.loads((build.parent / "mod.toml").read_text(encoding="utf-8"))["setting"]
mode = next(s["default"] for s in settings if s["name"] == "playtest mode")
for kind in ["standalone", "plugin"]:
    with tempfile.TemporaryDirectory(prefix="S&D test ") as folder:
        root = Path(folder)
        host = root / "test.exe"
        shutil.copyfile(out / "test.exe", host)
        # DtGameInit checks the current process's image file length in addition to the build id.
        with host.open("ab") as f:
            f.truncate(game.stat().st_size)
        shutil.copyfile(out / ("version.dll" if kind == "standalone" else "test_host.dll"), root / "version.dll")
        if kind == "plugin":
            shutil.copyfile(build / "survey_design.dll", root / "survey_design.dll")
        else:
            subprocess.run([host, game, "fresh"], cwd=root, timeout=30, check=True,
                           env={**os.environ, "APPDATA": str(root/"app")})
            fresh = (root / "mod_configs/survey_design.ini").read_text(encoding="utf-8").splitlines()
            assert f"playtest mode = {mode}" in fresh and "debug bookmark = Alt+End" in fresh

        controls = root / "mod_configs/survey_design/controllers.ini"
        controls.parent.mkdir(parents=True, exist_ok=True)
        controls.write_text("follow curves=00112233445566778899AABBCCDDEEFF/3\n"
                            "follow curves=00112233445566778899AABBCCDDEE00/5\n"
                            "nearest stake=00112233445566778899AABBCCDDEE00/3\n"
                            "show keys=00112233445566778899AABBCCDDEEFF/3\n"
                            "show map=bad\nunknown=00112233445566778899AABBCCDDEEFF/4\n")
        (root / "mod_configs/survey_design.ini").write_text("show hud = F8\nshow map = Alt+M\narea survey = none\nplaytest mode = off\n")
        manifest = 'format=2\nversion=1\n[[item]]\nid="{}"\nfile="tool.toml"\n'
        tool = '[[body]]\nname="bucket"\ncut={{face={{width={}}}}}\n[hooks]\n'
        for path, item in [("workshop-mods/123", "a"), ("mods/manual pack", "b"), ("untrusted", "ignored")]:
            pack = root / "app/Dirt Town/42" / path
            pack.mkdir(parents=True)
            (pack / "mod.toml").write_text(manifest.format(item))
            (pack / "tool.toml").write_text(tool.format(2.15))
        downloads = root / "zip folder"
        downloads.mkdir()
        for item, prefix, method in [("a", "", zipfile.ZIP_STORED), ("c", "mod/", zipfile.ZIP_DEFLATED)]:
            with zipfile.ZipFile(downloads / (item + ".zip"), "w", method) as z:
                z.writestr(prefix+"mod.toml", manifest.format(item))
                z.writestr(prefix+"tool.toml", tool.format(4.5))
        with zipfile.ZipFile(downloads / "invalid.zip", "w") as z:
            z.writestr("../mod.toml", manifest.format("invalid"))
        with zipfile.ZipFile(downloads / "large.zip", "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("mod.toml", manifest.format("large"))
            z.writestr("tool.toml", tool.format(4.5) + " " * 65536)
        with zipfile.ZipFile(downloads / "loader.zip", "w") as z:
            z.writestr("mod.toml", 'name="DLL only"')
            z.writestr("plugin.dll", b"dummy")
        with (root / "mod_configs/survey_design.ini").open("a") as settings:
            settings.write(f"vehicle zip folder = {downloads}\n")
        profiles = root / "mod_configs/survey_design/vehicle_profiles"
        profiles.mkdir(exist_ok=True)
        local = profiles / "old.sdcal"
        local.write_bytes(b"existing measurements")
        run = subprocess.run([host, game, kind], cwd=root, timeout=30, env={**os.environ, "APPDATA": str(root/"app")})
        log = (root / "survey_design.log").read_text()
        if run.returncode:
            print(log[-1500:])
            sys.exit(f"{kind} failed with {run.returncode}")
        detected = json.loads((profiles / "detected.json").read_text(encoding="utf-8"))
        offline = json.loads((profiles / "candidates.json").read_text(encoding="utf-8"))
        assert set(detected["profiles"]) == {"a", "b"}, detected
        assert detected["profiles"]["b"]["source"] == "manual"
        assert set(offline["profiles"]) == {"a", "c"}, offline
        assert offline["unresolved"].keys() == {"large"} and offline["skipped"] >= 2
        for report, width in [(detected, 2.15), (offline, 4.5)]:
            assert report["profiles"]["a"]["implement"]["cut_faces"]["bucket"]["width_m"] == width
        assert local.read_bytes() == b"existing measurements" and not (root / "mod.toml").exists()
        ini = (root / "mod_configs/survey_design.ini").read_text(encoding="utf-8")
        assert "show map = Alt+Shift+M" in ini and "area survey = none" in ini and "show hud = F8" in ini
        assert "experimental guest bake" not in ini
        assert log.count("ready: frame 1, ground yes") == (2 if kind == "plugin" else 1)
        assert "S&D F8 excerpt | Standalone |" in log and "map Alt+M" in log
        assert ("S&D F8 excerpt | Plugin |" in log) == (kind == "plugin")
        assert log.count("Loaded 3 controller shortcuts for 2 actions") == 1, log[-1500:]
        assert log.count("machine switch: unavailable") == (2 if kind == "plugin" else 1)
        assert "stick edit found" in log and "world depth: unsupported build or hook failure, using see-through" in log

        # A fresh process rechecks inputs, preserving an identical report and
        # replacing it when a loaded item disappears. Wait on the second report.
        catalog = profiles / "detected.json"
        os.utime(catalog, (1600000000, 1600000000))
        stamp = catalog.stat().st_mtime_ns
        for removed in (False, True):
            if removed:
                (root / "app/Dirt Town/42/mods/manual pack/mod.toml").unlink()
            (profiles / "candidates.json").unlink()
            (root / "mod_configs/survey_design.ini").write_text(
                f"show hud = F8\nshow map = Alt+M\narea survey = none\nplaytest mode = off\nvehicle zip folder = {downloads}\n")
            subprocess.run([host, game, kind], cwd=root, timeout=30, check=True,
                           env={**os.environ, "APPDATA": str(root/"app")})
            assert (catalog.stat().st_mtime_ns == stamp) == (not removed)
            items = json.loads(catalog.read_text(encoding="utf-8"))["profiles"]
            assert set(items) == ({"a"} if removed else {"a", "b"})
            assert local.read_bytes() == b"existing measurements"


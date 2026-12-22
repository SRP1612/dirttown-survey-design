"""Offline checks with an installed public game as read-only data. Never start Dirt Town."""
from pathlib import Path
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile

game = Path(sys.argv[1] if len(sys.argv) > 1 else r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe").resolve()
image = game.read_bytes()
digest = hashlib.sha256(image).hexdigest()
ids = sorted(set(re.findall(rb"([0-9a-f]{12})\x00(\d+\.\d+\.\d+)\x00", image)))
print(f"Game {len(image)} bytes, SHA-256 {digest}", flush=True)
for build_id, version in ids:
    print(f"Embedded build {build_id.decode()} ({version.decode()})", flush=True)
del image
if digest != "9f02cd8c62056b51927afb3ed1f094f2ffa8d0e5589c74083d604a2231cc906c":
    sys.exit("Requires an unmodified public 8bc760ee0dcf executable")
build = Path(__file__).resolve().parents[1] / "build"
out = build / "standalone"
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
            subprocess.run([host, game, "fresh"], cwd=root, timeout=30, check=True)
            assert (root / "mod_configs/survey_design.ini").is_file()

        controls = root / "mod_configs/survey_design/controllers.ini"
        controls.parent.mkdir(parents=True, exist_ok=True)
        controls.write_text("follow curves=00112233445566778899AABBCCDDEEFF/3\n"
                            "nearest stake=00112233445566778899AABBCCDDEE00/3\n"
                            "show keys=00112233445566778899AABBCCDDEEFF/3\n"
                            "show map=bad\nunknown=00112233445566778899AABBCCDDEEFF/4\n")
        (root / "mod_configs/survey_design.ini").write_text("show hud = F8\nshow map = Alt+M\narea survey = none\n")
        run = subprocess.run([host, game, kind], cwd=root, timeout=30)
        log = (root / "survey_design.log").read_text()
        if run.returncode:
            print(log[-1500:])
            sys.exit(f"{kind} failed with {run.returncode}")
        ini = (root / "mod_configs/survey_design.ini").read_text(encoding="utf-8")
        assert "show map = Alt+Shift+M" in ini and "area survey = none" in ini and "show hud = F8" in ini
        assert log.count("ready: frame 1, ground yes") == (2 if kind == "plugin" else 1)
        assert "S&D F8 excerpt | Standalone |" in log and "map Alt+M" in log
        assert ("S&D F8 excerpt | Plugin |" in log) == (kind == "plugin")
        assert log.count("Loaded 2 controller shortcuts") == 1, log[-1500:]
        assert log.count("machine switch: verified game routines") == (2 if kind == "plugin" else 1)
        assert "stick edit found" in log and "world depth: hooks installed" in log


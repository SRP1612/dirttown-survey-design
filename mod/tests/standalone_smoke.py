"""Offline checks with an installed public game as read-only data. Never start Dirt Town."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import sys
import tempfile

game = Path(sys.argv[1] if len(sys.argv) > 1 else r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe").resolve()
if hashlib.sha256(game.read_bytes()).hexdigest() != "c8569b9d05f75550d7adc4ef868e2826fe792bcf194290c20979ca76e01acf35":
    sys.exit("Requires an unmodified public 25c710534b58 executable")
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
        (root / "mod_configs").mkdir()
        (root / "mod_configs/survey_design.ini").write_text("show hud = F8\n")
        run = subprocess.run([host, game, kind], cwd=root, timeout=30)
        log = (root / "survey_design.log").read_text()
        if run.returncode:
            print(log[-1500:])
            sys.exit(f"{kind} failed with {run.returncode}")
        assert log.count("ready: frame 1, ground yes") == (2 if kind == "plugin" else 1)
        assert "stick edit found" in log and "world depth: hooks installed" in log


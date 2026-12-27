"""Exercise the real Plugin with a simulated SDK and Standalone with a linked test host."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

if not __debug__:
    raise SystemExit("Assertions required")
build = Path(__file__).resolve().parents[1] / "build"
out = build / "standalone"
for game, size, reason in (
    ("8bc760ee0dcf", 34397464, "wrong game ID"),
    ("778e4f870e24", 33650456, "wrong game ID"),
    ("b9b1e6c63227", 33545496, "wrong game ID"),
    ("", 31951640, "wrong game ID"),
    ("d92831bb5c11", 31951641, "wrong executable size"),
    ("d92831bb5c11", 31951640, "staging5 profile pending verification"),
):
    with tempfile.TemporaryDirectory(dir=out) as folder:
        root = Path(folder)
        host = root / "refusal.exe"
        shutil.copyfile(out / host.name, host)
        assert host.stat().st_size < size
        with host.open("ab") as f:
            f.truncate(size)
        shutil.copyfile(out / "version.dll", root / "standalone.dll")
        shutil.copyfile(out / "test_host.dll", root / "version.dll")
        shutil.copyfile(build / "survey_design.dll", root / "survey_design.dll")
        subprocess.run([host, game], cwd=root, timeout=20, check=True,
                       env={**os.environ, "APPDATA": str(root / "app")})
        log = (root / "survey_design.log").read_text()
        assert "Unsupported Dirt Town executable. S&D inactive." in log, log
        assert "Plugin | revision" in log and "host 4.1.7" in log, log
        assert f"survey_design: dt_game: {game or '(no id)'} ({size} bytes): {reason}" in log, log
        assert "ready: frame" not in log and not (root / "mod_configs").exists(), log
        print(f"PASS Plugin {game or '(no id)'} {size} ({reason}), linked Standalone constant target ID with size {size} denied")

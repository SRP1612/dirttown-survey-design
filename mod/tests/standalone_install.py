"""Exercise the actual ZIPs and scripts, without installing anything in Steam."""
import hashlib
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
from zipfile import ZipFile

preview = runpy.run_path(str(Path(__file__).resolve().parents[1] / "standalone/preview.py"))
game = Path(sys.argv[1] if len(sys.argv) > 1 else r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\dirttown.exe")
if hashlib.sha256(game.read_bytes()).hexdigest() != preview["PUBLIC"]:
    sys.exit("Requires the public 25c710534b58 executable")
plugin, standalone = preview["package"]()
with ZipFile(plugin) as z:
    assert [p for p in z.namelist() if p.endswith(".dll")] == ["mods/survey_design/survey_design.dll"]
    assert all(p.startswith("mods/survey_design/") for p in z.namelist())
    assert b"veilednet" in z.read("mods/survey_design/docs/LICENSE.txt")
with tempfile.TemporaryDirectory(prefix="S&D install ") as tmp:
    root = Path(tmp)
    exe, dll = root / "dirttown.exe", root / "version.dll"
    sentinel = b"existing loader"
    dll.write_bytes(sentinel)
    with ZipFile(standalone) as z:
        assert not any(p.lower().endswith(".dll") for p in z.namelist())
        z.extractall(root)
    folder, = root.glob("SurveyDesign-Standalone-*")
    payload = folder / "SurveyDesign.bin"
    data = payload.read_bytes()
    assert dll.read_bytes() == sentinel and b"veilednet" in (folder / "LICENSE.txt").read_bytes()

    def run(name, ok, expected):
        result = subprocess.run(["cmd.exe", "/d", "/c", ".\\" + name + ".cmd"], cwd=folder, input="\n",
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
        if (result.returncode == 0) != ok or expected not in result.stdout:
            raise AssertionError(result.stdout)

    exe.write_bytes(b"unknown game")
    run("Install", False, "Existing version.dll")
    run("Disable", False, "No matching")
    assert dll.read_bytes() == sentinel
    dll.unlink()
    run("Install", False, "Unsupported game")
    assert not dll.exists()
    shutil.copyfile(game, exe)
    payload.write_bytes(b"damaged download")
    run("Install", False, "Package mismatch")
    assert not dll.exists()
    payload.write_bytes(data)
    run("Install", True, "standalone installed")
    run("Install", False, "Existing version.dll")
    assert dll.read_bytes() == data
    run("Disable", True, "Standalone disabled")
    assert not dll.exists() and next(folder.glob("Disabled-*.bin")).read_bytes() == data
    print("PASS ZIP layout, notices, loader preservation, unsupported build, damaged package, install and disable")


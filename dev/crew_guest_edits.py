"""Run the guest editor against Crew Lab without building or loading a game DLL."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--guest", type=Path, default=root, help="Checkout with the native guest editor and test ImGui objects")
parser.add_argument("--disabled", action="store_true", help="Disable guest requests in the disposable source copy")
parser.add_argument("--ui", action="store_true", help="Also run guest map and radial tests with the same policy")
args = parser.parse_args()
mod = args.guest.resolve() / "mod"
model = root / "mod/src/crew_lab_edits.h"
driver = root / "mod/tests/crew_guest_edits.cpp"
if not (mod / "src/guest_edit_runtime.h").is_file():
    raise SystemExit("Select a checkout containing guest editing with --guest.")

ui_tests = ["mapview_test", "fpselect_test"] if args.ui else []
sources = [driver, model, mod / "tests/playtest_integration.bat",
           *(mod / f"tests/{name}.cpp" for name in ui_tests)]

def fingerprint():
    digest = hashlib.sha256()
    for path in [*sources, *sorted((mod / "src").rglob("*"))]:
        if path.is_file() and path != model:
            digest.update(path.name.encode() + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    digest.update(model.read_bytes())
    return digest.hexdigest()

with TemporaryDirectory(prefix="sd-crew-edits-") as tmp:
    work = Path(tmp)
    key = fingerprint()
    print("Source SHA-256", key, "disabled override", args.disabled, flush=True)
    shutil.copytree(mod / "src", work / "src")
    shutil.copy2(model, work)
    shutil.copy2(driver, work)
    if ui_tests:
        (work / "tests").mkdir()
        for name in ui_tests:
            shutil.copy2(mod / f"tests/{name}.cpp", work / "tests")
    policy = work / "src/tool_access.h"
    src = policy.read_bytes()
    if src.count(b"kGuestStakeRequests = true") != 1:
        raise SystemExit("Expected enabled guest requests in the selected source checkout.")
    if args.disabled:
        policy.write_bytes(src.replace(b"kGuestStakeRequests = true", b"kGuestStakeRequests = false"))
    (work / "vendor").mkdir()
    shutil.copy2(mod / "vendor/calibration_inflate.h", work / "vendor")
    (work / "build").mkdir()
    for shader in ("world_vs.h", "world_fs.h"):
        shutil.copy2(mod / "build" / shader, work / "build")
    for obj in ("imgui", "imgui_draw", "imgui_tables", "imgui_widgets"):
        shutil.copy2(mod / f"tests/build/imgui/{obj}.obj", work)
    flags = next(line for line in (mod / "tests/playtest_integration.bat").read_text(encoding="utf8").splitlines()
                 if line.startswith("set FLAGS="))
    ui = rf"""
{flags}
cl %FLAGS% /W2 tests\fpselect_test.cpp || exit /b 1
.\fpselect_test.exe || exit /b 1
cl %FLAGS% /W2 tests\mapview_test.cpp imgui*.obj /link user32.lib shell32.lib || exit /b 1
.\mapview_test.exe || exit /b 1
""" if args.ui else ""
    (work / "run.bat").write_text(rf'''@echo off
setlocal
set "LOADER={mod / 'vendor'}"
call "%LOADER%\tools\vsenv.bat" || exit /b 1
set "IMGUI=%LOADER%\third_party\imgui-1.92.9-docking"
{flags.replace('/O2', '/Od')}
cl %FLAGS% /W2 crew_guest_edits.cpp imgui*.obj /link user32.lib shell32.lib ole32.lib || exit /b 1
.\crew_guest_edits.exe || exit /b 1
{ui}
''', encoding="mbcs")
    subprocess.run(["cmd.exe", "/d", "/c", r".\run.bat"], cwd=work, check=True)
    if fingerprint() != key:
        raise SystemExit("Inputs changed during the run. Repeat on final sources.")

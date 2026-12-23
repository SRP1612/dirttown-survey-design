"""Build and exercise the local-only Crew Lab without changing ordinary DLLs."""
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
INPUTS = ("mod", "dev/evidence.py", "dev/TESTING.md", "dev/debug_timeline.py",
          "dev/evidence_shots.py", "dev/compare_crew.py", "dev/export_crew_measurement.py")


def snapshot(work):
    names = subprocess.check_output(
        ["git", "ls-files", "-z", "-co", "--exclude-standard", "--", *INPUTS], cwd=ROOT
    ).decode().split("\0")
    fingerprint = sha256()
    for name in sorted(set(names)):
        if not name or not (ROOT / name).is_file():
            continue
        data = (ROOT / name).read_bytes()
        fingerprint.update(name.encode() + b"\0" + sha256(data).digest())
        dest = work / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    return fingerprint.hexdigest()


def build(work):
    key = snapshot(work)
    env = os.environ.copy()
    env["CL"] = env.get("CL", "") + " /DSURVEY_CREW_LAB"

    def run(script, *args):
        print("Running", script, *args, flush=True)
        subprocess.run(["cmd", "/d", "/c", script, *args], cwd=work, env=env, check=True)

    run(r"mod\tests\run_tests.bat", "crew_lab_test")
    run(r"mod\build.bat", "both")
    run(r"mod\tests\standalone_smoke.bat")
    run(r"mod\tests\playtest_integration.bat")
    out = ROOT / "mod/build/crew-lab" / key[:12]
    for dll in ("survey_design.dll", "standalone/version.dll"):
        source = work / "mod/build" / dll
        data = source.read_bytes()
        if b"S&D Crew Lab" not in data:
            raise RuntimeError(f"Missing development panel in {dll}")
        dest = out / dll
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dest)
        print(sha256(data).hexdigest(), dest)
    shutil.copyfile(work / "mod/mod.toml", out / "mod.toml")
    print("Local development build only. No installation.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="sd-crew-") as folder:
        build(Path(folder))

"""Stage the full release set, using the same installers as preview builds."""
from io import BytesIO
from pathlib import Path
import runpy
import sys
import tempfile
import tomllib
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "dev"))
import release_policy as policy

complete = runpy.run_path(str(ROOT / "mod/complete/package.py"))
standalone = complete["PREVIEW"]
INSTALLERS = {"standalone": standalone["write_standalone"], "complete": complete["write_complete"]}


def check_installer(path, edition, version):
    """Compare individual files, independent of ZIP timestamps and compression."""
    expected = BytesIO()
    INSTALLERS[edition](expected, version, ZIP_STORED)
    with ZipFile(expected) as ref, ZipFile(path) as actual:
        if sorted(actual.namelist()) != sorted(ref.namelist()):
            raise ValueError(f"{path.name}: unexpected installer layout or wrong build")
        for name in ref.namelist():
            data = actual.read(name)
            if data != ref.read(name):
                raise ValueError(f"{path.name}: stale or modified {name}")
            if name.endswith(".bin") and version.encode() + b"\0" not in data:
                raise ValueError(f"{path.name}: missing candidate version in {name}")
        if not any(n.endswith("/GUIDE.pdf") for n in actual.namelist()):
            raise ValueError(f"{path.name}: missing PDF guide")


def package(out):
    version = tomllib.loads((ROOT / "mod/mod.toml").read_text("utf-8"))["version"]
    names = policy.archive_names(version)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        stage = Path(tmp)
        for edition, writer in INSTALLERS.items():
            writer(stage / names[edition], version)
        standalone["write_plugin"](stage / names["plugin"])
        with ZipFile(stage / names["tools"], "w", compression=ZIP_DEFLATED) as tools:
            for src in sorted((ROOT / "tools").glob("*.py")):
                tools.write(src, "tools/" + src.name)
            tools.writestr("tools/README.txt", standalone["text_copy"](ROOT / "tools/README.md"))
            tools.write(ROOT / "LICENSE", "LICENSE")
        for name in names.values():
            (stage / name).replace(out / name)
            print("Built", out / name)


if __name__ == "__main__":
    package(ROOT / "dist")

"""Stage the full release set, using the same packaging as preview builds."""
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
EDITIONS = {"standalone": standalone["write_standalone"], "complete": complete["write_complete"]}


def check_contents(names, edition):
    """Reject installer scripts and nested archives even if a writer adds one."""
    allowed = {".dll", ".txt", ".pdf", ".toml"} if edition != "tools" else {".py", ".txt"}
    for name in names:
        if name.endswith("/") or (edition == "tools" and name == "LICENSE"):
            continue
        if Path(name).suffix.lower() not in allowed:
            raise ValueError(f"{edition}: unexpected file type in {name}")
    if edition in EDITIONS:
        folders = {name.partition("/")[0] for name in names}
        if len(folders) != 1:
            raise ValueError(f"{edition}: expected a single versioned folder")
        folder = folders.pop() + "/"
        dlls = [name for name in names if name.lower().endswith(".dll")]
        if (not folder.startswith(f"SurveyDesign-{edition.title()}-")
                or dlls != [folder + "version.dll"] or folder + "README.txt" not in names):
            raise ValueError(f"{edition}: expected version.dll and README.txt in the edition folder")


def check_edition(path, edition, version):
    """Compare individual files, independent of ZIP timestamps and compression."""
    expected = BytesIO()
    EDITIONS[edition](expected, version, ZIP_STORED)
    with ZipFile(expected) as ref, ZipFile(path) as actual:
        check_contents(actual.namelist(), edition)
        if sorted(actual.namelist()) != sorted(ref.namelist()):
            raise ValueError(f"{path.name}: unexpected edition layout or wrong build")
        for name in ref.namelist():
            data = actual.read(name)
            if data != ref.read(name):
                raise ValueError(f"{path.name}: stale or modified {name}")
            if name.endswith("/version.dll") and version.encode() + b"\0" not in data:
                raise ValueError(f"{path.name}: missing candidate version in {name}")
        if not any(n.endswith("/GUIDE.pdf") for n in actual.namelist()):
            raise ValueError(f"{path.name}: missing PDF guide")


def package(out):
    version = tomllib.loads((ROOT / "mod/mod.toml").read_text("utf-8"))["version"]
    names = policy.archive_names(version)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        stage = Path(tmp)
        for edition, writer in EDITIONS.items():
            writer(stage / names[edition], version)
        standalone["write_plugin"](stage / names["plugin"])
        with ZipFile(stage / names["tools"], "w", compression=ZIP_DEFLATED) as tools:
            for src in sorted((ROOT / "tools").glob("*.py")):
                tools.write(src, "tools/" + src.name)
            tools.writestr("tools/README.txt", standalone["text_copy"](ROOT / "tools/README.md"))
            tools.write(ROOT / "LICENSE", "LICENSE")
        for edition, name in names.items():
            with ZipFile(stage / name) as archive:
                check_contents(archive.namelist(), edition)
        for name in names.values():
            (stage / name).replace(out / name)
            print("Built", out / name)


if __name__ == "__main__":
    package(ROOT / "dist")

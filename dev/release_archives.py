"""Stage the full release set, using the same packaging as preview builds."""
from io import BytesIO
from pathlib import Path
import re
import runpy
import sys
import tempfile
import tomllib
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "dev"))
import release_policy as policy

sys.path.insert(0, str(ROOT / "docs"))

complete = runpy.run_path(str(ROOT / "mod/complete/package.py"))
standalone = complete["PREVIEW"]
EDITIONS = {"standalone": standalone["write_standalone"], "complete": complete["write_complete"]}


def check_contents(names, edition, *, beta=False):
    """Reject installer scripts and nested archives even if a writer adds one."""
    allowed = {".dll", ".txt", ".pdf", ".toml"} if edition != "tools" else {".py", ".txt"}
    if edition == "guide_zh":
        allowed = {".html", ".pdf", ".png", ".jpg"}
    if beta:
        allowed.discard(".pdf")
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


def check_public_archive(archive, edition, version=None):
    """Private betas share the release version and writers, but have their own identity."""
    names = archive.namelist()
    check_contents(names, edition)
    if edition == "tools":
        return
    if edition == "guide_zh":
        if not version:
            raise ValueError("Missing release version for the Simplified Chinese guide")
        import build_zh_guide
        _, expected = build_zh_guide.inputs(version)
        pdf = "GUIDE.zh-CN.pdf"
        if sorted(names) != sorted([*expected, pdf]):
            raise ValueError("Unexpected Simplified Chinese guide contents")
        for name, content in expected.items():
            if archive.read(name) != content:
                raise ValueError(f"Stale or modified Chinese guide file: {name}")
        data = archive.read(pdf)
        if not data.startswith(b"%PDF-") or not data.rstrip().endswith(b"%%EOF"):
            raise ValueError(f"Invalid {pdf}")
        return
    dlls = [name for name in names if name.lower().endswith(".dll")]
    if edition == "plugin" and dlls != ["mods/survey_design/survey_design.dll"]:
        raise ValueError("plugin: expected only mods/survey_design/survey_design.dll")
    dll = dlls[0]
    data = archive.read(dll)
    # beta.snapshot generates both the Keys suffix and the support-log revision.
    # Reject either even when a clean title also appears elsewhere in the DLL.
    marker = re.search(rb"BETA B[0-9]{3,}(?:\.[1-9][0-9]*)?|B[0-9]{3,}(?:\.[1-9][0-9]*)?-[0-9a-f]{8}-[0-9a-f]{12}\x00", data)
    if marker:
        identity = marker[0].rstrip(b"\0").decode("ascii")
        raise ValueError(f"{dll}: private beta identity {identity} in public package. Rebuild with release.bat build.")
    for title in (b"KEYS", b"KEYS - S&D POINTS"):
        # Localized headings reserve {0} for SD_BETA_LABEL, empty in public builds.
        if title + b"\0" not in data and title + b"{0}\0" not in data:
            raise ValueError(f"{dll}: missing public Keys heading {title.decode('ascii')!r}")
    if version and policy.parts(version) >= (1, 3, 0, 0):
        if any(name.lower().endswith(".pdf") for name in names):
            raise ValueError(f"{edition}: the English PDF is a separate download")
        readme = Path(dll).with_name("README.txt").as_posix()
        if readme not in names or standalone["pdf_url"](version).encode() not in archive.read(readme):
            raise ValueError(f"{edition}: missing versioned PDF download link")
    if any(Path(name).name.lower() == "beta.txt" for name in names):
        raise ValueError(f"{edition}: private BETA.txt in public package")


def check_public_set(folder, version):
    for edition, name in policy.archive_names(version).items():
        with ZipFile(folder / name) as archive:
            check_public_archive(archive, edition, version)


def check_edition(path, edition, version, *, beta=False):
    """Compare individual files, independent of ZIP timestamps and compression."""
    expected = BytesIO()
    EDITIONS[edition](expected, version, ZIP_STORED, beta=beta)
    with ZipFile(expected) as ref, ZipFile(path) as actual:
        if beta:  # Only dev/beta.py asks for this. Public paths always check the identity.
            check_contents(actual.namelist(), edition, beta=True)
        else:
            check_public_archive(actual, edition, version)
        if sorted(actual.namelist()) != sorted(ref.namelist()):
            raise ValueError(f"{path.name}: unexpected edition layout or wrong build")
        for name in ref.namelist():
            data = actual.read(name)
            if data != ref.read(name):
                raise ValueError(f"{path.name}: stale or modified {name}")
            if name.endswith("/version.dll") and version.encode() + b"\0" not in data:
                raise ValueError(f"{path.name}: missing candidate version in {name}")


def package(out):
    # The private beta snapshot uses the edition writers only, without the guide builder.
    import build_zh_guide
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
        build_zh_guide.write_archive(stage / names["guide_zh"], version)
        check_public_set(stage, version)
        guide = ROOT / "docs/GUIDE.pdf"
        (ROOT / "docs" / standalone["pdf_url"](version).split("/")[-1]).write_bytes(guide.read_bytes())
        for name in names.values():
            (stage / name).replace(out / name)
            print("Built", out / name)


if __name__ == "__main__":
    try:
        package(ROOT / "dist")
    except ValueError as exc:
        sys.exit(f"Packaging stopped: {exc}")

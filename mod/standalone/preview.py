"""Package two independent test downloads. Never write to Steam or release ZIPs."""
from pathlib import Path
import hashlib
import tomllib
from zipfile import ZipFile, ZIP_DEFLATED

PUBLIC = "9f02cd8c62056b51927afb3ed1f094f2ffa8d0e5589c74083d604a2231cc906c"
HERE = Path(__file__).resolve().parent
MOD = HERE.parent
ROOT = MOD.parent
OUT = ROOT / "dist/preview"


def write_plugin(archive):
    """One S&D payload for plugin-only and Complete downloads."""
    plugin = MOD / "build/survey_design.dll"
    inputs = [MOD / "mod.toml", *MOD.joinpath("src").glob("*.*")]
    if not plugin.is_file() or any(p.stat().st_mtime > plugin.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale survey_design.dll. Run mod\\build.bat first.")
    folder = "mods/survey_design/"
    with ZipFile(archive, "w", compression=ZIP_DEFLATED) as z:
        z.write(plugin, folder + "survey_design.dll")
        z.write(MOD / "mod.toml", folder + "mod.toml")
        z.write(ROOT / "README.md", folder + "README.txt")
        write_docs(z, folder + "docs/")


def write_docs(z, docs):
    z.write(ROOT / "LICENSE", docs + "LICENSE.txt")
    z.write(ROOT / "docs/KEYS.md", docs + "KEYS.txt")
    guide = ROOT / "docs/GUIDE.pdf"
    if guide.is_file():
        z.write(guide, docs + "GUIDE.pdf")
    else:
        z.write(ROOT / "docs/GUIDE.md", docs + "GUIDE.txt")


def package():
    version = tomllib.loads((MOD / "mod.toml").read_text(encoding="utf-8"))["version"]
    standalone = MOD / "build/standalone/version.dll"
    inputs = [MOD / "mod.toml", *MOD.joinpath("src").glob("*.*"), *HERE.glob("*.cpp"),
              *HERE.glob("*.h"), HERE / "events.asm", HERE / "settings.py", HERE / "version.def"]
    if not standalone.is_file() or any(p.stat().st_mtime > standalone.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale version.dll. Rebuild standalone before packaging.")
    OUT.mkdir(parents=True, exist_ok=True)
    plugin_zip = OUT / f"survey_design-plugin-{version}-preview.zip"
    standalone_zip = OUT / f"survey_design-standalone-{version}-preview.zip"
    install = HERE.joinpath("Setup.cmd").read_text(encoding="ascii")
    digest = hashlib.sha256(standalone.read_bytes()).hexdigest()
    install = install.replace("@DLL_SHA256@", digest)
    install = install.replace("@EXE_SHA256@", PUBLIC).replace("\n", "\r\n")
    write_plugin(plugin_zip)
    folder = f"SurveyDesign-Standalone-{version}-{digest[:8]}/"
    with ZipFile(standalone_zip, "w", compression=ZIP_DEFLATED) as z:
        z.write(standalone, folder + "SurveyDesign.bin")
        z.write(HERE / "INSTALL.txt", folder + "INSTALL.txt")
        for script in ("Install.cmd", "Disable.cmd"):
            z.writestr(folder + script, install)
        write_docs(z, folder)
    print(plugin_zip)
    print(standalone_zip)
    return plugin_zip, standalone_zip


if __name__ == "__main__":
    package()


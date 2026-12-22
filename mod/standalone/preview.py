"""Package two independent test downloads. Never write to Steam or release ZIPs."""
from pathlib import Path
import hashlib
import re
import tomllib
from zipfile import ZipFile, ZIP_DEFLATED

HERE = Path(__file__).resolve().parent
MOD = HERE.parent
ROOT = MOD.parent
OUT = ROOT / "dist/preview"


def text_copy(path):
    text = path.read_text("utf-8")
    text = re.sub(r"\b(KEYS|README|CHANGELOG)\.md\b", r"\1.txt", text)
    return text.replace("docs/GUIDE.md", "docs/GUIDE.pdf").replace("\n", "\r\n")


def write_plugin(archive):
    """Build the separate Mod Loader plugin."""
    plugin = MOD / "build/survey_design.dll"
    inputs = [MOD / "mod.toml", MOD / "build.bat", MOD / "native_build.py", *MOD.joinpath("src").glob("*.*")]
    if not plugin.is_file() or any(p.stat().st_mtime > plugin.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale survey_design.dll. Run mod\\build.bat first.")
    folder = "mods/survey_design/"
    with ZipFile(archive, "w", compression=ZIP_DEFLATED) as z:
        z.write(plugin, folder + "survey_design.dll")
        z.write(MOD / "mod.toml", folder + "mod.toml")
        z.writestr(folder + "README.txt", text_copy(ROOT / "README.md"))
        write_docs(z, folder + "docs/")


def write_docs(z, docs):
    z.write(ROOT / "LICENSE", docs + "LICENSE.txt")
    z.writestr(docs + "KEYS.txt", text_copy(ROOT / "docs/KEYS.md"))
    z.writestr(docs + "CHANGELOG.txt", text_copy(ROOT / "CHANGELOG.md"))
    guide = ROOT / "docs/GUIDE.pdf"
    if guide.is_file():
        z.write(guide, docs + "GUIDE.pdf")
    else:
        z.write(ROOT / "docs/GUIDE.md", docs + "GUIDE.txt")


def write_standalone(archive, version, compression=ZIP_DEFLATED):
    standalone = MOD / "build/standalone/version.dll"
    inputs = [MOD / "mod.toml", MOD / "build.bat", MOD / "native_build.py", *MOD.joinpath("src").glob("*.*"), *HERE.glob("*.cpp"),
              *HERE.glob("*.h"), HERE / "events.asm", HERE / "settings.py", HERE / "version.def", HERE / "version.rc"]
    if not standalone.is_file() or any(p.stat().st_mtime > standalone.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale version.dll. Rebuild standalone before packaging.")
    with ZipFile(archive, "w", compression=compression) as z:
        write_edition(z, standalone, "Standalone", version)


def write_edition(z, dll, edition, version):
    """Keep extraction separate from the player's active version.dll."""
    data = dll.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    folder = f"SurveyDesign-{edition}-{version}-{digest[:8]}/"
    z.writestr(folder + "version.dll", data)
    readme = (MOD / edition.lower() / "README.txt").read_text("utf-8")
    readme = readme.rstrip() + f"\n\nS&D {version} | version.dll SHA-256\n{digest}\n"
    z.writestr(folder + "README.txt", readme.replace("\n", "\r\n"))
    write_docs(z, folder)
    return folder


def package():
    version = tomllib.loads((MOD / "mod.toml").read_text(encoding="utf-8"))["version"]
    OUT.mkdir(parents=True, exist_ok=True)
    plugin_zip = OUT / f"survey_design-plugin-{version}-preview.zip"
    standalone_zip = OUT / f"survey_design-standalone-{version}-preview.zip"
    write_standalone(standalone_zip, version)
    write_plugin(plugin_zip)
    print(plugin_zip)
    print(standalone_zip)
    return plugin_zip, standalone_zip


if __name__ == "__main__":
    package()


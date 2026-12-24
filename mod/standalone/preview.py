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


ONLINE_GUIDE = "https://github.com/SRP1612/dirttown-survey-design/blob/main/docs/GUIDE.md"


def pdf_url(version):
    return f"https://srp1612.github.io/dirttown-survey-design/Survey-and-Design-{version}.pdf"


def text_copy(path, *, beta=False):
    text = path.read_text("utf-8")
    text = re.sub(r"\b(KEYS|README|CHANGELOG)\.md\b", r"\1.txt", text)
    if beta:
        text = re.sub(r"(?<![\w/])(?:docs/)?GUIDE\.(?:md|pdf)\b", ONLINE_GUIDE, text)
        text = text.replace("Use the guide in your ZIP.", "Use the online guide linked above.")
    else:
        text = re.sub(r"(?<![\w/])(?:docs/)?GUIDE\.md\b", "https://srp1612.github.io/dirttown-survey-design/GUIDE.html", text)
    return text.replace("\n", "\r\n")


def write_plugin(archive, *, beta=False):
    """Build the separate Mod Loader plugin."""
    plugin = MOD / "build/survey_design.dll"
    inputs = [MOD / "mod.toml", MOD / "build.bat", MOD / "native_build.py", *MOD.joinpath("src").glob("*.*")]
    if not plugin.is_file() or any(p.stat().st_mtime > plugin.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale survey_design.dll. Run mod\\build.bat first.")
    folder = "mods/survey_design/"
    with ZipFile(archive, "w", compression=ZIP_DEFLATED) as z:
        z.write(plugin, folder + "survey_design.dll")
        z.write(MOD / "mod.toml", folder + "mod.toml")
        readme = text_copy(ROOT / "README.md", beta=beta)
        if not beta:
            version = tomllib.loads((MOD / "mod.toml").read_text("utf-8"))["version"]
            site = "https://srp1612.github.io/dirttown-survey-design/"
            repo = f"https://github.com/SRP1612/dirttown-survey-design/blob/v{version}/"
            readme = readme.replace("](CHANGELOG.txt)", "](docs/CHANGELOG.txt)")
            readme = re.sub(r"\]\(docs/(media|images)/", rf"]({site}\1/", readme)
            readme = readme.replace("](tools/README.txt)", f"]({repo}tools/README.md)")
            readme = readme.replace("](dev/RELEASING.md)", f"]({repo}dev/RELEASING.md)")
            readme += f"\r\nDownload the illustrated PDF: {pdf_url(version)}\r\n"
        z.writestr(folder + "README.txt", readme)
        write_docs(z, folder + "docs/", beta=beta)


def write_docs(z, docs, *, beta=False):
    z.write(ROOT / "LICENSE", docs + "LICENSE.txt")
    z.writestr(docs + "KEYS.txt", text_copy(ROOT / "docs/KEYS.md", beta=beta))
    z.writestr(docs + "CHANGELOG.txt", text_copy(ROOT / "CHANGELOG.md"))


def write_standalone(archive, version, compression=ZIP_DEFLATED, *, beta=False):
    standalone = MOD / "build/standalone/version.dll"
    inputs = [MOD / "mod.toml", MOD / "build.bat", MOD / "native_build.py", *MOD.joinpath("src").glob("*.*"), *HERE.glob("*.cpp"),
              *HERE.glob("*.h"), HERE / "events.asm", HERE / "settings.py", HERE / "version.def", HERE / "version.rc"]
    if not standalone.is_file() or any(p.stat().st_mtime > standalone.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale version.dll. Rebuild standalone before packaging.")
    with ZipFile(archive, "w", compression=compression) as z:
        write_edition(z, standalone, "Standalone", version, beta=beta)


def write_edition(z, dll, edition, version, *, beta=False):
    """Keep extraction separate from the player's active version.dll."""
    data = dll.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    folder = f"SurveyDesign-{edition}-{version}-{digest[:8]}/"
    z.writestr(folder + "version.dll", data)
    readme = (MOD / edition.lower() / "README.txt").read_text("utf-8")
    if beta:
        readme += f"\nOnline guide: {ONLINE_GUIDE}\n"
    else:
        readme += f"\nDownload the illustrated PDF: {pdf_url(version)}\n"
    readme = readme.rstrip() + f"\n\nS&D {version} | version.dll SHA-256\n{digest}\n"
    z.writestr(folder + "README.txt", readme.replace("\n", "\r\n"))
    write_docs(z, folder, beta=beta)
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


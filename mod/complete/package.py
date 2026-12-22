"""Build the Complete and plugin-only previews without changing the Steam install."""
from io import BytesIO
from pathlib import Path
import runpy
import tomllib
from zipfile import ZipFile, ZIP_DEFLATED

HERE = Path(__file__).resolve().parent
MOD = HERE.parent
ROOT = MOD.parent
OUT = ROOT / "dist/preview/integrated"
PREVIEW = runpy.run_path(str(MOD / "standalone/preview.py"))
STAGE = MOD / "build/complete"
DLL = STAGE / "build/v4/version.dll"


def write_complete(archive, version, compression=ZIP_DEFLATED, *, beta=False):
    guide = ROOT / "docs/GUIDE.pdf"
    if not beta and (not guide.exists() or any(
            (ROOT / "docs" / n).stat().st_mtime > guide.stat().st_mtime
            for n in ("GUIDE.md", "build_manual.py"))):
        raise SystemExit("Run python docs/build_manual.py before packaging.")
    inputs = [MOD / "mod.toml", MOD / "build.bat", MOD / "native_build.py", *MOD.joinpath("src").glob("*.*"),
              HERE / "prepare.py", HERE / "loader.patch"]
    if not DLL.is_file() or any(p.stat().st_mtime > DLL.stat().st_mtime for p in inputs):
        raise SystemExit("Missing or stale Complete DLL. Run mod\\build.bat complete.")
    with ZipFile(archive, "w", compression=compression) as z:
        folder = PREVIEW["write_edition"](z, DLL, "Complete", version, beta=beta)
        z.write(STAGE / "LICENSE", folder + "licenses/Dirt Town Mod Loader.txt")
        z.write(STAGE / "third_party/imgui-1.92.9-docking/LICENSE.txt", folder + "licenses/Dear ImGui.txt")


def package(out=OUT):
    version = tomllib.loads((MOD / "mod.toml").read_text("utf-8"))["version"]
    plugin = BytesIO()
    PREVIEW["write_plugin"](plugin)
    plugin_name = f"survey_design-plugin-{version}-preview.zip"
    complete_name = f"survey_design-complete-{version}-integrated-preview.zip"
    out.mkdir(parents=True, exist_ok=True)
    write_complete(out / complete_name, version)
    (out / plugin_name).write_bytes(plugin.getvalue())
    return out / complete_name, out / plugin_name


if __name__ == "__main__":
    for path in package():
        print(path)

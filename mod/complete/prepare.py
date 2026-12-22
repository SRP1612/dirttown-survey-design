"""Stage a clean upstream source snapshot and apply the S&D integration."""
from io import BytesIO
import json
from pathlib import Path
import subprocess
import tomllib
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
MOD = HERE.parent
REPO = MOD.parent
SOURCE = MOD / "build/upstream-411"
STAGE = MOD / "build/complete"
URL = "https://github.com/veilednet/DirtTownModLoader.git"
REVISION = "dbbd011960a63fce36ac0310672165aa3a3b04f2"


def verify_sdk(archive):
    # Complete compiles S&D against the vendored SDK and its host against upstream.
    # Branding comments can differ. Require review of any declaration or layout change.
    def declarations(data):
        return [line for line in data.decode("utf-8-sig").splitlines()
                if line.strip() and not line.lstrip().startswith("//")]

    for name in ("modloader.h", "imconfig_game.h", "paper.h"):
        local = (MOD / "vendor/sdk" / name).read_bytes()
        if declarations(local) != declarations(archive.read("sdk/" + name)):
            raise ValueError(f"Review Mod Loader SDK change in {name} before building Complete")


def prepare():
    if not SOURCE.exists():
        subprocess.run(["git", "clone", "--no-checkout", "--branch", "v4.1.1",
                        "--depth", "1", URL, SOURCE], check=True)
    # Never patch the upstream checkout. Only use files from the pinned commit.
    archive = subprocess.check_output(["git", "-C", SOURCE, "archive", "--format=zip", REVISION])
    with ZipFile(BytesIO(archive)) as z:
        verify_sdk(z)
        z.extractall(STAGE)
    subprocess.run(["git", "apply", "--directory=mod/build/complete",
                    "--whitespace=nowarn", HERE / "loader.patch"], cwd=REPO, check=True)
    manifest = tomllib.loads((MOD / "mod.toml").read_text("utf-8"))
    if set(manifest["events"]) != {"frame", "tick"}:
        raise ValueError("Update the built-in loader event declarations")
    version = manifest["version"]
    src = STAGE / "src"
    (src / "survey_version.h").write_text(
        f'#define SD_VERSION "{version}"\n#define SD_PRODUCT_VERSION {version.replace(".", ",")}\n',
        encoding="ascii")
    with (src / "survey_settings.inc").open("w", encoding="ascii") as out:
        for item in manifest["setting"]:
            fields = item["name"], item["default"], item.get("help", "")
            print("    {" + ", ".join(map(json.dumps, fields)) + "},", file=out)
    (STAGE / "build/v4").mkdir(parents=True, exist_ok=True)


if __name__ == "__main__":
    prepare()

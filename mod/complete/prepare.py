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
SOURCE = MOD / "build/upstream-406"
STAGE = MOD / "build/complete"
URL = "https://github.com/veilednet/DirtTownModLoader.git"
REVISION = "54050090540446b4ae940fe5c09e8b56c46ae1fd"


def prepare():
    if not SOURCE.exists():
        subprocess.run(["git", "clone", "--no-checkout", "--branch", "v4.0.6",
                        "--depth", "1", URL, SOURCE], check=True)
    # Never patch the upstream checkout. Only use files from the pinned commit.
    archive = subprocess.check_output(["git", "-C", SOURCE, "archive", "--format=zip", REVISION])
    with ZipFile(BytesIO(archive)) as z:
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

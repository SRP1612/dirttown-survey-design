"""Check the Windows plugin and embedded S&D entry point against both saved game images after standalone_smoke.bat."""
from pathlib import Path
import argparse
import hashlib
import os
import shutil
import subprocess
import tempfile

BUILD = Path(__file__).resolve().parents[1] / "build"
PUBLIC = "9f02cd8c62056b51927afb3ed1f094f2ffa8d0e5589c74083d604a2231cc906c"
STAGING = "e657244cd510d797dbb0f9dce853051fdbb509ecb1f228be1060a4d8a7b14dcc"


def check(branch, game, digest, plugin):
    edition = "Plugin" if plugin else "Complete (embedded entry)"
    game = game.resolve()
    if hashlib.sha256(game.read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Requires the verified {branch} game executable")
    for case in ("ok", "wrong-id", "size", "marker", "edit", "unknown", "retired"):
        with tempfile.TemporaryDirectory(prefix="S&D plugin ") as folder:
            root = Path(folder)
            host = root / "test.exe"
            shutil.copyfile(BUILD / "standalone/test.exe", host)
            args = [host, game, branch, case]
            if plugin:
                shutil.copyfile(BUILD / "standalone/test_host.dll", root / "version.dll")
                (root / "survey_design.dll").write_bytes(plugin)
            else:
                args.append("embedded")
            # Match the process length check without running the supplied image.
            with host.open("ab") as stream:
                stream.truncate(game.stat().st_size + int(case == "size"))
            result = subprocess.run(args, cwd=root, timeout=30,
                                    env={**os.environ, "APPDATA": str(root / "app")})
            log = (root / "survey_design.log").read_text()
            required = ("ready: frame 1, ground yes", "machine switch: verified game routines",
                        "world depth: hooks installed") if case == "ok" else ("S&D inactive",)
            if result.returncode or not all(msg in log for msg in required):
                raise SystemExit(f"FAIL {edition} {branch} {case} ({result.returncode})\n{log}")
            print(f"PASS {edition} {branch} {case}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("public", type=Path)
    parser.add_argument("staging5", type=Path)
    args = parser.parse_args()
    plugin = (BUILD / "survey_design.dll").read_bytes()
    print("Plugin SHA-256", hashlib.sha256(plugin).hexdigest(), flush=True)
    for dll in (plugin, None):
        check("public", args.public, PUBLIC, dll)
        check("staging5", args.staging5, STAGING, dll)

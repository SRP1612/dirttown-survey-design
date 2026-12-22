"""Native build steps. Run via build.bat in an initialized x64 MSVC environment."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from zipfile import BadZipFile, ZipFile

IMGUI = Path("third_party/imgui-1.92.9-docking")
UNITS = ("imgui", "imgui_draw", "imgui_tables", "imgui_widgets")
FLAGS = ["/nologo", "/bigobj", "/O2", "/MT", "/EHa", "/std:c++20", "/DNDEBUG",
         "/DNOMINMAX", "/D_CRT_SECURE_NO_WARNINGS", "/DWIN32_LEAN_AND_MEAN",
         "/Ivendor/sdk", f"/Ivendor/{IMGUI}", '/DIMGUI_USER_CONFIG="imconfig_game.h"']


def run(*args):
    subprocess.run(args, check=True)


def cache_key(src, config, flags):
    # Keep paths relative so isolated beta directories can share unchanged dependencies.
    compiler = Path(shutil.which("cl.exe"))
    env = {k: os.getenv(k) for k in ("CL", "_CL_", "INCLUDE", "VCToolsVersion",
                                     "WindowsSDKVersion", "VSCMD_ARG_TGT_ARCH")}
    h = hashlib.sha256(json.dumps([flags, env, str(compiler)]).encode())
    for path in [compiler, config, *sorted(src.glob("*.h")), *(src / (u + ".cpp") for u in UNITS)]:
        h.update(path.name.encode())
        h.update(hashlib.sha256(path.read_bytes()).digest())
    return h.hexdigest()


def restore(archive, objects):
    try:
        with ZipFile(archive) as z:
            for obj in objects:
                data = z.read(obj.name)
                if not data or hashlib.sha256(data).digest() != z.read(obj.name + ".sha256"):
                    return False
                obj.write_bytes(data)
        return True
    except (OSError, BadZipFile, KeyError):
        return False


def imgui(out, loader=False, flags=FLAGS):
    src = IMGUI if loader else Path("vendor") / IMGUI
    config = Path("src/loader_imconfig.h" if loader else "vendor/sdk/imconfig_game.h")
    out.mkdir(parents=True, exist_ok=True)
    objects = [out / (u + ".obj") for u in UNITS]
    root = os.getenv("SD_BUILD_CACHE", str(Path(os.environ["LOCALAPPDATA"]) / "SurveyDesign/BuildCache"))
    # Custom CL options can introduce external inputs (forced includes or response files).
    if os.getenv("CL", "").strip() not in ("", "/DSURVEY_BETA_BUILD") or os.getenv("_CL_"):
        root = ""
    key = cache_key(src, config, flags) if root and root.lower() != "off" else None
    cache = Path(root) / (key + ".zip") if key else None
    if cache and restore(cache, objects):
        print("Reused Dear ImGui", out, flush=True)
        return objects
    run("cl", *flags, "/MP4", "/W1", "/c", f"/Fo{out}\\", *(src / (u + ".cpp") for u in UNITS))
    if cache:
        if cache_key(src, config, flags) != key:
            sys.exit("Dear ImGui inputs changed while compiling. Rebuild from a stable checkout.")
        try:
            cache.parent.mkdir(parents=True, exist_ok=True)
            # Atomic publication. Another isolated build can populate the same key.
            with tempfile.TemporaryDirectory(dir=cache.parent) as tmp:
                staging = Path(tmp) / cache.name
                with ZipFile(staging, "w") as z:
                    for obj in objects:
                        data = obj.read_bytes()
                        z.writestr(obj.name, data)
                        z.writestr(obj.name + ".sha256", hashlib.sha256(data).digest())
                staging.replace(cache)
        except OSError as exc:
            print("Could not save ImGui cache:", exc, file=sys.stderr)
    return objects


def build(target, revision):
    if target not in ("", "plugin", "install", "probe", "standalone", "complete", "both", "all"):
        raise SystemExit(f"Unknown target {target}")
    flags = [*FLAGS, f'/DSURVEY_COMMIT="{revision}"', "/W3"]
    libs = ["user32.lib", "shell32.lib", "ole32.lib"]
    standalone = Path("build/standalone")
    complete = Path("build/complete/build/v4")
    objects = [] if target == "complete" else imgui(Path("build/imgui"))

    def plugin():
        out = Path("build/probe" if target == "probe" else "build")
        out.mkdir(exist_ok=True)
        probe = ["/DSURVEY_DEPTH_PROBE"] if target == "probe" else []
        run("cl", *flags, *probe, f"/Fo{out}\\", "src/survey_design.cpp", "/LD",
            f"/Fe:{out}/survey_design.dll", *objects, "/link", *libs)
        print("built", out / "survey_design.dll", flush=True)

    def embedded():
        # Both hosts use StartSurvey. Only share this object inside the same invocation.
        out = complete if target == "complete" else standalone
        out.mkdir(parents=True, exist_ok=True)
        obj = out / "survey_design.obj"
        run("cl", *flags, "/DSURVEY_STANDALONE", "/c", f"/Fo{obj}", "src/survey_design.cpp")
        if target != "complete":
            run(sys.executable, "-I", "standalone/settings.py")
            run("rc", "/nologo", "/I", out, "/fo", out / "version.res", "standalone/version.rc")
            run("ml64", "/nologo", "/c", f"/Fo{out}/events.obj", "standalone/events.asm")
            host = ("runtime", "mod_config", "proxy")
            run("cl", *flags, "/MP3", "/DSURVEY_STANDALONE", f"/I{out}", f"/Fo{out}\\",
                "/c", *(f"standalone/{unit}.cpp" for unit in host))
            # Keep the original link order even when compiler jobs finish out of order.
            run("cl", "/nologo", "/LD", f"/Fe:{out}/version.dll",
                obj, *(out / (unit + ".obj") for unit in host), out / "version.res",
                out / "events.obj", *objects, "/link", "/DEF:standalone/version.def", *libs)
            print("built", out / "version.dll", flush=True)
        if target in ("all", "complete"):
            run(sys.executable, "-I", "complete/prepare.py")
            if target == "all":
                shutil.copyfile(obj, complete / obj.name)
            run("cmd", "/d", "/c", r"build\complete\build.bat")

    if target in ("both", "all"):
        with ThreadPoolExecutor(2) as pool:
            companion = pool.submit(plugin)
            embedded()
            companion.result()
    elif target in ("standalone", "complete"):
        embedded()
    else:
        plugin()


if __name__ == "__main__":
    try:
        if sys.argv[1] == "loader-imgui" and len(sys.argv) > 3:
            imgui(Path("build/v4/imgui"), loader=True, flags=sys.argv[2:])
        elif sys.argv[1] == "test-imgui" and len(sys.argv) == 2:
            imgui(Path("tests/build/imgui"))
        else:
            build(sys.argv[1].lower(), sys.argv[2])
    except subprocess.CalledProcessError as exc:
        sys.exit(f"BUILD FAILED: {exc}")

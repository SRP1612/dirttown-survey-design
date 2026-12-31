"""Build the Apple Silicon survey plugin, or exercise its portable simulated host."""
import argparse
import hashlib
import os
from pathlib import Path
import platform
import struct
import subprocess
import tempfile
import tomllib
import urllib.request
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SDK = "DirtTown-macOS-4.1.7-rc.2-SDK"
URL = f"https://github.com/bu5hm4nn/macos-dirt-town-loader/releases/download/v4.1.7-rc.2/{SDK}.zip"
DIGEST = "6a4cea75b3749dd50347889ed7a5c0a9bed526a1fb07705cbcd322fa4762e398"
PLUGIN = "survey_mac"
TARGET = "8bc760ee0dcf"


def check(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def inspect(data):
    """Check the thin Mach-O slice, entry point and embedded ad hoc signature."""
    magic, cpu, _, kind, commands = struct.unpack_from("<5I", data)
    check((magic, cpu, kind) == (0xfeedfacf, 0x100000c, 6), "Expected an arm64 dylib")
    pos = 32
    entry = signed = False
    for _ in range(commands):
        command, size = struct.unpack_from("<II", data, pos)
        if command == 2:  # LC_SYMTAB
            table, count, strings, _ = struct.unpack_from("<4I", data, pos + 8)
            for i in range(count):
                index, flags = struct.unpack_from("<IB", data, table + 16 * i)
                if (flags & 0x1f) == 0x0f and data.startswith(b"_MLModInit\0", strings + index):
                    entry = True
        if command == 0x1d:  # LC_CODE_SIGNATURE
            offset, length = struct.unpack_from("<II", data, pos + 8)
            sig = data[offset:offset + length]
            check(struct.unpack_from(">I", sig)[0] == 0xfade0cc0, "Missing signature blob")
            slot, start = struct.unpack_from(">II", sig, 12)
            directory = sig[start:]
            magic, _, _, flags, hashes, _, _, count, limit = struct.unpack_from(">9I", directory)
            stride, algorithm, _, shift = struct.unpack_from("4B", directory, 36)
            check(slot == 0 and magic == 0xfade0c02 and flags & 2 and
                  (stride, algorithm) == (32, 2) and limit == offset, "Expected ad hoc SHA-256 signature")
            page = 1 << shift
            check(count == (limit + page - 1) // page, "Invalid code page count")
            for i in range(count):
                block = data[i * page:min(limit, (i + 1) * page)]
                check(hashlib.sha256(block).digest() == directory[hashes + i*32:hashes + (i+1)*32],
                      "Code page digest mismatch")
            signed = True
        pos += size
    check(entry and signed, "Missing exported MLModInit or signature")


def build(tmp, args):
    archive = args.sdk_zip or tmp / "sdk.zip"
    if not args.sdk_zip:
        with urllib.request.urlopen(URL, timeout=60) as response:
            archive.write_bytes(response.read())
    check(sha(archive.read_bytes()) == DIGEST, "Unexpected Mac SDK archive")
    with zipfile.ZipFile(archive) as sdk:
        sdk.extractall(tmp)
    sdk = tmp / SDK
    manifest = tomllib.loads((HERE / "mod.toml").read_text("utf-8"))
    check(manifest["needs"] == [PLUGIN + ".dll"] and manifest["game"] == [TARGET]
          and manifest["events"] == ["tick", "frame"], "Check loader contract")
    settings = {item["name"]: item["default"] for item in manifest["setting"]}
    check(len(settings) == len(manifest["setting"]) and set(settings) == {
        "reference", "target", "units", "show hud", "clear", "origin easting",
        "origin northing", "target elevation m", "readout units", "map", "record point"},
          "Check survey settings")

    include = sdk / "include"
    lib = tmp / (PLUGIN + ".dylib")
    test = HERE / "survey_test.cpp"
    source = HERE / "survey_mac.cpp"
    # These four sources match the loader's pinned 1.92.9 docking build.
    imgui = ROOT / "mod/vendor/third_party/imgui-1.92.9-docking"
    sources = [imgui / f"imgui{suffix}.cpp" for suffix in ("", "_draw", "_tables", "_widgets")]
    flags = ["-std=c++20", "-O2", "-Wall", "-Wextra", "-Wno-missing-field-initializers",
             "-I", include, "-I", imgui]
    plugin_flags = ["-fvisibility=hidden", "-Wl,-exported_symbol,_MLModInit"]
    os.environ["SURVEY_TEST_DIR"] = str(tmp / "storage-test")
    os.environ["SURVEY_EXAMPLE_DIR"] = str(HERE / "examples")
    install_name = "-Wl,-install_name,@rpath/" + lib.name
    if args.zig or args.host_only:
        check(platform.system() == "Windows", "Use native mode on Apple Silicon")
        host = tmp / "test.exe"
        run("cl", "/nologo", "/std:c++20", "/EHsc", "/utf-8", "/UNDEBUG", "/D_CRT_SECURE_NO_WARNINGS",
            "/I" + str(include), "/I" + str(imgui), test, *sources, "/Fe" + str(host),
            "user32.lib", "gdi32.lib", "imm32.lib", cwd=tmp)
        run(host, cwd=tmp)
        if args.host_only:
            return
        target = ["-target", "aarch64-macos.14.0"]
        run(args.zig, "c++", *target, *flags, *plugin_flags, "-DNDEBUG", "-dynamiclib",
            source, *sources, install_name, "-o", lib, cwd=tmp)
        tool = "Zig " + subprocess.check_output([args.zig, "version"], text=True).strip()
        result = "Windows simulated host passed. Cross-compiled only. No macOS execution."
    else:
        check(platform.system() == "Darwin" and platform.machine() == "arm64", "Use an Apple Silicon Mac")
        cxx = ["xcrun", "--sdk", "macosx", "clang++", "-arch", "arm64", "-mmacosx-version-min=14.0"]
        host = tmp / "test"
        objects = []
        for src in sources:
            obj = tmp / (src.stem + ".o")
            run(*cxx, *flags, "-DNDEBUG", "-c", src, "-o", obj)
            objects.append(obj)
        run(*cxx, *flags, "-UNDEBUG", test, *objects, "-Wl,-export_dynamic", "-o", host)
        run(host, cwd=tmp)
        run(*cxx, *flags, *plugin_flags, "-DNDEBUG", "-dynamiclib", source, *objects, install_name, "-o", lib)
        run("codesign", "--force", "--sign", "-", lib)
        run("codesign", "--verify", "--strict", lib)
        run("xcrun", "lipo", lib, "-verify_arch", "arm64")
        run(host, lib, cwd=tmp)
        tool = subprocess.check_output(["xcrun", "clang++", "--version"], text=True).splitlines()[0]
        result = "Apple Silicon simulated host and dylib load passed. No gameplay verification."

    inspect(lib.read_bytes())
    prefix = f"mods/{PLUGIN}/"
    files = {prefix + lib.name: lib.read_bytes(), prefix + "mod.toml": (HERE / "mod.toml").read_bytes(),
             "README.md": (HERE / "README.md").read_bytes(),
             "CHECKLIST.md": (HERE / "CHECKLIST.md").read_bytes(),
             "examples/survey-9.sdpoints": (HERE / "examples/survey-9.sdpoints").read_bytes(),
             "LICENSE": (ROOT / "LICENSE").read_bytes(),
             "IMGUI-LICENSE.txt": (imgui / "LICENSE.txt").read_bytes(),
             "SDK-LICENSE": (sdk / "LICENSE").read_bytes(),
             "LOADER-LICENSE": (sdk / "upstream/LICENSE").read_bytes()}
    info = (f"S&D Survey for Mac {manifest['version']} (M001 through M012)\n"
            f"Game {TARGET}, arm64 macOS 14+, solo only\nSDK {SDK} {DIGEST}\n"
            f"{tool}\n{result}\nSource survey_mac.cpp SHA-256 {sha(source.read_bytes())}\n")
    files["BUILD.txt"] = info.encode()
    files["SHA256SUMS"] = "".join(f"{sha(data)}  {name}\n" for name, data in files.items()).encode()
    args.out.mkdir(parents=True, exist_ok=True)
    path = args.out / f"survey_mac-{manifest['version']}-{sha(lib.read_bytes())[:12]}-arm64.zip"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    with zipfile.ZipFile(path) as z:
        check(all(z.read(name) == data for name, data in files.items()), "ZIP verification failed")
    print(info, path, sha(path.read_bytes()), sep="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk-zip", type=Path, help="Local copy of the pinned SDK ZIP")
    parser.add_argument("--out", type=Path, default=ROOT / "dist/macos")
    parser.add_argument("--zig", help="Zig executable for cross-builds from an x64 MSVC developer prompt")
    parser.add_argument("--host-only", action="store_true", help="Only run the Windows simulated host")
    with tempfile.TemporaryDirectory(prefix="survey-mac-") as folder:
        build(Path(folder), parser.parse_args())

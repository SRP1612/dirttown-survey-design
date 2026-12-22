"""Compile independent executables concurrently. Run in order with no compiler load."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import subprocess
import sys
import time

MOD = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(MOD))
from native_build import FLAGS, imgui

UI = ("mapview_test", "world_mesh_test", "map_draw_perf_test")
OUT = Path("tests/build")


def main(single=None):
    start = time.perf_counter()
    jobs = min(6, os.cpu_count() or 1)
    jobs = max(1, min(int(os.environ.get("SD_TEST_JOBS", jobs)), 24))
    OUT.mkdir(parents=True, exist_ok=True)
    objects = imgui(OUT / "imgui")
    ordinary = sorted(p.stem for p in Path("tests").glob("*_test.cpp") if p.stem not in UI)
    if not ordinary:
        sys.exit("No native tests found")
    order = [*ordinary, *UI] if single is None else [single]

    def compile_test(name):
        args = ["cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/Ivendor/sdk"]
        if name in UI:
            args = ["cl", *FLAGS, "/W3"]
        args.extend([f"/Fe:{OUT}/{name}.exe", f"/Fo{OUT}/{name}.obj", f"tests/{name}.cpp"])
        if name in UI:
            args.extend([*objects, "/link", "user32.lib", "shell32.lib"])
        result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            sys.stdout.buffer.write(result.stdout)
            sys.exit(f"BUILD FAILED: {name}.cpp")

    # Start expensive translation units first. The map timing test runs last.
    queue = [*UI, *ordinary] if single is None else order
    with ThreadPoolExecutor(jobs) as pool:
        pending = [pool.submit(compile_test, name) for name in queue]
        try:
            for task in as_completed(pending):
                task.result()
        except BaseException:
            for task in pending:
                task.cancel()
            raise
    print(f"Compiled {len(order)} tests in {time.perf_counter()-start:.1f}s ({jobs} workers)", flush=True)
    for name in order:
        print("==", name, flush=True)
        exe = (OUT / (name + ".exe")).resolve()
        if subprocess.run([exe], cwd="tests").returncode:
            sys.exit(f"FAILED: {name}.cpp")


if __name__ == "__main__":
    os.chdir(MOD)
    main(sys.argv[1] if len(sys.argv) > 1 else None)

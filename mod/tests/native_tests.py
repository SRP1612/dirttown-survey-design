"""Compile and run independent test executables concurrently. Run timing checks alone at the end.

native_tests.py [name]   compile, then run every test (or just one)
native_tests.py compile  compile only, so other checks can overlap (see dev/beta.py)
native_tests.py run      run what "compile" just built in the same unchanged checkout
"""
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import re
import subprocess
import sys
import time

MOD = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(MOD))
from native_build import FLAGS, imgui
import locales

UI = ("mapview_test", "world_mesh_test", "map_draw_perf_test", "road_sides_test", "road_crown_test", "width_taper_test")
# These measure elapsed time. Keep every other test and compiler out of their way.
TIMED = ("evidence_test", "map_perf_test", "map_draw_perf_test")
# The longest map cases. Starting them first evens out the workers. Order never affects coverage.
SLOW = ("TestImportPanel", "TestRampPreview", "TestPenRoad", "TestSelectionPanel", "TestShadeAndCfContours",
        "TestMapUpdateTrack", "TestIndependentSnaps", "TestPadTransitionEditor", "TestPenPad", "TestForkEditor")
OUT = Path("tests/build")


def exe(name):
    return (OUT / (name + ".exe")).resolve()


def check_map_cases(source):
    """Every map test must be in kCases or called by another test. Otherwise it would silently never run."""
    unused = [name for name in re.findall(r"^static void (Test\w+)\([^;\n]*$", source, re.M)
              if len(re.findall(rf"\b{name}\b", source)) < 2]
    if unused:
        sys.exit("Add to kCases in mapview_test.cpp: " + ", ".join(unused))


def ui_flags(source):
    """The mod's own flags. NDEBUG would silently compile out every assert in a test that relies on them."""
    return [f for f in FLAGS if f != "/DNDEBUG" or "<cassert>" not in source]


def compile_all(order, jobs):
    start = time.perf_counter()
    if "mapview_test" in order:
        check_map_cases(Path("tests/mapview_test.cpp").read_text("utf-8"))
    OUT.mkdir(parents=True, exist_ok=True)
    # A failed compile must never leave an older program for "run" to pick up.
    for name in order:
        exe(name).unlink(missing_ok=True)
    locales.check()
    # playtest_integration.bat owns tests/build/imgui and can run at the same time.
    objects = imgui(OUT / "native_imgui")

    def compile_test(name):
        args = ["cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/Ivendor/sdk"]
        if name in UI:
            args = ["cl", *ui_flags(Path(f"tests/{name}.cpp").read_text("utf-8")), "/W3"]
        args.extend([f"/Fe:{OUT}/{name}.exe", f"/Fo{OUT}/{name}.obj", f"tests/{name}.cpp"])
        if name in UI:
            args.extend([*objects, "/link", "user32.lib", "shell32.lib"])
        result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            sys.stdout.buffer.write(result.stdout)
            sys.exit(f"BUILD FAILED: {name}.cpp")

    # Start expensive translation units first.
    queue = sorted(order, key=lambda name: name not in UI)
    each(compile_test, queue, jobs)
    print(f"Compiled {len(order)} tests in {time.perf_counter()-start:.1f}s ({jobs} workers)", flush=True)


def each(work, items, jobs):
    """Run every item. The first failure cancels whatever has not started."""
    with ThreadPoolExecutor(jobs) as pool:
        pending = [pool.submit(work, item) for item in items]
        try:
            for task in as_completed(pending):
                task.result()
        except BaseException:
            for task in pending:
                task.cancel()
            raise


def run_all(order, jobs):
    start = time.perf_counter()
    missing = [name for name in order if not exe(name).is_file()]
    if missing:
        sys.exit("Not compiled: " + ", ".join(missing))
    results = {}
    work = []
    for name in order:
        if name == "mapview_test":
            listed = subprocess.run([exe(name), "--list"], stdout=subprocess.PIPE, text=True)
            cases = listed.stdout.split()
            if listed.returncode or not cases or len(cases) != len(set(cases)):
                sys.exit("FAILED: mapview_test.cpp --list")
            work += [(name, case) for case in cases]
        elif name not in TIMED:
            work.append((name, None))
    # Longest first: slow map cases, other tests, then the remaining short cases.
    work.sort(key=lambda w: SLOW.index(w[1]) if w[1] in SLOW else len(SLOW) + (w[1] is not None))

    def run_test(item):
        name, case = item
        result = subprocess.run([exe(name), *([case] if case else [])], cwd="tests",
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            sys.stdout.buffer.write(result.stdout)
            sys.stdout.buffer.flush()
            sys.exit(f"FAILED: {name}.cpp {case or ''} (exit {result.returncode})")
        results[item] = result.stdout

    each(run_test, work, jobs)
    # Report in a fixed order, whichever worker finished first.
    for name in order:
        if (name, None) in results:
            print("==", name, flush=True)
            sys.stdout.buffer.write(results[name, None])
            sys.stdout.buffer.flush()
        elif name == "mapview_test":
            print("==", name, flush=True)
            checks = 0
            for case in cases:
                match = re.search(rb"mapview: (\d+) checks, 0 failed", results[name, case])
                if not match:
                    sys.exit(f"FAILED: mapview_test.cpp {case} did not finish")
                checks += int(match[1])
            print(f"mapview: {checks} checks, 0 failed ({len(cases)} cases)", flush=True)
    for name in TIMED:
        if name in order:
            print("==", name, flush=True)
            if subprocess.run([exe(name)], cwd="tests").returncode:
                sys.exit(f"FAILED: {name}.cpp")
    print(f"Ran {len(order)} tests in {time.perf_counter()-start:.1f}s ({jobs} workers)", flush=True)


def main(target=None):
    jobs = min(6, os.cpu_count() or 1)
    jobs = max(1, min(int(os.environ.get("SD_TEST_JOBS", jobs)), 24))
    ordinary = sorted(p.stem for p in Path("tests").glob("*_test.cpp") if p.stem not in UI)
    if not ordinary:
        sys.exit("No native tests found")
    phase = target if target in ("compile", "run") else None
    order = [*ordinary, *UI] if phase or target is None else [target]
    if phase != "run":
        compile_all(order, jobs)
    if phase != "compile":
        run_all(order, jobs)


if __name__ == "__main__":
    os.chdir(MOD)
    main(sys.argv[1] if len(sys.argv) > 1 else None)

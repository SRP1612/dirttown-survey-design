"""Run the native tests under AddressSanitizer: reads or writes outside or after an object's lifetime.

memory_tests.py          every native test, each map case, and the two tests that compile the whole mod
memory_tests.py [name]   just one, such as mapview_test or playtest_integration

Finds what the ordinary run can miss, because freed memory often still holds the right value.
Every failure is reported. Its own output folder, so the ordinary test programs are left alone.
"""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
from native_tests import FLAGS, MOD, SLOW, UI, imgui

OUT = Path("tests/build/asan")
WHOLE_MOD = ("playtest_integration", "slip_volumes_integration")
# Asserts stay on. /Z7 keeps symbols in the objects, so parallel compilers never share a PDB.
ASAN = ["/O2", "/Z7", "/fsanitize=address"]
SMALL = ["/nologo", "/std:c++20", "/EHsc", "/Ivendor/sdk", *ASAN]
FULL = [*(f for f in FLAGS if f not in ("/O2", "/DNDEBUG")), *ASAN]
LIMIT = 300  # seconds for one program


def exe(name):
    return (OUT / (name + ".exe")).resolve()


def summary(output):
    """The sanitizer's report from its first line, or the end of an ordinary failure."""
    lines = output.decode("utf-8", "replace").splitlines()
    for i, line in enumerate(lines):
        if "ERROR: AddressSanitizer" in line:
            return "\n".join(lines[i:i+24])
    return "\n".join([x for x in lines if x.startswith("FAIL")][:8] or lines[-8:])


def execute(args, **kwargs):
    try:
        r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=LIMIT, **kwargs)
        return r.returncode, r.stdout
    except subprocess.TimeoutExpired as exc:
        return 1, (exc.stdout or b"") + f"\nTimed out after {LIMIT}s".encode()


def compile_one(name, objects):
    exe(name).unlink(missing_ok=True)
    full = name in UI or name in WHOLE_MOD
    args = ["cl", *(FULL if full else SMALL), f"/Fe:{OUT}/{name}.exe", f"/Fo{OUT}/{name}.obj", f"tests/{name}.cpp",
            *(objects if full else []), "/link", "/INCREMENTAL:NO", "user32.lib", "shell32.lib", "ole32.lib"]
    return execute(args)


def run_one(name, case):
    # Instrumented code is slower. Budgets belong to the ordinary run.
    # Short allocation stacks save about a third of the time. They change the report, not what is detected.
    env = dict(os.environ, MAP_PERF_SCALE="20", ASAN_OPTIONS=os.environ.get("ASAN_OPTIONS", "malloc_context_size=5"))
    if name == "playtest_integration":
        with tempfile.TemporaryDirectory(prefix="survey-memory-") as tmp:
            return execute([sys.executable, "-I", "dump_log_fixture.py", tmp, str(exe(name))], cwd="tests", env=env)
    return execute([exe(name), *([case] if case else [])], cwd="tests", env=env)


def main(target=None):
    cpus = os.cpu_count() or 1
    jobs = max(1, min(int(os.environ.get("SD_TEST_JOBS", min(6, cpus))), 24))
    # Nothing here is timed and each run is one light process, so use up to half the PC unless told otherwise.
    runners = jobs if "SD_TEST_JOBS" in os.environ else max(jobs, min(12, cpus // 2))
    names = sorted(p.stem for p in Path("tests").glob("*_test.cpp")) + list(WHOLE_MOD)
    if target:
        if target not in names:
            sys.exit(f"No native test named {target}")
        names = [target]
    start = time.perf_counter()
    OUT.mkdir(parents=True, exist_ok=True)
    big = (*WHOLE_MOD, *UI)
    objects = imgui(OUT / "imgui", flags=FULL) if set(names) & set(big) else []
    failures = {}
    times = {}

    def timed(work, item):
        began = time.perf_counter()
        result = work(*item)
        times[item] = time.perf_counter() - began
        return result

    def each(work, items, jobs):
        with ThreadPoolExecutor(jobs) as pool:
            for item, (code, output) in zip(items, pool.map(lambda i: timed(work, i), items)):
                if code:
                    failures[" ".join(x for x in item if isinstance(x, str))] = summary(output)

    names.sort(key=lambda n: n not in big)
    each(lambda name: compile_one(name, objects), [(n,) for n in names], jobs)
    print(f"Compiled {len(names)} tests in {time.perf_counter()-start:.1f}s ({jobs} workers)", flush=True)
    work = []
    for name in names:
        if name in failures:
            continue
        if name == "mapview_test":
            code, output = execute([exe(name), "--list"])
            cases = output.decode().split()
            if code or not cases:
                failures[name + " --list"] = summary(output)
            work += [(name, case) for case in cases]
        else:
            work.append((name, None))
    # Longest first, as in native_tests.
    work.sort(key=lambda w: (w[0] not in WHOLE_MOD, SLOW.index(w[1]) if w[1] in SLOW else len(SLOW)))
    times.clear()
    each(run_one, work, runners)
    slowest = sorted(times, key=times.get, reverse=True)[:5]
    print("Slowest:", ", ".join(f"{case or name} {times[name, case]:.0f}s" for name, case in slowest))
    for name, text in failures.items():
        print(f"\nFAILED: {name}\n{text}")
    print(f"\nMemory check: {len(names)} tests, {len(work)} runs, {len(failures)} failed "
          f"in {time.perf_counter()-start:.0f}s", flush=True)
    return bool(failures)


if __name__ == "__main__":
    os.chdir(MOD)
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else None))

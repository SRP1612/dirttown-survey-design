"""Run playtest integration against an isolated, game-shaped F8 dump."""
from pathlib import Path
import json
import shutil
import subprocess
import sys
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(sys.argv[1])
dump = root / "123/dumps/mark_123-20261221-170110_t987.zip"
dump.parent.mkdir(parents=True)
(root / "123/log").mkdir()
members = {"state.txt": b"[world]\ntick 987\n", "log.txt": b"game only", "shot_ui.jpg": bytes(range(256))}
with ZipFile(dump, "x", compression=ZIP_DEFLATED) as z:
    for name, data in members.items():
        z.writestr(name, data)
shutil.copyfile(dump, root / "machine.zip")
program = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).parent / "build/playtest_integration.exe"
subprocess.run([program, root], check=True)
with ZipFile(root / "machine.zip") as z:
    assert z.testzip() is None and all(z.read(n) == v for n,v in members.items())
    report = json.loads(z.read("survey_design.machine.json"))
    assert report == json.loads((root / "machine.json").read_text())
    assert report["samples"] == 3 and report["calibration"]["axes"]["arm"]["full_travel"]
    assert [p["sweep_position"] for p in report["poses"]] == [0, 1, 2]
    assert report["poses"][2]["sweep_axis"] == "arm"
with ZipFile(dump) as z:
    assert z.testzip() is None and len(z.infolist()) == len(members) + 1
    assert all(z.read(name) == data for name, data in members.items())
    assert z.read("survey_design.log") == b"ready: frame 1, ground yes\nCurrent keys: map Alt+M\n"
assert list(dump.parent.iterdir()) == [dump]

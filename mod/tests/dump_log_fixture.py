"""Run playtest integration against an isolated, game-shaped F8 dump."""
from pathlib import Path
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
subprocess.run([Path(__file__).parent / "build/playtest_integration.exe", root], check=True)
with ZipFile(dump) as z:
    assert z.testzip() is None and len(z.infolist()) == len(members) + 1
    assert all(z.read(name) == data for name, data in members.items())
    assert z.read("survey_design.log") == b"ready: frame 1, ground yes\nCurrent keys: map Alt+M\n"
assert list(dump.parent.iterdir()) == [dump]

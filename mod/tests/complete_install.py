"""Check the complete download without touching the installed game."""
from pathlib import Path
import runpy
import sys

if __name__ == "__main__":
    runpy.run_path(str(Path(__file__).with_name("manual_install.py")))["check"](
        "complete", beta=sys.argv[1:] == ["--beta"])

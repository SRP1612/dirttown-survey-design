"""Cut a release, only through the release gate:  release.bat   (or python -I dev\\release.py)

  1. turns the repo's git hooks on (a tag push re-runs the gate, so a hand-made tag can't skip it)
  2. runs dev/release_gate.py in full; stops unless it says READY
  3. asks, then tags vX.Y.Z on HEAD and pushes main and the tag
  4. writes dist/release-notes-X.Y.Z.md (the CHANGELOG section) and makes the GitHub Release with both zips
     (needs the GitHub CLI 'gh'; without it, it prints the steps to do it on the website)
  5. asks, then updates Nexus (dev/nexus.py publish): both zips as new file versions, the mod version, the
     changelog, the page text from dev/nexus/description.bbcode. Needs a Nexus API key (see dev/nexus.py); without
     one it prints the command to run later. Pictures stay a manual step.
"""
from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent


def run(*cmd: str, check: bool = True) -> subprocess.CompletedProcess:
    print("> " + " ".join(cmd))
    r = subprocess.run(cmd, cwd=REPO)
    if check and r.returncode:
        sys.exit(f"release stopped: '{' '.join(cmd)}' failed")
    return r


def out(*cmd: str) -> str:
    return subprocess.run(cmd, cwd=REPO, capture_output=True, text=True).stdout.strip()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--yes", action="store_true", help="don't ask before tagging and pushing")
    ap.add_argument("--github-only", action="store_true", help="skip all Nexus requests, including the dry run")
    a = ap.parse_args()

    m = re.search(r'^\s*version\s*=\s*"([^"]+)"', (REPO / "mod" / "mod.toml").read_text(encoding="utf-8"), re.M)
    version = m.group(1)
    tag = f"v{version}"

    if out("git", "config", "core.hooksPath") != "dev/hooks":
        run("git", "config", "core.hooksPath", "dev/hooks")

    print(f"\n== Release gate for {version} ==")
    if subprocess.run([sys.executable, "-I", str(REPO / "dev" / "release_gate.py")], cwd=REPO).returncode:
        print(f"\nNo release: the gate did not pass. Fix what it lists and run this again.")
        return 1

    if out("git", "ls-remote", "--tags", "origin", f"refs/tags/{tag}"):
        sys.exit(f"{tag} is already on GitHub: bump the version for a new release")
    if not a.yes and input(f"\nTag {tag} on HEAD and publish it? [y/N] ").strip().lower() != "y":
        print("Nothing done.")
        return 1

    if not out("git", "tag", "--list", tag):
        run("git", "tag", "-a", tag, "-m", f"Survey and Design {version}")
    run("git", "push", "origin", "HEAD:main")
    if run("git", "push", "origin", tag, check=False).returncode:   # the pre-push hook runs the gate again
        run("git", "tag", "-d", tag, check=False)
        sys.exit("release stopped: the tag push was refused; the local tag was removed")

    text = (REPO / "CHANGELOG.md").read_text(encoding="utf-8")
    sec = re.search(rf"^## {re.escape(version)}(?=\s|$).*?\n(.*?)(?=^## |\Z)", text, re.S | re.M)
    notes = REPO / "dist" / f"release-notes-{version}.md"
    notes.write_text(sec.group(1).strip() + "\n", encoding="utf-8")
    zips = [str(REPO / "dist" / f"survey_design-{version}.zip"), str(REPO / "dist" / f"survey_design-tools-{version}.zip")]
    if shutil.which("gh"):
        run("gh", "release", "create", tag, *zips, "--title", f"Survey and Design {version}", "--notes-file", str(notes))
    else:
        print(f"\nGitHub CLI not found. On GitHub: Releases > Draft a new release > tag {tag}, paste\n"
              f"  {notes}\nand attach\n  " + "\n  ".join(zips))
    if a.github_only:
        print("GitHub only. Nexus unchanged.")
        return 0
    nexus = [sys.executable, "-I", str(REPO / "dev" / "nexus.py")]
    later = "python -I dev\\nexus.py publish"
    print(f"\n== Nexus (mod 397) ==")
    if subprocess.run([*nexus, "publish", "--dry-run"], cwd=REPO).returncode:
        print(f"Nexus not updated. Fix the above (API key: see dev\\nexus.py), then run: {later}")
        return 0
    if a.yes or input("\nUpload to Nexus and update its page as shown? [y/N] ").strip().lower() == "y":
        if subprocess.run([*nexus, "publish"], cwd=REPO).returncode:
            print(f"Nexus update stopped part way. Run again (done steps are skipped): {later}")
    else:
        print(f"Nexus not updated. Later: {later}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

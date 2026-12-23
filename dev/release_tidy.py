"""List or delete what release checks leave behind. Default: list only.

Deletes only these leftovers, each recognised by name AND content or age:
  temporary folders   guide PDF browser profiles and test fixtures in %TEMP%, a day or older
  duplicate ZIPs      verified Nexus downloads and private release copies identical to the reviewed ZIP in dist/
  old install backups before-* folders past the newest five. An older one stays if it holds the only copy of
                      a save, project, design, ground capture or journal among the backups being kept
Other backups, playtest evidence, betas, mod/build and dist/ are never touched.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import re
import shutil
import stat
import tempfile
import time
import tomllib

import release_policy as policy

DAY = 24 * 60 * 60
# Names made by docs/build_manual.py, mod/tests/playtest_integration.bat and migration_integration.bat.
TEMPORARY = re.compile(r"guide_pdf_[a-z0-9_]{8}|survey-(?:playtest|migration)-[0-9]+-[0-9]+")
# Nexus renames downloads: "Survey Design Complete 397 1.1.0.0 2026-12-22T07-33Z abc.zip"
DOWNLOAD = re.compile(rf"Survey Design .*\b397 ({policy.VERSION}) .*\.zip")
KEEP_BACKUPS = 5
PLAYER_DATA = {".save", ".sdpoints", ".dtdesign", ".dteg", ".jsonl"}


def is_link(path):
    return path.is_symlink() or path.is_junction()


def temporary(temp, now):
    """Recent folders can belong to a running build or a failure still being looked at."""
    return [p for p in sorted(temp.iterdir()) if TEMPORARY.fullmatch(p.name) and not is_link(p) and p.is_dir()
            and now - p.stat().st_mtime >= DAY]


def reviewed(version):
    """Hashes of dist ZIPs that match the sign-off, once the version's downloads have been verified."""
    signoff = policy.ROOT / f"dev/signoff/{version}.md"
    names = policy.archive_names(version)
    if policy.parts(version) <= policy.parts("1.1.0.0"):
        names.pop("guide_zh")  # These signed sets predate the optional guide.
    archives = [policy.ROOT / "dist" / name for name in names.values()]
    if not signoff.is_file() or not all(p.is_file() for p in archives):
        return {}
    sums = policy.checksums(archives)
    if not all(f"- {line}" in signoff.read_text("utf-8").splitlines() for line in sums):
        return {}
    last = tomllib.loads((policy.ROOT / "dev/nexus.toml").read_text("utf-8"))["last_release"]
    proof = policy.ROOT / f"dist/release-{version}/verified.md"
    if policy.parts(version) > policy.parts(last):
        text = proof.read_text("utf-8") if proof.is_file() else ""
        if not all(line in text for line in sums):
            return {}
    return {line.split("  ")[0]: p for line, p in zip(sums, archives)}


def duplicates(downloads, private):
    found = {}
    for path in downloads.glob("Survey Design *.zip") if downloads.is_dir() else ():
        if match := DOWNLOAD.fullmatch(path.name):
            found.setdefault(match[1], []).append(path)
    for folder in private.iterdir() if private.is_dir() else ():
        if re.fullmatch(policy.VERSION, folder.name) and not is_link(folder):
            found.setdefault(folder.name, []).extend(
                p for name in policy.archive_names(folder.name).values() for p in folder.glob(f"*/{name}"))
    result = []
    for version, paths in found.items():
        known = reviewed(version)
        for path in sorted(paths):
            if known and not is_link(path) and policy.checksums([path])[0].split("  ")[0] in known:
                result.append(path)
    return result


def taken(folder):
    """Backup time from its name. Copying or moving a folder changes its modified time."""
    match = re.search(r"-(20[0-9]{6})(?:-([0-9]{6}))?(?![0-9a-f])", folder.name)
    if match:
        return match[1] + (match[2] or "000000")
    return time.strftime("%Y%m%d%H%M%S", time.localtime(folder.stat().st_mtime))


def player_data(folder):
    def unreadable(error):
        raise error
    return {hashlib.sha256((Path(root) / name).read_bytes()).digest()
            for root, _, files in os.walk(folder, onerror=unreadable) for name in files
            if Path(name).suffix.lower() in PLAYER_DATA}


def old_backups(roots, pool):
    """Returns (removable, kept for their data). Newest first, so the latest folder with each file is the keeper."""
    folders = sorted((p for root in roots if root.is_dir() for p in root.iterdir()
                      if p.name.lower().startswith("before-") and p.is_dir() and not is_link(p)), key=taken, reverse=True)
    if len(folders) <= KEEP_BACKUPS:
        return [], []
    seen, removable, kept = set(), [], []
    for i, (folder, data) in enumerate(zip(folders, pool.map(player_data, folders))):
        if i < KEEP_BACKUPS or data - seen:
            seen |= data
            if i >= KEEP_BACKUPS:
                kept.append(folder)
        else:
            removable.append(folder)
    return removable, kept


def size(path):
    if path.is_file():
        return path.stat().st_size
    total = 0
    for root, _, files in os.walk(path):
        for name in files:
            try:
                total += os.lstat(os.path.join(root, name)).st_size
            except OSError:
                pass
    return total


def writable_folder(function, path, error):
    """OneDrive marks its folders read-only, and Windows then refuses to remove them even when empty."""
    if function is os.rmdir:
        try:
            os.chmod(path, stat.S_IWRITE)
            os.rmdir(path)
        except OSError:
            pass  # remove() reports whatever is left


def remove(path):
    if path.is_dir():
        shutil.rmtree(path, onexc=writable_folder)
    else:
        try:
            path.unlink()
        except OSError:
            pass
    return not path.exists()


def main(argv, *, temp=None, downloads=None, private=None, backups=None):
    ap = argparse.ArgumentParser(prog="release.bat tidy", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--delete", action="store_true", help="delete the listed items")
    args = ap.parse_args(argv)
    temp = temp or Path(tempfile.gettempdir())
    downloads = downloads or Path.home() / "Downloads"
    local = Path(os.environ["LOCALAPPDATA"])
    private = private or local / "SurveyDesign/Release"
    backups = backups or [local / "SurveyDesign/Backups", local / "SurveyDesignBackups", policy.ROOT / "backups"]
    failed = []
    total = 0
    with ThreadPoolExecutor(8) as pool:
        removable, kept = old_backups(backups, pool)
        groups = [("Temporary build and test folders", temporary(temp, time.time())),
                  ("ZIPs identical to the verified release in dist", duplicates(downloads, private)),
                  (f"Install backups past the newest {KEEP_BACKUPS}", removable)]
        for title, paths in groups:
            sizes = list(pool.map(size, paths))
            total += sum(sizes)
            print(f"{title}: {len(paths)}, {sum(sizes) / 1e6:,.0f} MB")
            for path, n in zip(paths, sizes):
                print(f"  {n / 1e6:8,.1f} MB  {path}")
            if args.delete:
                failed += [p for p, gone in zip(paths, pool.map(remove, paths)) if not gone]
    if kept:
        print("Older backups kept for data found in no newer kept backup:\n  " + "\n  ".join(map(str, kept)))
    if not any(paths for _, paths in groups):
        print("Nothing to tidy.")
    elif not args.delete:
        print(f"Listed only, {total / 1e6:,.0f} MB. Run release.bat tidy --delete to remove these.")
    else:
        print("Deleted." if not failed else "Could not fully delete:\n  " + "\n  ".join(map(str, failed)))
    return 1 if failed else 0

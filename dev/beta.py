"""Prepare a private, numbered snapshot of the current working sources. No publishing."""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import tempfile
import tomllib
from zipfile import ZIP_DEFLATED, ZipFile

import release_policy as policy

REPO = policy.ROOT
BETA = Path(os.environ.get("LOCALAPPDATA", Path.home())) / "SurveyDesign/Beta"
DOWNLOADS = Path.home() / "Dropbox/Survey and Design - Beta Downloads"
EDITIONS = ("Standalone", "Complete", "Plugin")
BUILD = re.compile(r"B([0-9]{3,})(?:\.([1-9][0-9]*))?")
INPUTS = ("mod", "docs/images", "docs/media", "docs/build_manual.py", "docs/GUIDE.md",
          "docs/KEYS.md", "README.md", "CHANGELOG.md", "LICENSE", "dev/release_archives.py",
          "dev/release_policy.py", "dev/beta.py", "dev/beta_feedback.py", "dev/evidence.py", "dev/TESTING.md",
          "dev/debug_timeline.py", "dev/evidence_shots.py",
          "dev/compare_crew.py", "dev/export_crew_measurement.py")


def order(number):
    """Sort key. B023.10 follows B023.9, and B024 follows both."""
    series, step = BUILD.fullmatch(number).groups()
    return int(series), int(step or 0)


def next_id(root, shared=DOWNLOADS, new_series=False):
    """The next increment. Only a minor or major feature release starts a new series."""
    series, step = max((order(p.name) for location in (root, shared) if location.is_dir()
                        for p in location.iterdir() if BUILD.fullmatch(p.name)), default=(0, 0))
    if new_series or not series:
        return f"B{series+1:03}"
    return f"B{series:03}.{step+1}"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inputs():
    names = policy.git("ls-files", "-z", "-co", "--exclude-standard", "--", *INPUTS).split("\0")
    return {name: digest((REPO / name).read_bytes()) for name in sorted(set(names))
            if name and (REPO / name).is_file()}


def enable_debug_recorder(path):
    """Change only the isolated beta manifest, before hashing or compiling it."""
    source = path.read_bytes()
    updated, count = re.subn(rb'(?m)^(name = "playtest mode"\r?\ndefault = )"off"(?=\r?$)',
                             rb'\1"debug"', source)
    if count != 1:
        raise ValueError("Check the playtest mode default before preparing a debug beta.")
    path.write_bytes(updated)


def snapshot(work, out, number, *, debug_recorder=False):
    head = policy.git("rev-parse", "HEAD")
    files = inputs()
    for name, expected in files.items():
        dest = work / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(REPO / name, dest)
        if digest(dest.read_bytes()) != expected:
            raise ValueError(f"Source changed while copying {name}. Try again.")
    if files != inputs() or head != policy.git("rev-parse", "HEAD"):
        raise ValueError("Working inputs changed during the snapshot. Try again.")
    if debug_recorder:
        enable_debug_recorder(work / "mod/mod.toml")
        files["mod/mod.toml"] = digest((work / "mod/mod.toml").read_bytes())
    fingerprint = digest(json.dumps(files, sort_keys=True).encode())
    revision = f"{number}-{head[:8]}-{fingerprint[:12]}"
    header = work / "mod/build/beta_build.h"
    header.parent.mkdir(exist_ok=True)
    header.write_text(f'#define SD_BETA_LABEL "  |  BETA {number}"\n'
                      f'#define SD_BETA_REVISION "{revision}"\n', encoding="ascii")
    with ZipFile(out / "source.zip", "w", compression=ZIP_DEFLATED) as z:
        for name in [*files, "mod/build/beta_build.h"]:
            z.write(work / name, name)
    manifest = tomllib.loads((work / "mod/mod.toml").read_text("utf-8"))
    mode = next(s["default"] for s in manifest["setting"] if s["name"] == "playtest mode")
    return dict(beta=number, revision=revision, version=manifest["version"], head=head, playtest_mode=mode,
                inputs_sha256=fingerprint, source_sha256=digest((out / "source.zip").read_bytes()),
                created=datetime.now(timezone.utc).isoformat())


def check_tools():
    """The Python suites need the whole checkout, so they run here before the snapshot."""
    for folder in policy.PYTHON_TESTS:
        print("Running", folder, "tests", flush=True)
        subprocess.run([sys.executable, "-I", "-m", "unittest", "discover", "-s", folder], cwd=REPO, check=True)


def compile_and_test(work):
    git_dir = policy.git("rev-parse", "--absolute-git-dir")

    def run(*args, beta=False):
        print("Running", *args, flush=True)
        env = os.environ.copy()
        if args[-1].endswith("migration_integration.bat"):
            env["GIT_DIR"] = git_dir  # the snapshot has no history to read the old version from
        if beta:
            env["CL"] = env.get("CL", "") + " /DSURVEY_BETA_BUILD"
        subprocess.run(args, cwd=work, check=True, env=env)

    def batch(script, *args):
        run("cmd", "/d", "/c", script, *args, beta=script == r"mod\build.bat")

    # Reuse the pinned upstream Git objects without modifying the regular build.
    source = runpy.run_path(str(work / "mod/complete/prepare.py"))["SOURCE"]
    cache = REPO / source.relative_to(work)
    if cache.is_dir():
        run("git", "clone", "--no-hardlinks", "--no-checkout", str(cache), str(source))
    batch(r"mod\build.bat", "all")
    # Separate output trees. Wait for every worker before packaging or timing frames.
    with ThreadPoolExecutor(4) as pool:
        native = pool.submit(batch, r"mod\tests\run_tests.bat", "compile")
        playtest = pool.submit(batch, r"mod\tests\playtest_integration.bat")
        migration = pool.submit(batch, r"mod\tests\migration_integration.bat")
        manual = pool.submit(run, sys.executable, "-I", "docs/build_manual.py")
        batch(r"mod\tests\standalone_smoke.bat")
        batch(r"mod\tests\complete_smoke.bat")
        manual.result()
        playtest.result()
        migration.result()
        native.result()
    for edition in ("standalone", "complete"):
        run(sys.executable, "-I", f"mod/tests/{edition}_install.py", "--beta")
    batch(r"mod\tests\run_tests.bat", "run")


def welcome(number, mode="off"):
    recorder = ("Local debug recording starts on for new installations." if mode == "debug"
                else "Local debug recording is optional and starts off.")
    return f"""Survey and Design | Private beta {number}

Play as you normally would. Tell us what you built or what felt off in #beta-chat.
Even a quick "I made a haul road with a friend and it worked" helps.
There are no assignments or deadlines. Please keep the build in this group.

Before playing
Close Dirt Town. Back up the previous mod, saves, mod_configs and any custom
survey folder together. Play on a copy. Restore the whole set to roll back.
Each player installs one edition on their own PC. Never share version.dll.
For Steam auto sync, use the same beta ({number}) on the host and guests.
For manual sharing, send only the exported .sdsync file.

Standalone or Complete
Extract the ZIP to Downloads. Copy only version.dll next to dirttown.exe.
Never overwrite it. See README.txt for updates.

Plugin only
With a compatible loader, put the unopened plugin ZIP in mods.

Illustrated guide online
https://github.com/SRP1612/dirttown-survey-design/blob/main/docs/GUIDE.md
Ctrl+End opens the key card by default. Look for BETA {number} in its heading.

If something goes wrong
Use #beta-bugs. One issue per post. What did you do, what did you expect,
and what happened? Include {number}, edition, game build and solo, host or guest.
If you have a clip, a short one around the problem is plenty.

Local debug recorder
{recorder} Existing settings stay in effect.
Before launching, check mod_configs\\survey_design.ini in your game folder.
Set playtest mode = debug to record, or playtest mode = off to opt out.
Turn it off after testing. This setting can carry over to other builds.
S&D logs actions, timings and available machine readings locally. No automatic upload.

Mark a problem with Alt+End
1. On site, finish typing and tap Alt+End once. Release both keys promptly
   (within two seconds). Keep the game in focus and play for five more seconds.
2. S&D marks up to 30 seconds before and five seconds after the tap in the
   journal. Releasing the keys requests an F8 ZIP with screenshots and game data.
3. Check Esc > Open Dumps Folder. If the ZIP is missing after a few seconds,
   press F8 once. If you rebound the shortcut, see Map > Keys F1 > Change keys.

Optional private evidence
A description is enough. Include local time and time zone. The matching .jsonl
journal is separate, in the evidence folder under your S&D output folder
(normally mod_configs\\survey_design\\evidence). Review both files for account
IDs, save names, paths, screenshots, coordinates and controls. Keep files and
dump names out of channels. Send reviewed files only by private Discord DM
to Stickypow2821 (stickypow_2821). If DMs fail, ask for help without files.
"""


def archive_name(number, edition):
    return f"SurveyDesign-{number}-{edition}.zip"


def inspect_archive(path, edition, revision):
    with ZipFile(path) as z:
        dlls = [p for p in z.namelist() if p.lower().endswith(".dll")]
        if len(dlls) != 1 or z.testzip() is not None:
            raise ValueError(f"Invalid ZIP contents in {path.name}")
        payload = z.read(dlls[0])
        if revision.encode() + b"\0" not in payload or b"BETA " + revision.split("-")[0].encode() not in payload:
            raise ValueError(f"Missing beta identity in {path.name}")
        if edition == "Plugin" and dlls[0] != "mods/survey_design/survey_design.dll":
            raise ValueError("Unexpected plugin layout")
        return digest(payload)


def package(work, out, info, notes):
    number = info["beta"]
    mode = info["playtest_mode"]
    instructions = welcome(number, mode)
    writers = runpy.run_path(str(work / "dev/release_archives.py"))
    downloads = out / "Downloads"
    downloads.mkdir()
    info["dll_sha256"] = {}
    for edition in EDITIONS:
        path = downloads / archive_name(number, edition)
        if edition == "Plugin":
            writers["standalone"]["write_plugin"](path, beta=True)
        else:
            writers["EDITIONS"][edition.lower()](path, number, beta=True)
        with ZipFile(path, "a", compression=ZIP_DEFLATED) as z:
            prefix = z.namelist()[0].rsplit("/", 1)[0] + "/"
            z.writestr(prefix + "BETA.txt", instructions)
            writers["check_contents"](z.namelist(), edition.lower(), beta=True)
        info["dll_sha256"][edition] = inspect_archive(path, edition, info["revision"])
    (downloads / "START-HERE.txt").write_text(instructions, encoding="utf-8")
    tip = ("Debug recording is on for fresh settings. Upgrading? Check playtest mode = debug "
           "in mod_configs\\survey_design.ini. To mark a problem, tap Alt+End, release both keys "
           "and play for five more seconds. See START-HERE for opt-out and private reporting.\n\n"
           if mode == "debug" else "")
    (downloads / "WHATS-NEW.txt").write_text(f"S&D private beta {number}\n\n{tip}{notes}\n", encoding="utf-8")
    sums = "\n".join(policy.checksums(sorted(downloads.iterdir()))) + "\n"
    (out / "SHA256SUMS").write_bytes(sums.encode())
    info["sums_sha256"] = digest(sums.encode())
    (out / "manifest.json").write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
    recorder = ("Debug recording starts **on** for fresh settings." if mode == "debug"
                else "Debug recording is optional and starts off.")
    (out / "discord-draft.md").write_text(
        f"**Survey and Design · Private beta {number}**\n\n{notes}\n\n"
        "Pick one attached ZIP and read START-HERE before installing. Back up your mod, saves, "
        "settings and survey data together and play on a copy.\n\n"
        f"{recorder} Existing settings stay in effect. Check `playtest mode = debug` "
        "in `mod_configs\\survey_design.ini` before launch, or use `playtest mode = off` to opt out. "
        "To mark an issue, **tap Alt+End once, release both keys promptly and keep playing for five seconds**. "
        "Check Esc > Open Dumps Folder for the F8 ZIP. The journal stays local. See START-HERE for details.\n\n"
        "Play at your own pace. Tell us what you did in #beta-chat, even if everything worked. "
        "Use #beta-bugs for issues. Your build number is on the key card (Ctrl+End by default). "
        "Keep raw files private and review them before uploading. Thanks for helping!\n\n"
        "Optional private evidence — DM Stickypow2821 (stickypow_2821) on Discord.\n", encoding="utf-8")


def checksum_path(folder):
    # Older numbered archives kept the checksum list beside the player files.
    private = folder / "SHA256SUMS"
    return private if private.is_file() else folder / "Downloads" / "SHA256SUMS"


def verify(folder):
    info = json.loads((folder / "manifest.json").read_text("utf-8"))
    number = info["beta"]
    if not BUILD.fullmatch(number) or not info["revision"].startswith(number + "-"):
        raise ValueError("Invalid beta identity")
    if digest((folder / "source.zip").read_bytes()) != info["source_sha256"]:
        raise ValueError("Source archive changed")
    downloads = folder / "Downloads"
    names = {"START-HERE.txt", "WHATS-NEW.txt", *(archive_name(number, e) for e in EDITIONS)}
    checksum = checksum_path(folder)
    expected = names | {"SHA256SUMS"} if checksum.parent == downloads else names
    if {p.name for p in downloads.iterdir()} != expected:
        raise ValueError("Unexpected or missing download. Keep maintainer files private.")
    sums = ("\n".join(policy.checksums(sorted(downloads / n for n in names))) + "\n").encode()
    if digest(sums) != info["sums_sha256"] or sums != checksum.read_bytes():
        raise ValueError("Beta download checksum mismatch")
    for edition in EDITIONS:
        sha = inspect_archive(downloads / archive_name(number, edition), edition, info["revision"])
        if sha != info["dll_sha256"][edition]:
            raise ValueError(f"Changed {edition} payload")
    return number


def prepare_private_files(folder):
    """Keep the archive, evidence, drafts and feedback outside the shared folder."""
    tracker = folder / "feedback.md"
    if not tracker.exists():
        tracker.write_text(
            f"# {folder.name} · private play notes\n\n"
            "Record what people actually did. Missing reports leave coverage unknown.\n\n"
            "| Activity | Edition and game build | Solo or role | Outcome | Forum post or capture time |\n"
            "| --- | --- | --- | --- | --- |\n\n"
            "## Bugs\n\n"
            "| Forum post | Status | Evidence reference | Fixed in | Verification |\n"
            "| --- | --- | --- | --- | --- |\n", encoding="utf-8")
    links = folder.parent / "links.json"
    draft = folder / "discord-draft.md"
    if links.is_file():
        urls = json.loads(links.read_text("utf-8-sig"))
        message = draft.read_text("utf-8")
        message = message.replace("[private upload request]", "DM Stickypow2821 (stickypow_2821) on Discord")
        for key, token, prefix in (("downloads", "[view-only folder]", "scl/fo/"),):
            if token not in message:
                continue
            url = urls[key]
            if not url.startswith("https://www.dropbox.com/" + prefix) or re.search(r"[\s<>]", url):
                raise ValueError(f"Check the Dropbox {key} link in {links}")
            message = message.replace(token, f"<{url}>")
        if len(message) > 2000:
            raise ValueError("Shorten the private Discord draft.")
        draft.write_text(message, encoding="utf-8")


def stage(folder, shared):
    """Only an explicit --dropbox may copy verified player files to the sync folder."""
    number = verify(folder)
    if folder.name != number or not shared.is_dir():
        raise ValueError("Check the beta folder name and Dropbox Beta Downloads location.")
    target = shared / number
    if target.exists():
        raise ValueError(f"{number} already exists in Dropbox. Never replace a shared beta.")
    with tempfile.TemporaryDirectory(dir=folder.parent, prefix=".copy-") as tmp:
        payload = Path(tmp) / number
        payload.mkdir()
        downloads = folder / "Downloads"
        sums = checksum_path(folder).read_bytes()
        if digest(sums) != json.loads((folder / "manifest.json").read_text("utf-8"))["sums_sha256"]:
            raise ValueError("Checksums changed during staging")
        for line in sums.decode().splitlines():
            sha, name = line.split("  ", 1)
            data = (downloads / name).read_bytes()
            if digest(data) != sha:
                raise ValueError("Downloads changed during staging")
            (payload / name).write_bytes(data)
        payload.rename(target)
    print("Copied checked downloads to", target, "\nConfirm sync before sharing the draft.")


def main(argv):
    parser = argparse.ArgumentParser(prog="release.bat beta", description=__doc__)
    options = parser.add_mutually_exclusive_group()
    options.add_argument("--verify", metavar="B001", help="recheck a saved local beta")
    options.add_argument("--dropbox", metavar="B001", help="copy verified player files to Beta Downloads")
    options.add_argument("--inbox", action="store_true", help="index private evidence locally")
    parser.add_argument("--notes", type=Path, help="player-facing changes for this build")
    parser.add_argument("--debug-recorder", action="store_true",
                        help="default to local debug recording in this new beta only")
    options.add_argument("--new-series", action="store_true",
                         help="advance the main number for the next minor or major feature release")
    args = parser.parse_args(argv)
    if args.debug_recorder and (args.inbox or args.verify is not None or args.dropbox is not None):
        parser.error("--debug-recorder is only for preparing a new beta")
    if args.inbox:
        import beta_feedback
        BETA.mkdir(parents=True, exist_ok=True)
        beta_feedback.index(BETA)
        return 0
    if args.verify is not None or args.dropbox is not None:
        number = args.dropbox if args.dropbox is not None else args.verify
        if not BUILD.fullmatch(number):
            raise ValueError("Expected a matching beta number such as B001 or B033.1")
        if args.dropbox:
            stage(BETA / number, DOWNLOADS)
        elif verify(BETA / number) == number:
            print("Verified", number, "source, downloads and all three DLLs.")
        else:
            raise ValueError("Beta number does not match the archive.")
        return 0
    notes = (args.notes or REPO / "dev/beta-notes.md").read_text("utf-8-sig").strip()
    if not notes or len(notes) > 900:
        raise ValueError("Supply 1 to 900 characters of beta notes.")
    check_tools()
    BETA.mkdir(parents=True, exist_ok=True)
    number = next_id(BETA, new_series=args.new_series)
    print("Preparing private", number, flush=True)
    with tempfile.TemporaryDirectory(dir=BETA, prefix=".build-") as tmp:
        out = Path(tmp) / "packet"
        out.mkdir()
        with tempfile.TemporaryDirectory(prefix="sd-beta-") as src:
            work = Path(src)
            info = snapshot(work, out, number, debug_recorder=args.debug_recorder)
            print("Snapshot", info["revision"], flush=True)
            compile_and_test(work)
            package(work, out, info, notes)
        verify(out)
        destination = BETA / number
        if destination.exists():
            raise ValueError("Number already used by another build. Retry.")
        out.rename(destination)
    prepare_private_files(destination)
    print("Verified private beta", destination, "\nDiscord attachments after approval: three ZIPs, START-HERE.txt and WHATS-NEW.txt. Nothing was uploaded.")
    return 0

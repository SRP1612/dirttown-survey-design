"""Survey and Design releases. Default: offline plan. See dev/RELEASING.md."""
from __future__ import annotations

import argparse
import http.client
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "dev"))
import release_gate as gate
import release_packet as packet
import release_policy as policy
import release_organizer as organizer


def run(*args):
    subprocess.run(args, cwd=REPO, check=True)


def confirm(question):
    return input(question + " [y/N] ").strip().lower() == "y"


def check(plan, partial=False):
    cmd = [sys.executable, "-I", "dev/release_gate.py", "--version", plan.version]
    if partial:
        cmd += ["--no-dist", "--no-tests"]
    result = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True, encoding="utf-8", errors="replace")
    report = result.stdout + result.stderr
    print(report)
    title = "Preflight" if partial else ("Express gate" if plan.express else "Full gate")
    packet.save(plan.folder, "release-report.md", "# " + title + "\n\n~~~\n" + report + "\n~~~")
    if not partial:
        record = plan.folder / "gate-pass.json"
        record.unlink(missing_ok=True)
        if result.returncode == 0:
            packet.save(plan.folder, record.name, json.dumps(gate_state(plan), indent=2))
    return result.returncode


def gate_state(plan):
    return {"commit": policy.git("rev-parse", "HEAD"), "archives": policy.checksums(plan.archives)}


def gate_passed(plan):
    """A full pass counts until the commit, working tree or any ZIP changes. The tag push still runs the gate."""
    record = plan.folder / "gate-pass.json"
    try:
        return (json.loads(record.read_text("utf-8")) == gate_state(plan)
                and not policy.git("status", "--porcelain", "--untracked-files=all"))
    except (OSError, ValueError):
        return False


def verify_github(plan):
    import release_archives

    policy.require_tag(plan.version)
    tag = "v" + plan.version
    refs = policy.git("ls-remote", "--tags", "origin", f"refs/tags/{tag}", f"refs/tags/{tag}^{{}}")
    if policy.git("rev-parse", "HEAD") not in [row.split()[0] for row in refs.splitlines()]:
        raise ValueError("Remote tag does not point to this commit")
    raw = subprocess.check_output(["gh", "release", "view", tag, "--json", "isDraft,isPrerelease,url,assets"], cwd=REPO)
    release = json.loads(raw)
    if release["isDraft"] or release["isPrerelease"] or release["url"].lower() != f"{packet.GITHUB}/releases/tag/{tag}".lower():
        raise ValueError("Expected a published GitHub release in this repository")
    # GitHub hashes each stored asset itself, so comparing its digests needs no download.
    digests = {asset["name"]: asset.get("digest") for asset in release["assets"]}
    for line in policy.checksums(plan.archives):
        sha, name = line.split("  ", 1)
        if not digests.get(name):
            raise ValueError(f"GitHub lists no SHA-256 for {name}. Check the release assets and update gh.")
        if digests[name] != "sha256:" + sha:
            raise ValueError(f"GitHub checksum mismatch for {name}")
    release_archives.check_public_set(plan.archives[0].parent, plan.version)
    print("Verified GitHub tag and the SHA-256 of all downloads.")
    return release["url"]


def verify(plan):
    url = verify_github(plan)
    lines = [url, *policy.checksums(plan.archives)]
    if plan.nexus_base:
        import nexus
        cfg = nexus.load_cfg()
        print("Match the reviewed uploads to the live Nexus files. Check current scans, page, gallery and changelog.")
        try:
            key = nexus.api_key()
        except nexus.NexusError:
            print("No API key. Check all current file IDs, versions, categories and scan results on the website.")
            for entry in cfg["file"]:
                print(entry.get("file_id", "new"), entry["category"], nexus.render(entry["zip"], {"version": plan.version}))
            lines.append("Nexus listings reviewed on the website.")
        else:
            listings = nexus.live_listings(cfg, plan.version, key)
            if len(listings) != len(plan.archives):
                raise ValueError("Incomplete Nexus file set")
            print(*listings, sep="\n")
            lines.extend(listings)
        art = "header and main image unchanged, " if plan.express else ""
        if not confirm(f"Nexus {plan.version}: all {len(plan.archives)} reviewed uploads live in the right slots, "
                       f"scans clear, links and page including media checked, {art}no discrepancies?"):
            raise ValueError("Nexus verification remains open")
        if plan.express:
            lines.append("Express verification: Nexus header and main image unchanged.")
        lines.append(f"Nexus mod 397 {plan.version} verified by operator against live listings and scans. "
                     "Hashes above cover reviewed ZIPs and GitHub assets only.")
    packet.save(plan.folder, "verified.md", "# Release verification\n\n" + packet.bullets(lines))
    print("Release verified. Discord delivery is separate.")


def publish(plan, args):
    tag = "v" + plan.version
    notes = plan.folder / "publishing/github-release.md"
    if not shutil.which("gh"):
        raise ValueError("Install and authenticate gh before publication. No tag created.")
    run("gh", "auth", "status")
    hooks = subprocess.run(["git", "config", "--get", "core.hooksPath"], cwd=REPO, capture_output=True, text=True)
    if hooks.stdout.strip() not in ("", "dev/hooks"):
        raise ValueError("Existing custom hooks configured. Integrate dev/hooks/pre-push before release.")
    repo_url = policy.git("remote", "get-url", "--push", "origin").lower().removesuffix(".git")
    if repo_url not in (packet.GITHUB.lower(), packet.GITHUB.lower().replace("https://github.com/", "git@github.com:")):
        raise ValueError("Check the origin push destination against the GitHub release link")
    if not args.yes and not confirm(f"Publish {tag} on GitHub from main?"):
        return 1
    if not hooks.stdout.strip():
        run("git", "config", "core.hooksPath", "dev/hooks")
    if not policy.git("tag", "--list", tag):
        run("git", "tag", "-a", tag, "-m", f"Survey and Design {plan.version}")
    policy.require_tag(plan.version)
    # GitHub Pages serves docs/ from the site branch, so the public guide moves only with a release.
    run("git", "push", "--atomic", "origin", "HEAD:main", "HEAD:site", f"refs/tags/{tag}")
    # A push can succeed before gh fails. Never replace an existing release or re-upload changed assets.
    if subprocess.run(["gh", "release", "view", tag], cwd=REPO, stdout=subprocess.DEVNULL).returncode:
        run("gh", "release", "create", tag, "--verify-tag", *map(str, plan.archives),
            "--title", f"Survey and Design {plan.version}", "--notes-file", str(notes))
    verify_github(plan)
    if plan.nexus_base and not args.github_only:
        cmd = [sys.executable, "-I", "dev/nexus.py", "publish"]
        print("For manual upload use the reviewed ZIPs and", plan.folder / "publishing", flush=True)
        run(*cmd, "--dry-run")
        if not args.yes and not confirm("Update Nexus files, changelog and page as shown?"):
            print("Nexus pending. Resume with publish or complete the manual upload.")
            return 1
        run(*cmd)
        if plan.express:
            print("Update gallery images and captions in the Nexus editor. Preserve the live header and main image.")
    elif plan.nexus_base:
        print("Nexus deferred. Complete the manual upload before verification.")
    print("Next: release.bat verify after all targeted downloads are available. Discord has not been sent.")
    return 0


def send_discord(plan, message):
    policy.require_tag(plan.version)
    proof = plan.folder / "verified.md"
    receipt = plan.folder / "discord-receipt.txt"
    if not proof.exists() or receipt.exists():
        raise ValueError("Run verify first and check for an existing Discord receipt before attempting delivery.")
    evidence = proof.read_text("utf-8")
    if not all(s in evidence for s in policy.checksums(plan.archives)) or (plan.nexus_base and "Nexus mod 397" not in evidence):
        raise ValueError("Verification does not cover this release. Run verify again.")
    url = os.environ.get("SURVEY_DESIGN_DISCORD_WEBHOOK", "").strip()
    match = re.fullmatch(r"https://discord\.com(/api(?:/v[0-9]+)?/webhooks/[0-9]+/[A-Za-z0-9._-]+)", url)
    if not match:
        raise ValueError("Set SURVEY_DESIGN_DISCORD_WEBHOOK to a Discord channel webhook outside the repo.")
    if not confirm("Verified the release and destination, and checked this message has not already been posted? Send now?"):
        return 1
    payload = json.dumps({"content": message, "allowed_mentions": {"parse": []}}).encode()
    conn = http.client.HTTPSConnection("discord.com", timeout=20)
    with receipt.open("x", encoding="utf-8") as f:
        f.write("Delivery unconfirmed. Check the channel before retrying.\n")
    try:
        conn.request("POST", match[1] + "?wait=true", payload, {"Content-Type": "application/json"})
        response = conn.getresponse()
        if response.status != 200:
            raise ValueError("Webhook request failed")
        message_id = json.loads(response.read())["id"]
    except (OSError, ValueError, KeyError, http.client.HTTPException):
        raise ValueError("Delivery unconfirmed. Inspect the channel and local receipt before retrying.") from None
    finally:
        conn.close()
    receipt.write_text(f"Discord message {message_id}\n", encoding="utf-8")
    print("Posted Discord update", message_id)
    return 0


def main():
    # Private builds have their own numbering and never enter publication.
    if sys.argv[1:2] == ["beta"]:
        import beta
        return beta.main(sys.argv[2:])
    if sys.argv[1:2] == ["tidy"]:
        import release_tidy
        return release_tidy.main(sys.argv[2:])
    ap = argparse.ArgumentParser(description=__doc__, epilog=(
        "quick (alias simple) selects a focused review for the current untagged candidate and runs local "
        "preflight. express selects GitHub + Nexus with smoke tests and public page review only. "
        "preview stages promotional images. organize refreshes the private download dashboard. "
        "Only publish ships files."))
    ap.add_argument("command", nargs="?", default="plan",
                    choices=["plan", "playtest", "beta", "prepare", "quick", "simple", "express", "build", "preview", "check", "publish", "verify", "discord", "tidy", "organize"])
    ap.add_argument("kind", nargs="?", choices=policy.KINDS, help="plan only: suggest a version without editing files")
    ap.add_argument("--feature", help="playtest only: match a case ID or text")
    modes = ap.add_mutually_exclusive_group()
    for mode in packet.MODES:
        if mode != "playtest":
            modes.add_argument("--" + mode, dest="mode", action="store_const", const=mode)
    ap.add_argument("--github-only", action="store_true", help="publish only: defer a planned Nexus upload")
    ap.add_argument("--yes", action="store_true", help="publish only: approve GitHub and targeted Nexus writes")
    ap.add_argument("--send", action="store_true", help="discord only: request a separate interactive confirmation")
    args = ap.parse_args()
    cmd = args.command
    if cmd in ("beta", "tidy"):
        ap.error(f"Put {cmd} first. See release.bat {cmd} --help.")
    # Preserve the previous release.bat --github-only / --yes entry points.
    if (args.yes or args.github_only) and cmd == "plan" and "plan" not in sys.argv[1:]:
        cmd = "publish"
    if ((args.kind and cmd != "plan") or ((args.mode or args.feature) and cmd != "playtest")
            or (args.send and cmd != "discord") or ((args.yes or args.github_only) and cmd != "publish")):
        ap.error("Options do not match the command. See --help.")
    if cmd == "plan":
        base = max(policy.tags(), key=policy.parts, default="0.0.0")
        current = gate.toml_version(gate.read("mod/mod.toml"))
        print(f"Working version {current}")
        print(f"Latest local release v{base}. Fetch tags before freezing a release.")
        for kind in ([args.kind] if args.kind else policy.KINDS):
            print(f"{kind:7} {policy.bump(base, kind)}   GitHub" + (" + Nexus" if kind in ("major", "minor") else ""))
        return 0
    plan = policy.load()
    if cmd in ("quick", "simple", "express"):
        plan = policy.enable_review(plan, "quick" if cmd == "simple" else cmd)
        cmd = "prepare"
    if plan.express:
        print("Express: GitHub + Nexus and website. Keep the live Nexus header and main image. "
              "Smoke and package checks only, no gameplay or full guide review.")
    if plan.quick:
        print("Quick review: reuse matching evidence, check changed workflows. Full automated gate still required.")
    print(f"{plan.version} {plan.kind} | GitHub" + (f" + Nexus since {plan.nexus_base}" if plan.nexus_base else " only"))
    if cmd == "organize":
        return organizer.refresh(plan)
    if cmd == "build":
        if policy.git("tag", "--list", "v" + plan.version):
            raise ValueError("Refusing to replace archives for a tagged version")
        run("cmd", "/d", "/c", r"mod\build.bat", "all")
        run("cmd", "/d", "/c", r"mod\tests\standalone_smoke.bat")
        run("cmd", "/d", "/c", r"mod\tests\complete_smoke.bat")
        run("cmd", "/d", "/c", r".\package.bat")
        packet.generate(plan)
        organizer.refresh(plan)
        print(f"Built {len(plan.archives)} ZIPs. Test these exact files before sign-off.", plan.folder)
        return 0
    if cmd == "verify":
        verify(plan)
        organizer.refresh(plan)
        return 0
    if cmd == "playtest":
        packet.generate(plan, args.mode or "playtest", args.feature, testing_only=True)
        print(plan.folder / "testing" / "short" / "copy-prompt.html")
        print(plan.folder / "testing" / "short" / "START.md")
        return 0
    if cmd in ("discord", "preview"):
        if cmd == "preview" and plan.nexus_base == plan.version and plan.version in policy.tags():
            packet.nexus_drafts(plan, notes=None)
            message = "Refreshed Nexus drafts for the published version."
        else:
            message = packet.publishing(plan, announcement=cmd == "discord")
        if cmd == "preview" and plan.nexus_base:
            run(sys.executable, "-I", ".agents/skills/survey-design-documentation/scripts/nexus_preview.py", "--stage")
        if cmd == "preview":
            organizer.refresh(plan)
        print(plan.folder / "publishing", "\n\n" + message)
        return send_discord(plan, message) if args.send else 0
    packet.generate(plan)
    print(plan.folder, flush=True)
    if cmd == "publish" and gate_passed(plan):
        print("Release gate already passed for this commit and these ZIPs. The tag push runs it once more.", flush=True)
        return publish(plan, args)
    result = check(plan, partial=cmd == "prepare")
    if cmd in ("prepare", "check"):
        organizer.refresh(plan)
    if result or cmd != "publish":
        return result
    return publish(plan, args)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, RuntimeError, subprocess.CalledProcessError, EOFError) as exc:
        sys.exit(f"Release stopped: {exc}")

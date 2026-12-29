"""Nexus Mods page for Survey and Design (mod 397), driven from the repo through the Nexus v3 API.

    python -I dev\\nexus.py check              offline: the page text renders, its links point at real repo files
    python -I dev\\nexus.py diff               live page text vs dev/nexus/description.bbcode (no key needed)
    python -I dev\\nexus.py files              the mod's files on Nexus and their versions (key)
    python -I dev\\nexus.py page   [--dry-run] push the page text (and summary.txt, if there is one) (key)
    python -I dev\\nexus.py upload [--dry-run] upload dist zips to new or existing Nexus files, set the mod
                                              version, add the CHANGELOG section as the Nexus changelog (key)
    python -I dev\\nexus.py publish [--dry-run] upload, then page: what release.bat runs after the GitHub Release
    option: --version X.Y.Z (default: mod/mod.toml)

The page text is dev/nexus/description.bbcode (BBCode, as typed in the Nexus editor). {{version}}, {{game_version}},
{{game_build}} and {{loader}} are filled from mod/mod.toml and dev/release_gate.toml, so the page always names the
build the release is for. Edit the page here, not on the website: `page` overwrites the website text (run `diff`
first if someone may have edited it there). Pictures (main image, header, gallery) cannot be set through the API.

Every step can run again: a file that already has this version, a changelog that already has it, or a page that
already matches is skipped. The API key (nexusmods.com > Settings > API keys) is read from the environment variable
NEXUSMODS_API_KEY, or from the file ~/.nexusmods_api_key (one line). It is never written to the repo.
Settings: dev/nexus.toml. Standard library only (Python 3.11+).
"""
from __future__ import annotations

import argparse
import difflib
import html
import json
import os
import re
import shutil
import ssl
import sys
import time
import tomllib
import urllib.error
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "dev"))
import release_policy as policy

CFG_PATH = REPO / "dev" / "nexus.toml"
DIST = REPO / "dist"
API = os.environ.get("NEXUSMODS_API_BASE", "https://api.nexusmods.com/v3").rstrip("/")
# the API key goes to API: never let an environment variable point it at another host
if not re.fullmatch(r"https://api\.nexusmods\.com(/.*)?", API):
    sys.exit(f"NEXUSMODS_API_BASE={API} is not https://api.nexusmods.com: refusing to send the API key there")
UA = "survey-design-release/1.0"
KEY_FILE = Path.home() / ".nexusmods_api_key"
PLACEHOLDER = re.compile(r"\{\{\s*(\w+)\s*\}\}")

try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:
    pass


class NexusError(RuntimeError):
    pass


# ---------------------------------------------------------------------------------------------------- settings
def load_cfg() -> dict:
    return tomllib.loads(CFG_PATH.read_text(encoding="utf-8"))


def mod_version() -> str:
    m = re.search(r'^\s*version\s*=\s*"([^"]+)"', (REPO / "mod" / "mod.toml").read_text(encoding="utf-8"), re.M)
    if not m:
        raise NexusError("no version line in mod/mod.toml")
    return m.group(1)


def values(version: str) -> dict[str, str]:
    gate = tomllib.loads((REPO / "dev" / "release_gate.toml").read_text(encoding="utf-8"))
    return {"version": version, "game_version": gate["game_version"], "game_build": gate["game_build"],
            "loader": gate["loader"]}


def render(text: str, vals: dict[str, str]) -> str:
    def sub(m: re.Match) -> str:
        if m.group(1) not in vals:
            raise NexusError(f"unknown placeholder {m.group(0)} (known: {', '.join(vals)})")
        return vals[m.group(1)]
    return PLACEHOLDER.sub(sub, text)


def page_text(cfg: dict, version: str) -> tuple[str, str | None]:
    """(description, summary or None), rendered."""
    vals = values(version)
    desc = render((REPO / cfg["description"]).read_text(encoding="utf-8"), vals).strip() + "\n"
    summ_path = REPO / cfg.get("summary", "dev/nexus/summary.txt")
    summary = render(summ_path.read_text(encoding="utf-8"), vals).strip() if summ_path.exists() else None
    return desc, summary


def normalize(bb: str) -> str:
    """The editor's stored form (<br /> line breaks, HTML entities) -> plain BBCode, for comparing."""
    bb = bb.replace("\r\n", "\n")
    bb = re.sub(r"\n?<br\s*/?>", "\n", bb)
    bb = html.unescape(bb)
    return "\n".join(line.rstrip() for line in bb.strip().split("\n")) + "\n"


def curated_changelog(version: str) -> str | None:
    """Render the optional, version-specific Nexus summary."""
    policy.parts(version)
    curated = REPO / "dev" / "nexus" / f"changelog-{version}.txt"
    if curated.is_file():
        rendered = render(curated.read_text(encoding="utf-8"), values(version)).strip()
        if not rendered:
            raise NexusError(f"{curated.relative_to(REPO)} is empty")
        return plain_notes(rendered)
    return None


def changelog_text(version: str) -> str:
    """Use the reviewed summary or roll up stable releases since last_release."""
    if summary := curated_changelog(version):
        return summary
    text = (REPO / "CHANGELOG.md").read_text(encoding="utf-8")
    try:
        body = policy.notes(text, version, load_cfg()["last_release"], policy.tags())
    except ValueError as e:
        raise NexusError(str(e)) from None
    return plain_notes(body)


def plain_notes(body: str) -> str:
    entries: list[str] = []
    for line in body.splitlines():
        s = line.strip()
        if not s:
            if entries and entries[-1] != "":
                entries.append("")
            continue
        if s.startswith(("- ", "* ")):
            entries.append("- " + s[2:])
        elif entries and entries[-1] not in ("",):
            entries[-1] += " " + s
        else:
            entries.append("- " + s)
    out = []
    for e in (x for x in entries if x):
        e = re.sub(r"\*\*(.+?)\*\*", r"\1", e).replace("`", "")
        e = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", e)
        out.append(e)
    return "\n".join(out)


# ---------------------------------------------------------------------------------------------------- API
def api_key() -> str:
    key = os.environ.get("NEXUSMODS_API_KEY", "").strip()
    if not key and KEY_FILE.exists():
        key = KEY_FILE.read_text(encoding="utf-8").strip()
    if not key:
        raise NexusError(f"no Nexus API key: set NEXUSMODS_API_KEY or put the key in {KEY_FILE} "
                         "(nexusmods.com > Settings > API keys)")
    return key


def _ssl_fallback_context() -> ssl.SSLContext | None:
    """Return a verified SSLContext using Git's Mozilla CA bundle on Windows when the OS store trips OpenSSL."""
    git = shutil.which("git")
    candidates = []
    if git:
        root = Path(git).resolve().parent.parent
        candidates.extend([
            root / "mingw64" / "etc" / "ssl" / "certs" / "ca-bundle.crt",
            root / "usr" / "ssl" / "certs" / "ca-bundle.crt",
        ])
    candidates.append(Path(r"C:\Program Files\Git\mingw64\etc\ssl\certs\ca-bundle.crt"))
    for ca in candidates:
        if ca.is_file():
            return ssl.create_default_context(cafile=str(ca))
    return None


def request(method: str, url: str, *, key: str | None = None, body: bytes | None = None,
            headers: dict[str, str] | None = None, want_json: bool = True, raw_headers: bool = False):
    h = {"User-Agent": UA, **(headers or {})}
    if key:
        h["apikey"] = key
    full = url if url.startswith("http") else API + url
    req = urllib.request.Request(full, data=body, method=method, headers=h)
    try:
        try:
            r_cm = urllib.request.urlopen(req, timeout=120)
        except urllib.error.URLError as e:
            if isinstance(e.reason, ssl.SSLCertVerificationError):
                ctx = _ssl_fallback_context()
                if ctx is not None:
                    r_cm = urllib.request.urlopen(req, timeout=120, context=ctx)
                else:
                    raise
            else:
                raise
        with r_cm as r:
            data = r.read()
            if raw_headers:
                return r.headers
            return json.loads(data) if want_json and data else data
    except urllib.error.HTTPError as e:
        detail = e.read().decode("utf-8", "replace")[:500]
        where = url if not url.startswith("http") else url.split("?")[0]   # never print presigned query strings
        raise NexusError(f"{method} {where}: HTTP {e.code} {detail}") from None


def call(method: str, path: str, key: str | None, payload: dict | None = None):
    body = json.dumps(payload).encode() if payload is not None else None
    return request(method, path, key=key, body=body, headers={"Content-Type": "application/json"})


def find_mod(cfg: dict, key: str | None = None) -> dict:
    return call("GET", f"/games/{cfg['game']}/mods/{cfg['mod']}", key)["data"]


def mod_files(mod_id: str, key: str) -> list[dict]:
    return call("GET", f"/mods/{mod_id}/files", key)["data"]["mod_files"]


def file_versions(file_id: str, key: str) -> list[dict]:
    return call("GET", f"/mod-files/{file_id}/versions", key)["data"]["versions"]


def first_upload(entry: dict, cfg: dict, version: str) -> bool:
    """Allow one new slot while the configured, verified baseline is still current."""
    after = entry.get("create_after")
    if after:
        return cfg.get("last_release") == after and policy.parts(version) > policy.parts(after)
    return version == entry.get("create_for")


def resolve_files(cfg: dict, mod_id: str, key: str, version: str) -> list[tuple[dict, dict | None]]:
    """Resolve every destination before uploading. None denotes an authorized first version."""
    files = mod_files(mod_id, key)
    out = []
    for entry in cfg["file"]:
        if entry.get("file_id"):
            hit = [f for f in files if str(f["id"]) == str(entry["file_id"])]
        elif entry.get("create_for") or entry.get("create_after"):
            # Nexus retains the initial file name across versions. Never reuse staging or
            # create a replacement for an inactive or ambiguous match.
            want = entry["name"].casefold()
            hit = [f for f in files if f["name"].casefold() == want]
            if not hit and first_upload(entry, cfg, version):
                out.append((entry, None))
                continue
        else:
            want = entry["name_has"].lower()
            hit = [f for f in files if want in f["name"].lower() and f.get("is_active", True)]
            if entry.get("name_lacks"):
                hit = [f for f in hit if entry["name_lacks"].lower() not in f["name"].lower()]
        if len(hit) != 1 or not hit[0].get("is_active", True):
            raise NexusError(f"{entry['zip']}: expected one active Nexus file. Check nexus.py files and pin file_id.")
        if any(f and f["id"] == hit[0]["id"] for _, f in out):
            raise NexusError(f"Duplicate Nexus target for {entry['zip']}")
        out.append((entry, hit[0]))
    return out


def upload_zip(path: Path, key: str) -> str:
    """Multipart upload, as Nexus-Mods/upload-action does; returns the upload id once it is available."""
    size = path.stat().st_size
    up = call("POST", "/uploads/multipart", key, {"filename": path.name, "size_bytes": str(size)})["data"]
    part_size, urls = int(up["part_size_bytes"]), up["part_presigned_urls"]
    parts = []
    with path.open("rb") as fh:
        for n, url in enumerate(urls, 1):
            chunk = fh.read(part_size)
            hdr = request("PUT", url, body=chunk, raw_headers=True,
                          headers={"Content-Type": "application/octet-stream", "Content-Length": str(len(chunk))})
            etag = (hdr.get("ETag") or "").replace('"', "")
            if not etag:
                raise NexusError(f"upload part {n}: no ETag returned")
            parts.append(f"  <Part>\n    <PartNumber>{n}</PartNumber>\n    <ETag>{etag}</ETag>\n  </Part>")
    xml = "<CompleteMultipartUpload>\n" + "\n".join(parts) + "\n</CompleteMultipartUpload>"
    request("POST", up["complete_presigned_url"], body=xml.encode(), want_json=False,
            headers={"Content-Type": "application/xml"})
    call("POST", f"/uploads/{up['id']}/finalise", key)
    delay = 2.0
    for _ in range(40):
        if call("GET", f"/uploads/{up['id']}", key)["data"]["state"] == "available":
            return up["id"]
        time.sleep(delay)
        delay = min(delay * 1.5, 30)
    raise NexusError(f"upload of {path.name} was not processed in time (id {up['id']}); run again later")


# ---------------------------------------------------------------------------------------------------- commands
def cmd_check(cfg: dict, version: str) -> list[str]:
    """Offline problems with the page text (empty list = fine). Used by dev/release_gate.py too."""
    problems = []
    try:
        desc, summary = page_text(cfg, version)
        vals = values(version)
        entries = cfg["file"]
        expected = policy.archive_names(version)
        zips = [render(f["zip"], vals) for f in entries]
        if sorted(zips) != sorted(expected.values()):
            problems.append("Nexus ZIPs must match the full release archive set exactly once")
        if sum(bool(f.get("update_mod_version")) for f in entries) != 1:
            problems.append("Exactly one Nexus file must update the mod version")
        names = set()
        for f, filename in zip(entries, zips):
            name = render(f["name"], vals)
            if name.casefold() in names or not re.fullmatch(r"[a-zA-Z0-9 _'().-]{1,50}", name):
                problems.append(f"{filename}: invalid or duplicate file name")
            names.add(name.casefold())
            if len(render(f["description"], vals)) > 255:
                problems.append(f"{filename}: file description exceeds 255 characters")
            if sum(bool(f.get(k)) for k in ("file_id", "name_has", "create_for", "create_after")) != 1:
                problems.append(f"{filename}: choose one file target")
            if (f.get("create_for") or f.get("create_after")) and name != f["name"]:
                problems.append(f"{filename}: first upload requires a stable name")
            if f.get("create_after") and (filename != expected["guide_zh"] or f["create_after"] != cfg.get("last_release")):
                problems.append(f"{filename}: pin the verified guide file_id before another release")
            if filename == expected["guide_zh"]:
                if (f.get("category") != "optional" or f.get("allow_mod_manager_download") is not False
                        or f.get("update_mod_version")):
                    problems.append(f"{filename}: guide must be a manual optional download without a mod version update")
            if filename in (expected["standalone"], expected["complete"]):
                if f.get("category") != "main" or f.get("allow_mod_manager_download") is not False:
                    problems.append(f"{filename}: edition must be a manual main download")
    except (NexusError, KeyError, OSError) as e:
        return [str(e)]
    if summary is not None and not summary:
        problems.append("dev/nexus/summary.txt is empty")
    if summary and len(summary) > 255:
        problems.append(f"summary is {len(summary)} characters (Nexus shows up to 255)")
    for m in re.finditer(r"github\.com/SRP1612/dirttown-survey-design/(?:blob|tree)/main/([^\]\s#?]+)", desc):
        if not (REPO / m.group(1)).exists():
            problems.append(f"link to {m.group(1)} on GitHub: no such file or folder in the repo")
    for word in cfg.get("stale_words", []):
        if word.lower() in desc.lower():
            problems.append(f"page text still says '{word}' (listed as out of date in dev/nexus.toml stale_words)")
    for tag in ("b", "i", "u", "url", "size", "list", "color", "quote", "spoiler", "youtube", "code"):
        opened = len(re.findall(rf"\[{tag}(=[^\]]*)?\]", desc, re.I))
        closed = len(re.findall(rf"\[/{tag}\]", desc, re.I))
        if opened != closed:
            problems.append(f"[{tag}] opened {opened} times, closed {closed} times")
    return problems


def cmd_diff(cfg: dict, version: str) -> int:
    live = normalize(find_mod(cfg).get("description") or "")
    mine = normalize(page_text(cfg, version)[0])
    out = REPO / "dist" / "nexus-live-description.bbcode"
    out.parent.mkdir(exist_ok=True)
    out.write_text(live, encoding="utf-8")
    if live == mine:
        print("The Nexus page text matches dev/nexus/description.bbcode.")
        return 0
    sys.stdout.writelines(difflib.unified_diff(live.splitlines(True), mine.splitlines(True),
                                               "nexus (live)", "dev/nexus/description.bbcode (rendered)"))
    print(f"\nLive text saved to {out.relative_to(REPO)}. `page` would replace the live text with the repo's.")
    return 1


def live_listings(cfg, version, key):
    """Read the current stable slots only. A listing cannot prove the bytes served."""
    mod = find_mod(cfg, key)
    if mod.get("version") != version:
        raise NexusError(f"Expected Nexus {version}, found {mod.get('version')}")
    rows = []
    for entry, slot in resolve_files(cfg, mod["id"], key, version):
        name = render(entry["zip"], {"version": version})
        versions = file_versions(slot["id"], key) if slot else []
        current = versions[0] if versions else {}
        if current.get("version") != version or current.get("category") != entry["category"]:
            raise NexusError(f"Missing or mismatched live version/category for {name}")
        scan = str(current.get("security_scan_status") or "check on website")
        if re.search("pending|quarantin|block|fail|infect|malware|unsafe|reject|processing", scan, re.I):
            raise NexusError(f"{name}: Nexus scan {scan}. Resolve before verifying.")
        path = DIST / name
        if current.get("size_bytes") is not None and int(current["size_bytes"]) != path.stat().st_size:
            raise NexusError(f"{name}: conflicting size. Investigate the affected upload.")
        if current.get("sha256") and current["sha256"].lower() != policy.checksums([path])[0].split()[0]:
            raise NexusError(f"{name}: conflicting SHA-256. Investigate the affected upload.")
        rows.append(f"{name} · {entry['category']} · file {slot['id']} · "
                    f"website ID {current.get('game_scoped_id', '?')} · scan {scan}")
    return rows


def cmd_files(cfg: dict, key: str) -> int:
    mod = find_mod(cfg, key)
    print(f"{mod['name']} (mod {cfg['mod']}, id {mod['id']}), mod version {mod.get('version')}")
    for f in mod_files(mod["id"], key):
        vers = file_versions(f["id"], key)
        latest = ", ".join(f"{v['version']} ({v['category']}, website ID {v.get('game_scoped_id', '?')}, "
                           f"scan {v.get('security_scan_status', '?')})" for v in vers[:3])
        print(f"  file_id {f['id']}  {f['name']!r}  active={f.get('is_active')}  versions: {latest}")
    return 0


def cmd_page(cfg: dict, version: str, key: str, dry: bool, *, uploading=False) -> None:
    mod = find_mod(cfg, key)
    if mod.get("version") != version and not (dry and uploading):
        raise NexusError("The page must describe the current live Nexus version")
    desc, summary = page_text(cfg, version)
    if normalize(mod.get("description") or "") == normalize(desc) and summary is None:
        print("page: already matches the repo")
        return
    payload = {"description": desc.rstrip(), **({"summary": summary} if summary else {})}
    if dry:
        print(f"page: would update the description ({len(desc)} chars)" + (" and summary" if summary else ""))
        return
    call("PATCH", f"/mods/{mod['id']}", key, payload)
    after = normalize(find_mod(cfg, key).get("description") or "")
    print("page: updated" + ("" if after == normalize(desc) else
                             " (the stored text differs slightly from the repo's; run `diff` to see how)"))


def cmd_upload(cfg: dict, version: str, key: str, dry: bool, *, live_base=None) -> None:
    mod = find_mod(cfg, key)
    changes = changelog_text(version)
    expected = live_base or cfg["last_release"]
    if mod.get("version") not in (expected, version):
        raise NexusError(f"Live Nexus version {mod.get('version')} differs from {expected}. Reconcile before uploading.")
    vals = values(version)
    problems = cmd_check(cfg, version)
    if problems:
        raise NexusError("; ".join(problems))
    for filename in policy.archive_names(version).values():
        if not (DIST / filename).is_file():
            raise NexusError(f"{filename} missing. Run release.bat build.")
    targets = resolve_files(cfg, mod["id"], key, version)
    # Check every destination before the first write, including on a partial retry.
    histories = {f["id"]: file_versions(f["id"], key) for _, f in targets if f}
    for entry, f in targets:
        current = histories[f["id"]] if f else []
        if entry.get("create_after") and first_upload(entry, cfg, version):
            # On retry, only reuse a new slot for this candidate or its pending hotfix base.
            if f is None:
                continue
            if current and current[0]["version"] == version and current[0]["category"] == entry["category"]:
                continue
            if not live_base:
                raise NexusError(f"{entry['name']}: check the existing guide file before updating")
        if live_base:
            if (not current or current[0]["version"] not in (live_base, version)
                    or current[0]["category"] != entry["category"]
                    or not any(v["version"] == live_base for v in current)):
                raise NexusError(f"{entry['name']}: check live versions and category before updating")
    for entry, f in targets:
        path = DIST / render(entry["zip"], vals)
        if f and any(v["version"] == version for v in histories[f["id"]]):
            print(f"upload: {f['name']!r} already has {version}")
            continue
        name = render(entry.get("name", ""), vals) or path.name
        desc = render(entry.get("description", ""), vals) or None
        if dry:
            action = f"update file_id {f['id']}" if f else "create new file"
            print(f"upload: would {action} with {path.name} as {name!r} ({version}, {entry['category']})"
                  f"\n        description: {desc}")
            continue
        print(f"upload: {path.name} -> {name!r} ...")
        upload_id = upload_zip(path, key)
        body = {"upload_id": upload_id, "name": name, "version": version, "description": desc,
                "file_category": entry.get("category", "main"),
                "update_mod_version": bool(entry.get("update_mod_version", False))}
        for opt in ("allow_mod_manager_download", "primary_mod_manager_download", "show_requirements_pop_up"):
            if opt in entry:
                body[opt] = bool(entry[opt])
        if f:
            body["archive_existing_file"] = bool(entry.get("archive_previous", True))
            call("POST", f"/mod-files/{f['id']}/versions", key, body)
        else:
            body["mod_id"] = str(mod["id"])
            call("POST", "/mod-files", key, body)
        print(f"upload: {name!r} added (Nexus scans it before it can be downloaded)")

    have = call("GET", f"/mods/{mod['id']}/changelogs", key)["data"]
    if any(c["version"] == version for c in have):
        print(f"changelog: {version} already there")
    elif dry:
        print(f"changelog: would add {version}:\n" + changes)
    else:
        call("POST", f"/mods/{mod['id']}/changelogs", key, {"version": version, "changelog": changes})
        print(f"changelog: {version} added")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["check", "diff", "files", "page", "upload", "publish"])
    ap.add_argument("--version", help="release version (default: mod/mod.toml)")
    ap.add_argument("--dry-run", action="store_true", help="show what would change on Nexus, change nothing")
    a = ap.parse_args()
    cfg = load_cfg()
    try:
        version = a.version or mod_version()
        if a.command == "check":
            problems = cmd_check(cfg, version)
            print("\n".join(f"x {p}" for p in problems) or "Nexus page and download configuration: ok")
            return 1 if problems else 0
        if a.command == "diff":
            return cmd_diff(cfg, version)
        if a.command in ("upload", "publish"):
            plan = policy.load(version)
            if version != mod_version() or not plan.nexus_base:
                raise NexusError("This build does not target Nexus. See dev/RELEASING.md.")
            if not a.dry_run:
                policy.require_tag(version)
        key = api_key()
        if a.command == "files":
            return cmd_files(cfg, key)
        if a.command in ("upload", "publish"):
            cmd_upload(cfg, version, key, a.dry_run, live_base=plan.nexus_live_base)
        if a.command in ("page", "publish"):
            cmd_page(cfg, version, key, a.dry_run, uploading=a.command == "publish")
        if a.command == "publish" and not a.dry_run:
            media = ("Update the gallery and captions by hand. Keep the live header and main image unchanged."
                     if plan.express else "By hand, if they changed: pictures (main image, header, gallery).")
            print(f"\nNexus updated for {version}. {media}")
        return 0
    except (NexusError, ValueError, OSError) as e:
        print(f"nexus: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

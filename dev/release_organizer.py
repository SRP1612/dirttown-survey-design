"""Offline, disposable release views. Never change the original packet or publish from here."""
from __future__ import annotations

from dataclasses import dataclass
from datetime import date, datetime
import hashlib
from html import escape
import json
import os
from pathlib import Path
import re
import shutil
from string import Template
import tempfile
import time
import tomllib
from urllib.parse import quote

import release_policy as policy

EDITIONS = {"standalone": "Standalone", "complete": "Complete", "plugin": "Plugin",
            "tools": "Civil 3D tools", "guide_zh": "Simplified Chinese guide"}
STAGING = r"survey_design-(standalone|complete|plugin)-{}-(staging[0-9]+)-([0-9]+)\.zip"
MARKER = ".release-view.json"


def read(path):
    return path.read_text("utf-8-sig") if path.is_file() else ""


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def receipt(path, version):
    try:
        data = json.loads(read(path) or "{}")
        if isinstance(data, dict) and data.get("version") == version:
            return data
    except ValueError:
        pass
    return {}


def scan_hashes(folder, version):
    """Only an explicit, dated pass for the exact bytes counts. Checksums alone aren't scans."""
    scan = receipt(folder / "download-scan.json", version)
    hashes = scan.get("hashes")
    try:
        when = date.fromisoformat(str(scan.get("date")))
    except ValueError:
        return {}
    if (scan.get("result") == "pass" and isinstance(hashes, dict) and when <= date.today()
            and re.fullmatch(r"[0-9]+(?:\.[0-9]+)+", str(scan.get("signature", "")))):
        return hashes
    return {}


@dataclass
class Download:
    path: Path
    group: str
    edition: str
    build: str
    expected: str = ""
    sha: str = ""
    status: str = ""
    github: str = "No receipt"
    nexus: str = "No receipt"

    @property
    def target(self):
        return Path(self.group) / self.path.name


def staging(plan):
    """A port must be listed by hash in this version's branch record. Ignore loose ZIPs."""
    record = policy.ROOT / f"dev/releases/{plan.version}-staging.md"
    pattern = STAGING.format(re.escape(plan.version))
    slots = set()
    builds = {}
    for line in read(record).splitlines():
        entry = re.fullmatch(r"([0-9a-f]{64})  (?:(staging[0-9]+)/)?(" + pattern + ")", line)
        if not entry:
            continue
        sha, prefix, name, edition, branch, build = entry.groups()
        if ((prefix and prefix != branch) or (branch, edition) in slots
                or builds.setdefault(branch, build) != build):
            raise ValueError(f"Ambiguous staging entry for {name} in {record}")
        slots.add((branch, edition))
        yield Download(plan.folder / "staging" / branch / name, branch.capitalize(), edition, build, sha)


def nexus_listings(plan, proof):
    # The standard receipt records the five base slots. Additional ports need separate evidence.
    data = receipt(plan.folder / "verified-nexus.json", plan.version)
    names = {}
    if not data:
        data = receipt(plan.folder / "nexus-listing-check.json", plan.version)
    confirmed = f"Nexus mod 397 {plan.version} verified by operator" in proof
    if confirmed:
        names.update({p.name: "Verified" for p in plan.archives})
    if not isinstance(data.get("stable", []), list) or not isinstance(data.get("staging", {}), dict):
        return names
    for line in data.get("stable", []):
        if isinstance(line, str) and " · scan " in line:
            names[line.split()[0]] = "Scan cleared" if line.endswith("scan cleared") else "Scan unverified"
    for item in data.get("staging", {}).values():
        if isinstance(item, list) and len(item) == 3 and isinstance(item[0], str):
            names[item[0]] = "Scan cleared" if item[2] == "cleared" else "Scan " + str(item[2])
    return names


def inventory(plan):
    folder = plan.folder
    scanned = scan_hashes(folder, plan.version)
    proof = read(folder / "verified.md")
    live = nexus_listings(plan, proof)
    sums = read(folder / "SHA256SUMS").splitlines()
    try:
        passed = json.loads(read(folder / "gate-pass.json") or "{}").get("archives", [])
    except (ValueError, AttributeError):
        passed = []
    cfg = tomllib.loads(read(policy.ROOT / "dev/release_gate.toml"))
    public = cfg.get("game_build", "Public")
    record = read(policy.ROOT / f"dev/releases/{plan.version}-staging.md")
    steam = re.search(r"^\| Public \| ([0-9]+) \| `([0-9a-f]+)` \|", record, re.M)
    if steam and steam[2] == public:
        public = f"Steam {steam[1]}"
    rows = []
    for edition, name in policy.archive_names(plan.version).items():
        extra = edition in ("tools", "guide_zh")
        rows.append(Download(folder.parent / name, "Extras" if extra else "Public", edition,
                             "Optional" if extra else public))
    rows.extend(sorted(staging(plan), key=lambda r: (r.group, list(EDITIONS).index(r.edition))))
    for row in rows:
        name = row.path.name
        if row.expected:
            row.github = "Nexus only"
        elif not plan.nexus_base:
            row.nexus = "Not targeted"
        if not row.path.is_file():
            row.status = "Missing"
            continue
        row.sha = digest(row.path)
        line = f"{row.sha}  {name}"
        if row.expected:
            reviewed = row.sha == row.expected
        else:
            if "- " + line in proof.splitlines():
                row.github = "Verified"
            reviewed = line in sums and isinstance(passed, list) and line in passed
        if reviewed and name in live and (row.expected or row.github == "Verified"):
            row.nexus = live[name]
        if not reviewed:
            row.status = "Hash mismatch" if row.expected or line not in sums else "Gate pending"
        elif scanned.get(name) != row.sha:
            row.status = "Scan required"
        else:
            row.status = "Matched"
    # Never present a partial base release as a usable upload set.
    if any(row.status != "Matched" for row in rows if not row.expected):
        for row in rows:
            if row.status == "Matched":
                row.status = "Base set on hold"
    return rows


def link(path, label=None):
    return f'<a href="{escape(quote(path.as_posix(), safe="/:"))}">{escape(label or path.name)}</a>'


def resources(plan, files_out, dest, rows):
    """Link large originals. Keep private evidence and publication drafts outside ZIP folders."""
    folder = plan.folder
    evidence = [folder / name for name in (
        "release-report.md", "SHA256SUMS", "gate-pass.json", "download-scan.json",
        "verified.md", "verified-nexus.json", "nexus-listing-check.json", "discord-receipt.txt")]
    evidence.extend([policy.ROOT / f"dev/signoff/{plan.version}.md",
                     policy.ROOT / f"dev/releases/{plan.version}-staging.md"])
    media = policy.ROOT.parent / "Nexus Upload" / plan.version
    publishing = folder / "publishing"
    sections = {
        "Nexus Media": [p for p in sorted(media.rglob("*")) if p.suffix.lower() in (".jpg", ".jpeg", ".png", ".gif", ".webp")],
        "Publishing": [p for p in sorted(publishing.glob("*")) if p.suffix.lower() in (".txt", ".md", ".html", ".bbcode")],
        "Verification": evidence,
    }
    nav = []
    for title, files in sections.items():
        group = Path(title)
        items = [p for p in files if p.is_file()]

        def original(p, label=None):
            return link(Path(os.path.relpath(p, dest / title)), label)

        links = [original(p) for p in items]
        if title == "Verification":
            if folder.is_dir():
                links.append(original(folder, "Original private packet"))
            template = dict(version=plan.version, result="pending", signature="", date="",
                            hashes={r.path.name: r.sha for r in rows if r.sha})
            filename = "scan-record-template.json"
            files_out[group / filename] = json.dumps(template, indent=2)
            links.append(link(Path(filename), "Blank scan record with current hashes"))
        elif items:
            origin = media if title == "Nexus Media" else publishing
            links.insert(0, original(origin, "Open original folder"))
        body = "".join(f"<li>{item}</li>" for item in links) or "<li>No files yet</li>"
        files_out[group / "index.html"] = page(plan.version, title, f"<ul>{body}</ul>",
                                                link(Path("../index.html"), "Downloads"))
        nav.append(link(Path(title) / "index.html", f"{title} ({len(items)})"))
    return " ".join(nav)


def page(version, title, body, nav=""):
    template = Template(Path(__file__).with_name("release_dashboard.html").read_text("utf-8"))
    return template.substitute(version=escape(version), title=escape(title), body=body, nav=nav,
                               time=datetime.now().astimezone().strftime("%d %b %Y · %H:%M %Z"))


def dashboard(plan, rows, dest):
    files = {}
    nav = resources(plan, files, dest, rows)
    count = sum(row.status == "Matched" for row in rows)
    sections = [f"<p><strong>{count} of {len(rows)} ZIPs copied</strong> · "
                "Only reviewed files with matching local scan records appear in the folders. "
                "Check publication approval separately.</p>"]
    selected = {row.path.name for row in rows}
    excluded = sorted(p.name for p in (plan.folder / "staging").glob("*/*.zip") if p.name not in selected)
    if excluded:
        sections.append("<aside><b>Excluded from uploads</b><br>" + "<br>".join(map(escape, excluded)) + "</aside>")
    record = policy.ROOT / f"dev/releases/{plan.version}-staging.md"
    retained = re.findall(rf"Keep staging[0-9]+ (?:Standalone|Plugin|Complete) at {policy.VERSION}\.", read(record))
    if retained:
        sections.append("<p>" + " ".join(retained) + " " +
                        link(Path(os.path.relpath(record, dest)), "Compatibility notes") + "</p>")
    for group in sorted({r.group for r in rows}, key=lambda g: (g == "Extras", g)):
        header = link(Path(group), group) if any(r.group == group and r.status == "Matched" for r in rows) else group
        sections.append(f"<section><h2>{header}</h2><table><thead><tr><th>Edition</th>"
                        "<th>Compatibility</th><th>Local checks</th><th>GitHub</th><th>Nexus</th>"
                        "</tr></thead><tbody>")
        for row in rows:
            if row.group != group:
                continue
            title = EDITIONS[row.edition]
            if group == "Public":
                title += " · " + ("Optional" if row.edition == "plugin" else "Main")
            if row.status == "Matched":
                title = link(row.target, title)
            checks = "Scan passed" if row.status == "Matched" else row.status
            build = f"Steam {row.build}" if row.expected else row.build
            values = [build, checks, row.github, row.nexus]
            cells = "".join(f'<td class="{"ok" if v in ("Verified", "Scan passed", "Scan cleared") else ""}">{escape(v)}</td>'
                            for v in values)
            sections.append(f"<tr><td>{title}<details><summary>{escape(row.path.name)}</summary>"
                            f"{row.sha or 'No digest'}</details></td>{cells}</tr>")
        sections.append("</tbody></table></section>")
    older = []
    for folder in plan.folder.parent.glob("release-*"):
        version = folder.name.removeprefix("release-")
        if re.fullmatch(policy.VERSION, version) and policy.parts(version) < policy.parts(plan.version):
            view = dest.parent / version / "index.html"
            target = view if view.is_file() else folder
            older.append((policy.parts(version), link(Path(os.path.relpath(target, dest)), version)))
    if older:
        sections.append("<h2>Previous releases</h2><nav>" + " ".join(a for _, a in sorted(older, reverse=True)) + "</nav>")
    files[Path("index.html")] = page(plan.version, "Release downloads", "".join(sections), nav)
    return files


def manifest(folder):
    files = {}
    for path in folder.rglob("*"):
        if path.is_symlink() or path.resolve() != path.absolute():
            raise ValueError(f"Unexpected link in generated output: {path}")
        if path.is_file() and path != folder / MARKER:
            files[path.relative_to(folder).as_posix()] = digest(path)
    return files


def replace_file(target, content, expected):
    """Avoid renaming synced directories. Verify the temporary copy before exposing it."""
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as stream:
        temp = Path(stream.name)
    try:
        if isinstance(content, Path):
            shutil.copyfile(content, temp)
        else:
            temp.write_bytes(content.encode("utf-8"))
        if digest(temp) != expected:
            raise ValueError(f"Changed during copy: {target.name}")
        for attempt in range(5):
            try:
                temp.replace(target)
                return
            except PermissionError:
                if attempt == 4:
                    raise
                time.sleep(0.1 * (attempt + 1))
    finally:
        temp.unlink(missing_ok=True)


def text_digest(content):
    return hashlib.sha256(content.encode("utf-8")).hexdigest()


def refresh(plan):
    policy.parts(plan.version)
    root = plan.folder.parent / "Releases"
    dest = root / plan.version
    if root.resolve() != policy.ROOT.resolve() / "dist" / "Releases" or dest.resolve() != dest.absolute():
        raise ValueError("Refusing redirected release output")
    record = dest / MARKER
    if dest.exists() and not record.is_file():
        raise ValueError(f"Unmanaged folder. Preserve it before refreshing {dest}")
    index = root / "index.html"
    marker = "<!-- Generated release shortcut -->"
    if index.exists() and not read(index).startswith(marker):
        raise ValueError(f"Unmanaged shortcut: {index}")

    rows = inventory(plan)
    files = dashboard(plan, rows, dest)
    expected = {path.as_posix(): text_digest(body) for path, body in files.items()}
    for row in rows:
        if row.status == "Matched":
            files[row.target] = row.path
            expected[row.target.as_posix()] = row.sha

    # Compare only paths found under dest. Never take a deletion path from a manifest.
    current = manifest(dest)
    previous = json.loads(read(record) or "{}")
    if not isinstance(previous, dict) or any(sha not in (previous.get(k), expected.get(k))
                                             for k, sha in current.items()):
        raise ValueError(f"Local changes in {dest}. Preserve them before refreshing.")
    if not record.exists():
        replace_file(record, "{}", text_digest("{}"))
    for name in current.keys() - expected.keys():
        (dest / name).unlink()
    # Write downloads first, then pages that link to them.
    for path, content in sorted(files.items(), key=lambda item: isinstance(item[1], str)):
        sha = expected[path.as_posix()]
        if current.get(path.as_posix()) != sha:
            replace_file(dest / path, content, sha)
    saved = json.dumps(expected, indent=2, sort_keys=True)
    if read(record) != saved:
        replace_file(record, saved, text_digest(saved))
    href = f"{plan.version}/index.html"
    shortcut = (f'{marker}\n<!doctype html><meta charset="utf-8">'
                f'<meta http-equiv="refresh" content="0;url={href}">'
                f'<a href="{href}">Survey and Design {plan.version}</a>')
    if read(index) != shortcut:
        replace_file(index, shortcut, text_digest(shortcut))
    print("Local release dashboard:", dest / "index.html")
    for row in rows:
        if row.status != "Matched":
            print(row.status, row.path.name)
    return int(any(r.status != "Matched" for r in rows))

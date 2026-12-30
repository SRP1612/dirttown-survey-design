"""Release gate: the last check before a version is tagged and shipped.

    python -I dev\\release_gate.py                 check the version in mod/mod.toml
    python -I dev\\release_gate.py --version 0.9.0 check that version (must match mod.toml)
    options: --no-tests (skip unit tests)  --no-dist (before package.bat)  --strict (warnings fail too)

It fails (exit 1) when anything a player sees is out of step with the release:
  versions      mod.toml, kModVersion, README, GUIDE, CHANGELOG all name the same version; the CHANGELOG
                section is a release heading, not "GitHub main only"
  game / loader README, GUIDE and the showcase page name the game build and loader in dev/release_gate.toml;
                the "Match your game build" tables in README and GUIDE agree and list this version as latest
  keys          every key in mod.toml is in docs/KEYS.md and the GUIDE key tables with the same default
  settings      every other setting is in the GUIDE settings table with the same default; the code reads no
                setting mod.toml lacks
  links         relative links, images and #anchors in the player docs resolve; showcase <img> sizes are real
  pictures      every image has an entry in release_gate.toml; one whose features changed since it was taken
                (CHANGELOG words), or taken on another game build, must be re-taken or ticked as still right
  in-game test  you choose: the items in dev/TESTING.md's "## Release <version> check" (and any ids on its
                "Gate:" line) must be ticked [x] or waived by you ([-] ... waived: <why>); the rest never blocks
  nexus         for Nexus releases dev/nexus/description.bbcode renders, its BBCode tags
                balance, its GitHub links resolve, it has none of the stale_words in dev/nexus.toml
  findings      unresolved bugs need verification or a permitted deferral in dev/releases/<version>.toml
  launch        major releases need evidence or an explicit owner waiver for every launch review
  sign-off      dev/signoff/<version>.md (written by this script) records reviews or explicit waivers for the docs,
                the Nexus page and the flagged pictures
  dist          the zips exist, hold this version and are newer than the docs (skip with --no-dist)
  tests         every Python suite in tools/tests and dev, and mod/tests/run_tests.bat, playtest_integration.bat,
                migration_integration.bat and memory_tests.bat pass (skip with --no-tests)
  git           clean working tree, on main; a tag vX.Y.Z, if it exists, is HEAD

Express replaces the in-game checklist and extended test suites with edition smoke tests.
It groups media review under the public pages and omits the full guide review.
Warnings (stale "(new)" notes, TODOs, unused pictures, planned shots) are printed but only fail with --strict.
Standard library only (Python 3.11+).
"""
from __future__ import annotations

import argparse
import re
import struct
import subprocess
import sys
import tomllib
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "dev"))
import release_policy as policy

CFG_PATH = REPO / "dev" / "release_gate.toml"
SIGNOFF_DIR = REPO / "dev" / "signoff"
IMG_EXT = {".jpg", ".jpeg", ".png", ".gif", ".webp"}

try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:
    pass


# ---------------------------------------------------------------------------------------------------- results
class Report:
    def __init__(self) -> None:
        self.sections: list[tuple[str, list[tuple[str, str]]]] = []

    def section(self, name: str) -> list[tuple[str, str]]:
        items: list[tuple[str, str]] = []
        self.sections.append((name, items))
        return items

    def count(self, level: str) -> int:
        return sum(1 for _, items in self.sections for lv, _ in items if lv == level)

    def print(self) -> None:
        for name, items in self.sections:
            bad = [i for i in items if i[0] != "ok"]
            mark = "FAIL" if any(lv == "fail" for lv, _ in items) else ("warn" if bad else " ok ")
            print(f"[{mark}] {name}")
            for lv, msg in items:
                if msg:
                    print(f"       {dict(ok='-', fail='x', warn='!')[lv]} {msg}")


def fail(items, msg):
    items.append(("fail", msg))


def warn(items, msg):
    items.append(("warn", msg))


def ok(items, msg=""):
    items.append(("ok", msg))


# ---------------------------------------------------------------------------------------------------- helpers
def read(rel: str) -> str:
    return (REPO / rel).read_text(encoding="utf-8")


def git(*args: str, check: bool = False) -> str:
    r = subprocess.run(["git", *args], cwd=REPO, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if check and r.returncode:
        raise RuntimeError(r.stderr.strip())
    return r.stdout.rstrip() if r.returncode == 0 else ""


VERSION_RE = r"\d+\.\d+\.\d+(?:\.\d+)?(?![\d.])"


def vtuple(v: str) -> tuple[int, ...]:
    return tuple(int(p) for p in re.findall(r"\d+", v)[:4])


def toml_version(text: str) -> str | None:
    m = re.search(r'^\s*version\s*=\s*"([^"]+)"', text, re.M)
    return m.group(1) if m else None


def norm_key(k: str) -> str:
    """'Ctrl+Numpad 8', 'Ctrl+Num8', 'NumpadStar', 'Num\\*', 'Numpad .' -> one spelling."""
    k = k.strip()
    if k.startswith("**") and k.endswith("**") and len(k) > 4:
        k = k[2:-2]
    k = k.replace("\\", "").replace(" ", "").lower()
    k = k.replace("−", "-")
    for word, sym in (("dot", "."), ("star", "*"), ("multiply", "*"), ("slash", "/"), ("divide", "/"),
                      ("plus", "+"), ("add", "+"), ("minus", "-"), ("subtract", "-")):
        k = re.sub(rf"numpad{word}$", f"numpad{sym}", k)
    k = re.sub(r"(^|\+)num(?!pad)", r"\1numpad", k)
    return k


def image_size(path: Path) -> tuple[int, int] | None:
    data = path.read_bytes()
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return struct.unpack(">II", data[16:24])
    if data[:2] == b"\xff\xd8":
        i = 2
        while i < len(data) - 9:
            if data[i] != 0xFF:
                i += 1
                continue
            marker = data[i + 1]
            if marker in (0xC0, 0xC1, 0xC2, 0xC3, 0xC5, 0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF):
                h, w = struct.unpack(">HH", data[i + 5:i + 9])
                return w, h
            if marker in (0xD8, 0x01) or 0xD0 <= marker <= 0xD7:
                i += 2
                continue
            i += 2 + struct.unpack(">H", data[i + 2:i + 4])[0]
    return None


def gh_slug(heading: str) -> str:
    """GitHub's heading anchor: lower case, punctuation dropped, each space a hyphen (not collapsed)."""
    s = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", heading).strip().lower()
    s = re.sub(r"[^\w\- ]", "", s)
    return s.replace(" ", "-")


def md_anchors(text: str) -> set[str]:
    seen: dict[str, int] = {}
    out: set[str] = set()
    in_code = False
    for line in text.splitlines():
        if line.lstrip().startswith("```"):
            in_code = not in_code
            continue
        m = None if in_code else re.match(r"^#{1,6}\s+(.*?)\s*#*\s*$", line)
        if m:
            base = gh_slug(m.group(1))
            n = seen.get(base, 0)
            seen[base] = n + 1
            out.add(base if n == 0 else f"{base}-{n}")
    return out


def strip_code_blocks(text: str) -> str:
    return re.sub(r"```.*?```", "", text, flags=re.S)


def md_table_rows(text: str) -> list[list[str]]:
    rows = []
    for line in text.splitlines():
        if line.startswith("|") and not re.match(r"^\|\s*-", line):
            rows.append([c.strip() for c in line.strip().strip("|").split("|")])
    return rows


def changelog_sections(text: str) -> list[tuple[str, str, list[str]]]:
    return policy.sections(text)


# ---------------------------------------------------------------------------------------------------- sign-off
SIGN_RE = re.compile(r"^\s*-\s*\[\s*([xX]?)\s*\]\s*`([^`]+)`")


def parse_signoff(path: Path) -> tuple[str | None, dict[str, bool], str]:
    """(game build in its header, {id: ticked}, the free notes after '## Notes')."""
    text = path.read_text(encoding="utf-8")
    m = re.search(r"Game build:\s*`?([0-9a-f]{12})", text)
    body, _, notes = text.partition("\n## Notes")
    ticks = {mm.group(2): bool(mm.group(1)) for mm in map(SIGN_RE.match, body.splitlines()) if mm}
    return (m.group(1) if m else None), ticks, notes or "\n\n"


def past_signoffs(before: str) -> list[tuple[str, str | None, dict[str, bool]]]:
    out = []
    for p in SIGNOFF_DIR.glob("*.md"):
        if re.fullmatch(VERSION_RE, p.stem) and vtuple(p.stem) < vtuple(before):
            build, ticks, _ = parse_signoff(p)
            out.append((p.stem, build, ticks))
    return sorted(out, key=lambda t: vtuple(t[0]))


def needs_evidence(key):
    return key.startswith(("launch:", "review:nexus-media-", "review:quick-tests"))


def write_signoff(version: str, build: str, groups: list[tuple[str, list[tuple[str, str]]]],
                  test_record: list[str] | None = None, *, report: Report | None = None,
                  express=False) -> tuple[Path, int, int]:
    path = SIGNOFF_DIR / f"{version}.md"
    old_ticks: dict[str, bool] = {}
    waivers: dict[str, str] = {}
    evidence: dict[str, str] = {}
    pending_evidence = []
    notes = "\n\n"
    if path.exists():
        _, old_ticks, notes = parse_signoff(path)
        # Waivers apply only to this version. Never count them as prior picture reviews.
        body = path.read_text(encoding="utf-8").split("\n## Notes", 1)[0]
        waivers = dict(re.findall(r"^- \[-\] `([^`\n]+)` .*? waived:[ \t]*(\S.*)$", body, re.M))
        evidence = dict(re.findall(r"^- \[[ xX]\] `([^`\n]+)` .*? evidence:[ \t]*(\S.*)$", body, re.M))
    lines = [f"# Release {version} sign-off", "",
             f"Game build: `{build}`. Written by `dev/release_gate.py`; it keeps your ticks when it runs again.",
             "Use `[x]` after review or `[-]` with `waived: <reason>` for an owner-approved exception.", ""]
    total = done = 0
    for title, items in groups:
        if not items:
            continue
        lines += [f"## {title}", ""]
        if any(needs_evidence(key) for key, _ in items):
            lines += ["For launch, quick-tests and nexus-media rows, append `evidence:` and a file, link or session ID on the same line.", ""]
        for item_id, text in items:
            t = old_ticks.get(item_id, False)
            total += 1
            reason = waivers.get(item_id)
            if needs_evidence(item_id) and not reason:
                ref = evidence.get(item_id, "").strip()
                if ref.casefold() in {"", "-", "tbd", "todo", "pending", "<reference>"}:
                    t = False
                else:
                    text += f" evidence: {ref}"
                if not t:
                    pending_evidence.append(item_id)
            done += bool(t or reason)
            if reason:
                lines.append(f"- [-] `{item_id}` {text} waived: {reason}")
            else:
                lines.append(f"- [{'x' if t else ' '}] `{item_id}` {text}")
        lines.append("")
    if report is not None and pending_evidence:
        fail(report.section("Sign-off evidence"),
             "Review with evidence or explicitly waive: " + ", ".join(pending_evidence))
    if test_record:
        title = "Express review scope" if express else "In-game tests that gated this release (from dev/TESTING.md, for the record)"
        lines += ["## " + title, "", *test_record, ""]
    lines.append("## Notes" + notes.rstrip() + "\n")
    SIGNOFF_DIR.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    return path, done, total


# ---------------------------------------------------------------------------------------------------- checks
def check_versions(rep: Report, want: str | None) -> tuple[str, list]:
    items = rep.section("Versions")
    mod = toml_version(read("mod/mod.toml")) or "?"
    v = want or mod
    if want and want != mod:
        fail(items, f"--version {want} but mod/mod.toml says {mod}")
    found = {"mod/mod.toml": mod}
    m = re.search(r'kModVersion\s*=\s*"([^"]+)"', read("mod/src/survey_design.cpp"))
    found["kModVersion (survey_design.cpp)"] = m.group(1) if m else "missing"
    m = re.search(rf"(?:Latest release|Release build) ({VERSION_RE})", read("README.md"))
    found["README release version"] = m.group(1) if m else "missing"
    m = re.search(rf"^# Survey and Design ({VERSION_RE}): keys", read("docs/KEYS.md"))
    found["KEYS.md heading"] = m.group(1) if m else "missing"
    if "**Development preview.**" in read("docs/GUIDE.md"):
        fail(items, "Retire the GUIDE.md development preview notice when finalizing the release")
    m = re.search(rf"\(version `({VERSION_RE})`", read("docs/GUIDE.md"))
    found["GUIDE.md intro '(version ...)'"] = m.group(1) if m else "missing"
    m = re.search(rf"Survey and Design ({VERSION_RE})<", read("docs/index.html"))
    found["showcase"] = m.group(1) if m else "missing"
    if f'<strong>{v}</strong>' not in read("docs/GUIDE.html"):
        fail(items, "Regenerate docs/GUIDE.html using docs/build_manual.py")
    secs = changelog_sections(read("CHANGELOG.md"))
    found["CHANGELOG.md first section"] = secs[0][0] if secs else "missing"
    for where, got in found.items():
        if got != v:
            fail(items, f"{where}: {got} (want {v})")
    ok(items, f"{v} everywhere" if all(g == v for g in found.values()) else "")
    if secs and secs[0][0] == v:
        rest = secs[0][1]
        if not policy.dated(rest):
            fail(items, f"CHANGELOG heading '## {v} {rest}' is not a release heading: want '## {v} (YYYY-MM-DD)'")
        if not any(l.strip() for l in secs[0][2]):
            fail(items, f"CHANGELOG section {v} is empty")
    return v, secs


BUILD_TABLE = re.compile(r"^### Match your game build\n(.*?)(?=^#{1,3} |\Z)", re.M | re.S)


def check_build_table(items: list, cfg: dict) -> None:
    """README and GUIDE share one table; its latest row names this release, game build and loader."""
    version = tomllib.loads(read("mod/mod.toml"))["version"]
    tables = {}
    for doc in ("README.md", "docs/GUIDE.md"):
        m = BUILD_TABLE.search(read(doc))
        rows = [l.strip() for l in m[1].splitlines() if l.startswith("|")] if m else []
        tables[doc] = rows
        latest = [[c.strip(" *`") for c in r.strip("|").split("|")] for r in rows if "(latest)" in r]
        if len(latest) != 1 or latest[0][0] != f"{version} (latest)" \
                or cfg["game_build"] not in latest[0] or cfg["loader"] not in latest[0]:
            fail(items, f"{doc} 'Match your game build': the one (latest) row must name {version}, "
                        f"{cfg['game_build']} and loader {cfg['loader']}")
    if tables["README.md"] != tables["docs/GUIDE.md"]:
        fail(items, "The 'Match your game build' tables in README.md and docs/GUIDE.md differ")


def check_game_loader(rep: Report, cfg: dict) -> None:
    items = rep.section("Game build and loader named in the docs")
    build, loader, gv = cfg["game_build"], cfg["loader"], cfg["game_version"]
    for doc in ("README.md", "docs/GUIDE.md", "docs/index.html"):
        t = read(doc)
        for label, s in (("game build", build), ("loader", loader), ("game version", gv)):
            if s not in t:
                fail(items, f"{doc} does not name the {label} {s}")
    check_build_table(items, cfg)
    for doc in cfg["player_docs"]:
        if doc == "CHANGELOG.md":
            continue
        # The version table lists older game builds on purpose.
        for other in sorted(set(re.findall(r"\b[0-9a-f]{12}\b", BUILD_TABLE.sub("", read(doc)))) - {build}):
            if re.search(r"[a-f]", other) and re.search(r"\d", other):
                warn(items, f"{doc} also names game build {other}: still meant?")
    ok(items)


def check_keys_settings(rep: Report) -> None:
    items = rep.section("Keys and settings vs mod/mod.toml")
    settings = tomllib.loads(read("mod/mod.toml")).get("setting", [])
    defaults = {s["name"]: str(s.get("default", "")) for s in settings}
    src = "\n".join(p.read_text(encoding="utf-8", errors="replace") for p in (REPO / "mod" / "src").glob("*.*"))
    key_names = set(re.findall(r'Key(?:Pressed|Held)\(MOD,\s*"([^"]+)"', src)) | set(re.findall(r'KeyName\(MOD,\s*"([^"]+)"', src))
    # Remappable shortcuts now go through wrappers and the map's key card.
    key_names.update(re.findall(r'(?:ShortcutPressed|CurrentKey)\(\s*"([^"]+)"', src))
    key_specs = re.search(r'KeySpec\s+kKeySpecs\[\]\s*=\s*\{(.*?)\n\};', src, re.S)
    if key_specs:
        key_names.update(re.findall(r'\{\s*"[^"]*",\s*"([^"]+)"', key_specs[1]))
    read_names = set(re.findall(r'Setting(?:Str|Num|Int|Bool|Double)?\(\s*"([^"]+)"', src))
    read_names |= set(re.findall(r'ml->Setting\(MOD,\s*"([^"]+)"', src))
    # Only the angle is a current setting. The second argument reads pre-1.0 INIs.
    read_names.update(re.findall(r'BankSettingPct\(\s*"([^"]+)"', src))
    for n in sorted((key_names | read_names) - set(defaults)):
        fail(items, f"the code reads setting '{n}', which mod/mod.toml does not declare")
    for n in sorted(set(defaults) - key_names - read_names):
        warn(items, f"mod/mod.toml declares '{n}' but the code never reads it")

    keys = {n: d for n, d in defaults.items() if n in key_names}
    plain = {n: d for n, d in defaults.items() if n not in key_names}

    def key_table(doc: str, text: str) -> dict[str, str]:
        got = {}
        for row in md_table_rows(text):
            if len(row) >= 3 and re.fullmatch(r"`[^`]+`", row[1]):
                got[row[1].strip("`")] = row[0]
        for n, d in keys.items():
            if n not in got:
                fail(items, f"{doc}: key '{n}' ({d}) is missing from the key tables")
            elif norm_key(got[n]) != norm_key(d):
                fail(items, f"{doc}: key '{n}' listed as {got[n]}, mod.toml default is {d}")
        for n in sorted(set(got) - set(defaults)):
            fail(items, f"{doc}: lists '{n}', which mod/mod.toml does not have")
        return got

    key_table("docs/KEYS.md", read("docs/KEYS.md"))
    g = read("docs/GUIDE.md")

    def guide_section(heading: str) -> str:
        # Stop at the next heading of the same or higher level.
        depth = len(heading.split()[0])
        match = re.search(rf"^{re.escape(heading)}$.*?(?=^#{{1,{depth}}} |\Z)", g, re.S | re.M)
        return match.group(0) if match else ""

    key_table("docs/GUIDE.md Keys", guide_section("## Keys") + "\n" + guide_section("## Command reference"))

    # non-key settings: any GUIDE table row "| `name` | `default` |"
    guide_set = {}
    for row in md_table_rows(g):
        if len(row) >= 2 and re.fullmatch(r"`[^`]+`", row[0]):
            guide_set.setdefault(row[0].strip("`"), row[1])
    ref = {r[0].strip("`") for r in md_table_rows(guide_section("### Settings reference")) if r and r[0].startswith("`")}
    for n, d in plain.items():
        if n not in ref:
            fail(items, f"docs/GUIDE.md settings table lacks '{n}' (default {d or 'empty'})")
        if n in guide_set:
            shown = guide_set[n].strip("`*() ").lower()
            if not (shown == d.lower() or (d == "" and shown in ("empty", "", "none"))):
                fail(items, f"docs/GUIDE.md: '{n}' default shown as {guide_set[n]}, mod.toml says '{d}'")
    ok(items)


def check_links(rep: Report, cfg: dict) -> set[str]:
    items = rep.section("Links, images and anchors in the player docs")
    used: set[str] = set()
    for doc in cfg["player_docs"]:
        path = REPO / doc
        text = path.read_text(encoding="utf-8")
        if doc.endswith(".html"):
            targets = re.findall(r'(?:src|href)="([^"]+)"', text)
            for tag in re.findall(r"<img\b[^>]*>", text):
                src = re.search(r'src="([^"]+)"', tag)
                if not re.search(r'alt="[^"]+"', tag):
                    warn(items, f"{doc}: <img {src.group(1) if src else '?'}> has no alt text")
                w, h = re.search(r'width="(\d+)"', tag), re.search(r'height="(\d+)"', tag)
                if src and w and h and not re.match(r"[a-z]+:", src.group(1)):
                    p = (path.parent / src.group(1)).resolve()
                    real = image_size(p) if p.exists() else None
                    if real and real != (int(w.group(1)), int(h.group(1))):
                        fail(items, f"{doc}: <img {src.group(1)}> says {w.group(1)}x{h.group(1)}, the file is {real[0]}x{real[1]}")
            for u in re.findall(r'content="([^"]+\.(?:jpg|png))"', text):
                if not re.match(r"[a-z]+:", u):
                    targets.append(u)
                else:
                    m = re.search(r"/(images/[^/]+)$", u)
                    if m:
                        targets.append(m.group(1))
        else:
            body = strip_code_blocks(text)
            targets = re.findall(r"!?\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)", body)
        anchors = md_anchors(text) if doc.endswith(".md") else set(re.findall(r'id="([^"]+)"', text))
        for t in targets:
            if re.match(r"[a-z]+:|//", t) or t.startswith("mailto:"):
                continue
            file_part, _, frag = t.partition("#")
            if not file_part:
                if frag and frag not in anchors:
                    fail(items, f"{doc}: link #{frag} matches no heading")
                continue
            p = (path.parent / file_part).resolve()
            if not p.exists():
                fail(items, f"{doc}: {t} does not exist")
                continue
            if p.suffix.lower() in IMG_EXT:
                used.add(p.relative_to(REPO).as_posix())
            if frag and p.suffix == ".md" and frag not in md_anchors(p.read_text(encoding="utf-8")):
                fail(items, f"{doc}: {t}: no such heading in {file_part}")
    ok(items)
    return used


def check_wording(rep: Report, cfg: dict, version: str, secs) -> None:
    items = rep.section("Wording that goes stale")
    released = [s[0] for s in secs if "main only" not in s[1].lower() and vtuple(s[0]) < vtuple(version)]
    prev = max(released, key=vtuple) if released else None
    for doc in cfg["player_docs"]:
        if doc == "CHANGELOG.md":
            continue
        for n, line in enumerate(read(doc).splitlines(), 1):
            if re.search(r"\b(TODO|TBD|FIXME|XXX)\b|lorem ipsum", line):
                warn(items, f"{doc}:{n}: placeholder text: {line.strip()[:90]}")
            for m in re.finditer(r"(?<!Auto )\(new(?: in (\d+\.\d+(?:\.\d+){0,2}))?[,)]", line, re.I):
                if not m.group(1):
                    warn(items, f"{doc}:{n}: bare '(new)' note: new since which version?")
                elif prev and vtuple(m.group(1)) < vtuple(prev):
                    warn(items, f"{doc}:{n}: 'new in {m.group(1)}' is older than the last release ({prev})")
    shots = REPO / "dev" / "SCREENSHOTS.md"
    if shots.exists():
        for row in md_table_rows(shots.read_text(encoding="utf-8")):
            if any(c.strip("* ").lower() == "todo" for c in row):
                warn(items, f"dev/SCREENSHOTS.md: planned shot not taken yet: {next((c for c in row if 'images/' in c), row[1])}")
    ok(items)


def baseline_version(rel: str, cur: str) -> str:
    """mod.toml version when the picture was last committed (current version when it is changed/new)."""
    if git("status", "--porcelain", "--", rel):
        return cur
    sha = git("log", "-1", "--format=%H", "--", rel)
    if not sha:
        return cur
    return toml_version(git("show", f"{sha}:mod/mod.toml")) or "0.0.0"


def check_images(rep: Report, cfg: dict, version: str, secs, used: set[str]) -> list[tuple[str, str]]:
    items = rep.section("Pictures")
    entries = {e["file"]: e for e in cfg.get("image", [])}
    on_disk = {p.relative_to(REPO).as_posix() for p in (REPO / "docs" / "images").rglob("*") if p.suffix.lower() in IMG_EXT}
    for f in sorted(on_disk - set(entries)):
        fail(items, f"{f} has no [[image]] entry in dev/release_gate.toml (add what it shows and its game build)")
    for f in sorted(set(entries) - on_disk):
        fail(items, f"dev/release_gate.toml lists {f}, which does not exist")
    for f in sorted(on_disk - used):
        if not entries.get(f, {}).get("used"):
            warn(items, f"{f} is not used by any player doc (give it a 'used' note or delete it)")
    past = past_signoffs(version)
    flagged: list[tuple[str, str]] = []
    for f, e in sorted(entries.items()):
        p = REPO / f
        if not p.exists():
            continue
        size = image_size(p)
        if e.get("size") and size and f"{size[0]}x{size[1]}" != e["size"]:
            fail(items, f"{f} is {size[0]}x{size[1]}, must be {e['size']}")
        if p.stat().st_size > 1_500_000:
            warn(items, f"{f} is {p.stat().st_size // 1024} KB: slow on GitHub Pages / Nexus")
        base = baseline_version(f, version)
        ticked_builds = set()
        for sv, sbuild, ticks in past:
            if ticks.get(f"img:{f}"):
                if vtuple(sv) > vtuple(base):
                    base = sv
                ticked_builds.add(sbuild)
        reasons = []
        build = e.get("build", "unknown")
        if build != cfg["game_build"] and cfg["game_build"] not in ticked_builds:
            reasons.append("game build not recorded" if build == "unknown" else f"taken on build {build}")
        pats = [(w, re.compile(r"(?<![a-z0-9])" + re.escape(w.lower()) + (r"(?:s|es)?(?![a-z0-9])" if w[-1].isalnum() else "")))
                for w in e.get("shows", [])]
        hit_words: dict[str, list[str]] = {}
        example = ""
        for sv, _, lines in secs:
            if vtuple(base) < vtuple(sv) <= vtuple(version):
                text = " ".join(l.strip() for l in lines).replace("**", "")
                for w, pat in pats:
                    m = pat.search(text.lower())
                    if m:
                        hit_words.setdefault(sv, []).append(w)
                        if not example:
                            example = "..." + text[max(0, m.start() - 35):m.end() + 45].strip() + "..."
        if hit_words:
            said = "; ".join(f"{sv} mentions " + ", ".join(f"'{w}'" for w in ws) for sv, ws in hit_words.items())
            reasons.append(f"CHANGELOG since it was taken ({base}): {said}, e.g. \"{example}\"")
        if reasons:
            flagged.append((f"img:{f}", f"{Path(f).name}: " + "; ".join(reasons) + " -> re-take it, or tick if it still shows the mod as it is"))
    ok(items, f"{len(entries)} pictures, {len(flagged)} to check")
    return flagged


TEST_ID = r"[A-Z]+(?:\d+[A-Z]*)?(?:-[A-Za-z0-9]+)+|[A-Z]+\d+"
TEST_ITEM_RE = re.compile(rf"^\s*-\s*\[([^\]]*)\]\s*({TEST_ID})\.?\s+(.*)$")


def selected_tests(version, items):
    text = read("dev/TESTING.md")
    sections = re.findall(rf"^## Release {re.escape(version)} check\b.*?(?=^## |\Z)", text, re.S | re.M)
    if not sections:
        fail(items, f"no '## Release {version} check' section: add it and list the items that gate this release")
        return {}, []
    if len(sections) != 1:
        fail(items, f"Duplicate checklist headings for {version}")
    sec = sections[0]
    for line in sec.splitlines():
        if re.match(r"^\s*[-*]\s+\[", line) and not TEST_ITEM_RE.match(line):
            fail(items, f"Malformed release check: {line[:90]}")
    all_items = {mm.group(2): mm for mm in map(TEST_ITEM_RE.match, text.splitlines()) if mm}
    own = {mm.group(2): mm for mm in map(TEST_ITEM_RE.match, sec.splitlines()) if mm}
    if sum(bool(TEST_ITEM_RE.match(line)) for line in sec.splitlines()) != len(own):
        fail(items, "Duplicate test IDs in this release")
    all_items.update(own)   # ids like R0 repeat in each release's section: this release's own ones count
    chosen = list(own)
    for g in re.findall(r"^[ \t]*Gate:[ \t]*(.*)$", sec, re.M | re.I):
        for key in re.split(r"[,\s]+", g.strip()):
            if not re.fullmatch(TEST_ID, key):
                fail(items, f"Invalid test ID on Gate line: {key!r}")
            elif key not in chosen:
                chosen.append(key)
    for key in chosen:
        if key not in all_items:
            fail(items, f"{key}: no such item in dev/TESTING.md")
    if not chosen:
        fail(items, f"'## Release {version} check' names no items: list them, or a 'Gate:' line")
    return all_items, chosen


def check_testing(rep: Report, version: str) -> list[str]:
    """You decide what gates. Only these gate a release:
      - every checklist item inside '## Release <version> check' in dev/TESTING.md
      - every item id named on a 'Gate:' line inside that section (e.g. 'Gate: G2, G7, CI1'), wherever it is in the file
    Each must be ticked [x], or waived [-] with a reason after 'waived:' (your call; it goes into the sign-off record).
    Everything else in TESTING.md is listed for information and never blocks."""
    items = rep.section("In-game release check (dev/TESTING.md, the items you chose)")
    all_items, chosen = selected_tests(version, items)
    record, passed = [], 0
    for i in chosen:
        mm = all_items.get(i)
        if not mm:
            continue
        mark, rest = mm.group(1).strip().lower(), mm.group(3)
        if mark == "x":
            passed += 1
            record.append(f"- {i} passed")
        elif mark in ("-", "~"):
            why = re.search(r"waived:\s*(\S.*)$", rest, re.I)
            if why:
                ok(items, f"{i} waived: {why.group(1)[:100]}")
                record.append(f"- {i} **waived**: {why.group(1)}")
            else:
                fail(items, f"{i} is marked [-] but gives no reason: add 'waived: <why>'")
        else:
            fail(items, f"{i} not ticked (tick it, or waive it: [-] ... waived: <why>)")
    open_ = sum(1 for k, mm in all_items.items() if k not in chosen and mm.group(1).strip().lower() != "x")
    ok(items, f"{passed} of {len(chosen)} chosen items passed" + (f"; {open_} other items open (not gating)" if open_ else ""))
    return record


MZ = "mods/survey_design/"  # the mod's folder inside the release zip


def check_dist(rep: Report, version: str, dist: Path | None = None) -> None:
    items = rep.section("Release zips (dist/)")
    import release_archives
    dist = dist or REPO / "dist"
    paths = {key: dist / name for key, name in policy.archive_names(version).items()}
    z, tz = paths["plugin"], paths["tools"]
    for edition, p in paths.items():
        if not p.is_file():
            fail(items, f"{p.name} missing: run release.bat build")
            continue
        try:
            if edition in release_archives.EDITIONS:
                release_archives.check_edition(p, edition, version)
            else:
                with zipfile.ZipFile(p) as archive:
                    release_archives.check_public_archive(archive, edition, version)
                    # The other two editions already read and compare every member.
                    if bad := archive.testzip():
                        raise ValueError(f"ZIP integrity check failed for {bad}")
        except (SystemExit, ValueError, OSError, zipfile.BadZipFile) as e:
            fail(items, f"{edition}: {e}")
            if edition in ("plugin", "tools"):
                return
    if not z.is_file():
        return
    with zipfile.ZipFile(z) as zf:
        names = set(zf.namelist())
        if vtuple(version) >= (1, 3, 0, 0):
            pdf = REPO / "docs" / f"Survey-and-Design-{version}.pdf"
            source = REPO / "docs/GUIDE.pdf"
            data = pdf.read_bytes() if pdf.is_file() else b""
            if (not data.startswith(b"%PDF-") or not data.rstrip().endswith(b"%%EOF")
                    or (source.exists() and data != source.read_bytes())):
                fail(items, "Repackage the current English website PDF")
        # package.bat (0.8.1, #9): everything under mods/survey_design/, the layout the loader reads from a zip
        for need in (MZ + "mod.toml", MZ + "survey_design.dll", MZ + "docs/KEYS.txt",
                     MZ + "README.txt", MZ + "docs/CHANGELOG.txt", MZ + "docs/LICENSE.txt"):
            if need not in names:
                fail(items, f"{z.name} lacks {need}")
        if any(n.endswith(".py") for n in names):
            fail(items, f"{z.name} holds .py files (they belong in the tools zip)")
        if any(not n.startswith("mods/") for n in names if not n.endswith("/")):
            fail(items, f"{z.name} has files outside mods/: the loader would not read it as a drop-in zip")
        if MZ + "mod.toml" in names:
            zv = toml_version(zf.read(MZ + "mod.toml").decode("utf-8", "replace"))
            if zv != version:
                fail(items, f"{z.name}: its mod.toml says {zv}")
        if MZ + "mod.toml" in names and zf.read(MZ + "mod.toml") != (REPO / "mod/mod.toml").read_bytes():
            fail(items, "Packaged manifest differs from the working tree")
        dll = REPO / "mod/build/survey_design.dll"
        if MZ + "survey_design.dll" in names:
            data = zf.read(MZ + "survey_design.dll")
            if not dll.exists() or dll.read_bytes() != data or version.encode() + b"\0" not in data:
                fail(items, "Packaged DLL differs from the build or lacks the candidate version")
            elif any(p.stat().st_mtime > dll.stat().st_mtime + 1 for p in (REPO / "mod/src").glob("*") if p.is_file()):
                fail(items, "Mod sources changed after build. Rebuild and repackage.")
    if tz.exists():
        with zipfile.ZipFile(tz) as tools:
            for src in (REPO / "tools").glob("*.py"):
                if "tools/" + src.name not in tools.namelist() or tools.read("tools/" + src.name) != src.read_bytes():
                    fail(items, f"Missing or stale tool: {src.name}")
            for doc in ("tools/README.txt", "LICENSE"):
                if doc not in tools.namelist():
                    fail(items, f"Missing {doc} in tools archive")
    zt = z.stat().st_mtime
    for doc in ("docs/GUIDE.md", "docs/KEYS.md", "README.md", "CHANGELOG.md", "mod/mod.toml"):
        if (REPO / doc).stat().st_mtime > zt + 1:
            fail(items, f"{doc} changed after {z.name} was built: run package.bat again")
    dll = REPO / "mod" / "build" / "survey_design.dll"
    if dll.exists() and dll.stat().st_mtime > zt + 1:
        fail(items, f"the DLL is newer than {z.name}: run package.bat again")
    ok(items)


def check_tests(rep: Report, *, express=False) -> None:
    items = rep.section("Express edition smoke tests" if express else "Unit tests")

    def run(*args: str) -> tuple[bool, list[str]]:
        r = subprocess.run(args, cwd=REPO, capture_output=True, text=True, encoding="utf-8", errors="replace")
        return r.returncode == 0, (r.stdout + r.stderr).strip().splitlines()

    def batch(name: str, *args: str) -> tuple[bool, list[str]]:
        return run("cmd", "/c", str(REPO / "mod" / "tests" / name), *args)

    def report(name: str, result: tuple[bool, list[str]]) -> bool:
        passed, lines = result
        if not passed:
            shown = [x for x in lines if x.startswith(("FAIL", "ERROR"))][:8] or lines[-8:]
            fail(items, f"{name} failed:\n         " + "\n         ".join(shown))
        return passed

    if express:
        if sys.platform != "win32":
            fail(items, "Edition smoke tests require Windows")
            return
        for name in ("standalone_smoke.bat", "complete_smoke.bat"):
            report(name, batch(name))
        ok(items)
        return
    for folder in policy.PYTHON_TESTS:
        report(folder, run(sys.executable, "-I", "-m", "unittest", "discover", "-s", folder))
    if sys.platform == "win32":
        # Separate outputs, so these can overlap. The native run holds frame timings and goes last, alone.
        with ThreadPoolExecutor(3) as pool:
            native = pool.submit(batch, "run_tests.bat", "compile")
            others = {name: pool.submit(batch, name)
                      for name in ("playtest_integration.bat", "migration_integration.bat")}
        for name, task in others.items():
            report(f"mod/tests/{name}", task.result())
        # About 4 minutes with up to 12 processes, so it overlaps nothing.
        report("mod/tests/memory_tests.bat", batch("memory_tests.bat"))
        if report("mod/tests/run_tests.bat compile", native.result()):
            report("mod/tests/run_tests.bat run", batch("run_tests.bat", "run"))
    else:
        fail(items, "the native tests in mod/tests need Windows: not run")
    ok(items)


def check_git(rep: Report, version: str) -> None:
    items = rep.section("Git")
    dirty = [l for l in git("status", "--porcelain", "--untracked-files=all", check=True).splitlines()
             if l[3:] != f"dev/signoff/{version}.md"]
    if dirty:
        fail(items, f"{len(dirty)} uncommitted change(s), e.g. {dirty[0][3:]}")
    if git("status", "--porcelain", "--", f"dev/signoff/{version}.md", check=True):
        fail(rep.section("Sign-off commit"), f"commit dev/signoff/{version}.md with the release (it records what was checked)")
    br = git("rev-parse", "--abbrev-ref", "HEAD")
    if br != "main":
        fail(items, f"on branch {br}, releases are cut from main")
    tag = git("rev-parse", "-q", "--verify", f"refs/tags/v{version}^{{commit}}")
    if tag and tag != git("rev-parse", "HEAD"):
        fail(items, f"tag v{version} already exists on another commit")
    ok(items)


def check_nexus(rep: Report, version: str, *, express=False) -> str:
    """The Nexus page text in the repo (dev/nexus/description.bbcode), which release.bat pushes: offline checks."""
    import nexus
    items = rep.section("Nexus page text (dev/nexus)")
    for problem in nexus.cmd_check(nexus.load_cfg(), version):
        fail(items, problem)
    try:
        nexus.changelog_text(version)
    except nexus.NexusError as e:
        fail(items, str(e))
    import release_media
    try:
        description, _ = nexus.page_text(nexus.load_cfg(), version)
        gallery = release_media.gallery(version, description, preserve_art=express)
    except (ValueError, OSError, nexus.NexusError) as e:
        fail(items, str(e))
        return "pending"
    if express:
        ok(items, f"{len(gallery.pictures)} gallery images. Preserve the live main image and header.")
    else:
        ok(items, f"{len(gallery.pictures) - 2} gallery images plus main and header")
    return gallery.fingerprint


def review_rows(plan, cfg, media_id):
    launch = plan.launch_reviews()
    rows = []
    for review in cfg["review"]:
        key = review["id"]
        if key in launch or (key.startswith("nexus-") and not plan.nexus_base):
            continue
        if plan.express and key in ("guide", "guide-zh", "keys", "readme", "tools-readme", "testing-status"):
            continue
        if not plan.express and plan.kind == "hotfix" and key in ("showcase", "tools-readme"):
            continue
        if plan.quick and key in ("guide", "keys", "readme", "tools-readme", "showcase", "testing-status"):
            continue  # grouped in quick-docs
        what = review["what"]
        if key == "nexus-media":
            key += "-" + media_id
            if plan.express:
                what = ("Review inline highlights, gallery, thumbnail and captions. "
                        "Keep the live Nexus header and main image unchanged.")
        rows.append(("review:" + key, what))
    return rows + [("review:" + key, what) for key, what in plan.reviews()]


# ---------------------------------------------------------------------------------------------------- main
def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--version", help="the release version (default: mod/mod.toml)")
    ap.add_argument("--no-tests", action="store_true", help="skip the unit tests")
    ap.add_argument("--no-dist", action="store_true", help="skip the dist/ zip checks (before package.bat)")
    ap.add_argument("--strict", action="store_true", help="warnings fail the gate too")
    a = ap.parse_args()

    cfg = tomllib.loads(CFG_PATH.read_text(encoding="utf-8"))
    rep = Report()
    version, secs = check_versions(rep, a.version)
    try:
        plan = policy.load(version)
        policy.notes(read("CHANGELOG.md"), version)
    except (ValueError, KeyError, subprocess.CalledProcessError) as e:
        print(f"BLOCKED: {e}")
        return 1
    findings = rep.section("Release findings")
    for error in policy.finding_errors(plan.findings):
        fail(findings, error)
    check_game_loader(rep, cfg)
    check_keys_settings(rep)
    used = check_links(rep, cfg)
    check_wording(rep, cfg, version, secs)
    flagged = check_images(rep, cfg, version, secs, used)
    media_id = check_nexus(rep, version, express=plan.express) if plan.nexus_base else None
    if plan.express:
        flagged = []  # Public images are reviewed in the website and Nexus rows.
        scope = "Gameplay, full regression and full guide review omitted. No test pass implied."
        test_record = ["- " + scope]
        ok(rep.section("Express release"), scope)
    else:
        test_record = check_testing(rep, version)
    if not a.no_dist:
        try:
            check_dist(rep, version)
        except (OSError, zipfile.BadZipFile) as e:
            fail(rep.section("Archive integrity"), str(e))
    if not a.no_tests:
        check_tests(rep, express=plan.express)
    launch = plan.launch_reviews()
    reviews = review_rows(plan, cfg, media_id)
    if all(p.is_file() for p in plan.archives):
        sums = policy.checksums(plan.archives)
        fingerprint = "-".join(line[:12] for line in sums)
        archive_review = ("Confirm edition smoke tests, package checks and scans cover these exact ZIPs."
                          if plan.express else "Confirm packaged checks and evidence cover these exact ZIPs.")
        reviews.append((f"review:archives-{fingerprint}", archive_review))
        test_record += ["", "## Reviewed archives (SHA-256)", "", *["- " + line for line in sums]]
    path, done, total = write_signoff(version, cfg["game_build"], [
        ("Major launch", [(f"launch:{key}", text) for key, text in launch.items()]),
        ("Read through before release", reviews),
        ("Pictures that may be out of date", flagged),
    ], test_record, report=rep, express=plan.express)
    check_git(rep, version)
    items = rep.section(f"Sign-off ({path.relative_to(REPO).as_posix()})")
    if done < total:
        fail(items, f"{total - done} of {total} reviews outstanding: review or explicitly waive each one")
    ok(items)

    print(f"Release gate for {version} ({plan.kind}, GitHub" + (" + Nexus" if plan.nexus_base else " only") + ")\n")
    rep.print()
    fails, warns = rep.count("fail"), rep.count("warn")
    blocked = fails or (a.strict and warns)
    print(f"\n{fails} failure(s), {warns} warning(s){' (strict: warnings fail)' if a.strict and warns else ''}.")
    if blocked:
        hard = any(lv == "fail" and not name.startswith(("In-game release check", "Sign-off"))
                   for name, rows in rep.sections for lv, _ in rows)
        state = "BLOCKED" if hard else "REVIEW REQUIRED"
        print(f"{state}: fix the above before tagging v{version}.")
    elif a.no_dist or a.no_tests:
        print("Partial checks passed. Full gate still required.")
    else:
        print(f"READY to tag v{version}.")
    return 1 if blocked else 0


if __name__ == "__main__":
    sys.exit(main())

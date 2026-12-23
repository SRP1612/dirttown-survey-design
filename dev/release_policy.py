"""Shared release rules. All planning and validation here is offline."""
from __future__ import annotations

from dataclasses import dataclass
from datetime import date
from pathlib import Path
import hashlib
import re
import subprocess
import tomllib

PYTHON_TESTS = ("tools/tests", "dev")  # every test*.py in these runs in betas and the release gate
ROOT = Path(__file__).resolve().parents[1]
NUMBER = r"(?:0|[1-9][0-9]*)"
VERSION = rf"{NUMBER}\.{NUMBER}\.{NUMBER}(?:\.{NUMBER})?"
KINDS = ("major", "minor", "patch", "hotfix")


def archive_names(version):
    """Preserve existing plugin and tools filenames for updates."""
    return {edition: f"survey_design{suffix}-{version}.zip"
            for edition, suffix in (("standalone", "-standalone"), ("complete", "-complete"),
                                    ("plugin", ""), ("tools", "-tools"),
                                    ("guide_zh", "-guide-zh-CN"))}


def parts(version):
    if not re.fullmatch(VERSION, version):
        raise ValueError(f"Expected a three- or four-part release number, got {version!r}")
    fields = tuple(map(int, version.split(".")))
    return fields + (0,) * (4 - len(fields))


def bump(previous, kind):
    i = KINDS.index(kind)
    v = parts(previous)
    return ".".join(map(str, (*v[:i], v[i] + 1, *([0] * (3 - i)))))


def classify(previous, version):
    old, new = parts(previous), parts(version)
    if new <= old:
        raise ValueError(f"{version} must be newer than {previous}")
    i = next(i for i in range(4) if new[i] != old[i])
    if any(new[i+1:]):
        raise ValueError(f"Reset lower fields for a {KINDS[i]} bump, e.g. {bump(previous, KINDS[i])}")
    return KINDS[i]


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True, encoding="utf-8", errors="replace").strip()


def tags():
    return [t[1:] for t in git("tag", "--list", "v*").splitlines() if re.fullmatch("v" + VERSION, t)]


def sections(text):
    """Exact stable headings. Optional builds and non-version headings end a section."""
    result = []
    for block in re.split(r"^##[ \t]+", text, flags=re.M)[1:]:
        title, _, body = block.partition("\n")
        m = re.fullmatch(rf"({VERSION})(?:[ \t]+(.*))?", title)
        if m:
            result.append((m[1], m[2] or "", body.strip().splitlines()))
    return result


def dated(rest):
    try:
        return rest == f"({date.fromisoformat(rest[1:-1]).isoformat()})"
    except ValueError:
        return False


def notes(text, version, baseline=None, required=()):
    rows = sections(text)
    current = [r for r in rows if r[0] == version]
    if len(current) != 1 or not current[0][2]:
        raise ValueError(f"Need one nonempty CHANGELOG.md section for {version}")
    if baseline is None:
        return "\n".join(current[0][2])
    if parts(baseline) >= parts(version) or baseline not in [r[0] for r in rows]:
        raise ValueError(f"Check Nexus last_release {baseline} against CHANGELOG.md and {version}")
    included = {version: current[0][2]}
    for v, rest, lines in rows:
        if parts(baseline) < parts(v) < parts(version) and dated(rest):
            if v in included or not lines:
                raise ValueError(f"Duplicate or empty section for {v}")
            included[v] = lines
    for v in required:
        if parts(baseline) < parts(v) < parts(version) and v not in included:
            raise ValueError(f"Missing dated changelog for intermediate release {v}")
    return "\n\n".join("\n".join(included[v]) for v in sorted(included, key=parts, reverse=True))


@dataclass(frozen=True)
class Plan:
    version: str
    previous: str
    kind: str
    nexus_base: str | None
    findings: list
    nexus_live_base: str | None = None
    quick: bool = False
    express: bool = False

    @property
    def broad(self):
        return self.kind in ("major", "minor")

    @property
    def folder(self):
        return ROOT / "dist" / f"release-{self.version}"

    @property
    def archives(self):
        return [ROOT / "dist" / name for name in archive_names(self.version).values()]

    def launch_reviews(self):
        """Major launches replace the corresponding routine reviews with evidence-backed checks."""
        if self.kind != "major":
            return {}
        return {
            "guide": "Refresh the entire illustrated guide for the new workflows, UI and keys. "
                     "Follow the quick start, check every section and inspect the HTML and packaged PDF.",
            "nexus-page": "Rewrite the Nexus page for this release. Compare the rendered BBCode with the live page. "
                          "Verify features, requirements, installation, optional files and experimental limits.",
            "showcase": "Refresh the website and Nexus galleries with current captures and captions. "
                        "Check the hero, header, versions, features, testing status and install steps.",
            "gifs": "Prepare short feature demonstration GIFs. Check each loop at publish size for a readable "
                    "action and result. Record the filenames and intended placements.",
            "migration": f"Make the migration guide from {self.nexus_base} easy to find. Cover backups, old and new "
                         "bindings, native versus mod controls, existing designs, save compatibility and rollback.",
            "discord": "Approve the Discord launch draft with highlights since the last Nexus release, media, "
                       "upgrade steps, compatibility, known issues, download and guide links, and bug reporting. "
                       "Send only after release verification.",
            "regression": "Run the full regression suite on the packaged candidate. Cover core workflows, "
                          "native controls, editing, undo, save and reload, upgrades and existing designs.",
            "exploratory": "Run a separate exploratory playtest. Exercise boundary values, cancelled actions, "
                           "tool changes and conflicting inputs. Record the session, findings and retest results.",
        }

    def reviews(self):
        if self.express:
            rows = []
        elif self.quick:
            rows = [
                ("quick-tests", "Cite the tested build and run. Compare intervening changes, check each affected "
                 "workflow and adjacent risks, and record new retests or gaps."),
                ("quick-docs", "Review changed controls, instructions, compatibility, release notes and links. "
                 "Check the announcement only if planned."),
            ]
        else:
            rows = [
                ("scope", "Compare commits, settings, UI, native game interactions and open reports with the test list."),
                ("regression", "Check the packaged build, affected workflows, cancellation, undo, saves and upgrade compatibility."),
                ("discord", "Review announcement, download links, compatibility and known issues. Send only after verification."),
                ("evidence", "Review evidence for each pass and retest. Record blocked checks, waivers and remaining bugs."),
            ]
        if self.nexus_base:
            rows.append(("nexus-history", f"Confirm Nexus main file {self.nexus_live_base or self.nexus_base}, cumulative notes since {self.nexus_base} and staging file availability."))
        if self.broad and not (self.quick or self.express):
            rows.extend([
                ("full-tour", "Run the full solo regression and exploratory tour. Review captures and retake outdated media."),
                ("upgrade", "Test Standalone, Complete and the plugin separately. Check clean install, switching editions, upgrade, reload and rollback on copied saves."),
                ("vehicles", "Player tests vehicle operation, hold and release against native controls."),
                ("multiplayer", "Compare host and guest permissions and persistence on reconnect."),
                ("performance", "Compare large-site frame times and memory use with the previous public build."),
            ])
        if self.kind == "major":
            rows = [(key, text) for key, text in rows if key not in ("regression", "discord", "full-tour")]
            rows.append(("audit", "Audit all workflows, prior file formats and supported builds."))
        return rows


def load(version=None, *, select=None):
    version = version or tomllib.loads((ROOT / "mod/mod.toml").read_text("utf-8"))["version"]
    parts(version)
    releases = [v for v in tags() if v != version]
    if not releases:
        raise ValueError("Missing previous release tag. Fetch the repository tags first.")
    previous = max(releases, key=parts)
    kind = classify(previous, version)
    path = ROOT / "dev/releases" / f"{version}.toml"
    cfg = tomllib.loads(path.read_text("utf-8")) if path.exists() else {}
    if select is not None:
        if select not in ("quick", "express") or cfg.get(select, True) is False:
            raise ValueError(f"Resolve the conflicting review selection in {path} first.")
        cfg.setdefault(select, True)
    quick = cfg.get("quick", False)
    express = cfg.get("express", False)
    if type(quick) is not bool or type(express) is not bool or (quick and express):
        raise ValueError("quick and express must be booleans. Select only one review mode.")
    if (quick or express) and kind == "major":
        raise ValueError("Major launches require the full review")
    hotfix = cfg.get("nexus_hotfix", False)
    if type(hotfix) is not bool or (hotfix and kind != "hotfix"):
        raise ValueError("nexus_hotfix is a boolean exception for hotfixes only")
    live = cfg.get("nexus_live_base")
    if live is not None and (not hotfix or live != previous):
        raise ValueError("A pending Nexus publication must be the previous tagged release of a Nexus hotfix")
    base = None
    if kind in ("major", "minor") or hotfix or express:
        base = tomllib.loads((ROOT / "dev/nexus.toml").read_text("utf-8"))["last_release"]
        parts(base)
        if live and parts(live) <= parts(base):
            raise ValueError("Pending Nexus publication must follow the last verified release")
        if kind == "hotfix" and parts(live or base)[:3] != parts(version)[:3]:
            raise ValueError("A Nexus hotfix must target the current Nexus patch line")
    if set(cfg) - {"nexus_hotfix", "nexus_live_base", "finding", "quick", "express"}:
        raise ValueError(f"Unknown release settings in {path}")
    findings = cfg.get("finding", [])
    if not isinstance(findings, list) or any(not isinstance(f, dict) for f in findings):
        raise ValueError(f"Use [[finding]] tables in {path}")
    return Plan(version, previous, kind, base, findings, live, quick, express)


def enable_review(plan, mode):
    """Persist the selection for the same gate on check, publish and tag push."""
    if plan.version in tags():
        raise ValueError("Choose a new candidate first. Tagged releases stay unchanged.")
    selected = load(plan.version, select=mode)
    path = ROOT / "dev/releases" / f"{plan.version}.toml"
    source = path.read_bytes() if path.exists() else b""
    if tomllib.loads(source.decode("utf-8")).get(mode) is True:
        return selected
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(f"{mode} = true\n".encode() + source)
    return selected


def enable_quick(plan):
    return enable_review(plan, "quick")


def finding_errors(findings):
    seen = set()
    for f in findings:
        key = f.get("id", "")
        severity, status = f.get("severity"), f.get("status")
        if not key or key in seen or not all(str(f.get(k, "")).strip() for k in ("steps", "expected", "actual", "evidence")):
            yield f"{key}: need unique id, steps, expected, actual and evidence"
        seen.add(key)
        if severity not in ("critical", "high", "medium", "low", "cosmetic"):
            yield f"{key}: unknown severity"
        if status == "verified":
            if not all(f.get(k, "").strip() for k in ("fix", "retest")):
                yield f"{key}: verified requires fix commit and retest evidence"
        elif status == "deferred" and severity != "critical" and f.get("reason", "").strip():
            if severity == "high" and not f.get("approved_by", "").strip():
                yield f"{key}: high severity deferral requires owner approval"
        else:
            yield f"{key}: {severity} finding requires verified fix or permitted documented deferral"


def checksums(archives):
    return [f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}" for p in archives]


def require_tag(version):
    if git("rev-parse", "HEAD") != git("rev-parse", f"refs/tags/v{version}^{{commit}}") or git("status", "--porcelain"):
        raise ValueError(f"Use a clean checkout of v{version}")
    record = (ROOT / f"dev/signoff/{version}.md").read_text("utf-8").split("## Notes")[0]
    if not all(f"- {line}" in record.splitlines() for line in checksums(load(version).archives)):
        raise ValueError("Archives differ from the reviewed release. Restore the exact files.")

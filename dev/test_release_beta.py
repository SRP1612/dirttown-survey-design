"""Local fixtures only. No game, Dropbox or Discord access."""
from contextlib import redirect_stderr, redirect_stdout
from io import BytesIO, StringIO
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import beta
import beta_feedback as feedback
import release

REV = "B001-0123abcd-deadbeef9876"


class BetaTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.private = self.root / "private"
        self.build = self.private / "B001"
        self.downloads = self.build / "Downloads"
        self.downloads.mkdir(parents=True)
        self.shared = self.root / "shared"
        self.shared.mkdir()
        self.inbox = self.root / "inbox"
        self.inbox.mkdir()
        (self.build / "source.zip").write_bytes(b"private")
        (self.build / "discord-draft.md").write_text("[view-only folder] [private upload request]")
        (self.downloads / "START-HERE.txt").write_text(beta.welcome("B001"))
        (self.downloads / "WHATS-NEW.txt").write_text("notes")
        dlls = {}
        for edition in beta.EDITIONS:
            data = f"{edition}\0BETA B001\0{REV}\0".encode()
            dlls[edition] = beta.digest(data)
            path = self.downloads / beta.archive_name("B001", edition)
            with ZipFile(path, "w") as z:
                z.writestr("mods/survey_design/survey_design.dll" if edition == "Plugin"
                           else f"SurveyDesign-{edition}-B001-123/version.dll", data)
        sums = ("\n".join(beta.policy.checksums(sorted(self.downloads.iterdir()))) + "\n").encode()
        (self.build / "SHA256SUMS").write_bytes(sums)
        (self.build / "manifest.json").write_text(json.dumps(dict(
            beta="B001", revision=REV, source_sha256=beta.digest(b"private"),
            sums_sha256=beta.digest(sums), dll_sha256=dlls)))

    def test_key_card_and_beta_notes_share_snapshot_commit(self):
        work = self.root / "snapshot"
        out = self.private / "B035.1"
        out.mkdir()
        head = "abcdef12" * 5
        label = "B035.1 (abcdef)"
        manifest = self.root / "mod/mod.toml"
        manifest.parent.mkdir()
        manifest.write_text('version = "1.5.0.0"')
        with patch.object(beta, "REPO", self.root), patch.object(beta.policy, "git", return_value=head), \
                patch.object(beta, "inputs", return_value={"mod/mod.toml": beta.digest(manifest.read_bytes())}):
            info = beta.snapshot(work, out, "B035.1")
        with ZipFile(out / "source.zip") as z:
            header = z.read("mod/build/beta_build.h").decode()
        self.assertIn(f'#define SD_BETA_LABEL "  |  BETA {label}"', header)
        self.assertEqual(info["revision"], "B035.1-abcdef12-" + info["inputs_sha256"][:12])

        def write_fixture(path, number=None, *, beta):
            dll = "mods/survey_design/survey_design.dll" if number is None else f"fixture-{number}/version.dll"
            with ZipFile(path, "w") as z:
                z.writestr(dll, f"BETA {label}\0{info['revision']}\0".encode())

        writers = {"standalone": {"write_plugin": write_fixture},
                   "EDITIONS": dict.fromkeys(("standalone", "complete"), write_fixture),
                   "check_contents": lambda *args, **kwargs: None}
        with patch.object(beta.runpy, "run_path", return_value=writers):
            beta.package(work, out, info, "Changes")
        self.assertEqual(beta.verify(out), "B035.1")
        for name in ("Downloads/START-HERE.txt", "Downloads/WHATS-NEW.txt", "discord-draft.md"):
            self.assertIn(label, (out / name).read_text("utf-8").splitlines()[0])
        for edition in beta.EDITIONS:
            with ZipFile(out / "Downloads" / beta.archive_name("B035.1", edition)) as z:
                notes = z.read(next(n for n in z.namelist() if n.endswith("/BETA.txt")))
                self.assertIn(f"Ctrl+End for BETA {label}".encode(), notes)

    def test_beta_waits_for_background_checks_and_stops_on_failure(self):
        (self.root / "mod/complete").mkdir(parents=True)
        (self.root / "mod/complete/prepare.py").write_text(
            "from pathlib import Path\nSOURCE = Path(__file__).resolve().parent / 'upstream'\n")
        for failure in ("playtest_integration.bat", "migration_integration.bat", "build_manual.py", "standalone_smoke.bat", "compile", "run"):
            calls = []

            def run(args, *, cwd, check, env):
                self.assertTrue(check)
                self.assertEqual(cwd, self.root)
                calls.append(args)
                # The snapshot has no Git history. Only the save upgrade check needs it.
                self.assertEqual("GIT_DIR" in env, args[-1].endswith("migration_integration.bat"))
                if args[-1].endswith(failure):
                    raise RuntimeError(failure)

            with self.subTest(failure=failure), patch.object(beta, "REPO", self.root), \
                    patch.object(beta.policy, "git", return_value="history"), \
                    patch.object(beta.subprocess, "run", side_effect=run), redirect_stdout(StringIO()):
                with self.assertRaisesRegex(RuntimeError, failure):
                    beta.compile_and_test(self.root)
                self.assertEqual(calls[0][-2:], (r"mod\build.bat", "all"))
                # Tests and frame timing only start after every overlapping check has passed.
                self.assertEqual(any(c[-1] == "run" for c in calls), failure == "run")
                # Beta DLLs carry a private identity that the public package check rejects.
                for call in calls:
                    if call[-1] == "--beta" or call[-1].endswith("_install.py"):
                        self.assertEqual(call[-1], "--beta")
                if failure == "run":
                    self.assertEqual(sum(c[-1] == "--beta" for c in calls), 2)

    def test_shared_points_discord_instructions(self):
        text = beta.welcome("B033.49", discord=True)
        for part in ("B033.49", "Auto sync off", "disposable project", "Hold Grade off",
                     "#help-and-install", "#bug-reports", "private Discord DM"):
            self.assertIn(part, text)
        for part in ("#beta-", "keep the build in this group", "dropbox.com"):
            self.assertNotIn(part, text)
        self.assertIn("#beta-bugs", beta.welcome("B033.49"))

    def test_road_test_instructions_cover_solo_and_paired_controls(self):
        for discord in (True, False):
            text = beta.welcome("B033.60", discord=discord)
            for phrase in ("Steam staging5 build 27700264", "Flower Hill", "NEW", "HOST NEW", "Ctrl+Shift+F9", "Solo Rehearsal",
                           "Arm paired test", "Share my project this session", "sharing starts off", "real stakes", "solo-*.jsonl", "pair-*.jsonl"):
                self.assertIn(phrase, text)

    def test_beta_leads_with_map_sharing_and_keeps_edit_consent_separate(self):
        for discord in (True, False):
            text = beta.welcome("B034.3", discord=discord)
            basic = text.split("Optional automated road test", 1)[0]
            self.assertNotIn("Ctrl+Shift+F9", basic)
            for phrase in ("Ctrl+M > S&D points > Multiplayer", "Share my project this session",
                           "Allow all to edit", "Revoke all", "After rejoining", "Unlinked draft", "Ctrl+Y", "Ctrl+G",
                           "before anyone leaves", "F8"):
                self.assertIn(phrase, basic)
        notes = Path(__file__).with_name("beta-notes.md").read_text("utf-8-sig").strip()
        self.assertTrue(0 < len(notes) <= 900)

    def test_failing_python_suite_stops_before_a_number_is_used(self):
        failed = beta.subprocess.CalledProcessError(1, "unittest")
        with patch.object(beta, "BETA", self.private), patch.object(beta.subprocess, "run", side_effect=failed), \
                patch.object(beta, "snapshot") as snapshot, redirect_stdout(StringIO()):
            with self.assertRaises(beta.subprocess.CalledProcessError):
                beta.main(["--notes", str(self.downloads / "WHATS-NEW.txt")])
            snapshot.assert_not_called()

    def test_paired_staging_is_separate_and_never_overwritten(self):
        import shutil
        stage = self.private / "staging5"
        stage.mkdir()
        self.build.rename(stage / "B001")
        with patch.object(beta, "BETA", self.private), patch.object(beta, "check_tools"), \
                patch.object(beta, "next_id", return_value="B001"), patch.object(beta, "snapshot") as snapshot:
            self.assertEqual(beta.main(["--paired-staging5", "--verify", "B001"]), 0)
            with self.assertRaises(FileNotFoundError):
                beta.main(["--verify", "B001"])
            with self.assertRaises(SystemExit), redirect_stderr(StringIO()) as errors:
                beta.main(["--paired-staging5"])
            self.assertIn("requires --verify", errors.getvalue())
            with self.assertRaisesRegex(ValueError, "Already archived as a staging5 build"):
                beta.main([])
            snapshot.assert_not_called()
            shutil.copytree(stage / "B001", self.build)
            self.assertEqual(beta.main(["--verify", "B001"]), 0)

    def test_sequence_includes_shared_and_ignores_temporary_directories(self):
        (self.private / ".build-temp").mkdir()
        (self.shared / "B099").mkdir()
        self.assertEqual(beta.next_id(self.private, self.shared), "B099.1")
        self.assertEqual(beta.next_id(self.private, self.shared, new_series=True), "B100")
        (self.private / "B999").mkdir()
        self.assertEqual(beta.next_id(self.private, self.shared, new_series=True), "B1000")

    def test_series_increments_are_integers(self):
        for name in ("B033", "B033.9", "B033.10", "B033.x", "B033.0"):
            (self.private / name).mkdir()
        self.assertEqual(beta.next_id(self.private, self.shared), "B033.11")
        self.assertEqual(beta.next_id(self.private, self.shared, new_series=True), "B034")
        (self.private / "B033.9999").mkdir()
        self.assertEqual(beta.next_id(self.private, self.shared), "B033.10000")
        self.assertEqual(sorted(("B034", "B033.10", "B033", "B033.9"), key=beta.order),
                         ["B033", "B033.9", "B033.10", "B034"])
        self.assertEqual(beta.next_id(self.root / "none", self.root / "none"), "B001")
        for bad in ("B033.0", "B033.01", "B033.", "B033.1.2"):
            self.assertIsNone(beta.BUILD.fullmatch(bad))
        self.assertTrue(feedback.REVISION.fullmatch(REV.replace("B001", "B033.1")))

    def test_only_player_files_leave_private_storage(self):
        links = {"downloads": "https://www.dropbox.com/scl/fo/fixture",
                 "evidence": "https://www.dropbox.com/request/fixture"}
        (self.private / "links.json").write_text(json.dumps(links))
        beta.prepare_private_files(self.build)
        draft = (self.build / "discord-draft.md").read_text("utf-8")
        self.assertIn(links["downloads"], draft)
        self.assertNotIn(links["evidence"], draft)
        self.assertIn("stickypow_2821", draft)
        (self.build / "feedback.md").write_text("private notes")
        beta.prepare_private_files(self.build)
        self.assertEqual((self.build / "feedback.md").read_text(), "private notes")
        beta.stage(self.build, self.shared)
        self.assertEqual(sorted(p.name for p in (self.shared / "B001").iterdir()),
                         sorted(p.name for p in self.downloads.iterdir()))
        with self.assertRaises(ValueError):
            beta.stage(self.build, self.shared)

    def test_legacy_checksums_stay_local_when_staging(self):
        (self.build / "SHA256SUMS").rename(self.downloads / "SHA256SUMS")
        beta.stage(self.build, self.shared)
        self.assertEqual({p.name for p in (self.shared / "B001").iterdir()},
                         {"START-HERE.txt", "WHATS-NEW.txt",
                          *(beta.archive_name("B001", e) for e in beta.EDITIONS)})

    def test_private_checksums_are_still_required(self):
        checksum = self.build / "SHA256SUMS"
        checksum.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "checksum"):
            beta.verify(self.build)
        checksum.unlink()
        with self.assertRaisesRegex(ValueError, "missing"):
            beta.verify(self.build)

    def test_unreviewed_or_changed_packages_are_blocked(self):
        extra = self.downloads / "debug.jsonl"
        extra.write_text("private")
        with self.assertRaisesRegex(ValueError, "unexpected|Unexpected"):
            beta.stage(self.build, self.shared)
        extra.unlink()
        (self.downloads / "WHATS-NEW.txt").write_text("different")
        with self.assertRaisesRegex(ValueError, "checksum"):
            beta.stage(self.build, self.shared)
        self.assertFalse(any(self.shared.iterdir()))

    def test_requires_binary_identity(self):
        path = self.downloads / beta.archive_name("B001", "Plugin")
        with self.assertRaisesRegex(ValueError, "identity"):
            beta.inspect_archive(path, "Plugin", REV.replace("B001", "B002"))
        with self.assertRaisesRegex(ValueError, "identity"):
            beta.inspect_archive(path, "Plugin", REV, "B001 (0123ab)")

    def test_private_command_cannot_enter_publication(self):
        with patch.object(release, "publish") as publish, patch.object(release, "send_discord") as send, \
                patch.object(beta, "BETA", self.private), patch.object(beta, "DOWNLOADS", self.shared):
            with patch.object(sys, "argv", ["release.py", "beta", "--verify", "B001"]):
                self.assertEqual(release.main(), 0)
            for option in ("--yes", "--github-only", "--send"):
                with patch.object(sys, "argv", ["release.py", "beta", option]), \
                        patch.object(sys, "stderr", StringIO()), self.assertRaises(SystemExit):
                    release.main()
            for number in ("", "../B001", "B1", "b001", "B001.0", "B001./x"):
                with self.assertRaises(ValueError):
                    beta.main(["--dropbox", number])
            publish.assert_not_called()
            send.assert_not_called()
            self.assertFalse(any(self.shared.iterdir()))

    def report(self, *, outcome="complete", bookmark="req", attached="req", revision=REV,
               suffix="capture.zip", include_dump=True, result_id="req"):
        path = self.inbox / "private report.zip"
        with ZipFile(path, "w") as z:
            status = dict(schema=1, request_id="req", revision=REV, edition="Complete")
            result = dict(schema=1, request_id=result_id, dump=outcome, zip_suffix=suffix)
            z.writestr("report.json", json.dumps(dict(status=status, result=result)))
            rows = [dict(event="debug_start", commit=REV, session="s"),
                    dict(event="debug_bookmark", reason="external", request_id=bookmark,
                         commit=REV, session="s")]
            z.writestr("run.jsonl", "\n".join(map(json.dumps, rows)))
            if include_dump:
                raw = BytesIO()
                with ZipFile(raw, "w") as nested:
                    nested.writestr("survey_design.log",
                                    f"S&D F8 excerpt | Complete | revision {revision} | host 4.1.7\r\n"
                                    f"External bookmark: {attached}\r\n")
                z.writestr("mark_capture.zip", raw.getvalue())
        return path

    def test_report_requires_correlated_request_journal_and_f8(self):
        self.assertEqual(feedback.identify(self.report()), (REV, "report: matched F8 Complete"))
        for case in [dict(outcome="input_blocked"), dict(bookmark="old"), dict(attached="other"),
                     dict(result_id="different"), dict(revision="another"), dict(suffix="wrong.zip"),
                     dict(attached="req\nExternal bookmark: other")]:
            with self.subTest(case=case):
                self.assertEqual(feedback.identify(self.report(**case)), (None, "report: supplemental F8"))
        self.assertEqual(feedback.identify(self.report(outcome="input_blocked", include_dump=False)),
                         (REV, "report: journal only"))

    def test_default_inbox_keeps_sources_separate_and_explicit_folder_is_isolated(self):
        reports = self.root / "reports"
        reports.mkdir()
        path = self.report()
        (reports / path.name).write_bytes(path.read_bytes())
        (reports / "reports.csv").write_text("private")
        output = StringIO()
        with patch.object(feedback, "INBOX", self.inbox), patch.object(feedback, "REPORTS", reports), \
                redirect_stdout(output):
            rows = feedback.index(self.private)
            self.assertEqual({r["source"] for r in rows}, {"Beta Evidence", "sd-bug-reports"})
            self.assertEqual([r["build_hint"] for r in rows], ["B001", "B001"])
            self.assertEqual(len(feedback.index(self.private, self.inbox)), 1)
        self.assertNotIn(path.name, output.getvalue())

    def test_ambiguous_or_broken_attachments_do_not_break_indexing(self):
        path = self.report()
        with ZipFile(path, "a") as z:
            z.writestr("later.zip", b"unrelated")
        self.assertEqual(feedback.identify(path), (None, "report: supplemental F8"))
        path = self.report(include_dump=False)
        with ZipFile(path, "a") as z:
            z.writestr("mark_capture.zip", b"partial")
        with redirect_stdout(StringIO()):
            rows = feedback.index(self.private, self.inbox)
        self.assertEqual(rows[0]["kind"], "unreadable or incomplete")
        self.assertIsNone(rows[0]["build_hint"])

    def test_only_exact_revisions_are_hints_never_match_clips_by_filename(self):
        with ZipFile(self.inbox / "player-private.zip", "w") as z:
            z.writestr("survey_design.log", f"S&D F8 excerpt | Complete | revision {REV} | host 4.0.8\n")
            z.writestr("../unsafe", "never extract")
        (self.inbox / "session.jsonl").write_text(json.dumps({"commit": REV}) + "\n")
        (self.inbox / "B001.mp4").write_bytes(b"")
        (self.inbox / "corrupt.zip").write_bytes(b"broken")
        (self.inbox / "bad.jsonl").write_text("incomplete")
        (self.inbox / "other.jsonl").write_text(json.dumps({"commit": REV[:-1] + "0"}))
        with ZipFile(self.inbox / "oversize.zip", "w") as z:
            z.writestr("survey_design.log", "x" * (feedback.LIMIT + 1))
        output = StringIO()
        with redirect_stdout(output):
            rows = feedback.index(self.private, self.inbox)
        self.assertNotIn("player-private", output.getvalue())
        self.assertFalse((self.root / "unsafe").exists())
        self.assertEqual(len(rows), 7)
        self.assertEqual({r["kind"] for r in rows if r["build_hint"] == "B001"},
                         {"journal", "F8 Complete"})


if __name__ == "__main__":
    unittest.main()

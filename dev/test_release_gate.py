"""Regression checks for version-specific sign-off exceptions."""
from io import BytesIO
import sys
import tempfile
import unittest
from zipfile import ZipFile
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_gate as gate


class ReleaseVersions(unittest.TestCase):
    def test_four_part_patch(self):
        sections = gate.changelog_sections("## 0.9.3.1 (2026-12-16)\n- New\n## 0.9.3 (2026-12-16)\n- Old")
        self.assertEqual(sections[0], ("0.9.3.1", "(2026-12-16)", ["- New"]))
        self.assertLess(gate.vtuple("0.9.3"), gate.vtuple("0.9.3.1"))
        self.assertLess(gate.vtuple("0.9.3.1"), gate.vtuple("0.9.4"))
        with tempfile.TemporaryDirectory() as tmp, patch.object(gate, "SIGNOFF_DIR", Path(tmp)):
            for version in ("0.9.3", "0.9.3.1", "0.9.4"):
                gate.write_signoff(version, "25c710534b58", [])
            self.assertEqual([v for v, *_ in gate.past_signoffs("0.9.4")], ["0.9.3", "0.9.3.1"])


class BuildTable(unittest.TestCase):
    def test_table_must_match_release_and_other_copy(self):
        doc = ("### Match your game build\n\n| S&D version | Game ID | Mod Loader |\n|---|---|---|\n"
               "| **2.0.0.0 (latest)** | `8bc760ee0dcf` | 4.1.7 |\n| 1.0.0.0 | `25c710534b58` | 4.0.6 |\n\n## Next\n")
        cfg = {"game_build": "8bc760ee0dcf", "loader": "4.1.7"}

        def fails(readme, guide, version="2.0.0.0", **change):
            docs = {"mod/mod.toml": f'version = "{version}"', "README.md": readme, "docs/GUIDE.md": guide}
            report = gate.Report()
            with patch.object(gate, "read", side_effect=docs.__getitem__):
                gate.check_build_table(report.section("table"), cfg | change)
            return report.count("fail")

        self.assertEqual(fails(doc, doc), 0)
        self.assertEqual(fails(doc, doc, version="2.0.0.1"), 2)
        self.assertEqual(fails(doc, doc, game_build="d92831bb5c11"), 2)
        self.assertEqual(fails(doc, doc, loader="4.1.8"), 2)
        self.assertEqual(fails(doc, doc.replace("4.0.6", "4.0.5")), 1)
        self.assertEqual(fails(doc, "## Next\n"), 2)


class PlayerReference(unittest.TestCase):
    def test_map_and_wrapped_keys_are_checked_in_both_key_tables(self):
        docs = {
            "mod/mod.toml": '[[setting]]\nname="select target"\ndefault="Mouse4"\n'
                            '[[setting]]\nname="raise stake"\ndefault="Numpad8"\n'
                            '[[setting]]\nname="bank angle deg"\ndefault="default"\n',
            "docs/KEYS.md": "| Mouse4 | `select target` | Select |\n| Num8 | `raise stake` | Raise |",
            "docs/GUIDE.md": "## Keys\n### Default shortcuts\n| Mouse4 | `select target` | Select |\n"
                             "## Command reference\n### Additional commands\n"
                             "| Num8 | `raise stake` | Raise |\n## Menus\n"
                             "### Settings reference\n| `bank angle deg` | `default` | Angle |\n### FAQ\n",
        }
        with tempfile.TemporaryDirectory() as tmp, patch.object(gate, "REPO", Path(tmp)), \
                patch.object(gate, "read", side_effect=docs.__getitem__):
            src = Path(tmp) / "mod/src"
            src.mkdir(parents=True)
            (src / "mapview.h").write_text(
                'constexpr KeySpec kKeySpecs[] = {\n{"", "select target", "Mouse4", "select"},\n};\n'
                'ShortcutPressed("raise stake"); BankSettingPct("bank angle deg", "bank percent", 0);')
            report = gate.Report()
            gate.check_keys_settings(report)
            self.assertEqual(report.count("fail") + report.count("warn"), 0, report.sections)
            docs["docs/KEYS.md"] = docs["docs/KEYS.md"].replace("Mouse4", "Mouse5")
            docs["docs/GUIDE.md"] = docs["docs/GUIDE.md"].replace("Num8", "Num2")
            gate.check_keys_settings(report)
            self.assertEqual(report.count("fail"), 2, report.sections)


class EditionArchives(unittest.TestCase):
    headings = b"KEYS\0KEYS - S&D POINTS\0"

    def test_public_identity_is_independent_of_version_and_docs(self):
        import release_archives as archives

        for edition in ("plugin", "standalone", "complete"):
            folder = "mods/survey_design/" if edition == "plugin" else f"SurveyDesign-{edition.title()}-test/"
            dll = "survey_design.dll" if edition == "plugin" else "version.dll"
            for data, error in (
                (self.headings, None),
                (b"KEYS{0}\0KEYS - S&D POINTS{0}\0", None),
                (b"KEYS{0}\0KEYS - S&D POINTS{0}\0  |  BETA B020\0", "private beta identity BETA B020"),
                (b"KEYS{0}\0", "missing public Keys heading"),
                (self.headings + b"KEYS  |  BETA B007\0", "private beta identity BETA B007"),
                (b"KEYS - S&D POINTS  |  BETA B1000\0", "private beta identity BETA B1000"),
                (self.headings + b"B033.1-9062d728-ffc8fd074f48\0", "private beta identity B033.1-"),
                (self.headings + b"B007-9062d728-ffc8fd074f48\0", "private beta identity B007-"),
                (b"KEYS\0", "missing public Keys heading"),
                (b"KEYS - S&D POINTS\0", "missing public Keys heading"),
            ):
                with self.subTest(edition=edition, data=data), ZipFile(BytesIO(), "w") as z:
                    z.writestr(folder + dll, b"1.1.0.0\0" + data)
                    z.writestr(folder + "README.txt", b"Old BETA B007 notes")
                    if error:
                        with self.assertRaisesRegex(ValueError, error):
                            archives.check_public_archive(z, edition)
                    else:
                        archives.check_public_archive(z, edition)
                        z.writestr(folder + "BETA.txt", b"private")
                        with self.assertRaisesRegex(ValueError, "BETA.txt"):
                            archives.check_public_archive(z, edition)

    def test_public_mod_requires_separate_versioned_pdf(self):
        import release_archives as archives

        version = "1.3.0.0"
        url = archives.standalone["pdf_url"](version)
        for edition in ("plugin", "standalone", "complete"):
            folder = "mods/survey_design/" if edition == "plugin" else f"SurveyDesign-{edition.title()}-test/"
            dll = "survey_design.dll" if edition == "plugin" else "version.dll"
            with self.subTest(edition=edition), ZipFile(BytesIO(), "w") as z:
                z.writestr(folder + dll, self.headings)
                z.writestr(folder + "README.txt", url)
                archives.check_public_archive(z, edition, version)
                with self.assertRaisesRegex(ValueError, "missing versioned PDF"):
                    archives.check_public_archive(z, edition, "1.3.0.1")
                z.writestr(folder + "docs/GUIDE.PDF", "unwanted")
                with self.assertRaisesRegex(ValueError, "separate download"):
                    archives.check_public_archive(z, edition, version)

    def test_private_plugin_cannot_replace_reviewed_archives_or_pass_gate(self):
        import release_archives as archives

        def beta_plugin(path):
            with ZipFile(path, "w") as z:
                z.writestr("mods/survey_design/survey_design.dll", self.headings + b"BETA B007\0")

        import build_zh_guide
        self.enterContext(patch.object(build_zh_guide, "write_archive"))
        with tempfile.TemporaryDirectory() as tmp, patch.dict(archives.EDITIONS, clear=True), \
                patch.dict(archives.standalone, write_plugin=beta_plugin), patch.object(archives.policy, "archive_names",
                    return_value={"plugin": "plugin.zip", "tools": "tools.zip", "guide_zh": "zh.zip"}):
            folder = Path(tmp)
            plugin = folder / "plugin.zip"
            plugin.write_bytes(b"reviewed")
            with self.assertRaisesRegex(ValueError, "private beta identity"):
                archives.package(folder)
            self.assertEqual(plugin.read_bytes(), b"reviewed")
            self.assertFalse((folder / "tools.zip").exists())
            beta_plugin(plugin)
            report = gate.Report()
            gate.check_dist(report, "1.1.0.0", folder)
            self.assertIn("private beta identity", str(report.sections))

    def test_chinese_guide_requires_current_documents_and_only_referenced_images(self):
        import release_archives as archives
        import build_zh_guide
        version = "1.2.0.0"
        _, files = build_zh_guide.inputs(version)
        self.assertIn(version.encode(), files["GUIDE.zh-CN.html"])
        self.assertIn("zh-CN-review.html", files)
        image = next(name for name in files if name.startswith("images/"))
        files["GUIDE.zh-CN.pdf"] = b"%PDF-1.7\\nfixture\\n%%EOF"
        def verify(members, candidate=version):
            with ZipFile(BytesIO(), "w") as z:
                for name, data in members.items():
                    z.writestr(name, data)
                archives.check_public_archive(z, "guide_zh", candidate)
        verify(files)
        with self.assertRaises(ValueError):
            verify(files, "1.2.0.1")
        for name in ("GUIDE.zh-CN.pdf", "GUIDE.zh-CN.html", "zh-CN-review.html", image):
            with self.subTest(name=name), self.assertRaises(ValueError):
                verify({**files, name: b"wrong"})
            with self.subTest(missing=name), self.assertRaises(ValueError):
                verify({k:v for k,v in files.items() if k != name})
        for name in ("images/private.png", "version.dll", "../other.html"):
            with self.assertRaises(ValueError):
                verify({**files, name: b"extra"})

    def test_release_rejects_scripts_and_nested_archives(self):
        import release_archives as archives

        for edition in ("standalone", "complete", "plugin", "tools", "guide_zh"):
            for name in ("Install.CMD", "Disable.bat", "Setup.ps1", "more.zip"):
                with self.subTest(edition=edition, name=name), self.assertRaisesRegex(ValueError, "file type"):
                    archives.check_contents(["folder/" + name], edition)

    def test_beta_archives_reject_pdfs_in_every_edition(self):
        import release_archives as archives

        for edition in ("plugin", "standalone", "complete"):
            with self.subTest(edition=edition), self.assertRaisesRegex(ValueError, "file type"):
                archives.check_contents(["docs/Guide.PDF"], edition, beta=True)

    def test_beta_install_check_accepts_only_its_own_build(self):
        import release_archives as archives

        def writer(out, version, compression, *, beta=False):
            with ZipFile(out, "w", compression=compression) as z:
                z.writestr("SurveyDesign-Standalone-test/version.dll",
                           version.encode() + b"\0" + self.headings + b"BETA B008\0")
                if not beta:
                    z.writestr("SurveyDesign-Standalone-test/GUIDE.pdf", b"guide")
                z.writestr("SurveyDesign-Standalone-test/README.txt", b"readme")

        with tempfile.TemporaryDirectory() as tmp, patch.dict(archives.EDITIONS, {"standalone": writer}):
            path = Path(tmp) / "standalone.zip"
            writer(path, "1.0.0.0", 0, beta=True)
            with self.assertRaisesRegex(ValueError, "private beta identity"):
                archives.check_edition(path, "standalone", "1.0.0.0")
            archives.check_edition(path, "standalone", "1.0.0.0", beta=True)
            with self.assertRaisesRegex(ValueError, "stale or modified"):
                archives.check_edition(path, "standalone", "1.0.0.1", beta=True)

    def test_wrong_payload_or_extra_files_block_release(self):
        import release_archives as archives

        def writer(out, version, compression, *, beta=False):
            with ZipFile(out, "w", compression=compression) as z:
                z.writestr("SurveyDesign-Standalone-test/version.dll", version.encode() + b"\0" + self.headings)
                z.writestr("SurveyDesign-Standalone-test/GUIDE.pdf", b"guide")
                z.writestr("SurveyDesign-Standalone-test/README.txt", b"readme")

        with tempfile.TemporaryDirectory() as tmp, patch.dict(archives.EDITIONS, {"standalone": writer}):
            path = Path(tmp) / "standalone.zip"
            writer(path, "1.0.0.0", 0)
            archives.check_edition(path, "standalone", "1.0.0.0")
            with self.assertRaisesRegex(ValueError, "stale or modified"):
                archives.check_edition(path, "standalone", "1.0.0.1")
            with ZipFile(path, "a") as z:
                z.writestr("version.dll", b"loose")
            with self.assertRaisesRegex(ValueError, "single versioned folder"):
                archives.check_edition(path, "standalone", "1.0.0.0")


class TestSuites(unittest.TestCase):
    def test_every_suite_runs_and_any_failure_blocks(self):
        def names(bad):
            calls = []

            def run(args, **kwargs):
                calls.append(" ".join(args[-2:]))
                return gate.subprocess.CompletedProcess(args, int(calls[-1].endswith(bad)), "FAILED: x", "")

            report = gate.Report()
            with patch.object(gate.subprocess, "run", side_effect=run), patch.object(gate.sys, "platform", "win32"):
                gate.check_tests(report)
            return calls, report.count("fail")

        calls, failures = names("nothing")
        self.assertEqual((len(calls), failures), (7, 0))
        self.assertTrue(calls[-1].endswith("run_tests.bat run"))
        for bad in ("-s tools/tests", "-s dev", "playtest_integration.bat", "migration_integration.bat", "memory_tests.bat", "run"):
            with self.subTest(bad=bad):
                self.assertEqual(names(bad)[1], 1)
        calls, failures = names("compile")
        self.assertEqual((len(calls), failures), (6, 1), "ran tests that did not compile")


class ReviewExceptions(unittest.TestCase):
    def test_waivers_are_local_and_need_reasons(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(gate, "SIGNOFF_DIR", Path(tmp)):
            groups = [("Reviews", [("img:a", "A"), ("review:b", "B"), ("review:c", "C")])]
            def generate(version):
                return gate.write_signoff(version, "25c710534b58", groups)

            path, done, total = generate("1.0.0")
            self.assertEqual((done, total), (0, 3))
            path.write_text("- [-] `img:a` A waived: deferred by owner\n"
                            "- [-] `review:b` B waived:   \n"
                            "- [x] `review:c` C\n"
                            "## Notes\n- [-] `review:b` B waived: example\n", encoding="utf-8")
            for _ in range(2):
                self.assertEqual(generate("1.0.0")[1:], (2, 3))
                self.assertIn("[-] `img:a` A waived: deferred by owner", path.read_text(encoding="utf-8"))
            self.assertFalse(gate.parse_signoff(path)[1].get("img:a"))
            self.assertEqual(generate("1.0.1")[1:], (0, 3))


if __name__ == "__main__":
    unittest.main()

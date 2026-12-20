"""Regression checks for version-specific sign-off exceptions."""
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


class PlayerReference(unittest.TestCase):
    def test_map_and_wrapped_keys_are_checked_in_both_key_tables(self):
        docs = {
            "mod/mod.toml": '[[setting]]\nname="select target"\ndefault="Mouse4"\n'
                            '[[setting]]\nname="raise stake"\ndefault="Numpad8"\n'
                            '[[setting]]\nname="bank angle deg"\ndefault="default"\n',
            "docs/KEYS.md": "| Mouse4 | `select target` | Select |\n| Num8 | `raise stake` | Raise |",
            "docs/GUIDE.md": "## Keys\n### Default shortcuts\n| Mouse4 | `select target` | Select |\n"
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
    def test_release_rejects_scripts_and_nested_archives(self):
        import release_archives as archives

        for edition in ("standalone", "complete", "plugin", "tools"):
            for name in ("Install.CMD", "Disable.bat", "Setup.ps1", "more.zip"):
                with self.subTest(edition=edition, name=name), self.assertRaisesRegex(ValueError, "file type"):
                    archives.check_contents(["folder/" + name], edition)

    def test_wrong_payload_or_extra_files_block_release(self):
        import release_archives as archives

        def writer(out, version, compression):
            with ZipFile(out, "w", compression=compression) as z:
                z.writestr("SurveyDesign-Standalone-test/version.dll", version.encode() + b"\0")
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

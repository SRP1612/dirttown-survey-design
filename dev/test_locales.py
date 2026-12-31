"""Run with python -I dev/test_locales.py from the checkout root."""
from pathlib import Path
import re
import sys
import tomllib
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "mod"))
import locales


class CatalogTests(unittest.TestCase):
    def test_german_instructions_match_the_controls(self):
        path = locales.SRC / "locales" / "de.toml"
        messages = tomllib.loads(path.read_text("utf-8"))
        menu = messages["UiMapPadsV"]["text"].removesuffix("  v")
        section = messages["UiMapBakeRoadwaySection"]["text"]
        self.assertIn(f"{menu} > {section}", messages["BakeTry"]["text"])
        for key, row in messages.items():
            if "in Bake" in row["source"]:
                with self.subTest(key=key):
                    self.assertIn(menu, row["text"])
        for key in ("QtyReportStale", "QtyReportRefresh", "QtySurveyStale"):
            self.assertIn(messages["QtyRefresh"]["text"], messages[key]["text"])

    def test_bake_hints_name_the_current_chinese_menu(self):
        path = Path(__file__).resolve().parents[1] / "mod/src/locales/zh-CN.toml"
        messages = tomllib.loads(path.read_text("utf-8"))
        menu = messages["UiMapPadsV"]["text"].removesuffix("  v")
        section = messages["UiMapBakeRoadwaySection"]["text"]
        for key, row in messages.items():
            if "in Bake" in row["source"]:
                with self.subTest(key=key):
                    self.assertIn(f"“{menu}”", row["text"])
        self.assertIn(f"{menu} > {section}", messages["BakeTry"]["text"])

    def test_caption_index_is_exact_unique_and_excludes_patterns(self):
        source = {"UiZoom": "Zoom", "UiAdd": "Add", "UiCount": "All files ({0})", "Other": "Add"}
        empty = {code: {} for code in locales.LOCALES[1:]}
        header, _ = locales.generate(source, empty)
        index = header.split("Message captions[] = {")[1].split("};")[0]
        self.assertEqual(index.split(), ["UiAdd,", "UiZoom,"])
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            locales.generate(dict(source, UiAgain="Add"), empty)

    def test_result_templates_match_the_display_parser(self):
        src = Path(__file__).resolve().parents[1] / "mod" / "src"
        catalog = tomllib.loads((src / "locales/en.toml").read_text("utf-8"))
        rules = (src / "result_text.h").read_text("utf-8")
        rules += (src / "mapview.h").read_text("utf-8")
        matches = re.findall(r'\{(Result\w+),"([^"]+)"\}', rules)
        expected = {k for k, v in catalog.items() if k.startswith("Result") and "{" in v}
        self.assertEqual(expected, {key for key, _ in matches})
        self.assertEqual(len(expected), len(matches))
        for key, fields in matches:
            with self.subTest(key=key):
                self.assertRegex(fields, "^[adfpsu]{1,6}$")
                slots = re.findall(r"\{(\d)\}", catalog[key])
                self.assertEqual(slots, [str(i) for i in range(len(fields))])
                self.assertNotIn("}{", catalog[key])

    def test_history_labels_cover_project_and_native_actions(self):
        src = Path(__file__).resolve().parents[1] / "mod" / "src"
        catalog = tomllib.loads((src / "locales/en.toml").read_text("utf-8"))
        history = (src / "history_text.h").read_text("utf-8")
        keys = re.findall(r"\bHistoryStep\w+", history)
        self.assertEqual(set(keys), {k for k in catalog if k.startswith("HistoryStep")})
        translated = {catalog[k] for k in keys}
        self.assertEqual(len(keys), len(translated))
        editor = (src / "independent_edit.h").read_text("utf-8")
        labels = editor.split("inline const char* EditLabel(")[1].split("struct Editor")[0]
        actions = set(re.findall(r'"([^"]+)"', labels)) - {"road", "insert"}
        self.assertTrue(actions)
        self.assertFalse(actions - translated)
        native = (src / "survey_design.cpp").read_text("utf-8")
        for line in native.splitlines():
            call = re.search(r'\b(?:ChangeRoadPath|ChangeLoop|PushUndo)\(|BendHistory history\(', line)
            if call:
                for name in re.findall(r'"([^"]+)"', line[call.end():].split(");")[0]):
                    if name != "Clear ":
                        self.assertIn(name, translated)
        for key, fields in re.findall(r'\{(History\w+),"([a-z]+)"\}', history):
            self.assertEqual(re.findall(r"\{(\d)\}", catalog[key]), [str(i) for i in range(len(fields))])

    def test_compound_notices_have_translated_reasons(self):
        src = Path(__file__).resolve().parents[1] / "mod" / "src"
        catalog = tomllib.loads((src / "locales/en.toml").read_text("utf-8"))
        captions = {text for key, text in catalog.items() if key.startswith("Ui") and "{" not in text}
        for filename, expression in (
            ("independent_edit.h", r'(?:fail\(|error = )"([^"]+)"'),
            ("roadpath.h", r'\*msg = "([^"]+)"'),
            ("road_tools.h", r'return "([^"]+)"'),
            ("ramp.h", r'\.why = "([^"]+)"'),
        ):
            with self.subTest(filename=filename):
                reasons = set(re.findall(expression, (src / filename).read_text("utf-8")))
                self.assertTrue(reasons)
                self.assertFalse(reasons - captions)

    def test_preserve_utf8_without_compiler_codepage(self):
        literal = locales.literal('填1"\\')
        self.assertEqual(literal, r'"\345\241\2531\042\134"')

    def test_missing_and_stale_use_english(self):
        source = {"SlipHere": "HERE", "SlipCut": "CUT"}
        header, pending = locales.generate(source, {
            "zh-CN": {"SlipHere": {"source": "There", "text": "那里"}},
            "de": {"SlipHere": {"source": "HERE", "text": "HIER"},
                   "SlipCut": {"source": "Dig", "text": "ABTRAG"}},
        })
        self.assertEqual(pending, ["zh-CN stale SlipHere", "zh-CN missing SlipCut", "de stale SlipCut"])
        self.assertIn('SlipHere{{"HERE", nullptr, "HIER"}}', header)
        self.assertIn('SlipCut{{"CUT", nullptr, nullptr}}', header)

    def test_numbered_values_can_move_but_cannot_disappear_or_repeat(self):
        source = "grade {0}% limit {1}%"
        def generate(text):
            return locales.generate({"Grade": source}, {
                "zh-CN": {"Grade": {"source": source, "text": "上限 {1}%，坡度 {0}%"}},
                "de": {"Grade": {"source": source, "text": text}},
            })
        self.assertFalse(generate("Grenze {1}%, Steigung {0}%")[1])
        for bad in ("{0}", "{0}{1}{1}", "{0}{2}", "{0}{1}{", "{0}{1}{name}", "{0}{10}"):
            with self.subTest(text=bad), self.assertRaises(ValueError):
                generate(bad)

    def test_reject_unknown_keys_and_hidden_ids(self):
        with self.assertRaises(ValueError):
            locales.generate({}, {"zh-CN": {"Typo": {}}})
        for text in ("", "New pad##pen2", "cut\0fill", "x\n"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                locales.literal(text)


if __name__ == "__main__":
    unittest.main()

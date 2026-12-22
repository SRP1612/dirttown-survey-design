"""Run with python -I dev/test_locales.py from the checkout root."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "mod"))
import locales


class CatalogTests(unittest.TestCase):
    def test_caption_index_is_exact_unique_and_excludes_patterns(self):
        source = {"UiZoom": "Zoom", "UiAdd": "Add", "UiCount": "All files ({0})", "Other": "Add"}
        header, _ = locales.generate(source, {"zh-CN": {}})
        index = header.split("Message captions[] = {")[1].split("};")[0]
        self.assertEqual(index.split(), ["UiAdd,", "UiZoom,"])
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            locales.generate(dict(source, UiAgain="Add"), {"zh-CN": {}})

    def test_preserve_utf8_without_compiler_codepage(self):
        literal = locales.literal('填1"\\')
        self.assertEqual(literal, r'"\345\241\2531\042\134"')

    def test_missing_and_stale_use_english(self):
        source = {"SlipHere": "HERE", "SlipCut": "CUT"}
        header, pending = locales.generate(source, {"zh-CN": {"SlipHere": {"source": "There", "text": "那里"}}})
        self.assertEqual(pending, ["zh-CN stale SlipHere", "zh-CN missing SlipCut"])
        self.assertIn('SlipHere{{"HERE", nullptr}}', header)
        self.assertIn('SlipCut{{"CUT", nullptr}}', header)

    def test_numbered_values_can_move_but_cannot_disappear_or_repeat(self):
        source = "grade {0}% limit {1}%"
        def generate(text):
            return locales.generate({"Grade": source}, {"zh-CN": {"Grade": {"source": source, "text": text}}})
        self.assertFalse(generate("上限 {1}%，坡度 {0}%")[1])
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

"""Check the review sheets with python -I dev/test_translation_review.py."""
from html.parser import HTMLParser
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import translation_review as review


class ReviewLinks(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids, self.links, self.rows = [], [], []

    def handle_starttag(self, tag, attrs):
        props = dict(attrs)
        if "id" in props:
            self.ids.append(props["id"])
            if tag == "tr":
                self.rows.append(props["id"])
        if tag == "a" and "href" in props:
            self.links.append(props["href"])


class ReviewTests(unittest.TestCase):
    def test_site_matches_current_catalogs(self):
        for code in ("zh-CN", "fr"):
            with self.subTest(code=code):
                self.assertEqual((review.DOCS / f"{code}-review.html").read_text(encoding="utf-8"), review.render(code),
                                 "Regenerate the review pages with python -I dev/translation_review.py")

    def test_every_phrase_has_one_link_and_all_targets_exist(self):
        english = tomllib.loads((review.CATALOGS / "en.toml").read_text("utf-8"))
        public = [key for key in english if not review.private(key)]
        for code, keys in (("zh-CN", list(english)), ("fr", public)):
            with self.subTest(code=code):
                page = ReviewLinks()
                page.feed(review.render(code))
                self.assertCountEqual(page.rows, keys)
                self.assertEqual(len(page.ids), len(set(page.ids)))
                self.assertLessEqual({target[1:] for target in page.links if target.startswith("#")}, set(page.ids))
                self.assertLessEqual({"#" + key for key in keys}, set(page.links))
                if code == "zh-CN":
                    self.assertIn("https://github.com/SRP1612/dirttown-survey-design/issues/51", page.links)
        home = ReviewLinks()
        home.feed((review.DOCS / "index.html").read_text("utf-8"))
        self.assertIn("zh-CN-review.html", home.links)

    def test_french_page_leaves_out_private_beta_messages(self):
        english = tomllib.loads((review.CATALOGS / "en.toml").read_text("utf-8"))
        self.assertLessEqual(review.PRIVATE, set(english))
        for prefix in review.PRIVATE_PREFIXES:
            self.assertTrue(any(key.startswith(prefix) for key in english), prefix)
        page = review.render("fr")
        for key in ("CrewAllowEdits", "CrewPrivate", "UiCrewAccepted",
                    "HistoryStepSharedEdit", "HistoryStepCopySharedElement"):
            self.assertIn(key, english)
            self.assertNotIn(f'id="{key}"', page)
        for wording in ("Ctrl+Shift+F9", "beta player", "shares S&amp;D points", "driver labels"):
            self.assertNotIn(wording, page)

    def test_french_page_marks_labels_that_may_not_fit(self):
        self.assertTrue(review.long_label("Nouvelle plateforme", "New pad"))
        self.assertFalse(review.long_label("route", "road"))
        self.assertIn("Trop long ? 19 caractères, 7 en anglais", review.render("fr"))

    def test_check_does_not_write_and_rejects_missing_or_stale_pages(self):
        with TemporaryDirectory() as folder, patch.object(sys, "argv", ["translation_review.py", "--check"]), \
                patch.object(review, "DOCS", Path(folder)), patch.object(review, "OFFLINE", Path(folder) / "offline"), \
                patch("builtins.print"):
            with self.assertRaises(SystemExit):
                review.main()
            self.assertEqual(list(Path(folder).iterdir()), [])
            for code in ("zh-CN", "fr"):
                (Path(folder) / f"{code}-review.html").write_text(review.render(code), encoding="utf-8", newline="\n")
            review.main()
            for code in ("zh-CN", "fr"):
                page = Path(folder) / f"{code}-review.html"
                page.write_text("outdated", encoding="utf-8")
                with self.assertRaises(SystemExit):
                    review.main()
                self.assertEqual(page.read_text("utf-8"), "outdated")
                page.write_text(review.render(code), encoding="utf-8", newline="\n")
            self.assertFalse((Path(folder) / "offline").exists())


if __name__ == "__main__":
    unittest.main()

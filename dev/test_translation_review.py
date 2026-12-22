"""Check the review sheet in memory with python -I dev/test_translation_review.py."""
from html.parser import HTMLParser
from pathlib import Path
import sys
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
        self.assertEqual(review.SITE.read_text(encoding="utf-8"), review.render(),
                         "Regenerate the review page with python -I dev/translation_review.py")

    def test_every_phrase_has_one_link_and_all_targets_exist(self):
        page = ReviewLinks()
        page.feed(review.render())
        english = tomllib.loads((review.CATALOGS / "en.toml").read_text("utf-8"))
        self.assertCountEqual(page.rows, list(english))
        self.assertEqual(len(page.ids), len(set(page.ids)))
        self.assertLessEqual({target[1:] for target in page.links if target.startswith("#")}, set(page.ids))
        self.assertLessEqual({"#" + key for key in english}, set(page.links))
        self.assertIn("https://github.com/SRP1612/dirttown-survey-design/issues/51", page.links)
        home = ReviewLinks()
        home.feed((review.SITE.parent / "index.html").read_text("utf-8"))
        self.assertIn(review.SITE.name, home.links)

    def test_check_compares_only_the_tracked_page_and_does_not_write(self):
        with patch.object(sys, "argv", ["translation_review.py", "--check"]), \
                patch.object(review, "SITE") as site, patch.object(review, "OUTPUT") as offline:
            site.is_file.return_value = False
            with self.assertRaises(SystemExit):
                review.main()
            site.is_file.return_value = True
            site.read_text.return_value = "outdated"
            with self.assertRaises(SystemExit):
                review.main()
            site.read_text.return_value = review.render()
            with patch("builtins.print"):
                review.main()
            site.write_text.assert_not_called()
            self.assertEqual(offline.mock_calls, [])


if __name__ == "__main__":
    unittest.main()

"""Regression checks for version-specific sign-off exceptions."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_gate as gate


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

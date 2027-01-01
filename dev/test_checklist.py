"""Offline regression checks. Run python -I dev/test_checklist.py."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from contextlib import redirect_stdout
from io import StringIO

sys.path.insert(0, str(Path(__file__).resolve().parent))
import action_bindings
import checklist as catalog


class BindingReferenceTests(unittest.TestCase):
    def test_generated_bindings_match_manifest_checklist_and_both_references(self):
        with redirect_stdout(StringIO()):
            action_bindings.main(write=False)


class CatalogTests(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        for folder in ("mod/src", "docs", "cases"):
            (self.root / folder).mkdir(parents=True)
        self.setting = self.root / "mod/mod.toml"
        self.setting.write_text('[[setting]]\nname = "show"\ndefault = "Ctrl+M"\n')
        self.header = self.root / "mod/src/mapview.h"
        self.header.write_text("struct MapEvent { enum Kind { None, // skipped, word\n Show }; };")
        self.wheel = self.root / "mod/src/radial.h"
        self.wheel.write_text('const char* labels[fpselect::sectorCount] = {"Show", ""};\n'
                              'const char* roadLabels[fpselect::sectorCount] = {"Road\\nwidth"};')
        (self.root / "docs/GUIDE.md").write_text("### Map\n")
        (self.root / "probe.cpp").touch()
        self.sample = '''[[case]]
id = "map.open"
title = "Open"
example = "Press the key."
expect = "Map opens."
ui = "Check title."
guide = "Map"
tests = ["probe.cpp"]
events = ["Show"]
settings = ["show"]
radial = ["Show", "Road width"]
'''
        self.folder = self.root / "cases"
        (self.folder / "map.toml").write_text(self.sample)
        self.cases = catalog.load_cases(self.folder)

    def validate(self):
        return catalog.validate(self.root, self.cases)

    def test_build_brief(self):
        batches = {"map": ("Solo", "Map", ["map.open"])}
        state = {"Behavior": ("pass", "run"), "UI": ("blocked", "run")}
        def brief(*ids):
            return catalog.build_brief(self.cases, batches, {"map.open": state}, ids, "plugin-b1")
        report = brief("map.open", "map.open")
        self.assertIn("1/1", report)
        self.assertIn("Solo | map", report)
        self.assertIn("UI (blocked): Check title.", report)
        self.assertNotIn("Map opens.", report)
        self.assertIn("probe.cpp", report)
        state["UI"] = ("pass", "run")
        self.assertIn("0/1", brief("map.open"))
        state["Behavior"] = ("fail", "run")
        self.assertIn("Behavior (fail)", brief("map.open"))
        with self.assertRaises(ValueError):
            brief("unknown")

    def test_real_inventory_and_generated_page(self):
        cases = catalog.load_cases(catalog.ROOT / "dev/checklist")
        details = catalog.validate(catalog.ROOT, cases)
        self.assertEqual(catalog.read(catalog.INDEX), catalog.render(cases, *details))

    def test_recording_groups_generate_targeted_sheets(self):
        folder = catalog.ROOT / "dev/checklist"
        cases = catalog.load_cases(folder)
        batches = catalog.load_batches(folder / "RUNS.md", cases)
        self.assertEqual(sum(len(row[2]) for row in batches.values()), len(cases))
        for key, (setup, title, names) in batches.items():
            with self.subTest(group=key):
                sheet = catalog.run_sheet(cases, names)
                self.assertEqual(sheet.count("## "), len(names))
                self.assertEqual(sheet.count("Candidate frame"), len(names))

    def test_plan_rejects_duplicate_missing_unknown_and_oversized_batches(self):
        plan = self.root / "RUNS.md"
        for ids in ("map.open map.open", "other.case", " ".join(["map.open"] * 11), ""):
            plan.write_text(f"| `map` | Offline | Sample | `{ids}` |")
            with self.assertRaises(ValueError):
                catalog.load_batches(plan, self.cases)
        plan.write_text("")
        with self.assertRaisesRegex(ValueError, "Missing from"):
            catalog.load_batches(plan, self.cases)

    def test_review_requires_evidence_and_current_case(self):
        blank = catalog.run_sheet(self.cases, [], "plugin-a")
        path = catalog.save_sheet(self.root, "00001-map", blank)
        def review():
            return catalog.reviewed_results(self.root, "plugin-a", self.cases)
        self.assertEqual(review(), {})
        for outcome in ("pass | pass | covered |", "ok | pass | covered | shot"):
            path.write_text(blank.replace("open | open | open |", outcome), encoding="utf-8")
            with self.assertRaises(ValueError):
                review()
        path.write_text(blank.replace("open | open | open |", "pass | pass | covered | #4"), encoding="utf-8")
        self.assertIn("map.open", review())
        with self.assertRaisesRegex(ValueError, "scope"):
            catalog.reviewed_results(self.root, "complete-a", self.cases)
        self.cases["map.open"]["expect"] = "A different expectation"
        self.assertEqual(review(), {})

    def test_next_skips_special_groups_and_keeps_partial_checks(self):
        groups = {"cab": ("Player", "Cab", ["machine"]),
                  "map": ("Solo", "Map", ["blocked", "first", "second", "failed"])}
        states = {"blocked": {"Behavior": ("blocked", "a")},
                  "first": {"Behavior": ("pass", "a"), "UI": ("pass", "a")},
                  "second": {"UI": ("pass", "a")}, "failed": {"UI": ("fail", "a")}}
        self.assertEqual(catalog.next_batch(groups, states), ("map", ["second"]))
        states["second"]["Behavior"] = ("pass", "b")
        self.assertEqual(catalog.next_batch(groups, states), (None, []))

    def test_tracked_run_and_guide_followup(self):
        folder = catalog.ROOT / "dev/checklist"
        cases = catalog.load_cases(folder)
        batches = catalog.load_batches(folder / "RUNS.md", cases)
        total = len(cases)
        # Use the full catalog and redirect only the private output.
        def cli(*args, build="b101", edition="complete"):
            stream = StringIO()
            argv = ["checklist.py", *args, "--build", build, "--edition", edition]
            with patch.object(sys, "argv", argv), patch.object(catalog, "PRIVATE", self.root), redirect_stdout(stream):
                self.assertEqual(catalog.main(), 0)
            return stream.getvalue().strip()

        first = Path(cli("--next", "--save", "first"))
        sheet = catalog.read(first)
        self.assertIn("## map.navigate", sheet)
        self.assertEqual(sheet.count("- Result |"), len(batches["map"][2]))
        result = "open | open | open |"
        first.write_text(sheet.replace(result, "pass | pass | image | clip 00:10"), encoding="utf-8")
        self.assertIn("## keys.rebind", cli("--next"))
        page = first.parent / "PROGRESS.md"
        self.assertIn(f"0/{total} complete", catalog.read(page))
        second = Path(cli("--sheet", "map.navigate", "--save", "guide"))
        second.write_text(catalog.read(second).replace(result, "open | open | updated | guide revision 2"),
                          encoding="utf-8")
        self.assertIn(f"1/{total} complete", cli("--progress"))
        self.assertIn("[x] `map.navigate`", catalog.read(page))
        self.assertIn(f"0/{total} complete", cli("--progress", build="b102"))
        self.assertIn(f"0/{total} complete", cli("--progress", edition="plugin"))
        third = Path(cli("--batch", "map", "--save", "recheck"))
        third.write_text(catalog.read(third).replace(result, "open | fail | open | #7", 1), encoding="utf-8")
        self.assertIn(f"0/{total} complete", cli("--progress"))
        self.assertIn("UI fail", catalog.read(page))
        self.assertIn("clip 00:10", catalog.read(first))

    def test_new_controls_and_renamed_event(self):
        self.header.write_text("struct MapEvent { enum Kind { None, Open }; };")
        with self.setting.open("a") as out:
            out.write('[[setting]]\nname = "focus"\ndefault = "F"\n')
        self.wheel.write_text(catalog.read(self.wheel).replace('"Show"', '"Show", "Focus"'))
        with self.assertRaises(ValueError) as error:
            self.validate()
        for text in ("Unmapped events — Open", "map.open unknown events — Show",
                     "Unmapped settings — focus", "Unmapped radial — Focus"):
            self.assertIn(text, str(error.exception))

    def test_new_header_syntax_fails_closed(self):
        self.header.write_text("struct MapEvent { enum Kind { None, Show = 3 }; };")
        with self.assertRaisesRegex(ValueError, "MapEvent"):
            self.validate()

    def test_default_change_invalidates_index(self):
        before = catalog.render(self.cases, *self.validate())
        self.setting.write_text(catalog.read(self.setting).replace("Ctrl+M", "Ctrl+P"))
        self.assertNotEqual(before, catalog.render(self.cases, *self.validate()))

    def test_broken_guide_and_test_links(self):
        (self.root / "docs/GUIDE.md").write_text("### Renamed\n")
        (self.root / "probe.cpp").unlink()
        with self.assertRaises(ValueError) as error:
            self.validate()
        self.assertIn("missing guide heading", str(error.exception))
        self.assertIn("missing test", str(error.exception))
        self.assertEqual(catalog.guide_anchor("S&D Contour Tracking (`Ctrl+T`)"),
                         "sd-contour-tracking-ctrlt")

    def test_duplicate_id_and_missing_ui(self):
        extra = self.folder / "second.toml"
        extra.write_text(self.sample)
        with self.assertRaisesRegex(ValueError, "duplicate"):
            catalog.load_cases(self.folder)
        extra.write_text(self.sample.replace("map.open", "map.close").replace("Check title.", ""))
        with self.assertRaisesRegex(ValueError, "needs ui"):
            catalog.load_cases(self.folder)

    def test_targeted_sheet_preserves_previous_run(self):
        cases = dict(self.cases, another=self.cases["map.open"])
        sheet = catalog.run_sheet(cases, ["map.open"])
        self.assertNotIn("another", sheet)
        self.assertEqual(sheet.count("- [ ]"), 3)
        self.assertIn("F8 sequence / ZIP", sheet)
        self.assertIn("clip and offset", sheet)
        self.assertIn("retest on new build", sheet)
        self.assertIn("Guide review — Map", sheet)
        self.assertIn("crop · alt text", sheet)
        path = catalog.save_sheet(self.root, "test-1", sheet)
        self.assertEqual(catalog.read(path), sheet)
        with self.assertRaises(FileExistsError):
            catalog.save_sheet(self.root, "test-1", "replacement")
        self.assertEqual(catalog.read(path), sheet)
        with self.assertRaises(ValueError):
            catalog.save_sheet(self.root, "../bad", sheet)
        with self.assertRaises(ValueError):
            catalog.run_sheet(cases, ["missing"])


if __name__ == "__main__":
    unittest.main()

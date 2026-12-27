"""Run with python -I dev/test_evidence.py. Fixtures are entirely temporary."""
import contextlib
from datetime import datetime
from io import StringIO
import json
from pathlib import Path
import sys
import tempfile
import unittest
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import evidence as ev
import debug_timeline as timeline


def record(seq, event, **fields):
    return dict(schema=1, session="sample", seq=seq, event=event, game_build="abc",
                timestamp=f"2026-12-14T22:14:{seq:02}.150", **fields)


class ReviewTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.out = self.root / "report"
        self.journal = self.root / "sample.jsonl"
        self.ramp = record(1, "ramp", marked=True, count=3, verified=True, max_error_m=.007)
        self.undo = record(2, "undo", source="ramp", back=3, gone=0, kept=0, verified=True)

    def archive(self, second):
        path = self.root / f"mark_74343324-20261214-2214{second:02}_t123.zip"
        with ZipFile(path, "w") as z:
            z.writestr("log.txt", "run log: run.20261214-220919.40988.log\nDirt Town 0.2.0 (abc)\n"
                                   "save: loaded <script>bad()</script>")
            z.writestr("state.txt", "[world]\nsite data/sites/valley/valley.toml\n")
            z.writestr("frames.txt", "at_s\twall_ms\r\r\n1\t10\r\r\n2\t30\r\r\n3\tnan\r\r\n")
        return path

    def run_cli(self, *options):
        args = ["--no-shots", "--evidence", str(self.root), "--dumps", str(self.root), "--out", str(self.out)]
        with contextlib.redirect_stdout(StringIO()) as log:
            ev.main(args + list(options))
        return log.getvalue()

    def test_debug_journal_only(self):
        self.archive(1)
        rows = [record(1, "debug_bookmark", reason="<test>", history=[{"lift_error_m": .125}]),
                record(2, "debug_alert", reason="off plane"), record(3, "debug_limit")]
        self.journal.write_text("".join(json.dumps(r) + "\n" for r in rows))
        log = self.run_cli("--journal-only", "--videos", str(self.root))
        self.assertIn("0 dumps", log)
        page = (self.out / "index.html").read_text("utf-8")
        for text in ["Recorder timeline", "Bookmarks and alerts", "lift_error_m", "off plane",
                     "No matching complete", "&lt;test&gt;", "Debug storage limit reached"]:
            self.assertIn(text, page)
        self.assertNotIn("<test>", page)

    def test_debug_observations_and_manual_capture(self):
        self.journal.write_text(json.dumps(record(1, "capture")))
        self.assertIn("0 warnings", self.run_cli("--journal-only", "--videos", str(self.root)))
        rows = [self.ramp, record(2, "debug_sample"), record(3, "debug_bookmark"), dict(self.undo, seq=4)]
        self.assertEqual(ev.assess(rows)["RR4"].status, "pass")
        rows[2] = record(3, "debug_project_commit")
        self.assertNotIn("RR4", ev.assess(rows))

    def test_loader_observations(self):
        sample = record(2, "debug_loader", lift_input=-0.5, tilt_input=0, lift_deg=-12,
                        tilt_deg=3, native_hold=False, hold_engaged=False, edge_y_m=31.2)
        rows = [self.ramp, sample, dict(self.undo, seq=3)]
        self.assertEqual(ev.assess(rows)["RR4"].status, "pass")
        self.assertEqual(ev.assess([sample]), {})
        self.journal.write_text("".join(json.dumps(r) + "\n" for r in rows))
        self.run_cli("--journal-only", "--videos", str(self.root))
        page = (self.out / "index.html").read_text("utf-8")
        self.assertIn("Lift input -0.5", page)
        self.assertIn("tilt input 0", page)
        self.assertIn("edge 31.2 m", page)
        self.assertIn("Lift input ?", timeline.label({"event": "debug_loader"}))

    def test_bandicam_boundaries(self):
        def atom(tag, data):
            return (len(data) + 8).to_bytes(4, "big") + tag + data

        for version, name in enumerate(("dirttown 2026-12-14 22-14-00-150.mp4",
                                        "bandicam 2026-12-14 22-14-02-150.mp4")):
            width = 4 if not version else 8
            header = bytes([version]) + bytes(3 + 2 * width) + (1000).to_bytes(4, "big") + (2000).to_bytes(width, "big")
            (self.root / name).write_bytes(atom(b"mdat", bytes(99)) + atom(b"moov", atom(b"mvhd", header)))
        (self.root / "dirttown 2026-12-14 22-14-01-150.mp4").write_bytes(b"unfinished")
        start = datetime.fromisoformat("2026-12-14T22:14:00.150")
        end = datetime.fromisoformat("2026-12-14T22:14:04.150")
        clips = list(timeline.clips(self.root, start, end))
        self.assertEqual(len(clips), 2)
        self.assertIn("dirttown", timeline.video_links(start, clips))
        links = timeline.video_links(datetime.fromisoformat("2026-12-14T22:14:02.150"), clips)
        self.assertIn("bandicam", links)
        self.assertNotIn("dirttown", links)
        self.assertEqual(timeline.video_links(end, clips), "")
        self.journal.write_text(json.dumps(record(1, "debug_bookmark", unix_ms=20000, history=[
            {"sample_ms": 19750, "edge": {"centre_error_m": .125}, "machine": "<blade>"}])))
        self.run_cli("--journal-only", "--videos", str(self.root), "--video-shift", "0.5")
        report = (self.out / "index.html").read_text("utf-8")
        self.assertIn("#t=0.500", report)
        self.assertIn("#t=0.250", report)
        self.assertIn("&lt;blade&gt;", report)
        self.assertIn("<td>0.125</td>", report)

    def test_checklist_wave_ids(self):
        rows = "- [ ] LP-1 Close loop.\n  Check seam.\n- [ ] W4-04b. Click.\n- [x] SP-1. Done."
        self.assertEqual(ev.checklist(rows), {"LP-1": "Close loop. Check seam.", "W4-04b": "Click."})

    def test_reversed_profile(self):
        points = [dict(id=i, x=i, z=0, before_m=i*i, after_m=2*i) for i in (1, 2, 3)]
        self.ramp.update(area=1, complete=True, profile=points, **{"from": 1, "to": 3})
        reverse = {**self.ramp, "seq": 3, "from": 3, "to": 1}
        rows = [self.ramp, self.undo, reverse]
        self.assertEqual(ev.assess(rows)["RR5"].status, "pass")
        reverse["area"] = 0
        self.assertNotIn("RR5", ev.assess(rows))

    def test_undo_follows_replant(self):
        rows = [record(1, "height", area=3, id=1, before_m=3, after_m=4),
                record(2, "delete", area=3, id=1), record(3, "replant", area=3, old_id=1, id=5),
                record(4, "undo", area=3, id=1, back=1, kept=0, gone=0),
                record(5, "undo", area=3, id=5, back=1, kept=0, gone=0, verified=True, restored_m=3)]
        self.assertEqual(ev.assess(rows)["U5"].status, "pass")
        rows[-1]["id"] = 6
        self.assertNotIn("U5", ev.assess(rows))

    def test_legacy_session(self):
        self.archive(1)
        self.archive(3)
        self.assertIn("2 dumps 0 entries", self.run_cli("--list"))
        self.assertFalse(self.out.exists())
        self.assertIn("2 dumps | 0 warnings", self.run_cli())
        html = (self.out / "index.html").read_text("utf-8")
        self.assertIn("valley", html)
        self.assertIn("&lt;script&gt;", html)
        self.assertNotIn("<script>bad", html)
        self.assertIn("Legacy session", html)

    def test_frames(self):
        stats = ev.read_dump(self.archive(3)).perf
        self.assertEqual(stats["frames"], 2)
        self.assertEqual(stats["fps"], 50)
        self.assertAlmostEqual(stats["low_1_fps"], 1000 / 30)
        self.assertEqual(ev.frame_stats("bad header"), {})

    def test_repeatable_review_and_deduplication(self):
        self.archive(3)
        snap = record(3, "capture", settings={"pad max edge m": 0, "blades follow curves": False})
        self.journal.write_text("\n".join(map(json.dumps, (self.ramp, self.undo, snap))), "utf-8")
        (self.root / "sample_3_survey.json").write_text(json.dumps(dict(snap, recent_actions=[self.ramp])), "utf-8")
        sources = {p: p.read_bytes() for p in [*self.root.iterdir(), ev.TESTS, ev.HERE / "SCREENSHOTS.md"]}
        self.assertIn("sample | 1 dumps | 0 warnings", self.run_cli())
        html = (self.out / "index.html").read_text("utf-8")
        self.assertIn("Snapshot #3", html)
        self.assertEqual(html.count('id="event-3"'), 1)
        self.assertIn("Pad trimming disabled", html)
        if "RR4" in ev.checklist(ev.TESTS.read_text("utf-8")):  # proposals list open boxes only (RR4 ticked 2026-12-14)
            self.assertIn("RR4.", (self.out / "proposals.md").read_text("utf-8"))
        self.assertEqual(ev.assess([self.ramp, self.undo])["RR4"].status, "pass")
        self.run_cli()
        self.assertEqual(html, (self.out / "index.html").read_text("utf-8"))
        for path, content in sources.items():
            self.assertEqual(content, path.read_bytes())

    def test_uncertain_pairings(self):
        dumps = [ev.read_dump(self.archive(n)) for n in (1, 2)]
        for count, captures in ((2, [1]), (1, [1, 2])):
            self.journal.write_text("\n".join(json.dumps(record(n, "capture")) for n in captures), "utf-8")
            warnings = []
            ev.pair(dumps[:count], ev.load_records(self.root, warnings), warnings)
            self.assertTrue(warnings)
            self.assertFalse(any(d.snapshot for d in dumps))

    def test_missing_and_corrupt_input(self):
        self.journal.write_text(json.dumps(record(1, "capture")) + "\n{", "utf-8")
        (self.root / "broken.zip").write_bytes(b"partial")
        self.assertIn("3 warnings", self.run_cli())
        self.assertNotIn("[x]", (self.out / "proposals.md").read_text("utf-8"))

    def test_undo_needs_complete_pair(self):
        self.assertEqual(ev.assess([self.ramp, self.undo])["RR4"].status, "pass")
        for other in ({"seq": 3}, {"dropped": 2}, {"kept": 1}, {"verified": None}, {"back": 2}):
            self.assertEqual(ev.assess([self.ramp, dict(self.undo, **other)])["RR4"].status, "needs review")
        self.assertEqual(ev.assess([self.ramp, dict(self.undo, verified=False)])["RR4"].status, "fail")
        self.assertNotIn("RR4", ev.assess([self.ramp, record(2, "save"), dict(self.undo, seq=3)]))
        self.assertNotIn("RR4", ev.assess([self.undo]))
        self.assertNotIn("RR4", ev.assess([dict(self.ramp, marked=False), self.undo]))

    def test_guide_and_prerequisites(self):
        for status in ("observed", "skipped", "next"):
            findings = ev.assess([record(1, "guide", status=status, test_id="RR4")])
            self.assertEqual(findings["RR4"].status, "needs review")
        findings = ev.assess([record(1, "capture", settings={"pad max edge m": 0, "blades follow curves": "off"})])
        self.assertEqual(findings["PM2"].status, "blocked")
        self.assertEqual(findings["S9"].status, "blocked")

    def test_legacy_ocr_is_only_a_candidate(self):
        dump = ev.read_dump(self.archive(1))
        dump.ocr = "ramp from ramp to clear survey map contours every"
        self.assertEqual(ev.visual_checks([dump]), {"RR1": [0], "LB2": [0]})
        self.out.mkdir()
        counts = ev.render(self.out, dump.run, [dump], {}, [], "")
        self.assertEqual(counts["needs review"], 2)
        self.assertEqual(counts["pass"], 0)

    def test_layers_and_multiple_banks(self):
        snapshot = record(1, "capture", settings={"road width m": 8}, map_open=True,
                          layers={"contours": True, "proposed": False, "tint": True},
                          sticks=[{"effective_radius": 15, "effective_bank": x} for x in (3, 5)])
        status = ev.assess([snapshot])
        self.assertEqual(status["LB2"].status, "blocked")
        for key in ("S6", "S18", "PC1", "PC3"):
            self.assertEqual(status[key].status, "needs review")
        self.assertNotIn("PC2", status)

    def test_duplicate_conflicting_action_cannot_pass(self):
        conflict = dict(self.undo, back=0)
        self.journal.write_text("\n".join(map(json.dumps, (self.ramp, self.undo, conflict))), "utf-8")
        warnings = []
        groups = ev.load_records(self.root, warnings)
        self.assertTrue(warnings)
        self.assertEqual(ev.assess(groups["sample"])["RR4"].status, "needs review")

    def test_perf_matching_and_overhead(self):
        def sample(t, commit, fps, recording=True):
            return dict(event="perf", _time=datetime(2026, 12, 14, 22, 0, t), commit=commit,
                        site="valley", save="1", scene="map", game_build="abc", recording=recording,
                        frames=1000, fps=fps, draw_ms=200 / fps)
        old, new = sample(1, "a", 100), sample(3, "b", 70)
        result = ev.comparisons({"old": [old], "new": [new], "off": [sample(2, "b", 95, False)]}, "new")
        self.assertEqual(len(result), 2)
        self.assertTrue(all(flag for *_, flag in result[0][2]))
        self.assertFalse(any(flag for *_, flag in result[1][2]))
        history = ev.comparisons({"old": [old], "mid": [new], "latest": [sample(4, "c", 71)]}, "latest")
        self.assertTrue(all(flag == "b" for *_, flag in history[1][2]))
        reverse = ev.comparisons({"old": [old], "off": [sample(2, "a", 105, False)]}, "off")
        self.assertEqual(reverse[0][2][0], ("fps", 105, 100, ""))
        for changed in ({"save": "2"}, {"site": "hill"}, {"scene": "world"}, {"game_build": "xyz"},
                        {"recording": False}, {"frames": 20}, {"commit": "unknown"}):
            self.assertEqual(ev.comparisons({"old": [old], "new": [dict(new, **changed)]}, "new"), [])

    def test_hitch_spikes(self):
        def hitch(seq, frame, mod, **layers):
            return record(seq, "hitch", scene="map/3", frame_ms=frame, mod_ms=mod, game_ms=frame - mod,
                          threshold_ms=100, layers=dict(dict(ground_ms=0, design_ms=0, contours_ms=0, tint_ms=0), **layers),
                          hooks=dict(update_ms=1, draw_ms=mod - 1, map_ms=mod - 1, world_ms=0, first_person_ms=0,
                                     multiplayer_ms=0, io_ms=0, capture_ms=0), n=seq, suppressed=0)
        rows = [self.ramp, hitch(2, 300, 250, tint_ms=200), hitch(3, 400, 10), hitch(4, 200, 60, contours_ms=20),
                record(5, "hitch", frame_ms="bad"), self.undo]
        rows[-1] = dict(self.undo, seq=6)
        spikes = ev.hitches(rows)
        self.assertEqual([h["share"] for h in spikes], [250 / 300, 10 / 400, 60 / 200])
        self.assertEqual((spikes[0]["top"], spikes[0]["top_ms"]), ("tint_ms", 200))
        self.assertEqual(spikes[1]["top"], "map_other_ms")
        self.assertEqual(spikes[2]["parts"]["map_other_ms"], 39)
        # A spike between a ramp and its undo must not break the RR4 pairing.
        self.assertEqual(ev.assess(rows)["RR4"].status, "pass")
        with self.journal.open("w", encoding="utf-8") as f:
            for r in rows:
                f.write(json.dumps(r) + "\n")
        out = self.run_cli()
        self.assertIn("3 spike frames logged (S&D share >=50% on 1, 10% to <50% on 1, <10% on 1)", out)
        page = (self.out / "index.html").read_text("utf-8")
        self.assertIn("Spike frames (over 100 ms)", page)
        self.assertIn("tint_ms 200.0", page)
        self.assertIn("83.3%", page)
        self.assertIn("<th>S&amp;D share</th>", page)
        self.assertNotIn("<th>Blame</th>", page)
        self.assertNotIn("Recording limit reached", page)

    def test_hitch_names_the_part_of_the_update(self):
        hooks = dict(update_ms=130, draw_ms=2, io_ms=0, controllers_ms=125, startup_ms=1)
        old = {k: v for k, v in hooks.items() if k not in ("controllers_ms", "startup_ms")}
        rows = [record(n, "hitch", scene="world", frame_ms=200, mod_ms=132, hooks=h) for n, h in ((1, hooks), (2, old))]
        new, before = ev.hitches(rows)
        self.assertEqual((new["top"], new["top_ms"], new["parts"]["update_ms"]), ("controllers_ms", 125, 4))
        self.assertEqual((before["top"], before["top_ms"]), ("update_ms", 130))

    def test_depth_times_are_separate_from_frame_thread_share(self):
        depth = dict(depth_prepare_ms=.125, depth_upload_ms=115, depth_draw_ms=.25)
        window = dict(depth, depth_prepare_max_ms=1, depth_upload_max_ms=120, depth_draw_max_ms=.5)
        rows = [record(1, "perf", frames=250, **window),
                record(2, "hitch", frame_ms=150, mod_ms=3, hooks=dict(update_ms=1, **depth)),
                record(3, "hitch", frame_ms=150, mod_ms=3, hooks=dict(update_ms=1))]
        new, old = ev.hitches(rows)
        self.assertEqual(new["share"], old["share"])
        self.assertEqual(new["top"], "depth_upload_ms")
        self.assertEqual(old["top"], "update_ms")
        self.assertNotIn("depth_upload_ms", old["parts"])
        self.assertEqual(ev.summarize(rows[:1]), window)
        self.journal.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
        self.run_cli()
        page = (self.out / "index.html").read_text("utf-8")
        self.assertIn("depth_upload_ms 115.0", page)
        self.assertIn("depth_prepare_ms 0.125", page)
        self.assertIn("depth_draw_ms 0.25", page)
        self.assertIn("depth_upload_max_ms 120", page)
        self.assertIn("2.0%", page)

    def test_hitch_limit_and_legacy_scene(self):
        rows = [record(1, "hitch", scene="", frame_ms=200, mod_ms=20),
                record(2, "hitch", scene="world", frame_ms=200, mod_ms=100),
                record(3, "hitch_limit", limit=2)]
        spikes = ev.hitches(rows)
        self.assertEqual(spikes[0]["scene"], "unknown")
        self.assertIn(">=50% on 1, 10% to <50% on 1, <10% on 0", ev.spike_summary(rows, spikes))
        self.journal.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
        self.assertIn("Recording limit reached", self.run_cli())
        self.assertIn("Later spikes omitted", (self.out / "index.html").read_text("utf-8"))


if __name__ == "__main__":
    unittest.main()

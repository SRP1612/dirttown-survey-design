"""Run with python -I dev/test_playtest.py. No live input."""
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import time
import tomllib
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest as pt


class Playtest(unittest.TestCase):
    def test_autodump_recording_shortcuts(self):
        manifest = Path(__file__).resolve().parents[1] / "mod" / "mod.toml"
        defaults = {s["name"]: s["default"] for s in tomllib.loads(manifest.read_text("utf8"))["setting"]}
        self.assertEqual(defaults["zero stake road"], "Ctrl+F1")
        self.assertEqual(defaults["cycle limiter"], "Alt+F5")
        self.assertEqual(pt.SHORTCUTS["limiter-cycle"],
                         ("cycle limiter", defaults["cycle limiter"], 0x74, False, False, True, "seat"))
        for name, value in defaults.items():
            self.assertFalse({"F7", "Ctrl+F7", "Alt+F7"}.intersection(str(value).split(" or ")), name)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.session = "123_456"
        self.rows = [dict(schema=1, session=self.session, seq=i, event=event,
                          timestamp=f"2026-12-16T10:00:0{i}", unix_ms=int(time.time()*1000)-8000,
                          live=True, map_open=True, edit=False, open=True, bindings={"show map":"Ctrl+M"})
                     for i, event in enumerate(("map", "capture"), 1)]
        for obj, name, value in [(pt.ev, "EVIDENCE", self.root), (pt, "OUT", self.root),
                                 (pt, "archives", lambda: set(self.root.glob("*.zip")))]:
            mock = patch.object(obj, name, value)
            mock.start()
            self.addCleanup(mock.stop)
        self.write_records()
        self.archive("one")

    def write_records(self):
        (self.root / "123_456.jsonl").write_text("".join(json.dumps(r)+"\n" for r in self.rows))

    def archive(self, name):
        with ZipFile(self.root / (name + "_20261216-100002.zip"), "w") as z:
            z.writestr("shot_ui.jpg", b"\xff\xd8test\xff\xd9")

    def test_bundle(self):
        with contextlib.redirect_stdout(io.StringIO()):
            pt.bundle(self.session, 2, "map", 0, pt.archives())
        folder = self.root / self.session / "2"
        self.assertTrue(json.loads((folder / "map.json").read_text())["map_event_matches"])
        self.assertTrue((folder / "shot_ui.jpg").exists())

    def test_old_ambiguous_and_missing(self):
        with self.assertRaises(ValueError):
            pt.bundle(self.session, 2, fresh=set())
        self.archive("two")
        with self.assertRaises(ValueError):
            pt.bundle(self.session, 2)
        with self.assertRaises(ValueError):
            pt.bundle(self.session, 3)

    def test_no_map_event(self):
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaisesRegex(ValueError, "Inconclusive"):
            pt.bundle(self.session, 2, "map", 1)

    def test_scene(self):
        pt.validate_scene(self.rows, "click", 2)
        pt.validate_scene(self.rows, "map", 2)
        for change in (dict(edit=True), dict(map_open=False), dict(live=False), dict(unix_ms=0)):
            with self.assertRaises(ValueError):
                pt.validate_scene([dict(self.rows[-1], **change)], "click", 2)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows, "map", 1)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows, "world", 2)
        with self.assertRaises(ValueError):
            pt.validate_scene(self.rows + [dict(seq=3, event="save")], "map", 2)

    def test_road_pen_is_separate_from_edit_and_view(self):
        road = dict(self.rows[-1], draw_tool=1, draft_points=0, solo=True, save_solo=True,
                    machine_detected=False, restore_pending=False)
        self.assertEqual(pt.POINTER["road-click"], 4)
        for count in (0, 1, 2, 3):
            pt.validate_scene([dict(road, draft_points=count)], "road-click", 2)
        for action in ("click", "edit-click", "ctrl-click", "shift-click", "box"):
            with self.subTest(action=action), self.assertRaises(ValueError):
                pt.validate_scene([road], action, 2)
        for change in (dict(draw_tool=0), dict(draw_tool=2), dict(draw_tool=True), dict(draw_tool=None),
                       dict(draft_points=-1), dict(draft_points=None), dict(edit=True), dict(map_open=False),
                       dict(solo=False), dict(save_solo=False), dict(machine_detected=True),
                       dict(restore_pending=True), dict(unix_ms=0)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                pt.validate_scene([dict(road, **change)], "road-click", 2)
        with self.assertRaises(ValueError):
            pt.validate_scene([road, dict(seq=3, event="debug_input")], "road-click", 2)
        pt.validate_scene([dict(road, draw_tool=0, edit=True)], "edit-click", 2)

    def test_road_pen_accepts_solo_project_but_not_ambiguous_sources(self):
        project = dict(self.rows[-1], live=False, independent=True, site="flat", draw_tool=1,
                       draft_points=3, solo=True, save_solo=True, machine_detected=False,
                       restore_pending=False)
        pt.validate_scene([project], "road-click", 2)
        for change in (dict(live=True), dict(independent=False), dict(site="")):
            with self.subTest(change=change), self.assertRaises(ValueError):
                pt.validate_scene([dict(project, **change)], "road-click", 2)

    def test_only_periodic_debug_samples_leave_source_valid(self):
        pt.validate_scene(self.rows + [dict(seq=3, event="debug_sample")], "map", 2)
        for kind in ("debug_state", "debug_click", "debug_input", "debug_request", "debug_bookmark"):
            with self.subTest(kind=kind), self.assertRaises(ValueError):
                pt.validate_scene(self.rows + [dict(seq=3, event=kind)], "map", 2)

    def mock_controller(self):
        dll = self.enterContext(patch.object(pt.ct, "windll", create=True))
        self.enterContext(patch.object(pt, "check_process"))
        self.enterContext(patch.object(pt, "foreground"))
        self.enterContext(patch.object(pt.time, "sleep"))
        return dll.user32.keybd_event

    def test_debug_capture_pairs_bookmark_and_dump(self):
        send = self.mock_controller()
        self.rows[0].update(event="debug_start", bookmark="Alt+End")
        self.rows.insert(1, dict(self.rows[0], seq=2, event="debug_bookmark"))
        self.rows[-1]["seq"] = 3
        self.write_records()
        initial = {self.session: self.rows[:1]}, self.rows[:1]
        complete = pt.records(self.session)
        fresh = pt.archives()
        with patch.object(pt, "records", side_effect=[initial, complete, complete]), \
                patch.object(pt, "archives", side_effect=[set(), fresh, fresh, fresh]), \
                contextlib.redirect_stdout(io.StringIO()):
            pt.live(self.session, "capture", [], None)
        self.assertEqual([(c.args[0], c.args[2]) for c in send.call_args_list],
                         [(18, 0), (0x23, 1), (0x23, 3), (18, 2)])
        result = json.loads((self.root / self.session / "3/capture.json").read_text())
        self.assertEqual((result["bookmark_seq"], result["seq"]), (2, 3))

    def test_bad_debug_setup_stops_before_action(self):
        send = self.mock_controller()
        for kind, binding in (("map", None), ("debug_start", "End"), ("debug_limit", "Alt+End")):
            self.rows[0].update(event=kind, bookmark=binding)
            if kind == "debug_limit":
                self.rows[0].update(event="debug_start")
                self.rows.insert(1, dict(self.rows[0], seq=2, event=kind))
                self.rows[-1]["seq"] = 3
            self.write_records()
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "Alt[+]End|budget"):
                pt.live(self.session, "map", [], self.rows[-1]["seq"])
        send.assert_not_called()

    def test_arrow_taps_are_not_keypad_input(self):
        send = self.mock_controller()
        for vk in range(0x25, 0x29):
            pt.tap(456, vk)
            self.assertEqual([(c.args[0], c.args[2]) for c in send.call_args_list[-2:]],
                             [(vk, 1), (vk, 3)])

    def test_bookmark_releases_alt_on_interruption(self):
        send = self.mock_controller()
        pt.time.sleep.side_effect = RuntimeError("interrupted")
        with self.assertRaises(RuntimeError):
            pt.tap(456, 0x23, alt=True)
        self.assertEqual([(c.args[0], c.args[2]) for c in send.call_args_list[-2:]],
                         [(0x23, 3), (18, 2)])

    def test_unmarked_dump_never_triggers_a_second_keypress(self):
        send = self.mock_controller()
        self.rows[0].update(event="debug_start", bookmark="Alt+End")
        initial = {self.session: self.rows[:1]}, self.rows[:1]
        with patch.object(pt, "records", side_effect=[initial, (None, self.rows)]), \
                patch.object(pt, "archives", side_effect=[set(), pt.archives()]), \
                self.assertRaisesRegex(ValueError, "debug bookmark"):
            pt.live(self.session, "capture", [], None)
        self.assertEqual([c.args[0] for c in send.call_args_list], [18, 0x23, 0x23, 18])

    def test_edit_click_requires_edit(self):
        for action in ("click", "right-click", "hover", "shift-click"):
            with self.subTest(action=action):
                for edit in (True, False):
                    self.rows[-1]["edit"] = edit
                    pt.validate_scene(self.rows, ("edit-" if edit else "") + action, 2)
                    with self.assertRaises(ValueError):
                        pt.validate_scene(self.rows, ("" if edit else "edit-") + action, 2)

    def test_source_comparison_needs_the_same_save_and_opposite_source(self):
        self.rows[0].update(event="capture", timestamp="2026-12-16T09:59:50",
                            independent=False, site="hill", save="slot")
        self.rows[1].update(live=False, independent=True, site="hill", save="slot")
        self.write_records()
        with contextlib.redirect_stdout(io.StringIO()):
            pt.bundle(self.session, 2, "source", 1)
            for change in (dict(independent=False, live=True), dict(site="other"), dict(save="other")):
                self.rows[1] = dict(self.rows[1], live=False, independent=True, site="hill", save="slot")
                self.rows[1].update(**change)
                self.write_records()
                with self.subTest(change=change), self.assertRaisesRegex(ValueError, "Inconclusive"):
                    pt.bundle(self.session, 2, "source", 1)

    def test_on_foot_and_detail_guards(self):
        row = dict(self.rows[-1], solo=True, machine_detected=False, independent=False, map_open=False,
                   grade_sticks_equipped=False, tracking=dict(enabled=False, following=False, native_hold=False),
                   bindings={"volumes":"Ctrl+B", "follow curves":"Ctrl+T"}, volumes_on=True)
        for action in ("tracking-request", "volume-details"):
            pt.validate_scene([row], action, 2)
            for change in (dict(solo=False), dict(machine_detected=True), dict(bindings={})):
                with self.subTest(action=action, change=change), self.assertRaises(ValueError):
                    pt.validate_scene([dict(row, **change)], action, 2)
        with self.assertRaises(ValueError):
            pt.validate_scene([dict(row, volumes_on=False)], "volume-details", 2)
        for key in ("solo", "machine_detected"):
            with self.assertRaises(ValueError):
                pt.validate_scene([{k:v for k,v in row.items() if k != key}], "tracking-request", 2)

    def test_independent_design_and_source_guard(self):
        row = dict(self.rows[-1], live=False, independent=True, site="hill", map_open=False,
                   grade_sticks_equipped=False, tracking=dict(enabled=False, following=False, native_hold=False),
                   bindings={"independent design": "Ctrl+F6", "show keys": "Ctrl+End", "show map": "Ctrl+M",
                             "show in world": "Ctrl+F3", "show hud": "Ctrl+Home"})
        for action, vk in (("source", 0x75), ("map", ord("M")), ("keys", 0x23), ("world", 0x72), ("slip", 0x24)):
            self.assertEqual(pt.shortcut_vk(action), vk)
            pt.validate_scene([row], action, 2)
        pt.validate_scene([dict(row, independent=False, live=True)], "source", 2)
        pt.validate_scene([dict(row, map_open=True)], "click", 2)
        for change in (dict(site=""), dict(site="site"), dict(live=True), dict(independent=False),
                       dict(grade_sticks_equipped=True), dict(map_open=True), dict(edit=True),
                       dict(tracking={}), dict(tracking=dict(row["tracking"], native_hold=True)),
                       dict(bindings={"independent design": "Ctrl+G"})):
            with self.subTest(change=change), self.assertRaises(ValueError):
                pt.validate_scene([dict(row, **change)], "source", 2)
        self.rows[-1] = row
        self.write_records()
        with contextlib.redirect_stdout(io.StringIO()):
            pt.bundle(self.session, 2)
        self.assertTrue(json.loads((pt.OUT / self.session / "2/snapshot.json").read_text())["independent"])

    def test_focus_loss_sends_nothing(self):
        with patch.object(pt, "foreground", side_effect=ValueError), patch.object(pt.ct, "windll") as dll:
            with self.assertRaises(ValueError):
                pt.tap(456, 77, True)
            dll.user32.keybd_event.assert_not_called()

    def test_equipped_probes_and_stowed_controls_are_disjoint(self):
        row = dict(self.rows[-1], solo=True, save_solo=True, restore_pending=False, machine_detected=False,
                   independent=False, map_open=False, site="hill", save="hill_13", draft_points=0, draw_tool=0,
                   settings={"radial mouse":"3 button"},
                   selected="Blue road 2/4  ID 2", tracking=dict(enabled=False, following=False, native_hold=False),
                   bindings={name:key for name, key, _, _ in pt.FOOT_KEYS.values()})
        for action, (name, label, _, equipped) in pt.FOOT_KEYS.items():
            current = dict(row, grade_sticks_equipped=equipped)
            if action in pt.PROJECT_WHEEL:
                current.update(live=False, independent=True, project_status="Saved project")
                if action == "radial-place":
                    current["selected"] = ""
                for change in (dict(live=True, independent=False), dict(project_status="New project"),
                               dict(selected=None), dict(selected="Demo" if action == "radial-place" else "")):
                    with self.subTest(action=action, change=change), self.assertRaises(ValueError):
                        pt.validate_scene([dict(current, **change)], action, 2)
            pt.validate_scene([current], action, 2)
            for change in (dict(solo=None), dict(machine_detected=None), dict(save_solo=False), dict(save=""),
                           dict(restore_pending=True), dict(map_open=True), dict(edit=True), dict(draw_tool=1),
                           dict(draft_points=2), dict(tracking={}), dict(grade_sticks_equipped=not equipped),
                           dict(bindings={}), dict(bindings=dict(row["bindings"], duplicate=label))):
                with self.subTest(action=action, change=change), self.assertRaises(ValueError):
                    pt.validate_scene([dict(current, **change)], action, 2)
            if action == "old-keys":
                with self.assertRaises(ValueError):
                    pt.validate_scene([dict(current, bindings=dict(row["bindings"], other="Num."))], action, 2)
            elif action not in ("select-target", "clear-selection", "radial-centre", "radial-place"):
                with self.assertRaises(ValueError):
                    pt.validate_scene([dict(current, selected="")], action, 2)
            if action == "grade-stow":
                with self.assertRaises(ValueError):
                    pt.validate_scene([dict(current, bindings=dict(row["bindings"], other="1"))], action, 2)
            if action == "grade-middle":
                with self.assertRaises(ValueError):
                    pt.validate_scene([dict(current, settings={"radial mouse":"5 button"})], action, 2)

    def test_move_release_needs_a_matching_target_and_destination(self):
        folder = self.root / self.session / "2"
        folder.mkdir(parents=True)
        data = dict(session=self.session, seq=2, action="radial-move-preview", independent=True,
                    selected="R01 point 2", save="hill_13", site="hill", commit="revision", incomplete=False,
                    selected_ref=dict(area=0, id=2), radial=dict(open=True, chooser=False, sector=5,
                    area=0, id=2, move_x=81.5, move_z=11.5, automatic=False))
        with self.assertRaises(ValueError):
            pt.confirm_move_preview(self.session, 2, data)
        path = folder / "radial-move-preview.json"
        path.write_text(json.dumps(data))
        with self.assertRaises(ValueError):
            pt.confirm_move_preview(self.session, 2, data)
        (folder / "shot_ui.jpg").write_bytes(b"image")
        pt.confirm_move_preview(self.session, 2, data)
        for change in (dict(session="stale"), dict(seq=1), dict(selected=""), dict(independent=False),
                       dict(incomplete=True), dict(action="review"), dict(save=None), dict(commit="old"),
                       dict(radial=None), dict(selected_ref=None)):
            path.write_text(json.dumps(dict(data, **change)))
            with self.subTest(change=change), self.assertRaises(ValueError):
                pt.confirm_move_preview(self.session, 2, data)
        for change in (dict(open=False), dict(chooser=True), dict(sector=7), dict(id=3), dict(area=4),
                       dict(move_x=None), dict(move_z=float("inf")), dict(automatic=None)):
            bad = dict(data, radial=dict(data["radial"], **change))
            path.write_text(json.dumps(bad))
            with self.subTest(change=change), self.assertRaises(ValueError):
                pt.confirm_move_preview(self.session, 2, bad)
        native = dict(data, independent=False, radial=dict(data["radial"], automatic=True))
        path.write_text(json.dumps(native))
        pt.confirm_move_preview(self.session, 2, native)

    def demo_rows(self):
        first = dict(self.rows[-1], seq=1, game_build="build", commit="revision", solo=True, save_solo=True,
                     machine_detected=False, restore_pending=False, site="hill", save="hill_14", independent=False,
                     map_open=False, grade_sticks_equipped=False, draw_tool=0, draft_points=0,
                     tracking=dict(enabled=False, following=False, native_hold=False),
                     bindings={"radial key":"R"}, selected="", undo_depth=0, sticks=[])
        current = dict(first, seq=2, undo_depth=1, selected="Red road 3/4", selected_ref=dict(area=0, id=3),
                       sticks=[dict(area=0, id=i, pad=False) for i in range(1,5)])
        return first, current

    def test_native_move_only_on_new_four_stick_road(self):
        first, current = self.demo_rows()
        for action in pt.DEMO_ACTIONS:
            pt.validate_scene([first, current], action, 2, 1)
            for token in (None, 0, 2, 3):
                with self.assertRaises(ValueError):
                    pt.validate_scene([first, current], action, 2, token)
            for change in (dict(sticks=current["sticks"]), dict(undo_depth=1), dict(site="other"),
                           dict(save="other"), dict(live=False), dict(solo=False), dict(independent=True),
                           dict(session="other"), dict(map_open=True), dict(commit="other"), dict(save_solo=False)):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    pt.validate_scene([dict(first, **change), current], action, 2, 1)
            s = current["sticks"]
            for change in (dict(selected_ref=None), dict(selected_ref=dict(area=0, id=7)), dict(sticks=s[:3]),
                           dict(sticks=s + s[:1]), dict(sticks=s[:3] + s[:1]),
                           dict(sticks=s[:3] + [dict(s[3], pad=True)]),
                           dict(sticks=s[:3] + [dict(s[3], area=3)])):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    pt.validate_scene([first, dict(current, **change)], action, 2, 1)
            for event in (dict(seq=2, event="reset"), dict(current, independent=True, live=False)):
                with self.assertRaises(ValueError):
                    pt.validate_scene([first, event, dict(current, seq=3)], action, 3, 1)
        for action in pt.PROJECT_WHEEL.keys() - pt.DEMO_ACTIONS:
            with self.assertRaises(ValueError):
                pt.validate_scene([first, current], action, 2, 1)

    def test_demo_steps_check_context_and_always_release(self):
        first, row = self.demo_rows()
        for action, key in pt.DEMO_STEPS.items():
            for change in (dict(machine_detected=True), dict(grade_sticks_equipped=True),
                           dict(bindings={"other":key.lower()}), dict(tracking={}), dict(map_open=True)):
                with self.subTest(action=action, change=change), self.assertRaises(ValueError):
                    pt.validate_scene([first, dict(row, **change)], action, 2, 1)
            with patch.object(pt.ct, "windll", create=True) as dll, patch.object(pt.time, "sleep") as timer, \
                    patch.object(pt, "foreground") as focus:
                u = dll.user32
                u.GetAsyncKeyState.return_value = 0x8000
                with self.assertRaises(ValueError):
                    pt.foot_probe(456, action)
                u.keybd_event.assert_not_called()
                u.GetAsyncKeyState.return_value = 0
                pt.foot_probe(456, action)
                self.assertAlmostEqual(sum(c.args[0] for c in timer.call_args_list), .52)
                u.keybd_event.reset_mock()
                focus.side_effect = [1, ValueError("lost focus")]
                with self.assertRaises(ValueError):
                    pt.foot_probe(456, action)
                self.assertEqual([(c.args[0], c.args[2]) for c in u.keybd_event.call_args_list],
                                 [(ord(key), 0), (ord(key), 2)])

    def test_rebound_and_mouse_hubs(self):
        _, row = self.demo_rows()
        for preset, (binding, label, vk, down, up, data) in pt.MOUSE_PRESETS.items():
            current = dict(row, settings={"radial mouse":preset}, bindings={"radial key":"Y"})
            if binding:
                current["bindings"][binding] = label
            for action in pt.EXTRA_HUBS:
                pt.validate_scene([current], action, 2)
                for change in (dict(settings={}), dict(grade_sticks_equipped=True), dict(solo=False),
                               dict(bindings={"radial key":"R", "conflict":label})):
                    with self.assertRaises(ValueError):
                        pt.validate_scene([dict(current, **change)], action, 2)
            with patch.object(pt.ct, "windll", create=True) as dll, patch.object(pt.time, "sleep"), \
                    patch.object(pt, "foreground") as focus:
                u = dll.user32
                u.GetAsyncKeyState.return_value = 0x8000
                pt.foot_probe(456, "mouse-centre", preset)
                self.assertEqual([c.args for c in u.mouse_event.call_args_list],
                                 [(down,0,0,data,0), (up,0,0,data,0)])
                self.assertEqual([c.args[0] for c in u.keybd_event.call_args_list], [0x77, 0x77])
                focus.assert_called_with(456, held_mouse=vk)
                u.reset_mock()
                focus.side_effect = [1, ValueError("lost focus")]
                with self.assertRaises(ValueError):
                    pt.foot_probe(456, "mouse-centre", preset)
                self.assertEqual([c.args[0] for c in u.mouse_event.call_args_list], [down, up])
                u.keybd_event.assert_not_called()

    def test_equipped_middle_always_releases(self):
        with patch.object(pt.ct, "windll", create=True) as dll, patch.object(pt, "foreground"), \
                patch.object(pt.time, "sleep", side_effect=RuntimeError("interrupted")):
            u = dll.user32
            u.GetAsyncKeyState.return_value = 0
            with self.assertRaises(RuntimeError):
                pt.foot_probe(456, "grade-middle")
            self.assertEqual([c.args[0] for c in u.mouse_event.call_args_list], [0x20, 0x40])
            u.keybd_event.assert_not_called()

    def test_held_probes_release_even_on_lost_focus(self):
        with patch.object(pt.ct, "windll", create=True) as dll, patch.object(pt.time, "sleep"), patch.object(pt, "foreground") as focus:
            u = dll.user32
            u.GetAsyncKeyState.return_value = 0
            u.GetKeyState.return_value = 1
            for action, key, nested in (("grade-stow", 0x68, ord("1")), ("radial-centre", ord("R"), 0x77),
                                        ("grade-wheel", ord("R"), 0x77), ("rebound-centre", ord("Y"), 0x77)):
                u.keybd_event.reset_mock()
                focus.side_effect = [1, 1]
                pt.foot_probe(456, action)
                self.assertEqual([(c.args[0], c.args[2]) for c in u.keybd_event.call_args_list],
                                 [(key, 0), (nested, 0), (nested, 2), (key, 2)])
                u.keybd_event.reset_mock()
                focus.side_effect = [1, ValueError("lost focus")]
                with self.assertRaises(ValueError):
                    pt.foot_probe(456, action)
                self.assertEqual([(c.args[0], c.args[2]) for c in u.keybd_event.call_args_list], [(key, 0), (key, 2)])
            u.keybd_event.reset_mock()
            u.GetKeyState.return_value = 0
            with self.assertRaises(ValueError):
                pt.foot_probe(456, "grade-raise")
            u.keybd_event.assert_not_called()

    def test_solo_radial_wedges_capture_or_scroll_once(self):
        with patch.object(pt.ct, "windll", create=True) as dll, patch.object(pt.time, "sleep"), \
                patch.object(pt, "foreground", return_value=pt.win.HWND(12)), patch.object(pt, "click") as move:
            u = dll.user32
            u.GetAsyncKeyState.return_value = 0
            def size(hwnd, rect):
                rect._obj.right, rect._obj.bottom = 2560, 1440
                return 1
            u.GetClientRect.side_effect = size
            for action, (dx, dy) in pt.PROJECT_WHEEL.items():
                u.reset_mock()
                move.reset_mock()
                def pos(cursor):
                    cursor._obj.x, cursor._obj.y = move.call_args.args[2:4] if move.called else (1280, 720)
                    return 1
                u.GetCursorPos.side_effect = pos
                pt.foot_probe(456, action)
                self.assertEqual(move.call_args_list[0].args, (456, "hover", 1280+dx, 720+dy, 2560, 1440))
                keys = [(c.args[0], c.args[2]) for c in u.keybd_event.call_args_list]
                self.assertEqual((keys[0], keys[-1]), ((ord("R"), 0), (ord("R"), 2)))
                if action in pt.HELD_CAPTURE:
                    self.assertEqual(keys[1:-1], [(0x77, 0), (0x77, 2)])
                    self.assertEqual(move.call_args.args[2:4], (1280, 720))
                    u.mouse_event.assert_not_called()
                elif action in ("radial-place", "radial-move"):
                    u.mouse_event.assert_not_called()
                    self.assertEqual(move.call_count, 1)
                elif action == "radial-escape":
                    self.assertEqual(keys[1:-1], [(0x1B, 0), (0x1B, 2)])
                    self.assertEqual(move.call_args.args[2:4], (1280, 720))
                    u.mouse_event.assert_not_called()
                else:
                    u.mouse_event.assert_called_once_with(0x0800, 0, 0, 120, 0)
            move.reset_mock()
            u.reset_mock()
            def offset(cursor):
                cursor._obj.x, cursor._obj.y = move.call_args.args[2:4] if move.called else (1279, 730)
                return 1
            u.GetCursorPos.side_effect = offset
            pt.foot_probe(456, "radial-move-preview")
            self.assertEqual([c.args[2:4] for c in move.call_args_list], [(1280,720), (1188,812), (1280,720)])
            move.reset_mock()
            def off_centre(cursor):
                cursor._obj.x, cursor._obj.y = 1280, 740
                return 1
            u.GetCursorPos.side_effect = off_centre
            with self.assertRaises(ValueError):
                pt.foot_probe(456, "radial-move")
            move.assert_not_called()
            u.mouse_event.assert_not_called()
            u.GetClientRect.side_effect = None
            with self.assertRaises(ValueError):
                pt.foot_probe(456, "radial-height")
            u.mouse_event.assert_not_called()
            move.assert_not_called()
            self.assertEqual(u.keybd_event.call_args.args[2], 2)

    def shortcut_row(self, action):
        where = pt.SHORTCUTS[action][-1]
        return dict(self.rows[-1], solo=True, save_solo=True, restore_pending=False, independent=False,
                    machine_detected=where == "seat", map_open=False, site="flat",
                    save="flat_1" if where == "foot" else "", draw_tool=0, draft_points=0,
                    grade_sticks_equipped=False, radial=dict(open=False), undo_depth=2, selected="Red road 1/3",
                    tracking=dict(enabled=False, following=False, native_hold=False),
                    settings={"excavator limiter": "hard"},
                    bindings={v[0]: v[1] for k, v in pt.SHORTCUTS.items() if k not in pt.UNRECORDED})

    def settings(self, text):
        self.enterContext(patch.object(pt.ev, "GAME", self.root))
        path = self.root / "mod_configs/survey_design.ini"
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def test_shortcut_guards(self):
        good = "# choose machine = Alt+X\nchoose machine = Alt+V\nreturn to machine = Alt+Home\n"
        path = self.settings(good)
        for action, (name, label, *_, where) in pt.SHORTCUTS.items():
            row = self.shortcut_row(action)
            pt.validate_scene([row], action, 2)
            bad = [dict(solo=None), dict(save_solo=False), dict(restore_pending=True), dict(site=""), dict(site="site"),
                   dict(map_open=True), dict(edit=True), dict(draw_tool=1), dict(draft_points=1), dict(unix_ms=0),
                   dict(grade_sticks_equipped=True), dict(radial=dict(open=True)), dict(radial={}), dict(tracking={}),
                   dict(machine_detected=None), dict(bindings=dict(row["bindings"], other=label))]
            bad += [dict(tracking=dict(row["tracking"], **{k: True})) for k in row["tracking"]]
            if action not in pt.UNRECORDED:
                bad += [dict(bindings={}), dict(bindings=dict(row["bindings"], **{name: "Alt+P"}))]
            if where != "either":
                bad.append(dict(machine_detected=not row["machine_detected"]))
            if where == "foot":
                bad.append(dict(save=""))
            if where == "seat":
                bad.append(dict(settings={}))
            if action == "bake-preview":
                bad.append(dict(selected=""))
            for change in bad:
                with self.subTest(action=action, change=change), self.assertRaises(ValueError):
                    pt.validate_scene([dict(row, **change)], action, 2)
            with self.subTest(action=action), self.assertRaises(ValueError):
                pt.validate_scene([row], action, 1)
            with self.subTest(action=action), self.assertRaises(ValueError):
                pt.validate_scene([row, dict(seq=3, event="debug_input")], action, 2)
            if where == "either":
                pt.validate_scene([dict(row, machine_detected=True)], action, 2)
        for action in pt.UNRECORDED:
            for text in ("", good + good, good.replace("Alt+V", "Alt+X").replace("Alt+Home", "Alt+X"), None):
                path.unlink(missing_ok=True) if text is None else path.write_text(text, encoding="utf-8")
                with self.subTest(action=action, text=text), self.assertRaises(ValueError):
                    pt.validate_scene([self.shortcut_row(action)], action, 2)

    def test_refused_shortcut_sends_no_input(self):
        send = self.mock_controller()
        for action in pt.SHORTCUTS:
            self.rows = [dict(self.rows[0], event="debug_start", bookmark="Alt+End"),
                         dict(self.shortcut_row(action), map_open=True)]
            self.write_records()
            with self.subTest(action=action), self.assertRaises(ValueError):
                pt.live(self.session, action, [], 2)
        send.assert_not_called()

    def test_shortcut_keys_release_and_respect_focus(self):
        for action, (_, _, vk, ctrl, shift, alt, _) in pt.SHORTCUTS.items():
            mods = [17] * ctrl + [16] * shift + [18] * alt
            with self.subTest(action=action), patch.object(pt.ct, "windll", create=True) as dll, \
                    patch.object(pt.time, "sleep") as sleep, patch.object(pt, "foreground") as focus:
                u = dll.user32
                u.GetKeyState.return_value = 1
                u.GetAsyncKeyState.return_value = 0
                pt.shortcut_probe(456, action)
                extended = vk in (0x24, 0x2D)
                keys = [(c.args[0], c.args[2]) for c in u.keybd_event.call_args_list]
                self.assertEqual(keys, [(m, 0) for m in mods] + [(vk, int(extended)), (vk, 2 + extended)]
                                 + [(m, 2) for m in reversed(mods)])
                u.keybd_event.reset_mock()
                sleep.side_effect = RuntimeError("interrupted")
                with self.assertRaises(RuntimeError):
                    pt.shortcut_probe(456, action)
                self.assertEqual({c.args[0] for c in u.keybd_event.call_args_list if c.args[2] & 2}, {vk, *mods})
                u.keybd_event.reset_mock()
                u.GetAsyncKeyState.return_value = 0x8000
                with self.assertRaises(ValueError):
                    pt.shortcut_probe(456, action)
                u.GetAsyncKeyState.return_value = 0
                focus.side_effect = ValueError("lost focus")
                with self.assertRaises(ValueError):
                    pt.shortcut_probe(456, action)
                focus.side_effect = None
                u.GetKeyState.return_value = 0
                if action == "bake-preview":
                    with self.assertRaises(ValueError):
                        pt.shortcut_probe(456, action)
                u.keybd_event.assert_not_called()

    def test_shortcut_result_needs_one_matching_input_and_change(self):
        def key(name, **change):
            return dict(dict(event="debug_input", action=name, keyboard=True, controller=False), **change)
        mark = key("debug bookmark")
        for action, (name, *_) in pt.SHORTCUTS.items():
            before = self.shortcut_row(action)
            after = dict(before, settings={"excavator limiter": "off"})
            self.assertTrue(pt.shortcut_result(action, before, after, [key(name), mark])["input_matches"])
            for events in ([mark], [key(name), key(name)], [key("undo edit")], [key(name), key("undo edit")],
                           [key(name, controller=True)], [key(name, keyboard=False)]):
                with self.subTest(action=action, events=events):
                    self.assertFalse(pt.shortcut_result(action, before, after, events)["input_matches"])
        self.assertTrue(pt.shortcut_result("slip-view", {}, {}, [key("cycle slip"), key("show hud")])["input_matches"])
        mode = lambda value: {"settings": {"excavator limiter": value}}
        for action, old, new, ok in (("limiter-cycle", "off", "soft", True), ("limiter-cycle", "soft", "hard", True),
                                     ("limiter-cycle", "hard", "off", True), ("limiter-cycle", "hard", "soft", False),
                                     ("limiter-toggle", "off", "soft", True), ("limiter-toggle", "off", "hard", True),
                                     ("limiter-toggle", "soft", "off", True), ("limiter-toggle", "soft", "hard", False),
                                     ("limiter-toggle", "off", "off", False), ("limiter-cycle", None, "soft", False)):
            with self.subTest(action=action, old=old, new=new):
                self.assertIs(pt.shortcut_result(action, mode(old), mode(new), [])["result_matches"], ok)
        self.assertTrue(pt.shortcut_result("bake-preview", dict(undo_depth=2), dict(undo_depth=2), [])["result_matches"])
        self.assertFalse(pt.shortcut_result("bake-preview", dict(undo_depth=2), dict(undo_depth=3), [])["result_matches"])

    def test_shortcut_bundle_keeps_evidence_but_flags_a_missed_key(self):
        row = self.shortcut_row("minimap-in")
        self.rows = [dict(row, seq=1, timestamp="2026-12-16T09:59:50"),
                     dict(row, seq=2, event="debug_input", action="minimap zoom in", keyboard=True, controller=False),
                     dict(row, seq=3)]
        self.write_records()
        with contextlib.redirect_stdout(io.StringIO()):
            pt.bundle(self.session, 3, "minimap-in", 1)
            self.rows[1]["action"] = "volumes"
            self.write_records()
            with self.assertRaisesRegex(ValueError, "Inconclusive"):
                pt.bundle(self.session, 3, "minimap-in", 1)
        saved = json.loads((self.root / self.session / "3/minimap-in.json").read_text())
        self.assertFalse(saved["input_matches"])

    def test_selection_requires_open_map_and_edit_off(self):
        for action in ("ctrl-click", "box"):
            pt.validate_scene(self.rows, action, 2)
            for change in (dict(map_open=False), dict(edit=True)):
                with self.assertRaises(ValueError):
                    pt.validate_scene([dict(self.rows[-1], **change)], action, 2)


if __name__ == "__main__":
    unittest.main()

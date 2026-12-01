"""The combat tuning file's plain logic (_combat_tuning.py): float shortening, the entry shape, the stable text, the
write-only-when-changed rule, the never-overwrite decision and the recapture switch.

    python -B -m unittest Tools/Editor/test_combat_tuning.py
"""

import json
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import _combat_tuning as ct  # noqa: E402


def _as_float32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


class FloatTests(unittest.TestCase):
    def test_a_float32_reads_back_short(self):
        self.assertEqual(ct.float32_text_value(_as_float32(0.3)), 0.3)
        self.assertEqual(ct.float32_text_value(_as_float32(234.0)), 234.0)
        self.assertEqual(ct.float32_text_value(_as_float32(0.05)), 0.05)

    def test_the_short_text_is_the_same_float32(self):
        for value in (0.1, 0.35, 1.2345678, 300.0, 0.0001234, 123456.7):
            original = _as_float32(value)
            shortened = ct.float32_text_value(original)
            self.assertEqual(_as_float32(shortened), original)
            self.assertLessEqual(len(repr(shortened)), len(repr(original)))

    def test_ints_and_bools_are_left_alone(self):
        self.assertEqual(ct.normalize({"a": 3, "b": True, "c": [1, 0.30000001192092896]}),
                         {"a": 3, "b": True, "c": [1, 0.3]})


class EntryTests(unittest.TestCase):
    EXPORT = '{\n\t"staggerSeconds": 0.5,\n\t"fistsAttack": {"damage": 8.0000001, "name": "Fists"}\n}'

    def test_a_profile_entry_carries_its_class(self):
        entry = ct.make_entry(self.EXPORT, "/Game/Blueprints/AI/BP_Thug.BP_Thug_C")
        values, thug_class = ct.split_entry(entry)
        self.assertEqual(thug_class, "/Game/Blueprints/AI/BP_Thug.BP_Thug_C")
        self.assertNotIn(ct.THUG_CLASS_KEY, values)
        self.assertEqual(json.loads(ct.values_text(entry)), values)

    def test_a_move_set_entry_has_no_class(self):
        entry = ct.make_entry(self.EXPORT)
        self.assertIsNone(ct.split_entry(entry)[1])
        self.assertNotIn(ct.THUG_CLASS_KEY, entry)

    def test_an_export_must_be_an_object(self):
        with self.assertRaises(ValueError):
            ct.make_entry("[1, 2]")
        with self.assertRaises(ValueError):
            ct.make_entry("not json")

    def test_floats_that_read_back_the_same_do_not_differ(self):
        self.assertFalse(ct.entries_differ({"a": 0.30000001192092896}, {"a": 0.3}))
        self.assertTrue(ct.entries_differ({"a": 0.3}, {"a": 0.31}))


class FileTests(unittest.TestCase):
    def test_text_is_sorted_indented_and_ends_with_a_newline(self):
        text = ct.format_entries({"b": {"y": 1, "x": 2.5}, "a": {"z": True}})
        self.assertTrue(text.endswith("}\n"))
        self.assertLess(text.index('"a"'), text.index('"b"'))
        self.assertLess(text.index('"x"'), text.index('"y"'))
        self.assertIn('\n  "a": {', text)
        self.assertEqual(ct.format_entries(json.loads(text)), text)

    def test_write_only_when_changed(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "Combat", "tuning.json")
            entries = {"DA_X": {"v": 1.5}}
            self.assertTrue(ct.write_if_changed(path, entries))
            self.assertFalse(ct.write_if_changed(path, entries))
            self.assertEqual(ct.load_entries(path), entries)
            self.assertTrue(ct.write_if_changed(path, {"DA_X": {"v": 2.5}}))
            with open(path, "rb") as handle:
                self.assertNotIn(b"\r", handle.read())

    def test_a_missing_or_empty_file_is_no_entries(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "tuning.json")
            self.assertEqual(ct.load_entries(path), {})
            with open(path, "w") as handle:
                handle.write("\n")
            self.assertEqual(ct.load_entries(path), {})


class DecideTests(unittest.TestCase):
    SAME = {"v": 1.0}
    OTHER = {"v": 2.0}

    def test_no_entry_keeps_the_asset(self):
        self.assertEqual(ct.decide(False, None, self.SAME, False), "keep")
        self.assertEqual(ct.decide(True, None, self.SAME, True), "keep")

    def test_a_new_asset_takes_the_entry(self):
        self.assertEqual(ct.decide(False, self.OTHER, self.SAME, False), "import")
        self.assertEqual(ct.decide(False, self.SAME, self.SAME, False), "keep")

    def test_an_existing_asset_is_never_overwritten_without_force(self):
        self.assertEqual(ct.decide(True, self.OTHER, self.SAME, False), "differs")
        self.assertEqual(ct.decide(True, self.OTHER, self.SAME, True), "import")
        self.assertEqual(ct.decide(True, self.SAME, self.SAME, True), "keep")

    def test_force_reads_the_variable(self):
        self.assertTrue(ct.force_requested({"HAWKEYE_TUNING_FORCE": "1"}))
        self.assertFalse(ct.force_requested({"HAWKEYE_TUNING_FORCE": "0"}))
        self.assertFalse(ct.force_requested({}))

    def test_recapture_reads_its_own_variable(self):
        self.assertTrue(ct.recapture_requested({"HAWKEYE_TUNING_RECAPTURE": "1"}))
        self.assertFalse(ct.recapture_requested({"HAWKEYE_TUNING_RECAPTURE": "0"}))
        self.assertFalse(ct.recapture_requested({"HAWKEYE_TUNING_FORCE": "1"}))
        self.assertFalse(ct.force_requested({"HAWKEYE_TUNING_RECAPTURE": "1"}))

    def test_recapture_replaces_only_what_differs_from_the_class(self):
        self.assertEqual(ct.decide_recapture(self.OTHER, self.SAME), "recapture")
        self.assertEqual(ct.decide_recapture({"v": 1.00000001}, self.SAME), "keep")


if __name__ == "__main__":
    unittest.main()

"""The plain half of the combat tuning scripts: reading, comparing and writing Tools/Data/Combat/tuning.json.

No ``unreal`` import, so a CPython test covers it (test_combat_tuning.py). create_combat_data.py builds the
assets from the file and export_combat_tuning.py writes the file from the assets
(claude-docs/gameplay-semantics.md, "Combat tuning assets").

The file is one object keyed by asset name. Each value is the object ``export_tuning_json()`` returns, plus
``_thug_class`` (the generated class path the profile was captured from) for a thug profile. Floats are the
shortest text that reads back as the same 32-bit float, so a value tuned as 0.3 is written 0.3 and a diff shows
only what was changed.
"""

import json
import os
import struct

THUG_CLASS_KEY = "_thug_class"
FORCE_VARIABLE = "HAWKEYE_TUNING_FORCE"
RECAPTURE_VARIABLE = "HAWKEYE_TUNING_RECAPTURE"


def tuning_path(repo_root):
    return os.path.join(repo_root, "Tools", "Data", "Combat", "tuning.json")


def float32_text_value(value):
    """The shortest decimal that reads back as the same 32-bit float, as a Python float."""
    try:
        packed = struct.pack("<f", value)
    except (OverflowError, struct.error):
        return value
    for digits in range(1, 10):
        candidate = float("%.*g" % (digits, value))
        try:
            if struct.pack("<f", candidate) == packed:
                return candidate
        except (OverflowError, struct.error):
            break
    return value


def normalize(node):
    """The same structure with every float shortened (booleans and ints are left alone)."""
    if isinstance(node, dict):
        return dict((key, normalize(value)) for key, value in node.items())
    if isinstance(node, list):
        return [normalize(value) for value in node]
    if isinstance(node, float):
        return float32_text_value(node)
    return node


def make_entry(export_text, thug_class_path=None):
    """The file's entry for one asset: its export as an object, and the class of a thug profile."""
    entry = normalize(json.loads(export_text))
    if not isinstance(entry, dict):
        raise ValueError("a tuning export is a JSON object")
    if thug_class_path:
        entry[THUG_CLASS_KEY] = thug_class_path
    return entry


def split_entry(entry):
    """(values, thug_class_path) of an entry; values is what import_tuning_json takes."""
    values = dict(entry)
    thug_class = values.pop(THUG_CLASS_KEY, None)
    return values, thug_class


def values_text(entry):
    """The entry's values as the text ImportTuningJson reads."""
    return json.dumps(split_entry(entry)[0])


def entries_differ(left, right):
    return normalize(left) != normalize(right)


def format_entries(entries):
    """What the file holds: sorted keys, 2-space indent, trailing newline, so it diffs cleanly."""
    return json.dumps(normalize(entries), indent=2, sort_keys=True) + "\n"


def load_entries(path):
    """The file's entries, or an empty dict when there is no file yet."""
    if not os.path.exists(path):
        return {}
    with open(path, "r", encoding="utf-8-sig") as handle:
        text = handle.read()
    if not text.strip():
        return {}
    data = json.loads(text)
    if not isinstance(data, dict):
        raise ValueError("{0} is not a JSON object".format(path))
    return data


def write_if_changed(path, entries):
    """Writes the file only when its text would change. True when it was written."""
    text = format_entries(entries)
    if os.path.exists(path):
        with open(path, "r", encoding="utf-8", newline="") as handle:
            if handle.read().replace("\r\n", "\n") == text:
                return False
    directory = os.path.dirname(path)
    if directory and not os.path.isdir(directory):
        os.makedirs(directory)
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    return True


def _switch_on(name, environ):
    environ = os.environ if environ is None else environ
    return environ.get(name, "").strip() not in ("", "0")


def force_requested(environ=None):
    return _switch_on(FORCE_VARIABLE, environ)


def recapture_requested(environ=None):
    """HAWKEYE_TUNING_RECAPTURE=1: every asset is captured again from its class's defaults, the file ignored.

    For a change that adds fields or changes C++ defaults. It discards whatever was tuned in the editor.
    """
    return _switch_on(RECAPTURE_VARIABLE, environ)


def decide_recapture(asset_entry, captured_entry):
    """With the recapture switch: 'recapture' an asset whose values are not its class's capture, else 'keep'."""
    return "recapture" if entries_differ(asset_entry, captured_entry) else "keep"


def decide(existed, file_entry, asset_entry, force):
    """What to do with one asset: 'import' the file's entry over it, 'differs' (say so, change nothing), or 'keep'.

    A new asset takes the file's entry when there is one. An existing asset is never overwritten: when it differs
    from the file the reader is told to export, and only HAWKEYE_TUNING_FORCE=1 takes the file.
    """
    if file_entry is None:
        return "keep"
    if not existed:
        return "import" if entries_differ(file_entry, asset_entry) else "keep"
    if not entries_differ(file_entry, asset_entry):
        return "keep"
    return "import" if force else "differs"

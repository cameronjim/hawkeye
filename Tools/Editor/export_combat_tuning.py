"""Write what is tuned in the combat data assets back to Tools/Data/Combat/tuning.json.

    UnrealEditor-Cmd.exe Hawkeye.uproject -run=pythonscript -script=Tools\\Editor\\export_combat_tuning.py -unattended -nullrhi ...

One object keyed by asset name (DA_MoveSet_Kate, DA_ThugProfile_Fists, ...), each value the object the asset's
ExportTuningJson returns, plus `_thug_class` for a thug profile. Keys sorted, 2-space indent, trailing newline, floats in
their shortest 32-bit text: the file is stable and a diff shows only what was tuned. The file is written only when its text
changes. create_combat_data.py reads it back on a fresh clone (a new asset takes its entry; an existing one is never
overwritten). Plain logic is in _combat_tuning.py. claude-docs/gameplay-semantics.md, "Combat tuning assets".
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import _combat_tuning as ct  # noqa: E402
import _common as c  # noqa: E402
import create_combat_data as ccd  # noqa: E402


def run():
    path = ct.tuning_path(c.project_dir())
    entries = {}
    assets = [(name, False) for name, _folder, _source in ccd.MOVE_SETS]
    assets += [(name, True) for name, _folder, _source in ccd.PROFILES]
    for name, is_profile in assets:
        full = c.asset_path(ccd.DATA_PATH, name)
        asset = c.load_or_none(full)
        if asset is None:
            c.log("skipped", full, "not created yet; run create_combat_data.py")
            continue
        try:
            entries[name] = ccd.export_entry(asset, is_profile)
        except Exception as exc:  # noqa: BLE001 - one asset must not stop the rest
            c.log_error("export " + full, exc)
    if not entries:
        c.log("FAILED", path, "no combat data asset to export")
    elif ct.write_if_changed(path, entries):
        c.log("updated", path, "{0} asset(s)".format(len(entries)))
    else:
        c.log("exists", path, "{0} asset(s), unchanged".format(len(entries)))
    c.print_summary("export combat tuning")


if __name__ == "__main__":
    run()

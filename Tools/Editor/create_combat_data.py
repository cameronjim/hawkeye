"""Create the combat tuning data assets and name them on the characters that read them.

    /Game/Blueprints/Combat/DA_MoveSet_Kate         UCombatMoveSet, captured from BP_Kate's class
    /Game/Blueprints/Combat/DA_MoveSet_Clint        UCombatMoveSet, captured from BP_Clint's class
    /Game/Blueprints/Combat/DA_ThugProfile_Fists    UThugCombatProfile, captured from BP_Thug (and his AI controller)
    /Game/Blueprints/Combat/DA_ThugProfile_Bat      the same, for the bat thug
    /Game/Blueprints/Combat/DA_ThugProfile_Gunner   the same, for the gunner
    /Game/Blueprints/Combat/DA_ThugProfile_Heavy    captured from BP_Thug_Heavy
    /Game/Blueprints/Combat/DA_ThugProfile_Archer   captured from BP_Archer

Then:

    BP_Kate.MoveSet = DA_MoveSet_Kate, BP_Clint.MoveSet = DA_MoveSet_Clint
    BP_Thug.CombatProfiles        = Fists -> Fists, Bat -> Bat, Pistol -> Gunner
    BP_Thug_Heavy.CombatProfiles  = Shield -> Heavy, plus the three BP_Thug has
    BP_Archer.CombatProfiles      = Bow -> Archer, plus the three BP_Thug has

The assets start as today's values, so nothing in play changes. Tools/Data/Combat/tuning.json (written by
export_combat_tuning.py) holds what was tuned: a NEW asset takes its entry from the file; an asset that already exists is
never overwritten. When it differs from the file the script logs one "differs" line (run export_combat_tuning.py to keep
the editor's values, or set HAWKEYE_TUNING_FORCE=1 and run this again to take the file's). HAWKEYE_TUNING_RECAPTURE=1
captures every asset again from its class's defaults and ignores the file: for a change that adds fields or changes the
C++ defaults (then run export_combat_tuning.py and commit the assets and the JSON). It discards whatever was tuned in the
editor. Idempotent: safe to run twice.
Plain logic (comparing, merging, formatting) lives in _combat_tuning.py. claude-docs/gameplay-semantics.md, "Combat tuning
assets".
"""

import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import _combat_tuning as ct  # noqa: E402
import _common as c  # noqa: E402

DATA_PATH = "/Game/Blueprints/Combat"
PLAYER_PATH = "/Game/Blueprints/Player"
AI_PATH = "/Game/Blueprints/AI"
BOSS_PATH = "/Game/Blueprints/Bosses"

# (asset name, class of the asset, folder and name of the Blueprint it is captured from)
MOVE_SETS = [
    ("DA_MoveSet_Kate", PLAYER_PATH, "BP_Kate"),
    ("DA_MoveSet_Clint", PLAYER_PATH, "BP_Clint"),
]
PROFILES = [
    ("DA_ThugProfile_Fists", AI_PATH, "BP_Thug"),
    ("DA_ThugProfile_Bat", AI_PATH, "BP_Thug"),
    ("DA_ThugProfile_Gunner", AI_PATH, "BP_Thug"),
    ("DA_ThugProfile_Heavy", AI_PATH, "BP_Thug_Heavy"),
    ("DA_ThugProfile_Archer", BOSS_PATH, "BP_Archer"),
]

# What each thug Blueprint's CombatProfiles holds: weapon (an unreal.ThugWeapon member name) -> asset name. The heavy and
# the archer carry BP_Thug's three as well, so a child that swaps his weapon finds an entry (none applies unless the entry
# was captured from his exact class).
_BASE_PROFILES = [("FISTS", "DA_ThugProfile_Fists"), ("BAT", "DA_ThugProfile_Bat"), ("PISTOL", "DA_ThugProfile_Gunner")]
THUG_WIRING = [
    (AI_PATH, "BP_Thug", _BASE_PROFILES),
    (AI_PATH, "BP_Thug_Heavy", [("SHIELD", "DA_ThugProfile_Heavy")] + _BASE_PROFILES),
    (BOSS_PATH, "BP_Archer", [("BOW", "DA_ThugProfile_Archer")] + _BASE_PROFILES),
]
MOVE_SET_WIRING = [
    (PLAYER_PATH, "BP_Kate", "DA_MoveSet_Kate"),
    (PLAYER_PATH, "BP_Clint", "DA_MoveSet_Clint"),
]


def class_path_of(cls):
    try:
        return cls.get_path_name()
    except Exception:  # noqa: BLE001
        return None


def export_entry(asset, is_profile):
    """The tuning file's entry for a loaded asset."""
    thug_class = None
    if is_profile:
        thug_class = class_path_of(asset.get_editor_property("thug_class"))
    return ct.make_entry(asset.export_tuning_json(), thug_class)


def import_entry(asset, entry, is_profile):
    """Sets an asset's values (and a profile's class) from a file entry. True when the values parsed."""
    thug_class = ct.split_entry(entry)[1]
    if not asset.import_tuning_json(ct.values_text(entry)):
        return False
    if is_profile and thug_class:
        cls = unreal.load_class(None, thug_class)
        if cls is not None:
            asset.set_editor_property("thug_class", cls)
    return True


def capture_new(asset_class, source_class, is_profile, name):
    """A scratch asset captured from source_class, or None (and an error line) when any value found no property."""
    scratch = unreal.new_object(asset_class)
    missing = scratch.capture_from_class(source_class)
    if missing != 0:
        c.log("FAILED", name, "capture left {0} value(s) with no property of that name; see LogHawkeye".format(missing))
        return None
    return scratch


def build_asset(name, source_folder, source_name, is_profile, file_entries, force, recapture=False):
    full = c.asset_path(DATA_PATH, name)
    source_class = c.load_generated_class(source_folder, source_name)
    existing = c.load_or_none(full)
    if source_class is None and existing is None:
        c.log("skipped", full, "{0} is not there to capture from".format(source_name))
        return None
    file_entry = file_entries.get(name)
    asset_class = unreal.ThugCombatProfile if is_profile else unreal.CombatMoveSet

    if existing is None:
        scratch = capture_new(asset_class, source_class, is_profile, name)
        if scratch is None:
            return None
        captured = export_entry(scratch, is_profile)
        asset, created = c.create_asset(name, DATA_PATH, asset_class,
                                        _data_asset_factory(asset_class), quiet=True)
        if asset is None:
            return None
        ok = import_entry(asset, captured, is_profile)
        note = "captured from " + source_name
        if ok and not recapture and ct.decide(False, file_entry, captured, force) == "import":
            ok = import_entry(asset, file_entry, is_profile)
            note = "tuning.json"
        if not ok:
            c.log("FAILED", full, "its values did not import")
            return asset
        c.save(asset)
        c.log("created", full, note)
        return asset

    current = export_entry(existing, is_profile)
    if recapture:
        return recapture_existing(existing, full, asset_class, source_class, current, is_profile, name, source_name)
    decision = ct.decide(True, file_entry, current, force)
    if decision == "differs":
        c.log("differs", full, "tuning.json has other values; run export_combat_tuning.py to keep the editor's, "
              "or set HAWKEYE_TUNING_FORCE=1 and run this again to take the file's")
    elif decision == "import":
        if import_entry(existing, file_entry, is_profile):
            c.save(existing)
            c.log("updated", full, "tuning.json (HAWKEYE_TUNING_FORCE)")
        else:
            c.log("FAILED", full, "tuning.json did not import")
    else:
        c.log("exists", full)
    return existing


def recapture_existing(existing, full, asset_class, source_class, current, is_profile, name, source_name):
    """HAWKEYE_TUNING_RECAPTURE: the existing asset takes its class's defaults again (editor tuning is lost)."""
    if source_class is None:
        c.log("skipped", full, "{0} is not there to recapture from".format(source_name))
        return existing
    scratch = capture_new(asset_class, source_class, is_profile, name)
    if scratch is None:
        return existing
    captured = export_entry(scratch, is_profile)
    if ct.decide_recapture(current, captured) == "keep":
        c.log("exists", full, "already its class's defaults")
        return existing
    if import_entry(existing, captured, is_profile):
        c.save(existing)
        c.log("updated", full, "recaptured from {0} ({1})".format(source_name, ct.RECAPTURE_VARIABLE))
    else:
        c.log("FAILED", full, "the recapture did not import")
    return existing


def _data_asset_factory(asset_class):
    factory = c.new_factory("DataAssetFactory")
    if factory is not None:
        c.set_props(factory, [("data_asset_class", asset_class)], "DataAssetFactory")
    return factory


def _path_of(obj):
    try:
        return obj.get_path_name() if obj is not None else None
    except Exception:  # noqa: BLE001
        return None


def _map_as_dict(value):
    """An unreal.Map as {enum member name: object path}."""
    result = {}
    try:
        for key in value.keys():
            result[getattr(key, "name", str(key))] = _path_of(value[key])
    except Exception:  # noqa: BLE001 - an empty or odd map reads as no entries
        pass
    return result


def wire_move_set(folder, bp_name, asset_name):
    full = c.asset_path(folder, bp_name)
    bp = c.load_or_none(full)
    asset = c.load_or_none(c.asset_path(DATA_PATH, asset_name))
    cdo = c.blueprint_cdo(bp) if bp is not None else None
    if cdo is None or asset is None:
        c.log("skipped", full, "MoveSet: the Blueprint or {0} is missing".format(asset_name))
        return
    if _path_of(cdo.get_editor_property("move_set")) == _path_of(asset):
        c.log("exists", full, "MoveSet = " + asset_name)
        return
    c.set_props(cdo, [("move_set", asset)], bp_name)
    c.compile_blueprint(bp)
    c.save(bp)
    c.log("updated", full, "MoveSet = " + asset_name)


def wire_thug_profiles(folder, bp_name, wanted):
    full = c.asset_path(folder, bp_name)
    bp = c.load_or_none(full)
    cdo = c.blueprint_cdo(bp) if bp is not None else None
    if cdo is None:
        c.log("skipped", full, "CombatProfiles: the Blueprint is missing")
        return
    assets = {}
    for weapon, asset_name in wanted:
        asset = c.load_or_none(c.asset_path(DATA_PATH, asset_name))
        if asset is None:
            c.log("skipped", full, "CombatProfiles: {0} is missing".format(asset_name))
            return
        assets[weapon] = asset
    if _map_as_dict(cdo.get_editor_property("combat_profiles")) == dict((w, _path_of(a)) for w, a in assets.items()):
        c.log("exists", full, "CombatProfiles")
        return
    mapping = dict((getattr(unreal.ThugWeapon, weapon), asset) for weapon, asset in assets.items())
    c.set_props(cdo, [("combat_profiles", mapping)], bp_name)
    c.compile_blueprint(bp)
    c.save(bp)
    c.log("updated", full, "CombatProfiles " + ", ".join("{0} -> {1}".format(w, n) for w, n in wanted))


def run():
    if not c.ensure_directory(DATA_PATH):
        return
    file_entries = ct.load_entries(ct.tuning_path(c.project_dir()))
    force = ct.force_requested()
    recapture = ct.recapture_requested()
    if recapture:
        c.log("note", DATA_PATH, "{0} is set: every asset is captured again from its class".format(ct.RECAPTURE_VARIABLE))
    for name, folder, source in MOVE_SETS:
        build_asset(name, folder, source, False, file_entries, force, recapture)
    for name, folder, source in PROFILES:
        build_asset(name, folder, source, True, file_entries, force, recapture)
    for folder, bp_name, asset_name in MOVE_SET_WIRING:
        wire_move_set(folder, bp_name, asset_name)
    for folder, bp_name, wanted in THUG_WIRING:
        wire_thug_profiles(folder, bp_name, wanted)
    c.print_summary("combat data")


if __name__ == "__main__":
    run()

"""Create every starter asset, in dependency order.

    1. create_input_assets        IA_* and IMC_Default
    1b. create_audio              every sound, synthesised as MetaSounds (MS_*), the sound classes,
                                  the settings mix and the attenuations, under /Game/Audio
    1c. create_vfx                every particle effect (NS_*) and its materials under /Game/VFX, the
                                  Niagara plugin's template emitters tuned by UHawkeyeVfxBuilder
    2. import_gasp                the Game Animation Sample's sandbox character, AnimBP and
                                  UEFN mannequin, copied from the local GASP install (skipped
                                  when the sample is not installed; before BP_Kate derives from it)
    3. create_blueprints          BP_Hawkeye*, BP_Kate and WBP_Flashback
    3b. _materials                interior surface and lamp materials (M_Concrete, M_SteelPainted,
                                  M_Emissive and its instances)
    3c. create_world_blueprints   WBP_Hud, BP_Thug, BP_GrappleAnchor, BP_TraversableBlock
    3d. create_weapon_data        DA_Weapon_Hands, the bows and arrows
    3e. create_chase              DA_Chase_CH01_NightShift (Act 1's opening chase, planned from the same
                                  OpenStreetMap records as the city; skipped until they exist), the dumpster,
                                  vent and bulkhead meshes (after the world blueprints' BP_Thug and NS_PaperBurst)
    3f. create_boss               DA_Boss_CH04_Tomas (Act 1's boss and the roof he is fought on, planned from the
                                  same records), BP_Boss_Tomas and the arena's greybox meshes (after the chase,
                                  whose roofs it leaves alone, and the weapon data's confetti arrow)
    3g. create_site               DA_Site_CH02_ToyDrive (chapter 2's toy drive on Avenue B, planned from the records),
                                  BP_Thug_Reindeer, BP_Pickup_ToySack and the site kit (after the boss kit it reuses)
    3h. create_grotto             DA_Site_CH03_Grotto, DA_Site_CH03_GrottoInside, DA_Boss_CH03_Santa (chapter 3's grotto,
                                  planned from the records and Tools/Interiors/Grotto.json), BP_Thug_Elf, BP_Boss_Santa
                                  and the grotto kit (after the site it keeps clear of); run again after the interiors
                                  so its assets can name L_Int_Grotto
    4. create_mission_data        DA_CH01_NightShift to DA_CH04_SocialClub (after the chase, the sites and the bosses
                                  they name)
    4b. create_partner            BP_Clint, ST_Partner, BP_PartnerController, DT_Dialogue (after the
                                  weapon data, for DA_Bow_Clint)
    4c. create_enemies            ST_Thug, EQS_CoverPoints (wired into BP_Thug) and BP_Archer (after
                                  the world blueprints and the weapon data)
    4d. create_bow_ik             ABP_BowIK_Post(_Thug), the bow hands post-process AnimBPs, set on
                                  BP_Kate, BP_Clint and BP_Archer (after the partner and the enemies)
    4d1. create_kate_look         Kate drawn as Paragon's Sparrow over the hidden mannequin: IK rig,
                                  retargeter, retarget AnimBP, purple instances, BP_Kate.BodyLook
                                  (skipped, one line, when Sparrow is not in Content; BP_Kate is left to
                                  import_bodies while the built Kate is on disk)
    4d1b. import_bodies           the thugs', the heavy's and Clint's bodies and Lucky's mesh from Quaternius's CC0
                                  packs outside the repo (HAWKEYE_ASSETS_ROOT): import, materials, retargets from
                                  the mannequins, BodyLook on BP_Thug, BP_Thug_Heavy and BP_Clint, Kate's built suit on
                                  the female body and BP_Kate (Sparrow back on her if it fails) (skipped, one line,
                                  when the packs are not there; after the enemies, whose children it keeps on theirs)
    4d1b2. import_pistol          the gunner's pistol model (SM_Pistol, two material instances) from
                                  HAWKEYE_ASSETS_ROOT/built/props, built by Tools/Blender/build_pistol.py (skipped, one
                                  line, when not built: AThugCharacter keeps its slab of engine cubes)
    4d1c. import_authored_clips   the get-ups and hit reactions Tools/Blender/build_clips.py keys on the drivers'
                                  skeletons, from outside the repo (HAWKEYE_ASSETS_ROOT/built/clips): FBX import, retarget,
                                  AM_ montages, through import_combat_anims (skipped, one line each, when not built)
    4d1d. create_traversal_anims  the Game Animation Sample's landing clips (stand, walk, run, sprint, light and heavy, the
                                  roll, the stumble) and fall loop, copied in place and made AM_ montages in the combat
                                  folder, for the roles LandStandLight .. FallLoop (skipped, one line, without the sample)
    4d2. create_combat_anims      DA_AnimSet_Kate/_Clint/_Thug/_Archer filled from whatever AM_ combat
                                  montages Tools/import-anims.ps1 has made (none on a fresh clone), set
                                  on BP_Kate, BP_Clint, BP_Thug and BP_Archer (after the bow IK graph,
                                  whose slots the clips play in)
    4e. apply_audio_defaults      (create_blueprints) the sounds on BP_HawkeyeCharacter, BP_Thug,
                                  BP_HawkeyePlayerController and the trick arrows' data assets
    4f. apply_vfx_defaults        (create_blueprints) the effects on the same classes and data assets
    4g. create_grapple_rope       M_GrappleRope (the rope's material) and the grapple shot switched on for BP_HawkeyeCharacter
    5. fixup_redirectors          resave past any redirector the GASP copy brought in, then
                                  delete it
    5b. create_narrative          DT_Messages, DT_DialogueSequences, L_Scene_Placeholder and its game
                                  mode, DA_FB00_Placeholder (after the mission data and the partner's
                                  DT_Dialogue); it opens its own map, so it runs just before the city
    5c. create_challenges         the side challenges (DA_Challenge_*) under /Game/Challenges, planned
                                  from the same OpenStreetMap records the city is (skipped, like the
                                  city, until the records exist); generate_city places their pedestals
    5d. create_crimes            the street crimes (DA_Crime_*) under /Game/Crimes and BP_Civilian, the
                                  mugging's victim; generate_city places the City_CrimeSpot_ spots they
                                  start at, planned by create_crimes from the same records
    5e. generate_interior         every chapter interior, L_Int_<Name>, from its layout in Tools/Interiors/
                                  (BP_GameMode_Interior, the M_Int* materials); before the city, whose
                                  City_InteriorEntrance_ doors point at them
    5f. create_grotto             again: the grotto's sites and boss name L_Int_Grotto once it exists
    6. generate_city              L_District_EastVillage from OpenStreetMap, after everything
                                  else and only when Tools/Data/osm/east_village.buildings.json
                                  exists (Tools/fetch-osm.ps1 writes it); with it the hero block's
                                  December dressing from Tools/Data/dressing/ (_dressing_build.py)

Run headless:

    UnrealEditor-Cmd.exe Hawkeye.uproject -run=pythonscript ^
        -script="Tools\\Editor\\create_all.py" -unattended -nullrhi -nosplash -nop4 -stdout

or via Tools\\create-content.ps1. Every step is idempotent, so re-running only fills gaps.
"""

import os
import sys
import traceback

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import _common as c  # noqa: E402

# (title, module, function). The function defaults to run().
STEPS = [
    ("input assets", "create_input_assets"),
    ("audio", "create_audio"),
    ("vfx", "create_vfx"),
    ("gasp import", "import_gasp"),
    ("blueprints", "create_blueprints"),
    ("materials", "_materials"),
    ("world blueprints", "create_world_blueprints"),
    ("weapon data", "create_weapon_data"),
    ("chase", "create_chase"),
    ("boss", "create_boss"),
    ("site", "create_site"),
    ("grotto", "create_grotto"),
    ("mission data", "create_mission_data"),
    ("partner", "create_partner"),
    ("enemies", "create_enemies"),
    ("combat data", "create_combat_data"),
    ("bow ik", "create_bow_ik"),
    ("kate look", "create_kate_look"),
    ("bodies", "import_bodies"),
    ("pistol", "import_pistol"),
    ("authored clips", "import_authored_clips"),
    ("traversal anims", "create_traversal_anims"),
    ("combat anims", "create_combat_anims"),
    ("audio defaults", "create_blueprints", "apply_audio_defaults"),
    ("vfx defaults", "create_blueprints", "apply_vfx_defaults"),
    ("grapple rope", "create_grapple_rope"),
    ("fix up redirectors", "fixup_redirectors"),
    ("narrative", "create_narrative"),
    ("challenges", "create_challenges"),
    ("crimes", "create_crimes"),
    ("interiors", "generate_interior"),
    ("grotto maps", "create_grotto"),
    ("city", "generate_city"),
]

# Module names to leave out of this run, comma separated, e.g. HAWKEYE_SKIP_STEPS=generate_city.
SKIP_STEPS = set(
    name.strip() for name in os.environ.get("HAWKEYE_SKIP_STEPS", "").split(",") if name.strip())

# Step titles to run, comma separated, and nothing else (Tools\create-content.ps1 -Only; the gate uses it to redo just
# the steps a changed script feeds). Every step is idempotent, so a subset leaves the rest as it was.
ONLY_STEPS = set(
    name.strip().lower() for name in os.environ.get("HAWKEYE_ONLY_STEPS", "").split(",") if name.strip())

# Steps that need downloaded data: skipped (not failed) until the file exists.
_OSM_RECORDS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                            "Data", "osm", "east_village.buildings.json")
STEP_REQUIRES = {
    "create_chase": _OSM_RECORDS,
    "create_boss": _OSM_RECORDS,
    "create_site": _OSM_RECORDS,
    "create_challenges": _OSM_RECORDS,
    "generate_city": _OSM_RECORDS,
}


def main():
    c.reset_summary()
    unreal.log("[Hawkeye] ==== creating starter content ====")

    failures = []
    unknown = ONLY_STEPS - set(step[0].lower() for step in STEPS)
    if unknown:
        unreal.log_error("[Hawkeye] FAILED   HAWKEYE_ONLY_STEPS names no step: " + ", ".join(sorted(unknown)))
        failures.append("HAWKEYE_ONLY_STEPS")
    for step in STEPS:
        title, module_name = step[0], step[1]
        function_name = step[2] if len(step) > 2 else "run"
        if ONLY_STEPS and title.lower() not in ONLY_STEPS:
            continue
        unreal.log("[Hawkeye] ---- {0} ----".format(title))
        if module_name in SKIP_STEPS:
            c.log("skipped", title, "HAWKEYE_SKIP_STEPS")
            continue
        required = STEP_REQUIRES.get(module_name)
        if required and not os.path.exists(required):
            c.log("skipped", title, "missing " + required)
            continue
        try:
            module = __import__(module_name)
            getattr(module, function_name)()
        except Exception as exc:  # noqa: BLE001 - one broken step must not stop the rest
            failures.append(title)
            unreal.log_error(
                "[Hawkeye] FAILED   step '{0}' ({1}: {2})".format(title, type(exc).__name__, exc)
            )
            unreal.log_error(traceback.format_exc())

    unreal.log("[Hawkeye] ==== summary ====")
    for action, path, extra in c.summary():
        unreal.log("[Hawkeye] {0:<8} {1}{2}".format(action, path, "  (" + extra + ")" if extra else ""))

    counts = c.print_summary("content creation complete")
    if failures:
        unreal.log_error("[Hawkeye] steps that raised: " + ", ".join(failures))
    if counts.get("FAILED"):
        unreal.log_error("[Hawkeye] {0} asset(s) failed".format(counts["FAILED"]))
    return counts


main()

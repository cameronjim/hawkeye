# Combat plan

Written 2026-11-30 against `main` at `6c082d2`. Merged from two independent reports, `REPORT_COMBAT_FABLE.md` (F) and
`REPORT_COMBAT_ASTRA.md` (A), after checking what each says about this codebase against the source. No game code was changed
to write this.

How to read it:

1. **The plan** (C1 to C20). Each phase is sized for one focused session.
2. **Decisions**: all made; none are open.
3. **Where the reports agree and conflict**, and which side this plan takes.
4. **Claim check**: every codebase claim in both reports, marked CONFIRMED, WRONG or UNVERIFIABLE.

Every starting value below is an estimate to tune unless it says "current" (read from the source at the line given) or
"sourced". Neither report found a studio-published number for Insomniac's buffer, parry window, token counts, hit-stop or bow.
Nothing here was observed in a running game; C2 exists to fix that before the first behaviour change.

---

## 1. The plan

Rules for every phase: C++ changes build and pass `Tools\gate.ps1` before commit; anything with rules gets an automation
test; existing combat tests keep passing or are changed on purpose and named in the commit; tune on Normal difficulty;
finish with five minutes of play in the current block.

Dependency order: C1 and C2 first. C3 before anything that adds tuning. C4 to C7 (the enemy and contact fixes) do not need
C8 and C9 (the player action owner) and can go first, which puts the three confirmed defects ahead of the largest refactor.

### C1. Combat overlay

**Goal.** See why an exchange went wrong: what Kate is doing, which presses were dropped and why, who she is aimed at, what
each thug is doing and who holds a token. No behaviour changes.

**Files.**
- New `Source/Hawkeye/Combat/CombatDebug.h/.cpp`: pure text and timeline formatting, with a test in `Source/Hawkeye/Tests/`.
- `Source/Hawkeye/Player/HawkeyeCharacter.cpp`: a reason code on every early return in `StartMelee` (:2335), `TryParry`
  (:2866), `TryFinisher` (:2931), `TryDodge` (:2988) and `Input_FirePressed` (:3892), kept in a ring of the last 8 presses.
- `Source/Hawkeye/UI/HawkeyeHudWidget.cpp` or the HUD canvas: draw it under `hawkeye.DebugCombat` (0 off, 1 Kate, 2 Kate and
  thugs).
- `Source/Hawkeye/Combat/CombatTokenSubsystem.cpp`: `hawkeye.DebugTokens` draws every registered attacker every frame, with
  cooldown and budget size, not only on frames he asks (:12).
- A console command `hawkeye.SpawnDuel <weapon> <count>` that stands thugs in front of Kate, so a test fight is one line.

**Starting values.** Input history 8 presses; thug page covers 15 m; overlay cost under 0.5 ms with ten thugs.

**Check by playing.** Press light during your own wind-up: the history shows `refused: own windup`. Punch a thug: page 2
shows his state path change. Knock one down and punch him: the target line says `downed, forgiven`.

### C2. Baseline session

**Goal.** Replace inference with observation before changing behaviour. This is a play session with the overlay on, not a
coding session.

**Files.** A new note in `docs/playtests/`. One addition to `claude-docs/animation.md` recording the slot finding.

**What to record.**
- Does a thug who walks away show `Stunned` then `HoldRing` or `BackOff`, with no token? (confirms 3.1 below)
- Do Kate's strike and hit-reaction montages show at full weight? Use `ShowDebug Animation` on Kate. If the Game Animation
  Sample's Default Slot is weighted down, that is a shared cause of "shallow strikes" and "no reaction when hit", and C10 and
  C13 change shape.
- Which difficulty you have been playing on. On Story a fist does 9 damage and can never stagger Kate.
- With two melee thugs, how many tokens are out at once.
- Open the Rewind Debugger and scrub one missed parry.

**Check by playing.** The note answers each line above with what you saw. Open item 3 in section 2 is settled from it.

### C3. Tuning into data assets

**Goal.** Change a combat number in the editor and feel it on the next play, with no rebuild.

**Files.**
- New `Source/Hawkeye/Combat/CombatMoveSet.h/.cpp`: `UCombatMoveSet` (primary data asset) holding Kate's light, follow,
  finish and heavy attacks, combo, parry, dodge, buffer, hold and assist tuning now set in the constructor
  (`HawkeyeCharacter.cpp:171-221`) and declared at `HawkeyeCharacter.h:1474-1625`.
- New `Source/Hawkeye/World/ThugCombatProfile.h/.cpp`: `UThugCombatProfile` holding stagger, ring distance, back-off,
  cooldown, wind-ups and telegraph values from `ThugCharacter.h` and `ThugAIController.h`.
- New `Tools/Editor/create_combat_data.py`, added to `create_all.py`: creates `DA_MoveSet_Kate`, `DA_MoveSet_Clint` and one
  profile per thug type from `Tools/Data/Combat/tuning.json`, which starts as today's C++ values.
- New `Tools/Editor/export_combat_tuning.py`: writes the assets' current values back to that JSON, so what you tuned in
  the editor is what a fresh clone builds (decision 7).
- `HawkeyeCharacter.cpp`, `ThugCharacter.cpp`, `ThugAIController.cpp`: read the asset, fall back to the constructor value.

**Starting values.** None change. The assets equal today's defaults, asserted by a test.

**Check by playing.** Set `StaggerSeconds` to 2 in `DA_ThugProfile_Fists`, press Play, punch a thug, see him held for two
seconds. Run the export, then `create_all.py`, and confirm the 2 is still there. Set it back.

### C4. Punches land on bodies

**Goal.** Fix "enemy can fall and we are still punching nothing but it registers". A standing strike can no longer damage a
thug who is down or getting up.

**Seen in the C2 session.** It did not reproduce: downed thugs could not be hit. Start by finding the case that does (a
ragdoll knockdown against a clip knockdown, a thug getting up, a thug knocked down mid-swing) with the overlay's target
line and forgiven count, and fix what is found. If nothing reproduces, keep only the tests.

**Files.**
- `HawkeyeCharacter.cpp:2568`: `FindMeleeAssistTarget` skips knocked-down thugs for light and heavy picks.
- `Source/Hawkeye/Combat/MeleeComponent.cpp`: `FindForgivenTarget` (:1113-1137) refuses a target that is down or getting up;
  the contact plan (:347-354) no longer aims at a downed thug's capsule; the limb sweep (:625-635) does not count a downed
  thug's capsule; posture is checked again just before damage (:1186).
- `HawkeyeCharacter.cpp`: a light press with only a downed thug in reach starts the finisher when it is open.
- Tests: `Hawkeye.Melee.NoHitOnDownedFromStanding`, `Hawkeye.Melee.NoForgivenessOnDowned`, and one where the thug is knocked
  down after the pick but before the active frames.

**Starting values.** Forgiveness on standing targets unchanged (reach 234 cm, 30 degrees), pending open item 3.

**Check by playing.** Heavy a thug to the floor and mash light: no damage number moves, no hit sound, no hit-stop, and the
overlay shows `no target: downed` or the finisher starting. Have Clint knock your target down mid-swing: your punch whiffs.

### C5. Thugs stay in the fight

**Goal.** Fix "enemies turn away or walk away mid fight while I'm punching them".

**Seen in the C2 session (docs/playtests/2026-12-01-combat-baseline.md).** The thug walking away read
`Reposition > BackAway`: the gunner's retreat, and most street thugs are gunners. So the first change here is the
gunner: one being punched, or with Kate inside his crowd distance, does not walk off. He holds his ground facing her and
answers at close range (a shove or pistol whip through the melee component, on a melee token), and backs away only when
she has not hit him for `PressedMemory`. The melee ring changes below still stand; that chain was not observed.

**Files.**
- `Source/Hawkeye/Settings/DifficultySubsystem.cpp:37`: the group share rises so two melee attackers on Normal may both
  hold a token (decision 11).
- `Source/Hawkeye/World/ThugAIController.cpp`: reset `SwingsSinceBackOff` on stagger so a hit thug never leaves a stagger
  into `BackOff` (:905); a swing cancelled by a stagger applies the melee cooldown (today only `FinishSwing` does, :1944).
- `Source/Hawkeye/World/ThugTreeBuilder.cpp` (:254-266) and `ThugMeleeTasks.h/.cpp`: a new `Pressed` state under
  `Attack > Melee`, entered when Kate has hit him within `PressedMemory` and is within `PressedRadius`. He holds his ground
  facing her and does not walk to the ring.
- `ThugAIController.cpp` `CircleTarget` (:1921-1942) and `StartBackOff` (:1951-1973): shorter ring, shorter back-off, and
  facing her on arrival by turning at a rate, not the one-frame snap in `FaceTarget` (:1980-1991).
- `Tools/Editor/create_enemies.py` rebuilds `ST_Thug`. Tests in `ThugTreeTest.cpp`.

**Starting values.** `PressedRadius` 250 cm; `PressedMemory` 1.5 s; ring distance 220 cm (current 300,
`ThugAIController.h:236`); back-off 120 cm after 3 swings (current 200 after 2, `:224-228`); turn rate 540 deg/s (current
360, `ThugCharacter.cpp:260`).

**Check by playing.** Punch one fists thug five times: page 2 never shows `HoldRing` or `BackOff` and you never see his back.
Stop attacking and step away: he resumes circling.

**Known limit.** Thugs have one walk clip and turn to face travel on purpose, because a forward walk played sideways looked
wrong (`ThugCharacter.cpp:253-258`). This phase removes the walks; C6 adds the steps that let him move while facing you.

### C6. Thug footwork

**Goal.** A thug can shift a step back or sideways while facing Kate, so repositioning stops reading as leaving.

**Files.**
- `Tools/Blender/build_clips.py` and `Tools/Data/Anims/manifest.json`: three clips on the thug rig, `Step_Back`, `Step_Left`,
  `Step_Right`.
- `Source/Hawkeye/Combat/CombatAnimSet.h`: roles `StepBack`, `StepLeft`, `StepRight`; `Tools/Editor/create_combat_anims.py`
  `ROLES`.
- `ThugAIController.cpp`: moves under 150 cm while Alerted play a step with the body held facing the target; longer moves
  keep today's walk.

**Starting values.** Step 60 to 80 cm over 0.4 s, in place with the capsule moved by code; a ring fidget every 1.5 to 3 s.

**Check by playing.** Stand in front of a waiting thug: he shuffles and resets his guard, always facing you. No moonwalking.

### C7. Daze

**Goal.** "When an opponent is hit once they are almost stunned for a sec and cannot hit back right away, and it shows."

**Files.**
- `ThugTreeBuilder.cpp`, `ThugStateTreeNodes.h/.cpp`: a `Dazed` state after a stagger ends: own loop clip, faces Kate, asks
  for no token, then a lockout before his next wind-up.
- `build_clips.py`, `manifest.json`, `CombatAnimSet.h`: role `Dazed` (a loop: guard dropped, head rolling, one unsteady
  foot).
- `UThugCombatProfile`: the numbers.

**Starting values.** Flinch 0.35 s (current stagger 0.5, `ThugCharacter.h:617`); daze 1.0 s; lockout after daze 0.4 s; a
thug cannot be dazed again for 4 s, so strings flinch him without stunlocking; the heavy needs 3 lights.

**Check by playing.** Jab a lone thug once and wait: he is visibly dazed for about a second and his next wind-up starts
about 1.7 s after your hit (today about 0.5 s). Keep jabbing: he flinches each time but the daze does not restart.

### C8. Squad alert

**Goal.** "If one enemy detects me, all in the same area should detect me as well."

**Seen in the C2 session.** A thug with his back turned is not alerted by the fight behind him, and hitting one thug
leaves another oblivious when Kate is out of his sight. So the alert must not depend on sight at all: it travels as a
shout, by the hearing rules (`HawkeyeThugHearing`: walls and closed doors stop it), not by the eye-to-eye line it uses
today, and a thug who is hit alerts his crew at once, with no delay.

**Files.**
- `ThugAIController.cpp` `UpdateSquadAlert` and `ReceiveSquadAlert` (:689-752): recipients go to Alerted with Kate as
  target and her last known position, after a bark. The alert is sent when the thug goes Alerted, on a world timer, so it
  still fires if he dies inside the delay (today unpossessing clears it, :355-367).
- `MeleeComponent.cpp`, `WeaponComponent.cpp`, `ThugCharacter.cpp`: landed strikes, thug gunshots and hurt cries call
  `MakeNoise`. Today only the takedown, footsteps and the arrow switch do.
- `Source/Hawkeye/Tests/EnemyTypesTest.cpp:506-543`: `Hawkeye.Thug.SquadAlertPropagation` is changed on purpose.

**Starting values.** Delay 0.4 s (current 1.5, `ThugAIController.h:198`); radius 1500 cm from the alerter, same
`AlertGroup`, no chaining (current); recipients still need their own line of sight to shoot; sight confirm 0.3 s once the
group is alerted (current 0.6, `:75`).

**Check by playing.** Get seen by one thug in a group of four: within a second page 2 shows all four `Alerted` and the ones
without sight are running to where you were. Kill the spotter instantly: the others are still alerted.

### C9. One owner for what Kate is doing

**Goal.** One answer to "can she do this now, and if not, why", in place of five separate guard lists that already disagree
(the dodge does not check downed or drawing; melee and parry do).

**Files.**
- New `Source/Hawkeye/Combat/CombatActionComponent.h/.cpp`: `ECombatAction` (Free, Startup, Active, Recovery, Dodge, Parry,
  Staggered, Drawing, Finisher, Takedown, Downed, Locked), `CanStart(Action)` returning a reason, `Cancel(Reason)`. It
  derives state from the existing components at first; `UMeleeComponent`, `UBowComponent`, `UFinisherComponent` and
  `UTakedownComponent` keep their mechanics.
- `HawkeyeCharacter.cpp`: the five guards call `CanStart`. An `Active` phase is reported between wind-up and recovery
  (`EMeleePhase` has none, `MeleeComponent.h:131-139`).
- Tests: a table test of every action against every state.

**Starting values.** None; the rules are today's, with the dodge given the downed check it lacks.

**Check by playing.** The game plays as before. The overlay's state line now comes from the component, and every refusal
names one reason from one list.

### C10. Input buffer, cancel rules, dodge on press

**Goal.** Presses are remembered until legal instead of dropped, and the dodge answers on the press.

**Files.**
- New `Source/Hawkeye/Player/HawkeyeInputBuffer.h`: a pure struct, one pending offensive and one pending defensive intent,
  each with a press ID and expiry, timed in real seconds so hit-stop cannot stretch it. Tests.
- `CombatActionComponent`: a cancel table read from `UCombatMoveSet`. Montage callbacks carry an action ID so a late
  blend-out cannot close its successor's hit window.
- `Tools/Editor/create_input_assets.py` and `HawkeyeCharacter.cpp`: a new `IA_Dodge` on B that fires on press (today the
  dodge fires on crouch release, `:2056-2081`); crouch moves off B (open item 14). The combo step survives a dodge.

**Starting values.** Offensive buffer 0.15 s (sourced: Smash Ultimate's 9 frames, a community measurement of another game);
defensive buffer 0.10 s; dodge cancels any standard attack from its first frame (sourced: a design analysis of Marvel's
Spider-Man); dodge cooldown 0.15 s (current 0.8, `HawkeyeCharacter.h:1621`); dodge 300 cm over 0.36 s (current 0.4);
invulnerable for the first 0.20 s (current 0.25, `:1617`); chain held 1.0 s after a dodge; heavy hold 0.2 s (current).

**Check by playing.** Mash light through a wind-up: the history shows `buffered` then `started`, never `refused`. Tap dodge
mid-punch: Kate leaves on that frame. Punch, dodge, punch: the chain counter reads step 2. One press never produces two
actions, and a stale press never fires after a stagger.

### C11. Kate reacts to every hit

**Goal.** "I don't have animations for when enemies hit me."

**Files.**
- `HawkeyeCharacter.cpp` `HandleHealthChanged` (:3150-3162) and `HandleStaggered`: three tiers. Any landed blow, including
  one absorbed by hit grace, plays a flinch that does not take control away. Damage over the stagger threshold plays the
  zone clip. A heavy plays `HitHeavy`.
- `Source/Hawkeye/Combat/HealthComponent.cpp:79-82`: a blow refused by grace reports "landed, no damage" so feedback can
  play.
- `build_clips.py`, `manifest.json`: an upper-body additive `Flinch` per side.
- `Source/Hawkeye/Combat/CombatAnimPlayback.cpp:79-82`: stagger clips start a few frames before their peak with a short
  blend.

**Starting values.** Flinch 15 degrees of head and chest, 0.3 s (current: a 5 degree lean for 0.2 s,
`BowIKAnimInstance.h:239`); stagger clip starts 3 frames before peak with a 0.03 s blend; Kate's physical flinch stays off
(it was disabled for instability, `HawkeyeCharacter.cpp:225-226`).

**Check by playing.** Let two thugs hit you inside half a second: both blows show, even though the second does no damage.
A flinch never stops you dodging.

### C12. Threats you cannot miss

**Goal.** "The indicator is not aggressive enough."

**Files.**
- New `Source/Hawkeye/Combat/ThreatSubsystem.h/.cpp` (world subsystem): listens to `OnAttackWindup` (today only a test
  does) and drives every channel from one progress value bound to the scheduled impact time.
- `Source/Hawkeye/UI/HawkeyeThugOverheadWidget.h/.cpp`: a strike glyph distinct from the alert "!", larger, with a final
  flash; one for archers.
- `Tools/Editor/create_world_blueprints.py` (:63-93): the body emissive ramps with progress instead of stepping.
- `Tools/Editor/create_audio.py` (:481-486): a louder sting with a sharp accent at the answer window.
- HUD: a screen-edge pulse toward off-screen attackers. Controller rumble (none exists in `Source/` today).

**Starting values.** Glyph 48 pt growing 60% (current 36 pt and 30%); emissive 0 to 8 (current a step to 3); audio gain 0.6
(current 0.2); final urgency beat the last 0.15 s; edge pulse the last 0.25 s, or the whole wind-up when off screen; rumble
0.1 to 0.5 over the last 0.3 s; fists wind-up 0.6 s unchanged; off-screen minimum 1.0 s (current, Normal).

**Check by playing.** In a four-thug fight with page 2 off and the sound muted, call out each incoming swing and its side
before it lands. Then with sound on and the attacker behind you.

### C13. Counter

**Goal.** "No parry animation." A parry you can see, with a beat and an opening.

**Files.**
- `HawkeyeCharacter.cpp` `TryParry` (:2866-2916): committed for the deflect; success resolved against the attack's
  scheduled contact time; unblockables refused with a reason.
- `build_clips.py`, `manifest.json`: Kate `Counter` (a bow deflect that moves, then a strike) replacing the untrimmed
  Mixamo `Block` (`manifest.json:198`), and a thug `Parried` rebound that ends in the C7 daze.
- `CombatAnimSet.h`: roles `Counter`, `Parried`. A new `IA_Counter` on LB (decision 1); the parry no longer fires from
  the light button.
- A single owner for global slow motion, so the parry, perfect dodge, finisher and quiver wheel stop overwriting each other
  (`HawkeyeCharacter.cpp:2772-2793`, `FinisherComponent.cpp:207`).

**Starting values.** Counter window the last 0.35 s before impact (current on Normal: the whole telegraph); perfect window
the last 0.2 s (sourced length: Sekiro's 12-frame deflect, a community figure from another game); beat 0.25 s at 0.25
dilation (current 0.067 s at 0.1, `HawkeyeCharacter.h:1517, 1589`); victim dazed 1.5 s (current stagger length, `:1513`).

**Check by playing.** Counter a swing: you see the bow meet it, feel the beat, and the thug reels into a daze you can
punish. Press too early: nothing parries and the history says why.

### C14. Strikes that read, with kicks

**Goal.** "Combat animations are too shallow" and "lots of kicks instead of pure boxing".

**Files.**
- `Tools/Data/Anims/manifest.json` (:184-197): re-trim the lights to keep a visible load; put a kick in the light chain
  (the two imported kicks are unreachable today because Light3 has its own clips, `CombatAnimSet.cpp:85-98`, and the
  authored front kick is `"in_set": false`, `:187`).
- `Tools/Editor/import_combat_anims.py` (:695): blend-in per clip.
- `Tools/Blender/build_clips.py`: re-author the jab with more hip and chest turn if the re-trim is not enough.
- `UCombatMoveSet`: a buffered next strike waits for a minimum follow-through.

**Starting values.** Trim start 0.40 to 0.45 source seconds before the hit (current 0.265); rate 1.0 (current 1.15);
press-to-contact about 0.28 s (current 0.23); blend-in 0.05 s (current 0.1); follow-through shown at least 0.12 s; pelvis
turn 15 to 30 degrees in authored strikes (current jab 11).

**Check by playing.** At `slomo 0.25` each light shows a load, a held contact and some recoil. A full string contains a
kick, every time, on the same step. At full speed it does not feel slower to respond; if it does, keep the long load on the
first strike only.

### C15. Gap closer

**Goal.** "Spider-Man closes the distance on the first attack instead of running up."

**Files.**
- `build_clips.py`, `manifest.json`, `CombatAnimSet.h`: a `LungeStrike` role with a planted drive step.
- `MeleeComponent.cpp` (:372-384) and `Source/Hawkeye/Combat/MeleeRules.cpp`: choose the clip by distance band; the warp
  runs during the approach and ends before contact; the pick range equals the longest band's reach so nothing picked whiffs
  "too far" (today picks reach 350 cm but the slide tops out near 253, `HawkeyeCharacter.h:1566`, `MeleeRules.cpp:181-185`).

**Starting values.** Close strike to 1.4 m; lunge 1.4 to 3.5 m; lunge travel phase 0.2 to 0.3 s with a 60 to 90 cm root
step; closing speed cap 1100 cm/s (current, `MeleeComponent.h:108`). A 5 to 10 m leap is left for later.

**Check by playing.** From 3 m, one press: Kate drives in on a planted foot and connects, feet working, no glide. From 1 m
she does not lunge. Across a gap or through a wall she does not try.

### C16. Impact: one contact, every channel

**Goal.** Hits that feel weighty, and "nice sound effects, clear and not artificial".

**Files.**
- `MeleeComponent.cpp` `DeliverImpact` (:721-766): one contact result drives damage, reaction, hit-stop, sound, effect,
  camera kick and rumble, once per victim per strike.
- `Source/Hawkeye/Combat/HitContactRules.h` (:158-196): hit-stop tiers; the victim shakes during the freeze.
- `Tools/Editor/create_blueprints.py` (:708-711): Kate gets a swing sound (she has none assigned; thugs do).
- `Tools/Editor/create_audio.py` (:443-452): impact sounds built from recorded sources (a low thump, a flesh slap, a sharp
  transient), layered and levelled by script, one set per strike family (decision 6). Sources and licences go in
  `docs/CREDITS.md`.
- `ThugCharacter.cpp` (:677-679, :925): the victim's voice comes a few frames after the impact.

**Starting values.** Hit-stop light 0.06 s (current 0.062), chain ender 0.09 s (current 0.072), heavy 0.11 s (current
0.09), finisher 0.15 s; repeat hits inside 0.15 s get 40% (current); light knock-back 30 cm over 0.15 s (current 18);
lens kick 1.5 cm light, 4 cm heavy (current 0.8 to 2.5); whoosh 0.06 to 0.1 s before contact; victim voice 0.05 s after.

**Check by playing.** With the HUD off, say which thug was hit and from which side. With eyes shut, tell a whiff from a
body hit from a heavy. Hits should not feel sticky in a fast string; if they do, shorten the repeat scale first.

### C17. Ragdolls

**Goal.** "Ragdoll animations are still not consistent."

**Files.**
- `ThugCharacter.cpp` (:1043-1091): every fall uses the knockout model in
  `Source/Hawkeye/Combat/HitReactionComponent.cpp` (:724-817), not the separate flat-velocity knockdown ragdoll; clip or
  ragdoll is chosen by the attack's data, not by a launch-speed threshold (`ThugCharacter.h:651`).
- `ThugCharacter.cpp` (:1093-1104): get-up waits for the body to settle.
- `Source/Hawkeye/Combat/HitContactRules.cpp` (:397-400): back or front with a dead band.
- `Config/DefaultEngine.ini`: physics substepping, with the reason in the commit.
- A back-hit `HitBackStumble` clip replacing the borrowed one (`manifest.json:230`).

**Starting values.** Get-up when the pelvis is under 10 cm/s for 0.3 s, minimum 1.5 s, maximum 4 s (current: a fixed 3 s);
dead band 0.3; substep 1/60 s, up to 4; stumble 40 to 70 cm forward over 0.5 s with one catch step.

**Check by playing.** Knock the same thug down ten times with the heavy, a near blast and an arrow: the log names one path
and the falls look like one family. Repeat on a curb, stairs and against a wall. Hit one from behind: he stumbles forward
and keeps his feet.

### C18. Bow: true and felt

**Goal.** "Ranged shots that feel precise and powerful."

**Files.**
- `Source/Hawkeye/Combat/BowComponent.cpp` `FireArrow` (:525-589): ammunition, the release sound and `OnArrowFired` only
  when the projectile actually spawned. Today the arrow is spent first (:542) and the sound and event sit outside the
  spawn check (:564-584), so a failed spawn looks and sounds like a shot.
- `Tools/Editor/create_weapon_data.py` and `Source/Hawkeye/Combat/ArrowDefinition.h`: a gravity scale per arrow type
  (decision 8).
- `Source/Hawkeye/Combat/ArrowProjectile.cpp` (:470-521): an arrow hit sends the C16 contact result: a short freeze on the
  victim only, a reaction by charge.
- `Source/Hawkeye/UI/HawkeyeHudWidget.cpp:431`: a distinct headshot marker and sound (the handler ignores `bHeadshot`).
- `Tools/Editor/create_weapon_data.py` (:91-107): draw and spread.

**Starting values.** Full draw 0.65 s (current 0.8); minimum loose 25% of draw (current); full-draw spread 0 degrees
(current 0.5); speed 6000 cm/s (current); gravity scale 0.5 on standard arrows (current 1.0); arrow freeze on the victim 0.05 s, 0.08 s for a full-draw headshot; a click and
reticle tighten at full draw.

**Check by playing.** Twenty full-draw shots at a mark 20 m away with assist off land in one tight group a little under
the reticle, the same place every time. A headshot looks and sounds
different from a body hit. Fire into a railing at your elbow: one arrow spent, and it hits the railing, not the target.

### C19. Arrows inside the brawl

**Goal.** "He also has webs; our arrows and trick arrows can do that."

**Files.**
- `create_input_assets.py`, `HawkeyeCharacter.cpp`, `BowComponent.cpp`: a quick shot on RB that auto-targets
  and fires a partial-draw arrow. Cancel table: from the end of any strike's active frames, and into a dodge from release.
  Today a fire press during a strike is dropped (`HawkeyeCharacter.cpp:3892`).
- `Source/Hawkeye/Combat/ArrowEffects/HeldEffect.cpp` and `BolaEffect.cpp`: putty and bola put the thug into the C7 daze
  and release his token.

**Starting values.** Press to arrow 0.15 s; draw fraction 0.5; targeting prefers the stick direction, then the camera, and
skips your current melee target unless he is alone.

**Check by playing.** Mid-string, tap quick shot at a second thug, then dodge: all three happen without a dropped press.
Putty one thug, fight another, come back: the first is still held and visibly struggling.

### C20. Dodge through, Clint, crowd review

**Goal.** "Go underneath the opponent to chain combo moves", then a full encounter that holds together.

**Files.**
- `HawkeyeCharacter.cpp` `TryDodge` (:2984-3048): when the dodge runs into an attacking thug, a `DodgeUnder` clip, his
  capsule ignored for the travel only, a swept exit behind him, and a strike out of the dodge that keeps the chain.
- `Source/Hawkeye/Partner/HawkeyePartnerController.cpp`: Clint prefers thugs Kate is not hitting and does not knock down
  the one she has committed to.
- Token review from the overlay: does two-at-once on Normal hold up in a crowd of five.
- `Source/Hawkeye/Player/CameraRules.cpp`: ease the fight camera out when a second active threat would leave the frame.

**Starting values.** `DodgeUnder` travel 300 to 400 cm with the pelvis under 50 cm for 0.15 to 0.25 s; strike accepted in
the last 0.15 s of a dodge; perfect dodge in the last 0.2 s before impact gives 0.3 s of slow motion and a 0.5 s pause on
the attacker; camera up to 50 cm farther over 0.25 s.

**Check by playing.** HUD off, one run: lunge in, jab, read a swing, dodge under it, kick him from behind, quick-shot a
second thug, return to the first. Repeat by a wall and with Clint on. The plain dodge still works when there is no room.

---

## 2. Decisions

### Made on 2026-11-30

| # | Subject | Decision | Lands in |
|---|---|---|---|
| 1 | Counter input | Its own button: LB on an Xbox pad. The parry leaves the light button. | C13 |
| 2 | Dodge input | Its own button, on press: B on an Xbox pad. No crouch-tap alias. | C10 |
| 4 | Alert reach | Same crew within 15 m of the spotter, no chaining. The radius is a tuning value to play with. | C8 |
| 5 | Daze | One second on the first hit, then not again for 4 s. | C7 |
| 6 | Impact sounds | Best result over speed: recorded sources layered by script, not synthesis. Synthesized tones are the reason the current hits sound artificial, and no amount of tuning changes what they are. | C16 |
| 7 | Editor tuning and scripts | Best result over speed: tune in the editor (live, in play), and an export script writes the tuned values to a JSON file under `Tools/Data/` that the create script reads. Tuning is fast, and a fresh clone rebuilds the same numbers. | C3 |
| 8 | Arrow drop | Minor: some drop, not much. Gravity scale 0.5 on standard arrows (current 1.0), no launch compensation, trick arrows keep their arcs. At full draw that is about 27 cm of drop at 20 m, against 54 cm today. | C18 |
| 9 | Quick shot | Yes, with auto-targeting: RB on an Xbox pad. | C19 |
| 10 | Exaggeration | As far as the literature says Insomniac and its peers go: readable over realistic, enemy reactions pushed past real (large pose changes), the player's strikes with a clear load, contact and recoil. The sources give this in words, not degrees, so the pose numbers in C14 stay estimates to judge by eye. | C14, C16 |
| 11 | Two attackers on Normal | Both may hold a token; the existing impact spacing keeps their blows apart. | C5 |
| 12 | Order | As written. | |

### Also decided on 2026-11-30

3. **Near-misses: do what Insomniac does.** No source found says whether Marvel's Spider-Man counts a strike whose limb
   passes beside the body. What the sources do say points one way: Insomniac aligns Spider-Man to his target on the fly
   with sync joints and anchors, and makes his started attacks hard to interrupt, which is a game built to make a committed
   strike connect. Taking that as the intent (my inference, not a sourced fact), forgiveness stays for standing thugs and
   the aim is to need it less: C15's warp should put the fist on the body so the overlay's `forgiven` count falls toward
   zero. It is removed for thugs on the floor in C4.
13. **Tracking.** The research documents are committed (not pushed).

The button layout below is decided too.

14. **Three buttons are already taken.** The buttons chosen above have jobs today
    (`Tools/Editor/create_input_assets.py:139-159`):
    - **B is crouch**, and the slide. Crouch needs a new home.
    - **LB is switch character** (Kate and Clint).
    - **RB is the grapple.**
    The pad has no free button: the D-pad is taken too (left and right cycle arrows, up and down are the map and phone on
    a hold and arrow slots 1 and 2 on a tap, `:152-156`), R3 is the partner mark, View is the inventory. Three new actions
    need three displaced ones to move. **Decided 2026-11-30 (no longer open); lands in C10, C13 and C19:**
    - Crouch moves to a click of the right stick (R3).
    - The partner mark that R3 displaces moves to a tap of View; the inventory opens on a hold of View.
    - Switch character moves to a tap of D-pad down, replacing the "select grapple arrow" shortcut there (left and right
      still reach every arrow).
    - RB fires the grapple when a grapple marker is on screen and no thug is alerted, and the quick shot otherwise.

---

## 3. Where the reports agree and conflict

### Agreed, adopted

| Subject | Both say |
|---|---|
| Engine architecture | Keep C++ components, montages, StateTrees. No Gameplay Ability System, no motion matching for attacks. |
| Player action owner | One component answers what Kate may do and why; existing components become executors. |
| Tooling first | An on-screen overlay and data assets before behaviour changes. |
| Downed targets | A standing punch must not damage a thug on the floor. Both cite `MeleeComponent.cpp:347, 629, 1113-1137` and `HawkeyeCharacter.cpp:2568`. |
| Squad alert | Recipients only become Suspicious today; they should join the fight. |
| Dodge | Its own action, firing on press. |
| Kate's hit reactions | Blocked by the stagger threshold and hit grace; every landed hit needs a visible response that does not take control. |
| Kicks | Present in the data, unreachable in the light chain. |
| Sound | Synthesized and undifferentiated; contact sound must follow an accepted hit. |
| Tokens | Not shown to be broken; the problem is that nobody can see them. |
| Numbers | No studio-published timing values exist for these games; start from estimates and tune. |

### Conflicts

| Subject | F | A | Taken here, and why |
|---|---|---|---|
| Why thugs walk away | The stagger strips his token and the tree sends him to a ring 300 cm out, back turned. | Several mechanisms exist (ring facing, back-off, gunner retreat, retarget to Clint); which one fired is unproven. | F's chain is confirmed in the source step by step, but A is right that nothing was observed. C2 checks it; C5 fixes the chain and A's back-off case together. |
| Order | Player state, then AI, then contact. | Duel contact first, crowd last. | Contact and AI fixes first (C4 to C8): they are the confirmed defects and do not depend on the refactor. Then the player owner. |
| Phase size | 8 large phases. | 7 large phases. | 20 small ones, as asked. |
| Forgiveness | Keep, exclude downed. | Remove for standing attacks. | Keep for now. The code added it on purpose and the 2026-11-11 audit measured limb gaps of 0 to 16 cm; removing it risks near-misses on retarget error. Open item 3. |
| Timing source | Poll montage position against data; notifies are only aids. | One source; generate or validate notifies; tag callbacks with an action ID. | A's. The notifies drive today's tests; an action ID fixes the stale-callback risk at lower cost. Revisit if the overlay shows missed notifies. |
| Data shape | One move set per character, thug profiles, impact tuning, difficulty asset. | A feel profile plus one asset per move; scripts must preserve edits. | F's shape (fewer assets, matches the data-asset seam already named in `claude-docs/architecture.md`) with A's rule that scripts never overwrite tuning. The difficulty table stays in code for now. |
| Counter | Dedicated button. | Stay on the light button. | F's, by your decision 1. |
| Crouch-tap dodge | Remove. | Keep as an alias. | Remove, by your decision 2; it is why the dodge waits for a release. |
| Daze | Flinch 0.35 s, daze 1.0 s. | Keep 0.5 s; warns of stunlock. | F's, because your notes ask for it, with a 4 s re-daze guard for A's concern. |
| Hit-stop | 67 / 130 / 180 ms. | 50 / 80 ms. | Between: 60 / 110 / 150. A is right that long freezes in a crowd feel sticky; F is right that heavies need separation from lights. |
| Token budget | Raise two-attacker budget to 2. | Observe first. | F's, by your decision 11. |
| Alert reach | 20 m, chains. | 15 m route, no chain, own sight to attack. | A's. Your note says "not too far away". |
| Bow flight | Gravity 0.35. | Gravity 1.0, solved launch, predicted reticle. | Nearer F's, by your decision 8: gravity 0.5 on standard arrows, a small visible drop, no compensation. |
| Bow draw | 0.65 s, minimum 25%. | 0.60 s, minimum 0.10 s. | 0.65 s and 25%; a 0.1 s minimum makes the quick shot redundant. |
| Quick shot | Dedicated button. | Not proposed; test draw-to-defence transitions. | F's, since your notes ask for web-like arrows mid-fight. A's failed-spawn fix goes first (C18). |
| Thug facing | Controller focus while Alerted. | Strafe locomotion, possibly matched. | Neither as written: thugs have one walk clip and the source says sideways walking looked wrong. Short authored steps (C6). |
| Test arena | The current block. | A fixed arena with wall, step and Clint toggle. | A spawn command in the current block. Nothing is hand-placed in this project. |
| Clint | Not covered. | Reserve Kate's target, prefer free thugs. | A's, in C20. |
| Camera shake | Engine shake assets for heavies. | 2 and 5 cm kicks, aim ray untouched. | A's sizes on the existing lens kick; no new shake system. |

---

## 4. Claim check

Each row is a claim one report makes about this repository, checked against the file. Line numbers are at `6c082d2`.
CONFIRMED means the cited lines say it. UNVERIFIABLE means it depends on a running game, a binary asset or footage.
Paths in these tables are relative to `Source/Hawkeye/` unless they begin with `Tools/`, `Config/` or `docs/`.

### FABLE

| # | Claim | Verdict |
|---|---|---|
| F1 | Light attack does 15 and staggers (`Player/HawkeyeCharacter.cpp:171-178`); thug stagger threshold 10 (`Combat/HealthComponent.h:58`) | CONFIRMED |
| F2 | Stagger 0.5 s, cancels his swing, stops movement (`World/ThugCharacter.h:617`, `.cpp:924-937`) | CONFIRMED |
| F3 | Leaving Attack releases his token (`World/ThugStateTreeNodes.cpp:151-159`) | CONFIRMED |
| F4 | Melee subtree is BackOff, Swing, HoldRing, with Swing needing the token (`World/ThugTreeBuilder.cpp:254-266`) | CONFIRMED |
| F5 | After a stagger he re-enters at the root and lands in HoldRing or BackOff | UNVERIFIABLE (follows from F3 and F4; not observed) |
| F6 | Ring 300 cm (`World/ThugAIController.h:236`); slot from his own bearing (`Combat/CombatTokenSubsystem.cpp:407`) | CONFIRMED |
| F7 | Body turns to travel; `FaceTarget` only when stopped (`ThugCharacter.cpp:250-263`, `ThugAIController.cpp:1929-1931, 1980-1991`) | CONFIRMED |
| F8 | No `SetFocus` in the thug code | CONFIRMED (only `Partner/HawkeyePartnerController.cpp:536, 714`) |
| F9 | Back-off 200 cm after 2 swings (`ThugAIController.h:224-228`, `.cpp:905, 1951-1973`) | CONFIRMED |
| F10 | Parry fires from the light press (`HawkeyeCharacter.cpp:2259-2265`); Normal window is the whole telegraph (`Settings/DifficultySubsystem.cpp:24`, `Combat/MeleeRules.cpp:334-337`) | CONFIRMED |
| F11 | Parry clip is untrimmed Mixamo Block (`Tools/Data/Anims/manifest.json:198`); slow motion 0.067 s at 0.1 (`HawkeyeCharacter.h:1517, 1589`) | CONFIRMED |
| F12 | Parried thug has no role of his own and plays a gut hit | CONFIRMED for the role lookup (`Combat/CombatAnimPlayback.cpp:97-98`); what is seen is UNVERIFIABLE |
| F13 | Melee pick excludes only dead thugs (`HawkeyeCharacter.cpp:2568`) | CONFIRMED |
| F14 | Contact plan aims at the actor location for a downed thug (`Combat/MeleeComponent.cpp:347-354`); capsule counts when the body simulates (`:625-635`) | CONFIRMED |
| F15 | Forgiveness never asks whether he is down (`MeleeComponent.cpp:1118-1136`) | CONFIRMED |
| F16 | A thug's capsule blocks the dodge, cited to `ThugCharacter.cpp:1040, 1726` | WRONG as first written: those lines set it to Ignore while down. Corrected in the report; Block is at `:1307, 1527` |
| F17 | Lights trimmed 0.265 s before the hit at rate 1.15; blend-in 0.1 s (`manifest.json:184-197`, `Tools/Editor/import_combat_anims.py:695`) | CONFIRMED for rate and blend; the 0.265 figure is derived, not re-computed here |
| F18 | Authored jab turns the pelvis at most 11 degrees (`Tools/Blender/build_clips.py:900-921`) | UNVERIFIABLE from the lines read (docstring says "the hips turn only a little") |
| F19 | Knockdown picks clip or ragdoll by a 450 launch threshold (`ThugCharacter.cpp:1043-1046`, `.h:651`); death uses a separate model (`Combat/HitReactionComponent.cpp:724`) | CONFIRMED |
| F20 | Get-up after a fixed 3 s (`ThugCharacter.h:643`); back or front is one sign test (`Combat/HitContactRules.cpp:397-400`) | CONFIRMED |
| F21 | No physics substepping configured (`Config/DefaultEngine.ini`) | CONFIRMED that none is set; frame-rate variance is UNVERIFIABLE |
| F22 | Squad alert: 1.5 s, 1500 cm, same group, line of sight, recipients Suspicious (`ThugAIController.h:198-202`, `.cpp:689-752`) | CONFIRMED |
| F23 | Alert lost if the spotter dies inside the delay (`ThugAIController.cpp:355-367`) | CONFIRMED that unpossess clears the think timer; the outcome is UNVERIFIABLE |
| F24 | Only three `MakeNoise` callers outside tests | CONFIRMED (`Combat/TakedownComponent.cpp:361`, `HawkeyeCharacter.cpp:404`, `World/ArrowSwitch.cpp:87`) |
| F25 | Sight 1500 / 1800 / 35 degrees, confirm 0.6 s (`ThugAIController.h:60-75`) | CONFIRMED |
| F26 | Kate's hit clip plays only on a stagger over 10 damage (`Combat/HealthComponent.cpp:36-39`); Story fist is 9 (`ThugCharacter.cpp:100`, `DifficultySubsystem.cpp:21`) | CONFIRMED |
| F27 | Hit grace 0.8 / 0.6 / 0.45 returns 0 with no event (`DifficultySubsystem.cpp:40`, `HealthComponent.cpp:79-82`) | CONFIRMED |
| F28 | Non-staggering hit: shake and a 5 degree lean (`HawkeyeCharacter.cpp:3150-3162`, `Combat/BowIKAnimInstance.h:239`); physical flinch off (`:225-226`) | CONFIRMED |
| F29 | Telegraph: emissive step to 3, 36 pt glyph +30%, sting at gain 0.2 (`Tools/Editor/create_world_blueprints.py:63-93`, `UI/HawkeyeThugOverheadWidget.h:148`, `Combat/CombatReadability.cpp:114-124`, `Tools/Editor/create_audio.py:481-486`) | CONFIRMED |
| F30 | No force feedback anywhere | CONFIRMED (no match in `Source/`) |
| F31 | Fists wind-up 0.6 s (`ThugCharacter.cpp:99-106`) | CONFIRMED |
| F32 | Token rows 1/2/3 and 1/1/2, share 0.5, so two attackers on Normal get 1 (`DifficultySubsystem.cpp:33-39`, `Combat/CombatTokenRules.cpp:15-19`) | CONFIRMED |
| F33 | Staggered and killed holders give the token back (`Tests/CombatTokenTest.cpp:629, 640`) | CONFIRMED that the tests assert it |
| F34 | Melee cooldown 1.2 s set only by `FinishSwing` (`ThugAIController.cpp:1944-1949`, `.h:220`) | CONFIRMED |
| F35 | Pick range 350 exceeds the slide cap of 290 and 1100 cm/s (`HawkeyeCharacter.h:1566`, `.cpp:185`, `Combat/MeleeRules.cpp:181-185`, `MeleeComponent.h:108`) | CONFIRMED |
| F36 | `ComputeGapCloseDistance` has no caller outside tests | CONFIRMED (`Tests/MeleeAssistTest.cpp:60-63` only) |
| F37 | Fire press dropped during a strike; melee and parry refused while drawing (`HawkeyeCharacter.cpp:3892, 2336, 2868`) | CONFIRMED |
| F38 | Bow has no buffer (`Combat/BowComponent.cpp:345, 402-405`) | CONFIRMED |
| F39 | Dodge fires on crouch release (`HawkeyeCharacter.cpp:2056-2081`); 300 cm, 0.4 s, cooldown 0.8 s (`.h:1610-1621`) | CONFIRMED |
| F40 | Dodge invulnerability "not re-read" | CONFIRMED now: 0.25 s (`HawkeyeCharacter.h:1617`) |
| F41 | Light3 falls back to Kick only when empty (`Combat/CombatAnimSet.cpp:85-98`); front kick out of the set (`manifest.json:187`) | CONFIRMED |
| F42 | Punch is a 160 Hz tone plus noise (`create_audio.py:443-452`); Kate has hit sounds only (`Tools/Editor/create_blueprints.py:708-711`) | CONFIRMED |
| F43 | `EMeleePhase` has no Active (`Combat/MeleeComponent.h:131-139`) | CONFIRMED |
| F44 | Five guard lists (`HawkeyeCharacter.cpp:2335, 2866, 2931, 2988, 3892`) that disagree | CONFIRMED |
| F45 | `OnAttackWindup` subscribed only by a test (`Tests/MeleeCombatTest.cpp:112`) | CONFIRMED |
| F46 | Hand-written two-sine camera shake (`HawkeyeCharacter.cpp:1722-1731`); only when Kate is hurt | CONFIRMED |
| F47 | HUD ignores `bHeadshot` (`UI/HawkeyeHudWidget.cpp:431`) | CONFIRMED |
| F48 | Difficulty table is `constexpr` with 20 rows (`DifficultySubsystem.cpp:13-41`) | CONFIRMED |
| F49 | Hit-stop 0.05 to 0.09 s, repeat 40% inside 0.15 s, freeze dilation 0.001, light knock-back 18 cm (`Combat/HitContactRules.h:164-244`) | CONFIRMED |
| F50 | Log lines to look for (`ThugAIController.cpp:733, 1970`, `ThugCharacter.cpp:1050-1052`, `MeleeComponent.cpp:1156`, `HawkeyeCharacter.cpp:2916`) | CONFIRMED |
| F51 | The sample AnimBP's Default Slot may be weighted down | UNVERIFIABLE (binary asset) |
| F52 | Blueprints do not override these defaults | UNVERIFIABLE (binary assets; scripts set none of them) |

### ASTRA

| # | Claim | Verdict |
|---|---|---|
| A1 | Ring movement faces Kate only when not moving (`World/ThugAIController.cpp:1929-1931`); moving thugs orient to travel (`World/ThugCharacter.cpp:253-259`) | CONFIRMED |
| A2 | Back-off due after two swings (`ThugAIController.h:224`); gunners back away (`.cpp:1283`) | CONFIRMED |
| A3 | Damage can reassign his target to the instigator, so Clint can pull him (`ThugCharacter.cpp:897`) | CONFIRMED that `SetTarget(By)` is called there; the conditions around it were not read in full |
| A4 | `TryParry` asks for the Parry role and falls back to a procedural pose (`Player/HawkeyeCharacter.cpp:2896-2901`) | CONFIRMED |
| A5 | Limb query accepts the capsule when the mesh simulates (`Combat/MeleeComponent.cpp:629`); missed sweep falls to `FindForgivenTarget` (`:1148-1152`) using actor location and cylinder (`:1135`) | CONFIRMED |
| A6 | A hit during get-up costs health with the reaction suppressed (`ThugCharacter.cpp:916-921`) | CONFIRMED |
| A7 | Chain picks the attack by step (`HawkeyeCharacter.cpp:2320`); third step asks for Light3 (`:218`) | CONFIRMED |
| A8 | Nonlethal fall tries the clip then the ragdoll (`ThugCharacter.cpp:1044-1046`); death is a separate path (`:1879`) | CONFIRMED |
| A9 | Earlier audit found solver spikes at knockout under slow motion and landed lights from 250 cm (`docs/playtests/2026-11-11-melee-feel-audit.md:31, 44`) | CONFIRMED that the audit says so |
| A10 | Squad alert defaults and effect (`ThugAIController.h:198, 202`, `.cpp:690-748`) | CONFIRMED |
| A11 | Perception ignores pawns that are not player-controlled (`ThugAIController.cpp:513`) | CONFIRMED |
| A12 | Bullets use point damage and do not stagger (`Combat/WeaponComponent.cpp:405`, `Combat/HealthComponent.h:16`) | CONFIRMED |
| A13 | An arrow staggers a surviving victim even when grace absorbed the damage (`Combat/ArrowProjectile.cpp:497-503`) | CONFIRMED |
| A14 | Glyph grows 0.3 x progress plus a pulse (`Combat/CombatReadability.cpp:114-121`); unblockables x1.15 (`UI/HawkeyeThugOverheadWidget.cpp:122`); off-screen cue (`:248`) | CONFIRMED |
| A15 | Strike telegraph visibility rides on parry classification (`CombatReadability.cpp:131-136`) | CONFIRMED |
| A16 | Normal: up to 2 melee and 1 ranged tokens before further limits; impact spacing 0.45 s; off-screen tell 1.0 s (`Settings/DifficultySubsystem.cpp:33-39`) | CONFIRMED. The "further limits" include the group share, which makes it 1 for two attackers (F32) |
| A17 | Melee, burst and archer each book their own impact time (`ThugAIController.cpp:1173, 1566, 1883, 1900`) | CONFIRMED |
| A18 | Pick range 350 (`HawkeyeCharacter.h:1566`); floor and path checks (`.cpp:2575`, `MeleeComponent.cpp:379`) | CONFIRMED |
| A19 | Putty waits out the stagger, then holds; near-surface search (`Combat/ArrowEffects/HeldEffect.cpp:92, 116, 134`) | CONFIRMED |
| A20 | Impact point and reaction bone come from different sources (`MeleeComponent.cpp:676-717`) | CONFIRMED |
| A21 | Dodge is a directional role plus a constant-force dash (`HawkeyeCharacter.cpp:3025-3040`); perfect dodge tests a nearby wind-up (`:3050-3062`) | CONFIRMED |
| A22 | Kick is a fallback for an empty Light3 (`Combat/CombatAnimSet.cpp:95`); front kick excluded (`Tools/Data/Anims/manifest.json:187`); the generator skips excluded variants (`Tools/Editor/create_combat_anims.py:225`) | CONFIRMED |
| A23 | The strike path dispatches a swing sound and a hit sound (`MeleeComponent.cpp:850, 1233`) | CONFIRMED in code, but misleading for Kate: no swing sound is assigned to her (F42), so nothing plays |
| A24 | Heavies ignore ordinary stagger (`ThugCharacter.cpp:878-882`) | CONFIRMED |
| A25 | Dossier error: bow draw is on game time, not real seconds (`Combat/BowComponent.cpp:271, 305`) | CONFIRMED. The dossier is wrong here; F missed it |
| A26 | Dossier error: local hit-stop needs any `AHawkeyeCharacter`, so Clint qualifies (`MeleeComponent.cpp:731-742`) | CONFIRMED |
| A27 | Dossier imprecision: the archer's bow overrides the "common" values (`Tools/Editor/create_weapon_data.py:91-115`) | CONFIRMED |
| A28 | Dossier error: hit grace is read and applied (`HawkeyeCharacter.cpp:1241`, `Combat/HealthComponent.cpp:67-82`) | CONFIRMED; already corrected in the dossier |
| A29 | `FireArrow` spends the arrow first and plays the release and fires the event even if the spawn fails (`BowComponent.cpp:542-589`) | CONFIRMED. A real defect neither the dossier nor F reported |
| A30 | Light is on press by default (`HawkeyeCharacter.h:686`); heavy hold 0.2 s (`:1555`) | CONFIRMED |
| A31 | Current values: hit-stop 50 to 90 ms, 40% inside 150 ms (`Combat/HitContactRules.h:164-180`); dodge 0.4 s and 0.25 s (`HawkeyeCharacter.h:1613-1617`); spread 0.5 (`Combat/BowDefinition.h:51`); gravity 1.0 (`ArrowProjectile.cpp:241`); closing cap about 1100 cm/s | CONFIRMED |
| A32 | Its dossier line references (492, 920, 1089, 1362, 1699, 1702) | CONFIRMED when written; each is now 2 lines lower because the dossier was corrected afterwards |
| A33 | It sampled frames from `Saved/Demo/owner/street_fight.mp4` showing Kate and the nearer thug overlapping | UNVERIFIABLE here (the file exists; the footage was not viewed for this plan) |
| A34 | Which montage and pose reach the rendered character | UNVERIFIABLE (binary assets, runtime) |

### Totals

- FABLE: 52 claims. 43 confirmed outright, 1 wrong (already corrected), 8 unverifiable in whole or in part.
- ASTRA: 34 claims. 31 confirmed (one of them misleading in effect), 0 wrong, 3 unverifiable in whole or in part.
- The dossier had four errors in all. F found two (its table size, hit grace). A found three (hit grace, the bow clock, who
  triggers hit-stop) and one imprecision (archer bow values). The bow clock and hit-stop lines in the dossier are still
  uncorrected.

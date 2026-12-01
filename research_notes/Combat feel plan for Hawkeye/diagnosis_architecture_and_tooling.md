# Diagnosis: architecture and tooling of the player's combat (Hawkeye, main at 6c082d2)

Method. Sources are repository files only. The dossier (`docs/research/CODEBASE_DOSSIER_COMBAT.md`) was used as a map and its claims were re-read against the source at the cited lines; where I re-read a line myself the citation is to the source file, not the dossier. Nothing was built, run or played. Three kinds of statement are kept apart: "Cited Findings" are what the code says at the line given; "Inferences" are what I conclude happens at runtime from reading code paths (not observed); "Gaps" are what I could not confirm. Classification labels used: ARCHITECTURAL GAP (absent or structurally unable), PRESENT BUT SCATTERED (works, lives in several places), PRESENT AND SOUND. Paths are repo-relative. Engine behaviour stated from general UE knowledge (not from this repo) is flagged as such.

Note on the player's own notes (`docs/research/FEEL_NOTES_COMBAT.md`): items include "no parry animation" (:5), "i dont have animations for when enemies hit me" (:10), the enemy indicator "not aggressive enough like insomniac" (:11), "not even sure if the tokens work properly" (:12), and under what works, "tbh idek what works" (:28). These are player observations, not code facts; they are referenced below only where code bears on them.

## 1. Combat state: is there one authoritative player combat state?

### Takeaway
ARCHITECTURAL GAP. There is no single enum or state machine for "what Kate is doing". It is derived on every query from at least 25 flags, timers and component phases spread over `AHawkeyeCharacter`, `UMeleeComponent`, `FHawkeyeMeleePress`, `FHawkeyeComboTracker`, `UBowComponent`, `UFinisherComponent`, `UTakedownComponent`, `UHitReactionComponent` and `UHealthComponent`, and the same "may I act" rule is rewritten as a separate guard clause in each action function.

### Cited Findings
- The only player-side enums are the melee component's swing phase `EMeleePhase { Idle, Windup, Recover }` (Source/Hawkeye/Combat/MeleeComponent.h:131-139) and the melee button's view of it `EHawkeyeSwingPhase { None, BeforeHit, AfterHit }` (Source/Hawkeye/Player/HawkeyeMeleePress.h:6-14), which is computed from `EMeleePhase` on demand (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2198-2205). There is no "Active" phase in `EMeleePhase`: the hit is a moment (timer path) or an open-window flag inside `Recover` (clip path) (dossier 2, Melee, confirmed at Source/Hawkeye/Combat/MeleeComponent.h:135-138).
- Bow state is flags, not an enum: `bDrawing`, `DrawStartSeconds`, `FollowThroughUntilSeconds`, `bScriptedDraw`, `bScriptedAim`, and derived `IsDrawPose`, `IsBowRaised`, `IsBowInHand` (dossier 2, Bow, citing Source/Hawkeye/Combat/BowComponent.h:540-553 and BowComponent.cpp:324-332).
- The finisher has no enum; it is the booleans `bActive`, `bStruck`, `bSlowing`, `bSlowDone` (dossier 2, citing Source/Hawkeye/Combat/FinisherComponent.h:155-160). The takedown is `bIsPerformingTakedown` (dossier 2, citing Source/Hawkeye/Combat/TakedownComponent.h:161).

Inventory of what together makes up "what Kate is doing" (owner, declaration):

| State piece | Owner | Where |
|---|---|---|
| Swing phase Idle/Windup/Recover, `PhaseRemaining`, `bComboWindowOpen`, hit window open, `bHitFromNotify`, `bComboFromNotify`, `SwingSerial` | `UMeleeComponent` | Source/Hawkeye/Combat/MeleeComponent.h:131-139; MeleeComponent.cpp:42-45, 56-74 |
| Melee button press: `bDown`, `bLightFired`, `bHoldFired`, `bArmed`, `HeldSeconds`, `ArmedLeft` | `FHawkeyeMeleePress MeleePress` on the character | Source/Hawkeye/Player/HawkeyeMeleePress.h:152-157; HawkeyeCharacter.h:2334 |
| Light buffered | `bool bLightBuffered` | Source/Hawkeye/Player/HawkeyeCharacter.h:2337 |
| Which swing: `bSwingIsLight`, `SwingStep` | character | Source/Hawkeye/Player/HawkeyeCharacter.h:2340-2341 |
| Chain step, chain window, held flag, counter | `FHawkeyeComboTracker Combo` | Source/Hawkeye/Player/HawkeyeCharacter.h:1491; Source/Hawkeye/Combat/MeleeCombo.h:46-64 |
| Parry buffer, parry-over-own-windup guard | `ParryBufferRemaining`, `bParryOverOwnWindup` | Source/Hawkeye/Player/HawkeyeCharacter.h:2014, 2017 |
| Dodging, dodge i-frames, dodge cooldown, dodge owns invulnerability, dodge faces target | `DodgeRemaining`, `DodgeInvulnerableRemaining`, `DodgeCooldownRemaining`, `bDodgeOwnsInvulnerability`, `bDodgeFacesTarget` | Source/Hawkeye/Player/HawkeyeCharacter.h:2240-2246, 2371, 2351; `IsDodging()` is `DodgeRemaining > 0` (:830) |
| Dodge-or-crouch undecided | `bCrouchTapPending`, `CrouchTapHeldSeconds` | Source/Hawkeye/Player/HawkeyeCharacter.h:2360-2361 |
| Staggered | `StaggerRemaining`; `IsStaggered()` is `> 0` | Source/Hawkeye/Player/HawkeyeCharacter.h:2249, 844 |
| Soft turn / facing locked | `SoftTurnYaw`, `SoftTurnRemaining`, `bFacingLocked` | Source/Hawkeye/Player/HawkeyeCharacter.h:2344-2348 |
| Aiming, aim input held, aim blend | `bIsAiming`, `bAimInputHeld`, `AimAlpha`, `bStoppingAim` | Source/Hawkeye/Player/HawkeyeCharacter.h:2028, 2032, 2235, 2388 |
| Drawing | `UBowComponent::IsDrawing()` read by `IsDrawingBow()` | Source/Hawkeye/Player/HawkeyeCharacter.cpp:1457 |
| Downed, scripted lock, revive expected | `bDowned`, `bScriptedLock`, `bReviveExpected`, `bDiedFromDown`, `DownedSeconds` | Source/Hawkeye/Player/HawkeyeCharacter.h:2117-2124 |
| Locked out | derived: `bScriptedLock` or takedown running or finisher running | Source/Hawkeye/Player/HawkeyeCharacter.cpp:3885-3888 |
| Sprinting, sliding, rolling, landing | `bIsSprinting`, `bIsSliding`, `LandingState` (`IsRolling()`) | Source/Hawkeye/Player/HawkeyeCharacter.h:1710, 2137, 2210, 527 |
| Quiver wheel open | `bQuiverWheelOpen` | Source/Hawkeye/Player/HawkeyeCharacter.h:2289 |
| Frozen by hit-stop | `UHitReactionComponent::bFrozen`, `HitStopRemaining` | Source/Hawkeye/Combat/HitReactionComponent.cpp:218-246 |
| Invulnerable | `UHealthComponent` flag, written by the dodge, the finisher and others | Source/Hawkeye/Player/HawkeyeCharacter.cpp:3027-3031, 3088-3094 |
| "In a fight" (camera only) | `EngagedThugCount`, `FightCameraAlpha` | Source/Hawkeye/Player/HawkeyeCharacter.h:2391-2393 |

Rules checked in more than one place (each is a hand-written guard clause):
- `StartMelee` refuses on: melee cannot start, locked out, zipping, traversing, dodging, staggered, drawing, downed (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2335-2336).
- `TryParry` refuses on: own wind-up (unless from the buffer), locked out, zipping, traversing, dodging, staggered, drawing, downed (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2866-2868).
- `TryFinisher` refuses on: locked out, zipping, traversing, staggered, dodging, downed, dead (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2931-2932).
- `TryDodge` refuses on: zero direction, sprinting, dodging, cooldown, locked out, zipping, traversing, staggered, rolling, falling, flying (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2988-2997). It does not check `bDowned` or `IsDrawingBow()` (same lines).
- `Input_FirePressed` refuses on: wheel open, locked out, melee attacking, dodging, staggered, downed; then zipping or traversing only with a bow (Source/Hawkeye/Player/HawkeyeCharacter.cpp:3892, 3902).
- The same "cancel what she is doing" set is repeated by hand: `MeleeComponent->CancelAttack()` + `bLightBuffered = false` appears in `TryParry` (:2892-2893), `TryFinisher` (:2941-2945), `TryDodge` (:2999-3001, 3012), `UpdateMeleeHold` ConvertLight (:2247-2251); `MeleePress.Cancel()` in `PressMelee` (:2223), `TryFinisher` (:2946), `HandleStaggered` (:3107); `BowComponent->CancelDraw()` in `TryFinisher` (:2947-2950) and `HandleStaggered` (:3113-3116), and via `StopAim` in `TryDodge` (:3003).
- The `FHawkeyeMeleePress::Cancel` comment says it runs on "a stagger, a dodge, a downed Kate" (Source/Hawkeye/Player/HawkeyeMeleePress.h:131); `TryDodge` does not call it (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2984-3048), and `EnterDowned` does not (dossier 2, citing :420-429).
- Predicates on this state are read outside the character: by grep, `IsDodging()`, `IsStaggered()`, `IsDrawingBow()`, `IsMeleeAttacking()`, `IsLockedOutByTakedown()` or `bDowned` appear in non-test files `Boss/BossFightSubsystem.cpp`, `Combat/ReturningArrowProjectile.cpp`, `Partner/HawkeyePartnerController.cpp` (4), `Playtest/PlaytestSubsystem.cpp`, `Playtest/PlaytestTypes.*`, `UI/HawkeyeHintSubsystem.cpp` (4), `UI/HawkeyeHints.h`, `UI/HawkeyeObjectiveWidget.*`, `World/ThugAIController.*`, `World/ThugArcherTasks.cpp` (grep count over Source/Hawkeye, this session).

### Inferences
- Because each action re-derives permission from its own list, the lists already disagree (dodge ignores downed and drawing; fire ignores zipping only when bowless; parry ignores rolling, dodge does not). A new state (for example a kick or a counter) would need adding to every list by hand.
- A press of Light during her own wind-up is neither buffered nor started: `StartLightAttack` buffers only when the component is in `Recover` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2273, 2282) and otherwise returns false (:2287). This is an outcome of state being split between `EMeleePhase` and character flags.

### Gaps
- Whether a Blueprint (BP_Kate, the GASP AnimBP) writes any of these flags was not checked; Blueprints are binary.
- The partner's use of these predicates was counted by grep, not read.

## 2. Input buffering and cancels

### Takeaway
PRESENT BUT SCATTERED. There are three buffers (the light buffer, the armed heavy, the Story parry buffer), all melee-only, stored as separate fields and consumed in one tick function by an if/else chain. Every other action (dodge, draw, parry outside Story, heavy during a dodge) is dropped when pressed at the wrong time. Cancels exist but are expressed as individual `CancelAttack()` calls, not a priority table; the dodge cancels any part of a swing, including the wind-up and the hit.

### Cited Findings
What is buffered:
- Light buffer: `bool bLightBuffered` (Source/Hawkeye/Player/HawkeyeCharacter.h:2337), set by `StartLightAttack` when the melee component refuses a new swing and either (a) it is a light's `Recover` with the chain open or the hit window open, with no time limit, or (b) any `Recover` with `PhaseRemaining <= LightBufferSeconds` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2268-2287). `LightBufferSeconds` is 0.3 s, `EditDefaultsOnly` (Source/Hawkeye/Player/HawkeyeCharacter.h:1550-1551). The flag has no expiry timer of its own; it is cleared by a heavy start (:2310), a missed heavy (:2733), a parry (:2893), a finisher (:2945), a dodge (:3012), `ReleaseHeldInputs` (dossier 2, :619), the armed heavy firing (:2654) and its own consumption (:2659).
- Consumption: each tick `AdvanceMeleeFlow` runs `if armed heavy and CanStartAttack -> heavy; else if bLightBuffered and CanStartAttack -> StartComboLight` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2650-2662). `CanStartAttack` is `Idle`, or `Recover` with the clip's combo window open (Source/Hawkeye/Combat/MeleeComponent.cpp:42-45).
- Armed heavy: when the hold passes `HeavyHoldSeconds` (0.2 s on the character, Source/Hawkeye/Player/HawkeyeCharacter.h:1555, copied into the struct on every press at HawkeyeCharacter.cpp:2209) and a swing is already past its hit, the heavy is armed (Source/Hawkeye/Player/HawkeyeMeleePress.h:49-60, 94-97). It stays armed while the button is down and for `ArmedGraceSeconds` after release, set from `LightBufferSeconds` 0.3 s (HawkeyeMeleePress.h:78-84, 113-116; HawkeyeCharacter.cpp:2211).
- Parry buffer: after a light press that did not parry, `ParryBufferRemaining = max(ParryWindowDelta, 0)` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2267). `ParryWindowDelta` is the difficulty row `ParryWindowSeconds { 0.15, 0, -0.1 }` (Source/Hawkeye/Settings/DifficultySubsystem.cpp:24), whose column order the table states as "Story, Normal, Hard" (DifficultySubsystem.cpp:13). So only Story has a parry buffer (0.15 s). Each tick `UpdateParryBuffer` retries the parry, allowed over her own wind-up (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2843-2862).
- The bow component has no buffering: `StartDraw` refuses while drawing and `ReleaseDraw` returns false when not drawing (dossier 3, Bow, citing Source/Hawkeye/Combat/BowComponent.cpp:345, 402-405).

What is dropped (read from guard clauses; nothing stores the press):
- Dodge during a swing: not dropped; `TryDodge` cancels the swing in any phase (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2999-3002). But the dodge itself fires on the crouch button's release, not its press: a press while moving sets `bCrouchTapPending` (:2056-2061) and `ReleaseCrouch` calls `TryDodge` (:2075-2081); held `DodgeTapSeconds` 0.2 s it becomes a crouch (Source/Hawkeye/Player/HawkeyeCharacter.h:1625; dossier 3 citing :2162-2179). Standing still the press crouches (:2063-2066); sprinting it slides (:2048-2055). There is no dodge input action (Tools/Editor/create_input_assets.py bindings per dossier 3; IA_Crouch on LeftControl, C, FaceButton_Right).
- Dodge during a dodge or during cooldown 0.8 s: refused, not stored (:2988; DodgeCooldownSeconds at HawkeyeCharacter.h:1621).
- Swing during a dodge: `StartMelee` refuses while `IsDodging()` (:2336); the component is `Idle` (the dodge cancelled it), so `StartLightAttack` reaches `StartComboLight` (:2289), which returns false; nothing is buffered.
- Swing during her own wind-up: dropped (see section 1 inference; :2268-2287).
- Draw during a swing: `Input_FirePressed` returns while `IsMeleeAttacking()` (:3892); dropped.
- Swing or parry while drawing: refused by `IsDrawingBow()` in `StartMelee` (:2336) and `TryParry` (:2868).
- Parry during recovery: allowed. `TryParry` blocks only her own wind-up (:2866); on success it calls `CancelAttack` and clears the light buffer (:2892-2893).

Cancel rules that exist:
- Dodge cancels any swing phase (:2999-3002) and the draw through `StopAim` (:3003; dossier 2 citing :1500-1506).
- Hold-to-heavy cancels her own light before its hit window (`ConvertLight`, :2245-2252; HawkeyeMeleePress.h:55-57).
- Parry cancels her swing (:2892). Finisher cancels swing, buffer, press, draw (:2941-2950). Stagger cancels press, swing, draw (:3106-3116).
- Combo window gating: on the clip path a new swing may start only when `ANS_ComboWindow` is open in `Recover` (MeleeComponent.cpp:44); on the timer path no combo window ever opens, so a new swing waits for `Idle` (dossier 2, citing MeleeComponent.cpp:885).
- No priority table exists. The order is the if/else in `AdvanceMeleeFlow` (armed heavy before buffered light, :2650-2662), and in `StartLightAttack` the parry is tried before anything else (:2261-2265). `Input_Takedown` tries the stealth takedown then the finisher, and shares gamepad Y with Interact via a frame-counter flag (dossier 3 and 9, citing :3931-3949).

### Inferences
- Time from pressing dodge to the dash starting equals how long the button was held (up to 0.2 s), because the dash runs on release. A quick tap is short, but the dodge can never fire on the press frame.
- Because the light buffer in a chain has no time limit, a light pressed early in a light's recovery waits until the combo window or `Idle`; on the clip path that is the montage's `combo_s` start (for example 0.43 s into Strike_Jab, Tools/Data/Anims/manifest.json:184).
- A heavy hold that reaches its threshold during a dodge resolves `StartHeavy` (nothing swinging) and `StartMelee` refuses it; the outcome is returned once (HawkeyeMeleePress.h:88-98), so the heavy is lost.

### Gaps
- The exact runtime order of input events versus `Tick` within a frame (Enhanced Input dispatch before or after the pawn tick) was not established from the repo.
- Whether the GASP AnimBP adds its own input handling after `DropBlueprintInputBindings` was not checked (dossier 9 citing HawkeyeCharacter.cpp:656-676).

## 3. Timing data: where startup, active and recovery live, and what a designer can edit

### Takeaway
PRESENT BUT SCATTERED. An attack's timing has two sources that switch per clip: `FHawkeyeMeleeAttack.WindupSeconds` / `RecoverSeconds` (timer path) or the montage's `ANS_HitWindow` / `ANS_ComboWindow` (clip path), and the notify times are generated from `Tools/Data/Anims/manifest.json` by a Python script. Kate's move set (four attacks, combo settings, dodge, parry, buffers) lives as `EditDefaultsOnly` properties on `AHawkeyeCharacter`, initialised in its constructor; it is not in a data asset. The difficulty table is a `constexpr` array in C++.

### Cited Findings
- `FHawkeyeMeleeAttack` fields: `Name`, `Damage`, `WindupSeconds` (default 0.1), `RecoverSeconds` (0.2), `Range`, `Radius`, `bStagger`, `bKnockdown`, `KnockbackDistance`, `KnockbackSeconds`, `AnimRole`, `LungeDistance`, `LungeSeconds`, `bUnblockable`, `Contact`; all `EditAnywhere` (Source/Hawkeye/Combat/MeleeComponent.h:19-95). There is no "active" duration field; `GetTotalSeconds` is wind-up plus recover (:94).
- Kate's four attacks are members `LightAttack`, `HeavyAttack`, `ComboFollowAttack`, `ComboFinishAttack` and `Combo`, each `UPROPERTY(EditDefaultsOnly, BlueprintReadWrite)` (Source/Hawkeye/Player/HawkeyeCharacter.h:1474-1491), filled in the constructor: light 15 dmg, 0.1 s wind-up, 0.2 s recover, Light1 clip role, weight 0.3; heavy 35 dmg, 0.6 s, 0.3 s, Heavy role, knockdown, weight 1.0; follow Light2 role, weight 0.35; finish 25 dmg, 0.12 s, 0.28 s, 150 cm knockback, Light3 role, weight 0.55 (Source/Hawkeye/Player/HawkeyeCharacter.cpp:171-221). Parry, dodge, perfect dodge, buffer, hold and assist tuning are further `EditDefaultsOnly` properties on the character (Source/Hawkeye/Player/HawkeyeCharacter.h:1498-1601, 1610-1646).
- `create_blueprints.py` writes no combat, input-timing or camera tuning on BP_HawkeyeCharacter or BP_Kate; only sound and VFX assignments (dossier 7 preamble, citing Tools/Editor/create_blueprints.py:695-696, 862; the sound list re-read at create_blueprints.py:688-723).
- Clip path: when the attack's `AnimRole` resolves and the montage plays, the swing is timed by `ANS_HitWindow` and `ANS_ComboWindow` instead of the timers (Source/Hawkeye/Combat/MeleeComponent.h:156-160). Kate's clips play at rate 1 because `bFitClipToWindup` is false by default (dossier 2, citing MeleeComponent.h:450), so on the clip path her `WindupSeconds` does not set her startup.
- Notify windows are generated: role defaults `_STRIKE hit [0.25, 0.45], combo [0.45, 0.8]` and Heavy `hit [0.4, 0.55], combo [0.6, 0.85]` as fractions (Tools/Editor/import_combat_anims.py:77-80), overridden per clip by `hit_s` / `combo_s` seconds in the manifest (import_combat_anims.py:663-680). Kate's manifest rows give, for example, Strike_Jab `hit_s [0.27, 0.37]`, `combo_s [0.43, 0.72]`, rate 1.0 (Tools/Data/Anims/manifest.json:184); Roundhouse Kick (Heavy) `start_s 0.47`, `hit_s [0.92, 1.08]`, `combo_s [1.1, 1.6]`, rate 1.15 (manifest.json:196). The builder spec carries `HitStart`, `HitEnd`, `ComboStart`, `ComboEnd`, `WarpEnd` (Source/Hawkeye/Combat/CombatMontageBuilder.h:31-47).
- `UCombatAnimSet` per-clip data `FCombatClipData` holds `HitPeakTime`, `ContactDistance`, `ContactHeight`, `KnockbackCm`, `bWideSwing` and no timing windows (Source/Hawkeye/Combat/CombatAnimSet.h:127-162).
- The difficulty table is `static constexpr FRow Table[]`, 20 rows by 3 columns, "Story, Normal, Hard" (Source/Hawkeye/Settings/DifficultySubsystem.cpp:13-41). Combat rows include `ThugDamage`, `ThugHealth`, `ArcherDrawSeconds`, `ParryWindowSeconds`, `MeleeTokens`, `RangedTokens`, `TokenGapSeconds`, `OffScreenTelegraphSeconds`, `MeleeSeparationDegrees`, `ImpactIntervalSeconds`, `HitGraceSeconds`, `AimAssistScale` (:21-40).

Existing data assets and the tuning each holds (UPROPERTY count by grep of the header this session):
- `UWeaponDefinition` (15 properties; Source/Hawkeye/Combat/WeaponDefinition.h:17): display names, damage, magazine, reserve, fire rate, reload, spreads, headshot multiplier and bones, `bIsMelee`, `MeleeRange`, `MeleeCooldown`, `bStaggerOnHit` (:23-76). Per its own comment it is left for Hands and the thugs' hitscan (dossier 1, WeaponDefinition.h:9-11). Not used by Kate's melee string.
- `UBowDefinition` (14; Source/Hawkeye/Combat/BowDefinition.h:18): `FullDrawSeconds` 0.8, `MinDrawFraction` 0.25, `MaxSpeed`, `MinSpeedFraction`, `MinDamageFraction`, `MinSpread`, `MaxSpread`, `PerfectWindowSeconds` 0.1, `PerfectBonus` 0.25, `HeadshotMultiplier` 3, head bones, mesh, socket (:26-77). DA_Bow_Kate sets 0.8 s draw (Tools/Editor/create_weapon_data.py:104-105).
- `UArrowDefinition` (27; Source/Hawkeye/Combat/ArrowDefinition.h:48): slot, projectile class, `Damage`, `ImpactWeight`, `Cap`, recovery, on-hit effect, effect sound and VFX, flight VFX, decals, return flight, colours (:54-165).
- `UCombatAnimSet` (64; Source/Hawkeye/Combat/CombatAnimSet.h:170): one montage slot per role (Light1-3, Heavy, Kick, Parry, four dodges, hit reactions, finisher, bow, landings, ledges), variants, and `ClipData` (:260-446).
- `UBossDefinition` (34; Source/Hawkeye/Boss/BossDefinition.h:85): health, scale, `Moves` (`FBossMoveSet`), `Phases`, guard fraction, guard break, hazard, finisher camera, beats (:17-168).
- Kate's move set: in none of these. It is the character properties above.

Counts over the dossier's section 7 tables (computed this session by a script over `docs/research/CODEBASE_DOSSIER_COMBAT.md` lines 1403-2079; the markers are the dossier's own, which differ by area, so this is approximate). I counted 620 table rows where the dossier says 589; the difference is unexplained (likely rows with several values or how sub-tables were counted):

| Area | Rows | Marked literal/constexpr/ctor | Marked EditAnywhere/EDO/EA | Unmarked, located in a .h (most read as UPROPERTY defaults) | Unmarked, located only in a .cpp (likely literals) | Set by a Tools/*.py script | Location is a data-asset class or script |
|---|---|---|---|---|---|---|---|
| Player character | 85 | 21 | 12 (+1 mixed) | 38 | 5 | 2 | 1 |
| Melee, finishers, takedowns | 143 | 42 | 34 (+1 mixed) | 55 | 11 | 0 | 2 |
| Bow, arrows, trick arrows | 121 | 30 | 15 (+2 mixed) | 42 | 11 | 20 | 42 |
| Health, hit reactions, boss | 90 | 43 | 42 (+1 mixed) | 2 | 2 | 0 | 3 |
| Enemy and partner AI | 141 | 52 | 63 (+1 mixed) | 3 | 19 | 3 | 13 |
| Animation | 40 | 0 | 0 | 4 | 13 | 18 | 3 |
| Total | 620 | 188 | 166 (+6 mixed) | 144 | 61 | 43 | 64 |

(12 rows had other locations or several file types.)

### Inferences
- On the clip path (Kate has clips for Light1, Light2, Light3 and Heavy in the manifest, manifest.json:184-197), her real startup is the clip's hit time, not `WindupSeconds`. Reading `(hit_s - start_s) / rate`: about 0.23 s for the in-set Mixamo lights (Cross Punch (1.08-0.815)/1.15, Hook, Boxing, Uppercut Jab, Jab To Elbow), 0.27 s for Strike_Jab, and about 0.39 s for Roundhouse Kick (heavy), versus the C++ 0.1 s and 0.6 s. Whether `start_s` and `rate` combine this way in the montage builder was not traced end to end.
- Without code, a designer can change in the editor: Kate's attack structs and dodge/parry/buffer floats on BP_Kate (EditDefaultsOnly on a Blueprint CDO), the bow, arrow, anim set and boss data assets, and hit-stop/weld tuning on `UHitReactionComponent` (EditAnywhere, HitContactRules.h:164-180). Not without code: the difficulty table (constexpr), the roughly 250 rows marked literal or found only in .cpp, and the notify windows unless the manifest and import script are re-run (a hand edit on a montage would, presumably, be overwritten by the next import; UNVERIFIED).
- A second character (Clint) differs only by Blueprint overrides of the same character properties; there is no per-character move-set asset.

### Gaps
- Values actually stored in BP_Kate, BP_Clint and the DA_ assets were not read (binary). The constructor values are the shipped values only if no Blueprint override exists.
- `start_s` / `end_s` / `rate` handling in `import_combat_anims.py` beyond `montage_windows` was not read.

## 4. Debug tooling for combat

### Takeaway
ARCHITECTURAL GAP for the player: nothing on screen shows Kate's combat state, her buffered input, or open windows. PRESENT BUT SCATTERED for the rest: a handful of console variables (tokens, thug StateTree path, camera rig, movement line, knock-back and recoil scales), one log category used for everything, an offline JSON melee audit test, and a fight-fairness metric struct used only by tests. No Gameplay Debugger category and no Visual Logger use exist.

### Cited Findings
Console variables and commands (grep for `TAutoConsoleVariable`, `FAutoConsoleCommand`, `"hawkeye.` over Source, tests excluded):
- `hawkeye.DebugTokens` (int): red line from each attack-token holder to his target, grey from waiters with place in line, and logs every grant/return (Source/Hawkeye/Combat/CombatTokenSubsystem.cpp:12-15, drawing at :470-491).
- `hawkeye.DebugThugs` (int): draws each thug's active ST_Thug state path over his head (Source/Hawkeye/World/ThugTreeComponent.cpp:11-12, 35-57).
- `hawkeye.Combat.KnockbackScale`, `hawkeye.Combat.RecoilScale` (float multipliers) (Source/Hawkeye/Combat/HitReactionComponent.cpp:20-24).
- `hawkeye.DebugMovement` (int): HUD line with gait, ground speed, fall height (Source/Hawkeye/Player/HawkeyeCharacter.cpp:67-71; text built at :3880-3882; HUD at Source/Hawkeye/UI/HawkeyeHudWidget.cpp:666-685). No combat fields.
- `hawkeye.Camera.Debug`: spring arm pivot, shoulder, lens, feelers drawn (Source/Hawkeye/Player/HawkeyeSpringArmComponent.cpp:15, 295-304).
- Non-combat: `hawkeye.DebugGrapple`, `hawkeye.Grapple.LegacyBeam`, `hawkeye.ZipPose`, `hawkeye.LedgePose`, `hawkeye.Traversal.MotionBlur*`, `hawkeye.CharLight.*`, `hawkeye.Thug.*Grip`, `hawkeye.Hints`, `hawkeye.CrimeInterval`, `hawkeye.CrimeType`, commands `hawkeye.StartChapter` and `hawkeye.TimeOfDay` (same grep).
- Other debug draws: takedown candidate capsule (Source/Hawkeye/Combat/TakedownComponent.cpp:300), legacy weapon trace line (Source/Hawkeye/Combat/WeaponComponent.cpp:423).
- No `GameplayDebugger`, `UE_VLOG` or `AddOnScreenDebugMessage` in non-test Source (same grep returned none).
- Log categories: `LogHawkeye` (Source/Hawkeye/Hawkeye.h:5) and `LogHawkeyeEditor` (Source/HawkeyeEditor/HawkeyeEditorModule.h:9). Combat writes many Log lines, for example the assist pick (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2350-2357), dodge (:3045), parry (:2916), swing wind-up (Source/Hawkeye/Combat/MeleeComponent.cpp:76), hit (:1236-1240), forgiven hit (:1156).
- On-screen player-facing aids that touch combat: combo counter (Source/Hawkeye/UI/HawkeyeHudWidget.cpp:226), draw/perfect-window indicator and spread ring (:426-428), hit-marker flash on bow and weapon hits (:431-433, 714-716), melee target marker under the assist's pick (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2372; `FHawkeyeTargetMarker` Source/Hawkeye/Combat/CombatReadability.h:15), thug telegraph glyph and off-screen cue (dossier 1 citing CombatReadability.h:85-94).
- `FHawkeyeFightMetrics`: pure struct measuring "annoyance" (share of a fight Kate was staggered or down) and fairness (every hit on her preceded by a telegraph within 1 s) (Source/Hawkeye/Combat/FightMetrics.h:5-66). Referenced only by `Tests/LapTest.cpp` and `Tests/CombatFairnessTest.cpp` (grep this session).
- `Hawkeye.Audit.MeleeFeel`: standalone -game test, about 4 minutes, measuring per blow the limb-to-body gap at the damage frame, facing, time from the press, what follows (hit-stop, reaction, sound), five knockout kinds, magnetism probes, buffering and clip blends; writes `Saved/Automation/melee_feel_audit.json`; fails only on seen-body offset over 30 cm or a landed limb gap over 25 cm (Source/Hawkeye/Tests/MeleeFeelAuditTest.cpp:44-60, 1476-1498).
- Playtest kit: F12 note with screenshot and the last 20 `LogHawkeye` lines, session counters (play time, deaths, fights won, movement states), log copy (Source/Hawkeye/Playtest/PlaytestSubsystem.h:17-32).

### Inferences
- To see why a press did nothing today one would read the log: the refusals in `StartMelee`, `TryParry`, `TryDodge` and `Input_FirePressed` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2335-2339, 2866-2871, 2988-2997, 3892-3895) return without a log line, so a dropped press leaves no trace there.
- The token debug draw exists, which bears on the player's "not even sure if the tokens work" note (FEEL_NOTES_COMBAT.md:12).

### Gaps
- What `UHawkeyeHudWidget` shows in the Blueprint layout (WBP_Hud) was not read.
- `Tests/CameraAudit.cpp` and the editor Traversal Debugger were not read for combat content.

## 5. Camera in a fight

### Takeaway
PRESENT BUT SCATTERED for what exists (fight widening, finisher push, a centimetre-scale lens kick on landed blows, a custom shake only when Kate is hurt or near a blast); ARCHITECTURAL GAP for target framing and lock-on: no code turns or frames the camera toward a melee target, and no `UCameraShakeBase` is used.

### Cited Findings
- Fight camera: with two or more engaged thugs (recount every 0.1 s), the boom lengthens by up to `ExtraArmLength` 70 cm and the lens pitches down 4 degrees, blended in 0.5 s and out 1 s, cancelled by aiming and the finisher push, capped indoors (Source/Hawkeye/Player/HawkeyeCharacter.cpp:1740-1750; tuning Source/Hawkeye/Combat/CombatReadability.h:55-81 per dossier 7). It does not move the look direction.
- Finisher push: arm shortened by `CameraPushDistance * GetCameraPushAlpha()` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:1733-1738).
- Lens kick on a landed melee blow: `CameraKickDistance` from weight between `LightCameraKickDistance` 0.8 cm and `HeavyCameraPunchDistance` 2.5 cm, over `HeavyCameraPunchSeconds` 0.1 s of real time (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2718-2725, 1752-1761; Source/Hawkeye/Player/HawkeyeCharacter.h:1593-1601).
- Shake: a hand-written two-sine offset `ActiveShakeAmplitude * alpha * (sin(t*1.7), cos(t*2.3))` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:1722-1731), triggered by `PlayImpactShake` from `HandleHealthChanged` when someone else hurts her (:3150-3157), and from the explosive blast (dossier 8 citing Source/Hawkeye/Combat/ArrowEffects/ExplosiveBlast.cpp:120-128). Default 0.2 s, 6 cm (HawkeyeCharacter.h:1650-1654). No shake when she lands a blow (no call in the melee component per dossier 8, and `HandleMeleeLanded` only sets the kick, :2695-2726).
- Lock-on: none. Soft framing is the body's soft turn and the target marker; the aim assist turns the control rotation only while aiming a bow (dossier 8, citing :2468-2517).
- Camera easing runs on unscaled time; aim alpha, fight alpha, shake and the dodge timers run on the dilated tick delta (dossier 8, citing :1802-1809, 1874-1875, 3167).

### Inferences
- With the shake timer on the dilated delta and Kate frozen by her own hit-stop when struck (section 6), the hurt shake would hold still for the freeze and play afterwards. Not observed.
- Because the camera never yaws toward the assist's pick, a target outside the view is struck (the assist turns her body, Source/Hawkeye/Player/HawkeyeCharacter.cpp:2341-2366) without being framed.

### Gaps
- Boss beat cameras were not re-read (dossier 8 covers them). Whether BP_Kate overrides camera properties was not checked.

## 6. Hit-stop and time

### Takeaway
PRESENT AND SOUND as a mechanism for melee (per-actor freeze on both parties, weighted, chain-scaled, tested), but PRESENT BUT SCATTERED as a time system: three independent writers of time exist (per-actor `CustomTimeDilation` for melee hit-stop, global time dilation for parry/perfect dodge/finisher/quiver wheel with no stack), and arrows get no hit-stop at all.

### Cited Findings
- Melee hit-stop: `UMeleeComponent::DeliverImpact` computes seconds with `ComputeHitStopSecondsAfter(weight, tuning, seconds since last stop)` and calls `BeginFreeze` on the attacker (clock dilation) and the victim (montages held at rate 0), only when Kate (or Clint) is a party (Source/Hawkeye/Combat/MeleeComponent.cpp:721-752).
- Length: `lerp(MinSeconds 0.05, MaxSeconds 0.09, weight)`; a blow within `MinGapSeconds` 0.15 s of the last stop gets `ChainScale` 0.4 of its own (Source/Hawkeye/Combat/HitContactRules.cpp:126-139; Source/Hawkeye/Combat/HitContactRules.h:164-180, all EditAnywhere).
- By Kate's weights (constructor, Source/Hawkeye/Player/HawkeyeCharacter.cpp:188, 195, 208, 221): light 0.3 gives 0.062 s, follow 0.35 gives 0.064 s, finish 0.55 gives 0.072 s, heavy 1.0 gives 0.09 s (arithmetic from the formula above).
- Freeze on the attacker sets `CustomTimeDilation = min(saved, FreezeDilation)` with `FreezeDilation` 0.001 (Source/Hawkeye/Combat/HitReactionComponent.cpp:238-242; dossier 7 citing HitContactRules.h:196); the hit-stop counts down on world delta (dossier 2 citing HitReactionComponent.cpp:826-839); `EndFreeze` restores the clock, flushes the knock-back and runs the post-freeze action such as the queued knockdown (HitReactionComponent.cpp:287-314; MeleeComponent.cpp:1201-1215).
- Parry and perfect dodge use global time dilation: `ApplyTimeWarp` sets `SetGlobalTimeDilation` and a timer of `RealSeconds * Dilation`, refused while a finisher runs; parry 0.067 s at 0.1, perfect dodge 0.1 s at 0.3 (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2772-2793, 2915, 3065; HawkeyeCharacter.h:1517, 1533-1536, 1589). `EndHitStop` restores 1 or the wheel's 0.2 (:2786-2793). The finisher sets its own global slow motion (dossier 8 citing FinisherComponent.cpp:207-232).
- Arrow hits: `AArrowProjectile::DamageVictim` sets a pending impact, applies damage, calls `Stagger` and `PlayHitReaction`, but no `BeginFreeze` (Source/Hawkeye/Combat/ArrowProjectile.cpp:470-521).

### Inferences
- Engine behaviour (general UE knowledge, not in this repo): an actor's tick delta and its components' tick deltas are scaled by its `CustomTimeDilation`. If so, during Kate's freeze (about 50 to 90 ms real) her `Tick` timers barely advance: the light buffer has no timer so it is unaffected, but `MeleePress.HeldSeconds`, `Combo` chain window, `ParryBufferRemaining`, dodge and stagger timers, and the melee component's `PhaseRemaining` all pause (Source/Hawkeye/Player/HawkeyeCharacter.cpp:1906-1918 tick order). A heavy hold would therefore need 0.2 s of her own time plus the freeze length in real time. Input events still arrive (the controller is not frozen), so a press during the freeze is evaluated against the frozen phase: in `Recover` after a landed light with chain or hit window open it is buffered (:2273-2277).
- Montage time on Kate stops with the dilation; the victim's montages are held at rate 0 (MeleeComponent.cpp:745-749).

### Gaps
- Whether Enhanced Input "Triggered" timing or the GASP AnimBP is affected by the actor's dilation was not checked.

## 7. Bow in a fight

### Takeaway
PRESENT BUT SCATTERED. Bow and melee are mutually exclusive by guard clauses: no shot can be started from a melee string (the press is dropped), no melee from a draw; a dodge cancels a draw. Time to first arrow from a press is the minimum draw, 0.2 s game time for Kate. Arrow hits give a reticle flash, a surface impact sound and VFX, a stagger and a reaction on the victim, and nothing on the camera.

### Cited Findings
- Draw refused while melee attacking, dodging, staggered, locked out, wheel open, downed (Source/Hawkeye/Player/HawkeyeCharacter.cpp:3892-3895). Melee and parry refused while drawing (:2336, 2868). Dodge cancels the draw through `StopAim` (:3003; dossier 2 citing :1500-1506). Stagger cancels it (:3113-3116); a non-staggering hit does not (dossier 2 citing :3150-3162).
- Drawing calls `NotifyBowDrawStarted`, which stops a sprint toggle, calls `StartAim` and updates walk speed (dossier 8 citing Source/Hawkeye/Combat/BowComponent.cpp:359-363 and HawkeyeCharacter.cpp:1462-1470). Aim gives walk gait and strafing via GASP flags (dossier 8 citing :1557-1584, 748-749). `DrawWalkSpeedMultiplier` 0.6 applies only on a non-GASP character (dossier 9 citing :1644-1656).
- Draw fraction is `clamp(elapsed / FullDrawSeconds)`; release below `MinDrawFraction` is a cancel that spends nothing (dossier 2 citing BowDefinition.cpp:9-12 and BowComponent.cpp:412-419). Kate's bow: `FullDrawSeconds` 0.8, `MinDrawFraction` 0.25 (Source/Hawkeye/Combat/BowDefinition.h:31-35; Tools/Editor/create_weapon_data.py:92, 104-105). There is no separate raise state gating the release (dossier 2, Bow, "Raising: no separate state").
- On hit: impact sound and VFX by surface at the impact point (Source/Hawkeye/Combat/ArrowProjectile.cpp:399-402); damage, `Stagger`, `PlayHitReaction` (:497-507); `NotifyArrowHit` -> `OnHit` (:518-520) -> HUD `FlashHitMarker` on the reticle (Source/Hawkeye/UI/HawkeyeHudWidget.cpp:415, 431-433). No camera call in this path (same lines).

### Inferences
- Time to first arrow from the fire press: 0.25 x 0.8 = 0.2 s of game time at `DrawRate` 1, plus the release press. The bow becomes "raised" through `BowAlpha` blending over `BlendSeconds` (dossier 2 citing BowIKAnimInstance.cpp:208), but nothing waits for it.
- Shooting out of a melee string requires the swing to fully end (`IsMeleeAttacking()` false) and a fresh fire press, since the earlier press is dropped.

### Gaps
- HUD hit-marker duration and look (`HitFlashSeconds`, WBP_Hud) were not read. Headshot-specific feedback was not found in the HUD handler (it ignores `bHeadshot`, HawkeyeHudWidget.cpp:431); other headshot feedback was not searched.

## 8. Audio and VFX timing

### Takeaway
PRESENT BUT SCATTERED. Melee impact sound and puff are played from C++ in the same call that applies damage (not from anim notifies); I found no notify-driven combat sound, though that search was incomplete (see Gaps). Kate has no whoosh or anticipation sound: her melee component is given only hit sounds.

### Cited Findings
- Order inside `ResolveSweep` on a landed blow: build impact, `ApplyMeleeDamage`, knockdown/knock-back, `DeliverImpact` (freeze, reaction, `SpawnImpactPuff`), then `PlayAt(HitSound or HeavyHitSound)` (Source/Hawkeye/Combat/MeleeComponent.cpp:1180-1235; puff at :765, :803-814).
- `SwingSound` plays when the hit window opens (clip path) or at `Strike()` (timer path), i.e. at the hit, not before it (MeleeComponent.cpp:850, 1104). `WindupSound` plays at swing start only if `WindupSeconds >= TelegraphMinWindup` 0.3 s (MeleeComponent.cpp:78-81; MeleeComponent.h:311-313).
- Assignments: BP_HawkeyeCharacter's melee component gets `hit_sound` MS_Melee_Punch and `heavy_hit_sound` MS_Melee_Heavy only; the character gets `stagger_sound` MS_Melee_Stagger and `parry_sound` MS_Parry; the finisher `strike_sound` MS_Melee_Heavy. BP_Thug's melee component gets `windup_sound` MS_Thug_Telegraph, `swing_sound` MS_Thug_BatSwing, `hit_sound` MS_Melee_Punch (Tools/Editor/create_blueprints.py:688-723).
- The melee sound assets are synthesised by script: MS_Melee_Punch, MS_Melee_Heavy, MS_Melee_Block, MS_Melee_Stagger, MS_Parry, MS_Thug_Telegraph, MS_Thug_BatSwing (from a `bat_whoosh` generator), MS_Thug_Hurt, MS_Thug_Death (Tools/Editor/create_audio.py:496, 721-730).
- Parry sound and ring VFX play at the parry midpoint in `TryParry` (Source/Hawkeye/Player/HawkeyeCharacter.cpp:2911-2914). Stagger sound in `HandleStaggered` (:3108).
- The only combat notify classes in Source are `ANS_HitWindow` and `ANS_ComboWindow`, which forward to the melee component (dossier 1 citing Source/Hawkeye/Combat/AnimNotifyState_HitWindow.h:13, AnimNotifyState_ComboWindow.h:13; MeleeComponent.h:156-160). Every melee sound and puff call found is in C++ at the lines above.

### Inferences
- Kate's jab, chain and heavy have no swing whoosh (no `swing_sound` assigned) and no anticipation cue (no `windup_sound`; her 0.1 s jab is below the 0.3 s telegraph threshold by design per MeleeComponent.h:311). Her heavy's 0.6 s wind-up would qualify for `WindupSound` but none is assigned.
- Because sound and puff fire in the same call as damage, they are tied to the sweep result, which is correct for "on contact" but means a whoosh before contact would need a new trigger point.

### Gaps
- My grep for notify-driven sound (`AnimNotify_PlaySound` across Source and Tools) failed on a glob error and was not re-run, so whether the montage builder or import script adds sound notifies is unconfirmed; Blueprint-authored notifies inside montage assets (binary) could also exist and were not inspected.

## 9. What already works, by the tests' account

### Takeaway
PRESENT AND SOUND as a safety net: about 25 automation test files lock combat behaviour, mostly pure-rule tests plus some world tests and one long audit. A rebuild must keep these passing or replace them deliberately.

### Cited Findings (test name, file, what it locks; names from `IMPLEMENT_SIMPLE_AUTOMATION_TEST`)
- Melee core, `Source/Hawkeye/Tests/MeleeCombatTest.cpp`: `Hawkeye.Melee.ThugSwingHitsAndStaggersPlayer` (:47), `Melee.WindupTelegraphsBeforeDamage` (:94), `Melee.KateLightDamageAndTiming` (:191), `Melee.KateHeavyKnocksDown` (:229), `Dodge.InvulnerabilityWindow` (:270), `Dodge.LateDodgeOutlastsTheSwing` (:316).
- Depth, `MeleeDepthTest.cpp`: `Melee.ComboWindowAndDamage` (:66), `Melee.AirChainAdvancesOnMiss` (:173), `Melee.ComboCounterResetAndBonus` (:230), `Melee.ParryWindowPerEnemy` (:297), `Melee.FinisherEligibilityAndInvulnerability` (:386), `Melee.FinisherGate` (:460), `Animation.HitLeanDirection` (:524), `Animation.StrikePoseTargets` (:601), `Melee.SoftLockSelection` (:673).
- Press, weld and freeze, `MeleeWeldTest.cpp`: `MeleeWeld.LightOnPressHeavyOnHold` (:294), `MeleeWeld.KatePressStartsTheLight` (:356), `MeleeWeld.BothPartiesFreezeTheWorldRunsOn` (:446), plus vibration, alignment, knock-back profile, reaction choice, variant scoring, puff (:48-421).
- Assist and magnetism: `MeleeAssistTest.cpp` (rules, pick, closes the gap, forgives a step back, keeps facing; :35-210); `MeleeMagnetismTest.cpp` including `Melee.LightBufferedAfterHeavy` (:239), no pull through walls or over ledges (:129, :171).
- Hit contact and stagger: `HitContactTest.cpp` including `HitContact.HitStopScaling` (:171) and `HitContact.ParryGuardTelegraphUnchanged` (:271); `HitStaggerTest.cpp` (distance by weight, direction, wall clamp, recoil; :53-268).
- Readability and camera: `CombatReadabilityTest.cpp` (`Melee.TargetMarkerLifetime`, `Camera.FightCameraThresholds`, `Camera.FightCameraWidensForTwoThugs`, `Melee.HitStopAndTelegraphGlyph`, `Melee.OffScreenTelegraphCue`; :37-249); `CameraRulesTest.cpp` (lens height, pitch curve, cuts, floor rule, lag clock; :71-526).
- Clips: `CombatAnimTest.cpp` (`CombatAnim.NotifyWindowsTimeTheSwing` :158, `CombatAnim.NoClipKeepsProceduralBehaviour` :386, variants, thug clip fit).
- Bow: `BowComponentTest.cpp` (draw fraction and cancel, speed/spread/damage by draw, perfect window, arrow count, headshot, sticks, recovery, damages and staggers thug; :91-335); `ArrowEmbedTest.cpp`; `AimAssistTest.cpp`; `HawkeyeHudCrosshairTest.cpp` (`Hud.HitMarkerFlash`, :39).
- Fairness and AI: `CombatFairnessTest.cpp` including `Fight.AnnoyanceAndTelegraphMetric` (:479) and heavy/shield/archer rules; `CombatTokenTest.cpp` (priority, queue, ring slots, four melee take turns, budget by group, impact stagger, post-hit grace, fidget; :290-822); `ThugAITest.cpp`, `ThugTreeTest.cpp` (not read).
- Health, difficulty, takedown: `HealthComponentTest.cpp` (:18-164); `DifficultyAccessibilityTest.cpp` (`Difficulty.Table` :83, `Difficulty.ParryWindow` :250, `Accessibility.ShakeAndFlash` :501); `TakedownComponentTest.cpp` (:18-113).
- Character: `HawkeyeCharacterTest.cpp` (aim slows and tightens, sprint cancels aim, aim FOV blend, look sensitivity, rig; :22-222).
- Audit: `Hawkeye.Audit.MeleeFeel` (MeleeFeelAuditTest.cpp:1605), limits at :1484-1498.

### Inferences
- Several tests call members a refactor would move: `GetMeleeHitStopSeconds` is called only from tests (dossier 9 citing CombatReadabilityTest.cpp:216-217 and HitContactTest.cpp:207-208); `UMeleeComponent::OnAttackWindup` is bound only in MeleeCombatTest.cpp:112 (dossier 9). Tests that drive `AHawkeyeCharacter` directly (press, dodge, parry) will need their call sites updated if those functions move.

### Gaps
- Test bodies were not read beyond names and the audit's header and limits; which tests run in the quick gate (`Tools\gate.ps1`) was not checked. No test results were looked at.

## 10. Seams named in claude-docs/architecture.md "Known next steps"

### Takeaway
The document proposes cutting `AHawkeyeCharacter` into components (camera rig, player combat, landing, downed, footstep/noise, quiver input to UI) and moving Kate's move set to a data asset (claude-docs/architecture.md:593-599). Today the class is larger than the doc states, and the combat seam touches about 69 of its 203 out-of-line functions plus every guard clause listed in section 1. No recommendation is made here.

### Cited Findings
- The doc gives 2,212 header lines and 3,840 .cpp lines (claude-docs/architecture.md:595). Current files: `HawkeyeCharacter.h` 2,421 lines, `HawkeyeCharacter.cpp` 3,957 lines, `HawkeyeCharacterTraversalPose.cpp` 230 lines (line counts this session).
- Size measures (grep this session): 203 out-of-line `AHawkeyeCharacter::` function definitions across the two .cpp files; 217 `UPROPERTY` and 144 `UFUNCTION` in the header; 14 `CreateDefaultSubobject` calls; 64 `#include` lines in HawkeyeCharacter.cpp; 5 `TActorIterator<AThugCharacter>` scans (FindSoftLockTarget, FindMeleeAssistTarget, FindParryTarget, CheckPerfectDodge, UpdateFightCamera; dossier 9 citing :2391-2412, 2553-2584, 2797-2823, 3050-3073, 1856-1863). The doc counts about 22 such iterations project-wide (claude-docs/architecture.md:609-610).
- Combat-related out-of-line functions by name (69; selected by a keyword filter, so approximate): melee flow (`Input_MeleePressed/Released`, `PressMelee`, `ReleaseMelee`, `UpdateMeleeHold`, `StartLightAttack`, `StartComboLight`, `StartHeavyAttack`, `GetComboAttack`, `StartMelee`, `AdvanceMeleeFlow`, `HandleMeleeLanded/Missed`, `HandleComboWindowChanged`, `GetSwingPhase`, `IsMeleeAttacking`; Source/Hawkeye/Player/HawkeyeCharacter.cpp:2183-2750), targeting (`FindSoftLockTarget`, `GetMeleeAssistDirection`, `FindMeleeAssistTarget`, `BeginSoftTurn`, `UpdateSoftTurn`; :2391-2644), parry (`FindParryTarget`, `CanParryNow`, `UpdateParryBuffer`, `TryParryFromBuffer`, `TryParry`; :2797-2920), finisher glue (`IsPerformingFinisher`, `TryFinisher`, `HandleFinisherStarted/Struck`; :2924-2980), dodge (`TryDodge`, `CheckPerfectDodge`, `UpdateDodge`; :2984-3096), reactions (`HandleStaggered`, `HandleHealthChanged`, `UpdateHitReactions`; :3100-3170), time (`ApplyTimeWarp`, `EndHitStop`; :2772-2793), arms (`UpdateArmPoses`, `ApplyCombatAnimSet`; :2669-2770), bow/aim glue (`Input_FirePressed/Released`, aim press/release, `StartAim`, `StopAim`, `NotifyBowDrawStarted/Ended`, aim assist; :1416-1526, 2424-2545, 3890-3921), camera combat layers (`UpdateFightCamera`, `GetCameraPunchOffset`, `PlayImpactShake`; :1062, 1848-1883), downed (`EnterDowned`, `AdvanceDowned`, `TryPartnerRevive`, `ReviveFromDown`; :420-504), `IsLockedOutByTakedown` (:3885), `Input_Takedown` (:3931).
- Move-set data that the data-asset seam would move: `LightAttack`, `HeavyAttack`, `ComboFollowAttack`, `ComboFinishAttack`, `Combo`, `ComboEnderFinisherSeconds`, parry (`ParryRange`, `ParryAngleDegrees`, `ParryStaggerSeconds`, `ParryHitStopSeconds`, `ParryVfx`, `ParrySound`), perfect dodge (3), dodge (`DodgeDistance`, `DodgeSeconds`, `DodgeInvulnerableSeconds`, `DodgeCooldownSeconds`, `DodgeTapSeconds`), `LightBufferSeconds`, `HeavyHoldSeconds`, `bLightAttackOnPress`, soft lock and assist (7), `HitStopTimeDilation`, camera kick (3), `StrikePose`, `HitLean` (Source/Hawkeye/Player/HawkeyeCharacter.h:686, 1474-1625). Readers include the constructor (Source/Hawkeye/Player/HawkeyeCharacter.cpp:171-221), `GetMeleeHitStopSeconds` (:1885-1890), the partner (`Partner->StartLightAttack()`, dossier 3 citing Source/Hawkeye/Partner/HawkeyePartnerController.cpp:545), the boss fight writing Kate's finisher camera values (dossier 8 citing Source/Hawkeye/Boss/BossFightSubsystem.cpp:1339-1372), and the tests in section 9.
- Dependencies a combat component would need from the character today: `UMeleeComponent`, `UBowComponent`, `UFinisherComponent`, `UTakedownComponent`, `UHitReactionComponent`, `UHealthComponent`, `UInventoryComponent`, `UCombatAnimSet` (`ApplyCombatAnimSet`, :2752-2770), the character's traversal predicates `IsZipping`, `IsTraversing`, `IsRolling` (Source/Hawkeye/Player/HawkeyeCharacter.h:138, 142, 527), `StopAim`/crouch/slide (:3003-3007, 2364), movement root motion (:3033-3043), and the HUD/Hints/Playtest/AI readers listed in section 1.

### Inferences
- The two seams overlap: the move-set fields are read by the same functions the combat-component seam would move, and by tests and the partner, so the order of the two changes determines how many call sites change twice.

### Gaps
- Blueprint graphs calling `BlueprintCallable`/`BlueprintPure` members on the character were not searchable (binary). Exact counts of external callers per member were not taken.

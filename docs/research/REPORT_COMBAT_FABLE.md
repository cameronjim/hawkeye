# Rebuild Kate's fight from the state up

Research date 2026-11-30, against `main` at `6c082d2`. Nothing in this report was built, run or played, and nobody in this research watched the gameplay footage on your machine. Code statements come from reading the repository; runtime behaviour is inferred from code paths. External claims carry a link and a label: **developer** (a statement by someone at the studio that made the game), **developer on another game** (a developer talking about someone else's game), **community** (wiki, forum, tutorial, critic or player measurement), or **estimate** (my number, unsourced).

## 1. Executive summary (max 10 sentences)

Your combat feels bad for three reasons that no amount of number tuning will fix on its own: Kate has no single combat state or input priority table, so presses are silently dropped and nothing on screen tells you why; thugs have no "engaged at close range" behaviour, so every punch sends a staggered thug walking away with his back to you; and every hit is measured against the thug's capsule, so a man on the floor is still punched in empty air and the blow registers. The remaining complaints (shallow strikes, weak hit reactions on Kate, no visible parry, a timid telegraph, synthetic sound, inconsistent ragdolls) are content and tuning problems sitting on top of a hit-stop, token and motion-warping foundation that is mostly sound and well tested. The external research found that studios publish almost no frame numbers: the best-sourced anchors are community measurements from other games (a 9-frame input buffer in Super Smash Bros. Ultimate, a 12-frame deflect window in Sekiro, 9/11/13-frame hit-stop in Street Fighter), plus developer descriptions of the techniques Insomniac, Santa Monica, Naughty Dog and Rocksteady use. The plan therefore treats almost every number as an estimate to tune in-editor, which is why phase C1 builds an on-screen combat overlay and moves Kate's move set and the thug tuning into data assets before any behaviour changes. Do not adopt the Gameplay Ability System: build one C++ `UHawkeyeCombatComponent` with an explicit state enum, a timestamped input buffer and a data-driven cancel table, and copy GAS's "montage owns timing, notifies send events" pattern without the plugin. After C1, the order is player core (C2), enemies that stay in the fight (C3), hits that land on bodies (C4), threat and counter (C5), strike content and impact (C6), the bow inside the melee flow (C7), and dodge-through flow (C8). The game stays playable after each phase, and each phase names the playtest observation and the overlay readout that prove it worked. The single most useful thing you can do before starting is spend ten minutes with `hawkeye.DebugThugs 1` and `hawkeye.DebugTokens 1` on in the playtest block, because those two existing views will confirm or kill the top two root causes in one fight.

## 2. Core principles (ranked, each with sources)

**1. The player's defensive action must be able to interrupt nearly everything, and the AI must cover the moments it cannot.** A design analysis of Marvel's Spider-Man states that "absolutely every standard combat animation can be cancelled into a dodge" while finishers cannot, and that enemies do not attack during finishers ([Game Developer, Costiuc, design analyst](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis)). Insomniac's AI postmortem describes invincibility added to Spider-Man's attack animations so enemies could not knock him out of attacks already started, with exceptions for spammed moves, dodges and boss fights ([Game Developer on Noonchester's GDC 2019 talk, developer](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-)). The contrary case is instructive: a critic's analysis of Arkham Origins reports that removing Batman's ability to interrupt his own attack to counter was felt as lost responsiveness, though readers in the comments dispute whether it changed ([Twenty Sided, community](http://www.shamusyoung.com/twentysidedtale/?p=21722)). My inference: dodge and counter sit at the top of the priority table, cancel from frame 1 of any standard attack, and the game protects uncancellable moves by withholding enemy attacks rather than by hoping the player waits.

**2. Buffer intent briefly and only near the end of an action, then consume it by priority.** The best-documented buffer is Super Smash Bros.: 10 frames at the end of most moves in Brawl and 9 in Ultimate (about 150 ms at 60 fps), with a fixed priority order in Smash 4 (specials, shield, attacks, jumps, stick) ([SmashWiki, community, another game](https://www.ssbwiki.com/Buffer)). No buffer length has been published for Spider-Man, Arkham, God of War (2018), DMC or Sekiro. Enhanced Input has no buffer of its own; community practice is a timestamped buffer consumed while a montage window is open ([UE forum, community](https://forums.unrealengine.com/t/combo-with-multiple-input/2776040)).

**3. Enemies attack in turns, and the turn system is what makes the fight fair and readable.** Spider-Man passes an attacker token, prioritises on-screen attackers, slows off-screen ranged fire to give Spider-Sense "a fraction of a second more", and starts a "momentary enemy idle timer" after a dodge ([Game Developer, developer](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-)). Kingdoms of Amalur published the most complete numbers: grid capacity 12, soldier weight 4, troll weight 8, attack capacity 10, attack costs 3 to 6, eight slots, waiting enemies standing at assigned slots on an approach ring ([Dawe, Game AI Pro ch. 28, developer](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf)). DOOM (2016) uses per-attack-type token pools per difficulty with token stealing ([Game Developer, secondary write-up of id's GDC talks](https://www.gamedeveloper.com/design/cyber-demons-the-ai-of-doom-2016-)). Your token system already implements this pattern; its problem is what non-holders and hit thugs do, not the tokens.

**4. Every hit needs an immediate, exaggerated, readable reaction, and both parties freeze for an instant.** God of War (2018) "pops the target to the hit pose and holds both Kratos and the target in that first frame for a short duration", with reactions that "break reality with huge pose changes, flips, and even air juggling" ([PlayStation Blog, Wohlwend of Naughty Dog, developer on another game](https://blog.playstation.com/?p=370399)). Sakurai's eight hit-stop techniques include shaking the victim more, keeping the attacker moving slightly, and interpolating into the damage pose ([Nintendo Wire summary of Sakurai's video, community summary of a developer](https://nintendowire.com/news/2022/12/12/this-week-in-sakurai-12-5-12-11-fine-tuning-hit-stop-and-cheating-the-system/)). Itsuno (DMC5) wants heavy hits stressed by a hit-stop that holds part of the animation longer, and says feedback "should be visual, audio. You need to hear it." ([Kotaku on his GDC 2019 talk, developer](https://kotaku.com/devil-may-cry-5s-director-tells-us-how-they-made-combat-1833642299)). The only per-strength durations found are community frame counts from Street Fighter: about 9, 11 and 13 frames for light, medium and heavy, and about 12 frames on the victim only for projectiles ([sonichurricane, community, another genre](https://sonichurricane.com/?p=1043)).

**5. Telegraphs must be long, loud and coded by the answer they demand.** Naughty Dog replaced short, undodgeable tells with "longer enemy attack tells" and "more obvious enemy attack tells" in The Last of Us Part II, so that "skilled players can survive unscathed" ([Chou, GDC 2021 slides, developer](https://media.gdcvault.com/GDC+2021/Melee+AI+in+The+Last+of+Us+Part+II.pdf)). Sucker Punch credits God of War's yellow and red rings, which indicate the required response, as the model for Ghost of Tsushima's parryable and unblockable glints ([PlayStation Blog, Fishman, developer on another game](https://blog.playstation.com/?p=370399)). No studio has published a telegraph lead time in milliseconds; a critic estimates Arkham's counter window at "about a second" after the warning appears ([Twenty Sided, community](http://www.shamusyoung.com/twentysidedtale/?p=21722)).

**6. Attacks reach the target; the player picks the target, the game closes the distance.** Camouflaj's founding insight for Arkham Shadow was "Batman doesn't walk across the room. Batman punches across the room" ([ESPN, Payton quoting Darcey, developer](https://global.espn.com/gaming/story/_/id/44602369/batman-arkham-shadows-virtual-reality)). Insomniac's web strikes let Spider-Man "instantly approach" an enemy, and sync joints and anchors align him to the target on the fly ([Game Watch on Coddington's GDC 2019 talk, developer](https://game.watch.impress.co.jp/docs/news/1175860.html); [Game Developer, developer](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-)). Naughty Dog published a root-motion scaling formula, `Ideal Movement Multiplier = Projected Distance to Cover / Raw Remaining Distance`, where the projected distance includes target speed times remaining time ([Chou slides, developer](https://media.gdcvault.com/GDC+2021/Melee+AI+in+The+Last+of+Us+Part+II.pdf)). UE5's Motion Warping with Skew Warp and Facing rotation is the engine tool for it ([Epic docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)).

**7. In a close third-person camera, keep shake small and let sound and animation carry the impact.** God of War's camera shake "is also significantly reduced", which hurts impact perception but "greatly improves legibility", and the loss is "made up for in audio and animation" ([PlayStation Blog, Wohlwend, developer on another game](https://blog.playstation.com/?p=370399)). God of War's sound team aligned the waveform apex of the axe-catch sweeteners with the hand-grab frame and used side-chain compression to duck lesser sounds under big attacks ([A Sound Effect, Clanin and Niederquell, developer](https://www.asoundeffect.com/god-of-war-sound/)).

**8. Ranged and melee are one arsenal, with the ranged move one button away and cancellable.** God of War put Atreus's arrows on a dedicated button, and Ragnarök made playable Atreus's attacks "less committed" so he can evade out of them ([PlayStation, Evolution of Atreus, developer](https://www.playstation.com/en-us/editorial/god-of-war-ragnarok-evolution-of-atreus/)). Horizon Forbidden West's combat lead wanted the player to "go back and forth between melee and range", with melee charging a payload that an arrow detonates ([PlayStation Blog, Zopfi, developer](https://blog.playstation.com/?p=355446)). Aim assist is a stack of friction, magnetism, centering and bullet magnetism, deliberately hidden from the player ([Game Developer, Smart quoting Griesemer of Bungie, developer](https://gamedeveloper.com/design/why-not-just-use-thumbsticks-); [Insomniac GDC 2013 abstract, developer](https://gdcvault.com/play/1017942/Techniques-for-Building-Aim-Assist)).

**9. You cannot tune what you cannot see.** This one is my inference from your notes ("tbh idek what works", "not even sure if the tokens work") and from the diagnosis that every refusal in `StartMelee`, `TryParry`, `TryDodge` and `Input_FirePressed` returns without a log line (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:2335-2339, 2866-2871, 2988-2997, 3892-3895`). God of War's sound designers named the lack of a real-time animation previewer as a cost to iteration ([A Sound Effect, Sanchez, developer](https://www.asoundeffect.com/god-of-war-sound/)). Epic's Rewind Debugger records anim graphs and notifies for scrubbing ([Epic docs](https://dev.epicgames.com/documentation/unreal-engine/animation-rewind-debugger-in-unreal-engine)).

## 3. Reference architecture in UE5

The recommended shape is a small number of C++ owners with one job each, tuned entirely from data assets, with montages owning timing and Blueprints owning nothing that has rules. Every piece below either exists in the repository today in a scattered form or is a thin addition to an engine feature you already use.

**GAS decision: do not adopt it.** GAS gives tag-gated activation, cancel and block rules, cooldown effects, gameplay cues and montage event tasks, but its distinguishing value is multiplayer prediction, it has no input buffer (you would write one anyway), and the community case against it for single-player games is that the logic of one ability fragments across abilities, effects, tags and calculation classes ([GASDocumentation, community](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md); [Stevenson, community](https://masonstevenson-dev.github.io/posts/2023-09-23-GAS)). Your project also has about 25 combat test files that drive `AHawkeyeCharacter` and `UMeleeComponent` directly, and a GAS migration would rewrite all of them for no player-visible gain. Copy the one GAS idea worth having: the montage owns timing and fires typed events into the combat logic. I commit to this and the plan does not revisit it.

**Player combat state: `UHawkeyeCombatComponent` (new, C++).** It owns one enum, `EHawkeyeCombatState { Free, Startup, Active, Recovery, Dodge, Counter, Staggered, Drawing, Releasing, Finisher, Takedown, Downed, Locked }`, plus a `FGameplayTagContainer` for modifiers (for example `State.Uninterruptible`, `State.Airborne`). It replaces the 25-odd flags and timers spread over `AHawkeyeCharacter`, `UMeleeComponent`, `FHawkeyeMeleePress`, `FHawkeyeComboTracker`, `UBowComponent`, `UFinisherComponent`, `UTakedownComponent`, `UHitReactionComponent` and `UHealthComponent` (for example `bLightBuffered`, `DodgeRemaining`, `StaggerRemaining`, `bDowned`, `bIsAiming`, `HawkeyeCharacter.h:2014-2393`) with one authoritative answer, and it replaces the five hand-written guard clauses (`HawkeyeCharacter.cpp:2335-2336, 2866-2868, 2931-2932, 2988-2997, 3892`) with one function, `CanStart(Action) -> FHawkeyeRefusal`, which returns a reason that the overlay and log show. Existing components (`UMeleeComponent`, `UBowComponent`, `UFinisherComponent`, `UTakedownComponent`) keep their mechanics and become executors that the combat component starts and cancels. I recommend a hand-written enum state machine over a StateTree for the player because the rules must run synchronously inside one input frame and be unit-testable as pure functions; no source shows Epic recommending StateTree for player combat state.

**Input buffer: `FHawkeyeInputBuffer` (new, pure struct, tested).** One slot per channel (Defence, Special, Bow, Attack, Move), each holding `{ActionTag, PressTime, bStillHeld}`. A press is stored when `CanStart` refuses; each tick the component tries the highest-priority live entry; entries expire after their action's `BufferSeconds`. Store world real time, not frames, so hit-stop cannot stretch the buffer. Enhanced Input triggers decide what was pressed; the buffer decides when it is consumed.

**Move data: `UHawkeyeMoveSet` data asset (new).** One per character (`DA_MoveSet_Kate`, `DA_MoveSet_Clint`). Each `FHawkeyeMoveSpec` holds the anim role, damage, weight, contact, and the timing windows in montage seconds: `HitStart`, `HitEnd`, `ComboOpen`, `DodgeCancelFrom`, `AnyCancelFrom`, plus `CancelsInto` tag lists and a priority. Each tick the component reads `Montage_GetPosition` and compares it to these windows, so the `ANS_HitWindow` and `ANS_ComboWindow` notifies become authoring and visualisation aids, not the source of truth. This sidesteps the NotifyState begin and end bugs on montage restart and cancel that Epic staff acknowledged in 2025 ([UE forum, Epic staff reply](https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832)). The window values still come from `Tools/Data/Anims/manifest.json` through `import_combat_anims.py`, which should write them into the anim set's `FCombatClipData` so code and montage cannot disagree.

**Targeting: `UHawkeyeTargetingComponent` (extract from the character).** It merges `FindSoftLockTarget`, `FindMeleeAssistTarget`, `FindParryTarget` and the perfect-dodge scan (`HawkeyeCharacter.cpp:2391-2412, 2553-2584, 2797-2823, 3050-3073`) into one scored selector: candidates in a radius, reference direction from the stick in camera space or camera forward when the stick is idle, score from angle, distance, on-screen and current-target bonus, filtered by state (standing, downed, dazed). It locks the target from the start of a strike to its hit frame (Amalur's "lock during attack" rule) and re-picks only when a challenger beats the incumbent by a margin. Its reference point is the body (pelvis bone), not the capsule, which fixes the downed-target bug at the root.

**Hit pipeline: sweep, event, impact subsystem.** Keep the limb sweep in `UMeleeComponent` (it already sweeps socket to socket inside the hit window, the same idea as the MIT-licensed MeleeTrace plugin, [GitHub](https://github.com/rlewicki/MeleeTrace)). Its result becomes one `FHawkeyeHitEvent` (attacker, victim, bone, point, direction, weight tier, source melee or arrow). A new `UHawkeyeImpactSubsystem` (world subsystem) consumes it and fires, on the same frame, the hit-stop, the impact audio with transient on the contact frame, the VFX, the camera kick, the controller rumble and the victim reaction request. Arrows send the same event, so they finally get hit-stop and camera feedback. All tier values live in one `UHawkeyeImpactTuning` data asset.

**Time: `UHawkeyeTimeSubsystem` (new).** One owner for global time dilation with a priority stack of requests (finisher slow motion, parry beat, perfect dodge, quiver wheel, aim slow), so the five writers today cannot overwrite each other (`HawkeyeCharacter.cpp:2772-2793`; `FinisherComponent.cpp:207-232` per the dossier). Per-hit hit-stop stays per-actor as it is now (`UHitReactionComponent::BeginFreeze`), which is the right split: global dilation for beats, per-actor freeze for hits.

**Enemy side.** The existing `UCombatTokenSubsystem` remains the attack director. The thug StateTree gains a `Pressed` state (engaged at close range, faces Kate, shuffles, blocks or backs a step while she attacks) and a `Dazed` state (own clip, faces Kate, no token request for a set time). Thug facing in combat moves from orient-to-movement to controller focus: `SetFocus(Kate)` with `bUseControllerDesiredRotation` while Alerted, so a thug can walk backwards or sideways while facing her. A new `UHawkeyeEncounterSubsystem` holds squad awareness: alert groups by transitive proximity, a shared last-known position with a timestamp, and combat noise as a stimulus.

**Threat channel: `UHawkeyeThreatSubsystem` (new).** Subscribes to `OnAttackWindup` (today subscribed only by a test, `Tests/MeleeCombatTest.cpp:112`) and drives every telegraph channel from one event with one progress value: glyph, body emissive ramp, screen-edge pulse, rumble, audio sting. Colour encodes the answer (counter or dodge), as God of War's rings do.

**Camera.** Keep the spring arm and the custom fight camera. Replace the hand-written two-sine shake (`HawkeyeCharacter.cpp:1722-1731`) with `UCameraShakeBase` assets (Perlin pattern, Single Instance) per hit tier ([Epic docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/camera-shakes-in-unreal-engine)). Add soft framing: a slow yaw nudge toward the locked melee target when it is near the screen edge. Do not move to the Gameplay Camera System; the 5.9 docs label it Experimental with a shipping caution ([Epic docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-camera-system-overview)).

**Animation.** Locomotion stays in the Game Animation Sample's motion matching. Every authored attack, dodge, counter and reaction is a montage injected through the sample's Default Slot, which is where the sample injects traversal montages and where offset-root and aim offset are suppressed while a montage plays ([Epic GASP docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/game-animation-sample-project-in-unreal-engine)). Bow draw while moving uses an upper-body slot. Motion Warping (already used) closes distance. Keep `UCombatAnimSet` roles rather than moving to Chooser Tables: the role table is generated by script and covered by tests, whereas Chooser assets are binary, hard to diff, and the docs still label them Experimental even though Epic staff call them production ready ([UE forum, Epic staff](https://forums.unrealengine.com/t/how-close-is-the-chooser-plugin-to-production-readiness/2709573)). Do not adopt Contextual Animation for paired moves; your finisher already pairs attacker and victim montages with a warp.

**Debug.** A `hawkeye.DebugCombat` console variable draws a Canvas overlay (described in C1). Turn on Rewind Debugger recording for PIE to scrub any bad exchange frame by frame. I recommend the Canvas overlay over a Gameplay Debugger category because the Gameplay Debugger extension API described in the 5.9 docs looked like the legacy pre-4.13 one, and the current `FGameplayDebuggerCategory` route is unverified from a source.

## 4. Diagnosis of current code (root cause per FEEL_NOTES item, architectural vs tuning, with file paths and line references)

Every cause below is cited to the source, not to the dossier. The 152 file and line ranges in this section were each resolved to a real file and line and then read against the claim they support; paths are relative to the repository root, at `main` `6c082d2`. Nothing was observed running, so "what happens in a fight" is still a reading of code paths. Section 4.18 lists where the dossier was wrong and what it left out. "Picked up by" names the phase in section 5 that fixes it.

### 4.1 "enemies often turn away or start walking away mid fight while im punching them"

**Root cause.** Every light punch (15 damage, `bStagger`, `Source/Hawkeye/Player/HawkeyeCharacter.cpp:171-178`) is above the thug's `StaggerThreshold` of 10 (`Source/Hawkeye/Combat/HealthComponent.h:58`), so `HitReaction` staggers him for `StaggerSeconds` 0.5 s (`Source/Hawkeye/World/ThugCharacter.h:617`; `Source/Hawkeye/World/ThugCharacter.cpp:924`), cancels his swing and stops his movement (`Source/Hawkeye/World/ThugCharacter.cpp:930, 937`). The Stunned state releases his attack token (`Source/Hawkeye/World/ThugStateTreeNodes.cpp:34-42, 151-159`). When the stagger ends the tree re-enters at the root and, without the token, picks `HoldRing` or `BackOff` (`Source/Hawkeye/World/ThugTreeBuilder.cpp:254-266`). `HoldRing` walks him to a spot 300 cm from Kate on his own side (`MeleeWaitRingDistance`, `Source/Hawkeye/World/ThugAIController.h:236`; `Source/Hawkeye/World/ThugAIController.cpp:1845-1870`; slot yaw from his own bearing, `Source/Hawkeye/Combat/CombatTokenSubsystem.cpp:407`). Because the pawn uses `bOrientRotationToMovement = true` and `bUseControllerDesiredRotation = false` (`Source/Hawkeye/World/ThugCharacter.cpp:250-263`), walking out turns his back to her, and `FaceTarget` is only an instant `SetActorRotation` when he stops (`Source/Hawkeye/World/ThugAIController.cpp:1980-1991, 1921-1942`), so arrival is a one-frame 180-degree snap. There is no `SetFocus` anywhere in `Source/Hawkeye/World`; the only two calls in the game module are the partner's (`Source/Hawkeye/Partner/HawkeyePartnerController.cpp:536, 714`). After two finished swings `BackOff` walks him 200 cm straight away (`Source/Hawkeye/World/ThugAIController.cpp:905-906, 1951-1973`), and the swing count survives a stagger, so a thug hit after his second swing comes out of the stagger straight into the back-off. Gunners she closes on back away to 600 cm (`Source/Hawkeye/World/ThugAIController.cpp:1283-1330`) and archers zip off when crowded under 800 cm (`Source/Hawkeye/World/ThugAIController.cpp:886-889`).

**Classification.** Architectural first: the melee loop has only ring, swing and back-off, with no "engaged at close range" state, and the body has no facing control while moving. Tuning second: ring radius 300 cm, back-off 200 cm after 2 swings, stagger 0.5 s. **Picked up by C3.**

### 4.2 "no parry animation"

**Root cause.** A parry exists and plays a clip, but it is invisible as a parry. It fires on the same button as the jab whenever a thug in front is in his telegraph (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:2259-2265`; on Normal the window is the whole 0.6 s telegraph, `Source/Hawkeye/Settings/DifficultySubsystem.cpp:24`, `Source/Hawkeye/Combat/MeleeRules.cpp:334-337`). Kate's clip is Mixamo's untrimmed "Block", a guard raise rather than a deflection, with default blends (`Tools/Data/Anims/manifest.json:198`; `Tools/Editor/import_combat_anims.py:81, 695`), played from frame 0 at rate 1 (`Source/Hawkeye/Combat/CombatAnimPlayback.cpp:130-139`). The parried thug has no "parried" role: with no pending impact, he plays the ordinary gut-hit clip a jab would cause (`Source/Hawkeye/Combat/CombatAnimPlayback.cpp:97-98`; `Source/Hawkeye/Combat/CombatAnimSet.cpp:255-283`). The slow-motion beat is 0.067 s of real time at 0.1 dilation (`Source/Hawkeye/Player/HawkeyeCharacter.h:1517, 1589`; `Source/Hawkeye/Player/HawkeyeCharacter.cpp:2911-2915`), about 4 frames, too short to perceive as a beat. Nothing commits Kate after the parry, so the next light press cuts the clip (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:2259-2290`). The 1.5 s parry stagger (`Source/Hawkeye/Player/HawkeyeCharacter.h:1513`) outlasts the victim's clip and he stands in idle, which reads as recovery.

**Classification.** Content (weak Kate clip, no victim clip), architectural (no counter input, no parried-attacker role, no committed beat), tuning (beat length). **Picked up by C5.**

### 4.3 "enemy can fall and we are still standing up and punching nothing but it registers"

**Root cause.** Target selection filters only dead thugs (`!It->IsLimp()`, `Source/Hawkeye/Player/HawkeyeCharacter.cpp:2568`, confirmed in this session), so knocked-down thugs stay valid strike targets. Their capsule stays upright where they fell and "still takes hits and arrows" (`Source/Hawkeye/World/ThugCharacter.cpp:1037-1041`). Contact planning aims at the capsule for a downed thug (`Source/Hawkeye/Combat/MeleeComponent.cpp:347-354`), so the warp pulls Kate to the empty capsule. Two hit paths then land: with a ragdoll knockdown the limb sweep deliberately counts the capsule ("there the capsule still counts", `Source/Hawkeye/Combat/MeleeComponent.cpp:625-635`); with a clip knockdown the sweep passes over the body on the floor and the assist's forgiveness lands the blow anyway (`Source/Hawkeye/Combat/MeleeComponent.cpp:1118-1136, 1150-1159`; reach 234 cm and 30 degrees). Puff and sound are placed on the capsule (`Source/Hawkeye/Combat/MeleeComponent.cpp:700-717, 812, 1233-1235`). No ground strike exists (`Tools/Data/Anims/manifest.json:184-193`), and the finisher, which is the intended move on a downed thug, is on the Takedown button, not the light button. The code knows the right answer elsewhere: the finisher rule measures to the mesh (`Source/Hawkeye/Combat/MeleeRules.cpp:346-347`).

**Classification.** Architectural (targeting, contact and hit detection have no notion of a body that has left its capsule) plus content (no ground-strike clip). **Picked up by C4.**

### 4.4 "combat animations are not exaggerated enough they are too shallow"

**Root cause.** Every Mixamo light is trimmed to start 0.265 source seconds before its hit and played at 1.15x, so contact lands 0.23 s after the press (`Tools/Data/Anims/manifest.json:184-197`; table in the animation diagnosis, section 3). The 0.1 s blend-in (`Tools/Editor/import_combat_anims.py:695`) eats about half of that, leaving roughly 0.13 s of visible wind-up: the trim almost certainly removed the weight shift and shoulder cock. In a chain the next montage starts the moment the combo window opens, 0.1 s after contact (`Source/Hawkeye/Combat/MeleeComponent.cpp:42-45`; `Source/Hawkeye/Player/HawkeyeCharacter.cpp:2268-2278`), so follow-through is never seen. The authored jab, variant 0 of Light1, is deliberately compact (pelvis yaw at most 11 degrees, `Tools/Blender/build_clips.py:900-921`). Motion warping can glide the capsule up to 253 cm at up to 1100 cm/s while the legs play a 30 cm step (`Source/Hawkeye/Combat/MeleeComponent.cpp:372-374`; `Source/Hawkeye/Combat/MeleeRules.cpp:181-185`), so strikes read as sliding. Victim reactions are small: 18 cm shove, 0.05 to 0.07 s hit-stop for lights, physical flinch capped at 0.5 blend (`Source/Hawkeye/Combat/HitContactRules.cpp:126-139, 287-297, 336-353`).

**Classification.** Content (clip choice, authored amplitude) plus tuning (trims, rates, blends, chain cut points, knock-back). The underlying montage, warp and hit-stop systems are sound. **Picked up by C6.**

### 4.5 "ragdoll animations are still not consistent"

**Root cause.** At least seven paths put a thug on the floor, chosen by which attack hit him and by a launch-speed threshold of 450 (`Source/Hawkeye/World/ThugCharacter.cpp:1043-1046`; `Source/Hawkeye/World/ThugCharacter.h:651`), and they use two different physics models. The knockdown ragdoll sets every body to one flat velocity with default damping, no blend from the pose and no settle (`Source/Hawkeye/World/ThugCharacter.cpp:1055-1091`), while the death ragdoll (`Source/Hawkeye/Combat/HitReactionComponent.cpp:724-817, 906-936`) is held asleep through hit-stop, thrown by a weighted model with caps, blended from a clip only if one was playing, damped on landing and put to sleep. The same thug goes down in place (heavy, bola, far blast) or flies 450 cm/s with a hop (near blast, archer, `Source/Hawkeye/Combat/ArrowEffects/ExplosiveBlast.cpp:115-116`). Killing a thug who is already a knockdown ragdoll freezes the moving bodies then pops them. Get-up runs after a fixed 3 s with no settle test (`Source/Hawkeye/World/ThugCharacter.cpp:1093-1104`), and back-or-front is one sign test (`Source/Hawkeye/Combat/HitContactRules.cpp:397-400`) that flips for a body on its side. No physics substepping is configured (`Config/DefaultEngine.ini:127-128` holds only two debug lines), and physics runs on a hidden driver mesh with the visible body retargeted from it (`Source/Hawkeye/Player/BodyLook.cpp:87-108`).

**Classification.** Architectural (two ragdoll models, path chosen by launch speed), tuning (launch, lift, damping, hold rules), content (one in-place knockdown clip). **Picked up by C4.**

### 4.6 "enemies dont detect me - if one enemy detects me, then all in the same area (not too far away) should detect me as well"

**Root cause.** The squad alert exists but does not do what you expect. 1.5 s after a thug goes Alerted (`SquadAlertDelay`, `Source/Hawkeye/World/ThugAIController.h:198`, confirmed), squadmates of the same `AlertGroup` within 1500 cm of the alerter with a clear eye-to-eye line become only Suspicious, not Alerted, get no target, and do not relay (`Source/Hawkeye/World/ThugAIController.cpp:689-752`). They then walk at 300 cm/s to the spot and must see Kate themselves for 0.6 s (`Source/Hawkeye/World/ThugAIController.cpp:831-846`). If the alerter dies within 1.5 s nothing is sent (`Source/Hawkeye/World/ThugAIController.cpp:355-367`). Fight noise is not a stimulus: punches, hits and thug gunshots call no `MakeNoise`. The only three calls outside tests are the takedown (`Source/Hawkeye/Combat/TakedownComponent.cpp:361`), Kate's footsteps (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:404`) and the arrow switch (`Source/Hawkeye/World/ArrowSwitch.cpp:87`). Sight is a 35-degree half-angle cone (`Source/Hawkeye/World/ThugAIController.h:60-69`). The test `Hawkeye.Thug.SquadAlertPropagation` asserts the current "suspicious" result (`Source/Hawkeye/Tests/EnemyTypesTest.cpp:506-543`), so this is designed behaviour, not a bug.

**Classification.** Architectural (alert result is Suspicious, no shared target, no chaining, no combat noise), tuning (cone, radius, delay, confirm time). **Picked up by C3.**

### 4.7 "i dont have animations for when enemies hit me"

**Root cause.** Kate has hit clips and a path that plays them, but only through `HandleStaggered`, which fires only when one hit's damage is strictly above her stagger threshold of 10 (`Source/Hawkeye/Combat/HealthComponent.cpp:36-39`). On Story a fist does 9 (15 from `Source/Hawkeye/World/ThugCharacter.cpp:100` times the 0.6 `ThugDamage` row, `Source/Hawkeye/Settings/DifficultySubsystem.cpp:21`) and never staggers her. On every difficulty the hit grace (0.8 / 0.6 / 0.45 s, `Source/Hawkeye/Settings/DifficultySubsystem.cpp:40`) makes a second blow return 0 damage and no event at all (`Source/Hawkeye/Combat/HealthComponent.cpp:72-82`), and the dodge's invulnerability does the same. A non-staggering hit shows only a 5-degree, 0.2 s spine lean and a shake (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:3150-3162`; `Source/Hawkeye/Combat/BowIKAnimInstance.h:239`). Her physical flinch is off (`bPhysicalReaction` false, `Source/Hawkeye/Player/HawkeyeCharacter.cpp:225-226`). Staggering hits start the clip at its peak frame with zero blend (`Source/Hawkeye/Combat/CombatAnimPlayback.cpp:79-82`) and can be cut after 0.35 s by her next attack. Whether the sample AnimBP's Default Slot shows full-body montages at full weight was not inspected.

**Classification.** Tuning (threshold versus damage, hit grace suppressing feedback, lean size), content (short authored clips), possible architectural (if the Default Slot is weighted down). **Picked up by C4** (reaction tiers), with the slot check in **C1**.

### 4.8 "when enemy is about to hit me the indicator is not aggressive enough like insomniac"

**Root cause.** The telegraph is four small, separate, binary cues during the wind-up only: a red emissive step on the ski-mask region (intensity 3, `Tools/Editor/create_world_blueprints.py:63-64, 84-93`; `Source/Hawkeye/World/ThugCharacter.cpp:645-663`), a 36 pt "!" glyph growing 30% with a 12% pulse (`Source/Hawkeye/UI/HawkeyeThugOverheadWidget.h:133`; `Source/Hawkeye/Combat/CombatReadability.cpp:114-124`), which is the same character as the calm alert glyph, a quiet 0.12 s sine blip at gain 0.2 shared with the gunner's pistol raise (`Tools/Editor/create_audio.py:481-486`), and an off-screen copy on an ellipse round Kate. No rumble (a search of `Source/` for `ForceFeedback` returns nothing, tests included), no screen-space effect, no escalation toward impact, no glyph for archers. Melee lead time is the wind-up, 0.6 s for fists and bat at every difficulty (`Source/Hawkeye/World/ThugCharacter.cpp:99-146`).

**Classification.** Mostly tuning (sizes, colours, levels, lead time), with an architectural part (no screen, controller or audio-escalation channel; nothing subscribes to `OnAttackWindup`). **Picked up by C5.**

### 4.9 "not even sure if the tokens work properly tbh"

**Root cause.** The tokens work as coded and have no leak: a staggered, knocked-down or dead holder returns his token at once, and tests check it (`Source/Hawkeye/Tests/CombatTokenTest.cpp:629, 640`). What reads as broken is the design doing its job. With two melee thugs on Normal the group budget is 1 (`Clamp(ceil(2 x 0.5), 1, 2)`, `Source/Hawkeye/Combat/CombatTokenRules.cpp:15-19`; `Source/Hawkeye/Settings/DifficultySubsystem.cpp:33-39`), so one always circles at 300 cm; the last attacker goes to the back of the line; each finished swing sends him out to the ring for a 1.2 s cooldown (`Source/Hawkeye/World/ThugAIController.cpp:1944-1949`; `MeleeCooldownSeconds`, `Source/Hawkeye/World/ThugAIController.h:220`); a hit thug loses his turn (4.1); and a gunner without the single ranged token stands still facing her with no telegraph (`Source/Hawkeye/World/ThugGunnerTasks.cpp:86-107`). `hawkeye.DebugTokens` draws a thug only on frames when he asks, so thugs in BackOff or Stunned vanish from the view, and it never shows cooldowns or the budget size on screen.

**Classification.** Mostly tuning (budget, share, gap for small groups), architectural (non-holders have no behaviour except walking to and idling on a ring, and the player has no read of whose turn it is). **Picked up by C1** (visibility) **and C3** (behaviour and tuning).

### 4.10 "spiderman has a way to close the distance first attack instead of running up to them to attack"

**Root cause.** Gap closing exists only as the warp or lunge inside an ordinary light: up to `min(290, 1100 x time to hit)`, about 253 cm for a 0.23 s light (`Source/Hawkeye/Combat/MeleeComponent.cpp:372-374`; `Source/Hawkeye/Combat/MeleeRules.cpp:181-185`; `Source/Hawkeye/Player/HawkeyeCharacter.cpp:185`). The assist picks targets up to 350 cm (`Source/Hawkeye/Player/HawkeyeCharacter.h:1566`), so a thug picked between roughly 320 and 350 cm is a whiff ("too far", `Source/Hawkeye/Combat/HitContactRules.cpp:24-28`). There is no gap-closer role in `ECombatAnimRole`, no distance-banded clip choice, and `ComputeGapCloseDistance` (`Source/Hawkeye/Combat/MeleeRules.cpp:187-191`) has no non-test caller: a search of `Source/` finds it only in its own header and in `Source/Hawkeye/Tests/MeleeAssistTest.cpp:60-63`.

**Classification.** Architectural (no distance-band clip selection), content (no lunge or leap clip), tuning (pick range larger than reach). **Picked up by C6**, with the grapple-arrow pull variant in **C7**.

### 4.11 "he also has webs, i guess our arrows/trick arrow can do"

**Root cause.** Trick arrows exist (bola, putty, smoke, EMP, explosive, returning, grapple; dossier section 5), but bow and melee are mutually exclusive by guard clauses: a fire press during any melee attack is dropped (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:3892`), melee and parry are refused while drawing (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:2336, 2868`), and the bow has no buffer: `StartDraw` returns when already drawing and `ReleaseDraw` returns false when not (`Source/Hawkeye/Combat/BowComponent.cpp:345, 402-405`). Time to the first arrow is 0.2 s of draw plus a separate release press (`Source/Hawkeye/Combat/BowDefinition.h:31-35`). Arrow hits get no hit-stop (`Source/Hawkeye/Combat/ArrowProjectile.cpp:470-521`) and nothing on the camera. Whether the grapple arrow can pull a thug or zip Kate to one as a melee opener was outside every note's scope (unverified).

**Classification.** Architectural (no bow entry from the melee state, no shared priority table), tuning (draw time, feedback). **Picked up by C7.**

### 4.12 "good physics, realistic. if you hit him in the face his body moves accordingly, if you hit him from behind enemy tries not to lose balance"

**Root cause.** Locational reactions exist: from the front a zone clip is chosen by the hit bone's region (head, gut, legs) and weight (`Source/Hawkeye/World/ThugCharacter.cpp:949-961`; `Source/Hawkeye/Combat/CombatAnimPlayback.cpp:97-112`), plus a motorised physical flinch on the struck chain with a blend peak capped at 0.5 and gone by 0.4 s (`Source/Hawkeye/Combat/HitReactionComponent.cpp:628-636, 864-866`; `Source/Hawkeye/Combat/HitContactRules.cpp:328-353`). From behind, `HitBack` is Paragon's Sparrow reaction only (`Tools/Data/Anims/manifest.json:230`), and there is no stumble, step or balance-recovery logic. The physics runs on the hidden driver mesh with the visible body retargeted from it (`Source/Hawkeye/Player/BodyLook.cpp:87-108`), so contact can look wrong even when the driver is right.

**Classification.** Content (no back stumble or balance clips), tuning (flinch strength and duration), architectural only for the driver and visible mesh split, which this plan does not change. **Picked up by C4.**

### 4.13 "dodge animations are important, spiderman for example can go underneath opponent to chain combo moves"

**Root cause.** The dodge is four untrimmed Mixamo "Standing Dodge" clips over a 300 cm, 0.4 s root-motion dash (`Tools/Data/Anims/manifest.json:199-202`; `Source/Hawkeye/Player/HawkeyeCharacter.cpp:3035-3043`; `Source/Hawkeye/Player/HawkeyeCharacter.h:1610-1613`). It fires on the crouch button's release, not its press (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:2056-2061, 2075-2081`), so it can never start on the press frame. It cannot pass through an enemy (a thug's capsule ignores the Pawn channel only while he is knocked down or taken down, `Source/Hawkeye/World/ThugCharacter.cpp:1040, 1726`, and is set back to Block when he gets up, `Source/Hawkeye/World/ThugCharacter.cpp:1307, 1527`). It ends the combo chain (`Source/Hawkeye/Combat/MeleeComponent.cpp:1005-1008`; `Source/Hawkeye/Player/HawkeyeCharacter.cpp:2744-2750`), strikes are refused while dodging and not buffered (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:2335-2337`), and the cooldown is 0.8 s (`Source/Hawkeye/Player/HawkeyeCharacter.h:1621`).

**Classification.** Architectural (no dodge input action, dodge-to-attack chain broken, no pass-through), content (untrimmed clips, no vault or slide-under clip). **Picked up by C2** (input and cancel) **and C8** (dodge-through and chain).

### 4.14 "lots of kicks instead of pure boxing"

**Root cause.** Two kick clips are imported but unreachable: the `Kick` role is read only when Light3's slot is empty (`Source/Hawkeye/Combat/CombatAnimSet.cpp:85-98`), and Light3 holds UppercutJab and JabElbow (`Tools/Data/Anims/manifest.json:192-195`); the authored front kick is `"in_set": false` (`Tools/Data/Anims/manifest.json:187`). The only kicks played are the heavy roundhouse and the two finishers.

**Classification.** Content and data (manifest choices), no code change needed beyond letting the move set reference kicks directly. **Picked up by C6.**

### 4.15 "nice sound effects, clear and not artificial"

**Root cause.** Every impact is procedurally synthesised: the punch is a 160 Hz tone for 0.09 s with a pitch drop plus a 40 ms noise burst, the heavy a 120 Hz tone with pink noise (`Tools/Editor/create_audio.py:443-452`). One cue covers every light, kick or punch. On a landed light three cues stack on one frame (Kate's hit sound, the victim's hurt and stagger sounds, `Source/Hawkeye/World/ThugCharacter.cpp:677-679, 925`). Kate's melee component has no swing whoosh or wind-up sound assigned (`Tools/Editor/create_blueprints.py:708-723`), and the thug's swing sound plays when the hit window opens, not before contact (`Source/Hawkeye/Combat/MeleeComponent.cpp:848-852`).

**Classification.** Content (synthesised sources), tuning (layering, timing, ducking). **Picked up by C6.**

### 4.16 "when opponent hit once, they are almost stunned for a sec and cannot hit back right away, kind of dazed and it shows with animations"

**Root cause.** A light punch gives a 0.5 s stagger (`Source/Hawkeye/World/ThugCharacter.h:617`) with no post-stagger recovery: a cancelled swing never runs `FinishSwing`, so no cooldown is applied (`Source/Hawkeye/World/ThugAIController.cpp:1944-1949`; `Source/Hawkeye/World/ThugMeleeTasks.cpp:54-116`), and a lone thug can start a fresh 0.6 s wind-up the instant the stagger ends. Chained punches every 0.3 s refresh the 0.5 s stagger into a stunlock rather than a readable daze. No daze or stunned-loop animation role exists. The parry already uses a 1.5 s stagger, which is the "dazed" length, but with no loop clip.

**Classification.** Tuning (one number) plus architectural (no daze state with its own clip, facing and attack lockout). **Picked up by C3.**

### 4.17 "What already works and should not be broken: tbh idek what works"

**Root cause.** The safety net is the test suite, not your perception: about 25 combat test files lock behaviour, including `Hawkeye.Melee.*`, `Hawkeye.MeleeWeld.*`, `Hawkeye.HitContact.HitStopScaling`, `Hawkeye.Tokens.*`, `Hawkeye.Dodge.InvulnerabilityWindow`, the bow and aim-assist tests, and the four-minute `Hawkeye.Audit.MeleeFeel` (`Source/Hawkeye/Tests/MeleeFeelAuditTest.cpp:1605`). Systems that the diagnosis judged sound: the per-actor hit-stop with chain scaling, the token rules, motion warping to a contact plan, the limb sweep, and the bow draw model. Several tests call members a refactor will move (`GetMeleeHitStopSeconds`, `OnAttackWindup`, character press functions).

**Classification.** Not a defect; a visibility gap. **Picked up by C1**, which records a baseline and keeps the gate green through every phase.

### 4.18 Where the dossier was wrong, and what it left out

The root causes above were checked against the source, and the dossier's statements on the same subjects were compared with what the source says. On those subjects the dossier's facts and line numbers held. Two statements in it were wrong, and both have been corrected in `docs/research/CODEBASE_DOSSIER_COMBAT.md`:

- **The size of its own tuning table.** The dossier said its section 7 tables hold 589 rows, of which 583 were checked. A recount finds 633 value rows. The 589 was the number of rows the checking script could parse (a number in the first cell and a `path:line` in the row), so 44 rows were never machine-checked, not 6. The values themselves are not known to be wrong; the claim about how much was verified was.
- **Hit grace.** In its section 6, under AI, the dossier said `HitGraceSeconds` "is not read by any file in this area" and marked its home as unverified. The source reads it: the character copies the difficulty row into Kate's health component (`Source/Hawkeye/Player/HawkeyeCharacter.cpp:155, 1241`) and the health component applies it (`Source/Hawkeye/Combat/HealthComponent.cpp:78-82`). The dossier says so correctly in three other places, so it contradicted itself. This matters here because hit grace is one of the two reasons Kate shows no reaction when hit (4.7).

The larger problem was not error but silence. The dossier describes each system in isolation and never follows a punch through all of them, so these facts, each of which drives a complaint, are in the source and not in the dossier:

- A swing cancelled by a stagger never reaches `FinishSwing`, so it sets no cooldown (`Source/Hawkeye/World/ThugAIController.cpp:1944-1949`; 4.16). The dossier lists the cooldown and the cancel separately.
- A thug who loses his token to a stagger comes back through the tree's root into the waiting ring, which is what walks him away (4.1). The dossier documents the ring, the token release and the facing rule in three different sections and draws no line between them.
- The squad alert is lost if the alerting thug is killed or taken down inside its 1.5 s delay, because unpossessing clears his think timer (`Source/Hawkeye/World/ThugAIController.cpp:355-367`; 4.6).
- Nothing in a fight makes noise for the AI: the dossier lists the `MakeNoise` callers it met but not that strikes, hits and gunfire are absent from the list (4.6).
- The hit forgiveness and the contact plan both treat a downed thug's empty capsule as the target (`Source/Hawkeye/Combat/MeleeComponent.cpp:347-354, 1118-1136`; 4.3). The dossier records that a swing can still land after a missed sweep, without the downed case.
- Kate's melee component is given hit sounds only, while the thugs get a wind-up and a swing sound (`Tools/Editor/create_blueprints.py:708-723`; 4.15).
- No force feedback exists anywhere in `Source/` (4.8).

Assumptions about the code that this section still could not confirm are in section 7.


## 5. Phased plan

Every phase ends with the full combat test suite passing (`Tools\gate.ps1`, full gate before each phase is closed), a commit per logical step, and a short playtest in the current block. Every number is marked; "estimate" means I picked it and you should tune it.

### C1. See it and tune it without code

**Goal and position.** Make combat state, buffered input, open windows and AI decisions visible on screen, and move every combat tuning value you will touch in C2 to C8 into data assets. It comes first because every later phase is judged by feel, and feel is untunable when a press can be dropped silently and a number needs a rebuild. Behaviour does not change in C1, so the game is exactly as playable as today.

**Systems.**
The overlay is `hawkeye.DebugCombat` (int, 0 off, 1 compact, 2 full), drawn on the HUD canvas. Line 1 is Kate's derived state today (computed from the existing flags until C2 replaces them): swing phase, montage name and position in seconds, dodge, stagger, draw fraction, hit-stop remaining, global dilation and who set it. Line 2 is input: the last 8 presses with timestamps and their outcome (`started`, `buffered`, `refused: <reason>`). Line 3 is a horizontal timeline bar for the current montage with the hit window, combo window, dodge-cancel point and the playhead, coloured as they open. Line 4 is the target: assist pick, its distance, standing or downed, and whether it was a forgiven hit. A second page (level 2) lists every thug within 15 m with state path (reusing `ThugTreeComponent`'s path string), alert state, token status including cooldown remaining and place in line, the group budget, and a wind-up progress bar. Fix `hawkeye.DebugTokens` so it draws every registered attacker every frame, not only on frames he asks.
Every early `return` in `StartMelee`, `TryParry`, `TryDodge`, `TryFinisher` and `Input_FirePressed` gets a reason code written to the overlay's input history and to `LogHawkeye` at Verbose.
Data assets: `UHawkeyeMoveSet` (`DA_MoveSet_Kate`, `DA_MoveSet_Clint`) takes `LightAttack`, `HeavyAttack`, `ComboFollowAttack`, `ComboFinishAttack`, `Combo`, parry, dodge, perfect dodge, buffer, hold and assist tuning from the character (`HawkeyeCharacter.h:1474-1625`), with the character reading the asset and falling back to its constructor values. `UThugCombatProfile` per archetype (`DA_ThugProfile_Fists`, `_Bat`, `_Heavy`, `_Gunner`, `_Archer`) takes stagger seconds, ring radius, back-off, cooldown, wind-ups and the telegraph values. `UHawkeyeImpactTuning` takes the `HitContactRules.h` hit-stop and knock-back values and the camera kick. The `constexpr` difficulty table (`DifficultySubsystem.cpp:13-41`) moves to a `UHawkeyeDifficultyTable` data asset generated by a script, with the same 20 rows. All assets are created by a new `Tools/Editor/create_combat_data.py`, so nothing is hand-made.
Turn on Rewind Debugger auto-record in PIE for Kate and the thugs, and verify the Game Animation Sample AnimBP's Default Slot (open `SandboxCharacter_CMC_ABP` once, note where the slot sits relative to foot IK and any post-slot blend, and record the answer in `claude-docs/animation.md`).

**Target numbers.** None change in C1. The overlay must cost under 0.5 ms per frame with 10 thugs (estimate).

**Acceptance tests.** By play: press light during your own wind-up and the overlay shows `refused: own windup` (this confirms the dropped-press inference). Punch a thug and the level-2 page shows him go `Stunned` then `HoldRing` or `BackOff` with his token grey. Knock a thug down, punch him, and line 4 shows `downed, forgiven`. Change `StaggerSeconds` in `DA_ThugProfile_Fists` in the editor, play, and see the difference without a rebuild. By automation: a new `Hawkeye.MoveSet.MatchesConstructorDefaults` test asserts the generated asset equals today's constructor values, and `Hawkeye.Difficulty.Table` passes against the asset.

**Risks.** The data-asset seam touches the same functions as the future combat component, and the partner and boss code write some of these values (`BossFightSubsystem.cpp:1339-1372` per the dossier); move the data first and keep accessor names stable so C2 changes each call site once. If the overlay is unreadable in a crowd, cut it to the player lines and put the thug page behind level 2.

### C2. One state, one buffer, one priority table

**Goal and position.** Replace the scattered flags and guard clauses with `UHawkeyeCombatComponent`, `FHawkeyeInputBuffer` and a cancel table read from the move set, and give the dodge its own input that fires on press. Every later phase adds moves, reactions and cancels, and each would otherwise be added to five guard lists by hand. The game is playable throughout because the component wraps the existing executors.

**Systems.**
`UHawkeyeCombatComponent` with `EHawkeyeCombatState`, `CanStart(Action)` returning a reason, `Cancel(Reason)` doing the one "cancel what she is doing" set that is now repeated in `TryParry`, `TryFinisher`, `TryDodge`, `HandleStaggered` and `UpdateMeleeHold`.
`FHawkeyeInputBuffer` as a pure struct with its own tests. Priority, highest first: Dodge, Counter, Special (trick arrow, gadget), Bow, Attack, Move. This follows the Smash 4 idea of a fixed priority (community, other game), reordered so defence beats offence as Spider-Man's dodge rule implies.
Windows read from the montage position each tick against `FHawkeyeMoveSpec` times. Add an explicit `Active` state between `Startup` and `Recovery` (today `EMeleePhase` has none, `MeleeComponent.h:131-139`).
New `IA_Dodge` in `create_input_assets.py` on its own key (keyboard Space is jump in many setups, so use Left Alt or a mouse thumb button; gamepad B/Circle), firing on press; crouch keeps its button. The crouch-tap-to-dodge path is removed.
The chain no longer resets on dodge: the combo tracker keeps the step for `ChainHoldAfterDodge` seconds.
Write the cancel table as data: every standard attack `CancelsInto` Dodge and Counter from its first frame; Attack into Attack from `ComboOpen`; Attack into Bow quick shot from `HitEnd`; finishers and takedowns carry `State.Uninterruptible` and the token director grants no tokens while that tag is on Kate (the Spider-Man finisher rule, DOOM's glory-kill rule).
Kate's stagger cancels to Dodge after `StaggerDodgeCancelFrom`.

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Default buffer lifetime | light buffer has no expiry in a chain (`HawkeyeCharacter.cpp:2268-2287`) | 0.15 s | sourced: Smash Ultimate 9 frames, [SmashWiki](https://www.ssbwiki.com/Buffer), community, other game |
| Dodge buffer lifetime | not buffered | 0.20 s | estimate |
| Buffer opens | any time in Recover | last 0.25 s of the current action, or any time once the combo window is open | estimate (Smash "last N frames" idea, community) |
| Dodge input latency | 0 to 0.2 s (fires on release) | fires on press frame | estimate (design target) |
| Dodge cancels attack from | any phase | frame 0 of every standard attack | sourced: Spider-Man rule, [Game Developer, design analyst](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis) |
| Dodge cooldown | 0.8 s (`HawkeyeCharacter.h:1621`) | 0.15 s | estimate |
| Dodge distance and time | 300 cm over 0.4 s | 300 cm over 0.35 s | estimate |
| Attack accepted out of dodge | refused | from 0.2 s into the dodge (buffered before) | estimate |
| Kate stagger, dodge-cancel from | not allowed | 0.15 s into stagger | estimate |
| Chain hold after a dodge | chain reset | 1.0 s | estimate |

**Acceptance tests.** By play: mash light during a wind-up and the overlay shows the press buffered and consumed, never `refused: own windup`. Tap dodge in the middle of any punch and Kate leaves on the same frame (overlay timeline shows the cancel at the playhead). Punch, dodge, punch: the overlay's chain counter shows step 2, not step 1. By automation: `Hawkeye.InputBuffer.ExpiresAfterLifetime`, `Hawkeye.InputBuffer.PriorityDodgeBeatsAttack`, `Hawkeye.InputBuffer.HeldStateSurvives`, `Hawkeye.Combat.CancelTableFromMoveSet`, `Hawkeye.Combat.UninterruptibleBlocksTokens`; update `Hawkeye.Dodge.InvulnerabilityWindow` and the `MeleeWeld.*` press tests to call through the component.

**Risks.** This is the largest refactor in the plan and touches about 69 character functions; do it as three commits (state enum reading existing flags; buffer and `CanStart`; cancel table and dodge input), running the gate after each. If dodge-on-press feels twitchy because the crouch button was doubling as dodge, keep the new button and add a "dodge on crouch tap" accessibility option rather than reverting. If a 0.15 s buffer feels like dropped inputs, raise it per action in the move set before touching code.

### C3. Thugs stay in the fight, get dazed, and fight as a squad

**Goal and position.** Fix the most-visible complaint (thugs walking away) and the behaviour behind three others (tokens, detection, daze). It comes after C2 because the daze and pressure states are only satisfying when Kate's follow-up presses are not dropped, and before C4 to C8 because every hit-feel test needs a thug that stays in front of you.

**Systems.**
Facing: in Alerted, thugs use `SetFocus(Target)` and `bUseControllerDesiredRotation = true` with `bOrientRotationToMovement = false`, so they strafe and back-pedal while facing Kate; `FaceTarget`'s instant `SetActorRotation` is replaced by the movement component's rotation rate. Calm and Suspicious keep orient-to-movement. This relies on standard UE character-movement behaviour that was not read in engine source, so check it on the overlay in the first hour.
New StateTree state `Pressed` under `Attack > Melee`, entered when Kate is within `PressedRadius` and has attacked him in the last `PressedMemory` seconds: he stays at contact distance, faces her, shuffles a small side step, and may guard; he leaves only when she disengages. `HoldRing` is for thugs nobody is fighting.
New StateTree state `Dazed`, entered after a stagger ends when `DazeChance` passes or after N hits in a window: plays a new `Dazed` loop clip, holds facing, requests no token for `DazeSeconds`, then a `PostDazeLockout` before his next wind-up. A cancelled swing now applies the cooldown (add `ExitState` to the Swing task so `FinishSwing` logic runs on cancel too).
Swing count resets on stagger so a hit thug never comes out of a stagger into `BackOff`.
Tokens: keep `UCombatTokenSubsystem` and its rules. Tune the group share so two melee thugs on Normal get a budget of 2 with the existing impact interval keeping their swings apart; this matches Amalur's result of two or three engaged melee enemies with one or two active swings (developer). Make non-holders read as threats: feints, weapon raises, a step in and out, never a walk with the back turned.
Gunner without a token: walks a strafe arc while aiming instead of standing still.
Squad awareness in a new `UHawkeyeEncounterSubsystem`: groups form by transitive same-`AlertGroup` proximity (Days Gone pattern, [Game AI Pro Online 2021, developer](http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter12_Squad_Coordination_in_Days_Gone.pdf)); when any member goes Alerted it posts a timestamped last-known position (TLOU pattern, [Game AI Pro 2 ch. 34, developer](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter34_Human_Enemy_AI_in_The_Last_of_Us.pdf)) and every member within the link distance goes straight to Alerted with Kate as target, after a short call-out bark; members without sight move to the last-known position at rush speed. Punches, thug gunshots and hurt cries call `MakeNoise` at gunshot loudness. Update `Hawkeye.Thug.SquadAlertPropagation` deliberately to the new rule.
Data for all of the above in `UThugCombatProfile` and the difficulty asset.

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Thug flinch (stagger) | 0.5 s | 0.35 s | estimate |
| Daze length | none | 1.0 s | estimate, from your note "stunned for a sec" |
| Post-daze lockout before next wind-up | 0 | 0.4 s | estimate |
| Light hits to trigger daze | n/a | 1 on fists and bat, 3 on heavy | estimate |
| Melee ring radius | 300 cm | 220 cm | estimate |
| Back-off after swings | 200 cm after 2 | 120 cm after 3, facing her | estimate |
| Pressed radius | n/a | 250 cm | estimate |
| Thug rotation rate in combat | 360 deg/s and instant snaps | 540 deg/s, no snaps | estimate |
| Melee budget, Normal, 2 attackers | 1 | 2 | estimate, shaped by Amalur's example ([Game AI Pro ch. 28](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf), developer, other game) |
| Squad alert delay | 1.5 s | 0.4 s, with a bark | estimate |
| Squad alert result | Suspicious | Alerted, shared target | design decision |
| Squad link distance | 1500 cm from alerter, no chaining | 2000 cm, transitive | estimate (Days Gone uses a maximum link distance but publishes no value) |
| Sight confirm time in combat | 0.6 s | 0.3 s once the group is alerted | estimate; TLOU uses about 1 to 2 s normally and "much lower" in combat ([Game AI Pro 2](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter34_Human_Enemy_AI_in_The_Last_of_Us.pdf), developer) |
| Post-dodge enemy idle | none | 0.3 s on the thug she dodged | estimate; the mechanism is sourced to Spider-Man ([Game Developer](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-), developer), the length is not |

**Acceptance tests.** By play: punch a fists thug five times in a row; on the level-2 overlay he goes `Stunned`, `Dazed`, `Pressed`, never `HoldRing` or `BackOff`, and the camera never shows his back. Fight two fists thugs on Normal; the overlay shows both holding tokens at times but never two impacts within the impact interval. Get spotted by one thug in a group of four; within 1 s all four show `Alerted`. By automation: `Hawkeye.ThugTree.HitThugStaysPressed`, `Hawkeye.Thug.DazeLocksOutAttack`, `Hawkeye.Thug.CancelledSwingCoolsDown`, `Hawkeye.Encounter.AlertChainsTransitively`, `Hawkeye.Encounter.CombatNoiseAlerts`, and an update to `Hawkeye.Tokens.FourMeleeTakeTurns` for the new ring radius.

**Risks.** Focus-driven facing can make thugs moonwalk if their locomotion clips have no strafe or back-pedal set; check the thug single-node animation graph handles sideways velocity, and if it does not, keep orient-to-movement only for moves longer than 3 m. If the fight becomes too dangerous with budget 2, lower the share back and lean on `Pressed` thugs feinting. If the daze makes the game trivial, gate it to the first hit of a string and make chained hits flinch only.

### C4. Hits land on bodies, and every hit shows

**Goal and position.** Make what registers match what you see: no punches on empty capsules, a reaction on Kate for every landed blow, one ragdoll model, and balance reactions from behind. It comes after C3 because the downed and dazed states must exist before targeting can route by state, and before C6 because polishing strike content is wasted while blows land on air.

**Systems.**
`UHawkeyeTargetingComponent` (section 3) measures to the pelvis bone of the visible body. Knocked-down thugs are excluded from light and heavy strike picks; pressing light with only a downed thug in reach starts the finisher if open, else a new `GroundStrike` role (stomp or knee drop).
Forgiveness (`FindForgivenTarget`) refuses downed targets. The limb sweep ignores a downed thug's capsule entirely and counts only his bodies.
Thug capsule on knockdown: shrink to a crouched half-height and move it to follow the pelvis, or set it to ignore the melee trace channel; measure the arrow path against bodies, which `FindBodyEntry` already does.
One ragdoll path: every fall goes through the knockout model (`BeginKnockout` with hold, weighted throw, caps, landing damping, sleep), including the knockdown ragdoll. The choice between clip and ragdoll is an explicit per-attack field (`EKnockdownStyle { Clip, Ragdoll }`) in the move or arrow data, not a speed threshold.
Get-up waits for settle (pelvis under 10 cm/s for 0.3 s, the existing sleep rule) with a minimum and maximum time; back-or-front uses the pelvis forward with a dead band, defaulting to the side's last confident answer.
Enable physics substepping in `Config/DefaultEngine.ini` (note the reason in the commit, per project rule).
Kate reaction tiers, independent of the stagger threshold: every landed hit, including one inside hit grace, plays at least a `Flinch` (additive upper-body clip or a bigger lean plus Kate's physical flinch enabled at low blend); damage over the threshold plays the zone `Stagger` clip from a few frames before its peak with a short blend; heavy hits play `HitHeavy`. Hit grace still zeroes damage but no longer zeroes feedback.
Thug back hits: a new `HitBackStumble` role (forward stumble with a catch step) replacing the Sparrow-only `HitBack`, and a physical flinch on the spine with the legs kept animated so he keeps his feet. Epic documents the partial-ragdoll method: simulate bodies below the hit bone and ramp the physics blend weight up then back to 0 ([Epic, Physics Driven Animation](https://dev.epicgames.com/documentation/unreal-engine/physics-driven-animation-in-unreal-engine)).
Clip requirements for the script pipeline: `GroundStrike` needs contact height 10 to 30 cm, contact distance 60 to 80 cm, hit at 0.25 to 0.3 s; `HitBackStumble` needs a forward pelvis travel of 40 to 70 cm over 0.5 s with one catch step and the torso pitched forward 20 to 30 degrees at the peak; Kate `Flinch` needs an upper-body-only additive of 0.25 to 0.35 s with head and chest displaced 10 to 20 degrees away from the hit.

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Kate's minimum reaction on any landed hit | 5 deg lean, 0.2 s | 15 deg additive flinch, 0.3 s | estimate |
| Kate physical flinch | off | on, peak blend 0.25 | estimate |
| Kate stagger clip start | at peak, 0 blend | 3 frames before peak, 0.03 s blend | estimate |
| Thug physical flinch peak blend | up to 0.5, over 0.4 s | 0.3 to 0.6 by weight, over 0.25 s | estimate (notes' inference) |
| Ragdoll launch cap | 450 cm/s flat plus lift | 300 cm/s body, 350 cm/s bone (existing knockout caps) | existing project values in `HitContactRules.h` per the dossier |
| Get-up wait | fixed 3 s | settle rule, minimum 1.5 s, maximum 4 s | estimate |
| Back-or-front dead band | sign of `BodyFront.Z` | absolute Z above 0.3, else keep previous | estimate |
| Physics substep | none | max substep delta 1/60 s, 4 substeps | estimate |
| Assist forgiveness on downed targets | lands | never | design decision |

**Acceptance tests.** By play: knock a thug down with the heavy and press light; the overlay line 4 shows `downed: ground strike` (or `finisher`) and no hit sound plays in empty air; with `show collision`, no upright capsule is left where he fell. Let two thugs hit Kate within 0.5 s; both blows show a visible reaction even when the second does no damage. Knock down the same thug ten times with the heavy, the near blast and an archer shot; every fall uses the same physics style (the log shows one path name). Hit a thug from behind; he stumbles forward and stays on his feet. By automation: `Hawkeye.Targeting.DownedNotALightTarget`, `Hawkeye.Melee.NoForgivenessOnDowned`, `Hawkeye.HitReaction.EveryLandedHitReacts`, `Hawkeye.Ragdoll.OnePathForEveryFall`, `Hawkeye.Ragdoll.GetUpWaitsForSettle`, and the existing `Hawkeye.Audit.MeleeFeel` limits must still pass.

**Risks.** Substepping costs CPU; on your machine RAM, not CPU, is the constraint, but measure frame time with ten ragdolls. If the visible body still looks wrong over a correct driver ragdoll, the retarget is the cause; log the driver pelvis against the visible pelvis distance and treat over 10 cm as a bug in the look. If Kate's flinch on every hit makes her feel stunlocked, make the `Flinch` tier additive-only so it never blocks input.

### C5. Threats you cannot miss, answered by a counter you can see

**Goal and position.** Make enemy attacks announce themselves with Spider-Sense intensity and give Kate a deliberate counter with its own button, clip pair and beat. It follows C3 (tokens and pressure decide who attacks) and C4 (the counter's victim reaction needs the reaction tiers), and precedes C6 so strike polish is judged in fights you can read.

**Systems.**
`UHawkeyeThreatSubsystem` subscribes to `OnAttackWindup` and drives all channels from one `Progress` value from 0 at wind-up start to 1 at impact: the body emissive becomes a ramp, not a step, and covers the whole upper body plus a rim on the weapon; the glyph changes to a distinct strike symbol (not the alert "!"), scales with progress and flashes at the counter window; a screen-edge vignette pulse in the attack's direction for off-screen attackers and for every attack inside the last 0.25 s; a controller rumble that ramps with progress; and an audio sting with a distinct "counter now" transient at the window open. Colour encodes the answer: one colour for counterable, another for dodge-only (unblockable), following God of War's rings. Archers get a glyph too.
Counter input: a dedicated counter on gamepad Y / Triangle and keyboard F, taking priority over takedown and finisher while any telegraph is live within range (the Arkham layout). The parry no longer fires from the light button.
Counter montage pair: Kate `Counter` (deflect then strike) and victim `Parried` (weapon knocked aside, stagger back, then the C3 `Dazed` loop). The pair is warped with Motion Warping to a contact point, as the finisher is.
Committed beat: Kate is `Counter` state with `State.Uninterruptible` for the deflect part, then cancellable into attack from the strike's hit frame.
Counter timing: a generous window inside the wind-up and a "perfect" window just before impact that grants a bonus (longer daze, combo bonus, one trick arrow recovered). An anti-spam rule shrinks the window after a recent miss, the Sekiro mechanism (community wiki).
Off-screen rule stays: off-screen token holders get the longer wind-up already in the difficulty table, and the threat subsystem's edge pulse fires for them.

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Fists wind-up (telegraph lead) on Normal | 0.6 s | 0.7 s | estimate; Arkham "about a second" ([Twenty Sided](http://www.shamusyoung.com/twentysidedtale/?p=21722), critic) |
| Counter window (Normal) | whole telegraph | last 0.35 s before impact | estimate |
| Perfect counter window | none | last 0.2 s before impact | sourced length: Sekiro deflect 12 frames ([Fextralife](https://sekiroshadowsdietwice.wiki.fextralife.com/Deflection), community, other game) |
| Anti-spam: window after a missed counter | none | shrinks to 0.067 s, resets after 0.5 s or on success | sourced: Sekiro 4 frames and 30-frame reset ([Fextralife](https://sekiroshadowsdietwice.wiki.fextralife.com/Deflection), community, other game) |
| Counter beat (global slow motion) | 0.067 s at 0.1 | 0.25 s at 0.25 | estimate |
| Victim daze after counter | 1.5 s stagger, no loop | 1.5 s `Dazed` loop | existing value; loop is new |
| Glyph size | 36 pt, +30% over wind-up | 48 pt, +60% over wind-up | estimate |
| Body telegraph emissive | step to 3 | ramp 0 to 8 by progress | estimate |
| Telegraph audio gain | 0.2 | 0.6, 2D for the attacker she faces | estimate |
| Rumble | none | ramp from 0.1 to 0.5 over the last 0.3 s | estimate |
| Edge pulse | none | last 0.25 s, all attacks; whole wind-up when off-screen | estimate |

**Acceptance tests.** By play, with the overlay's wind-up bars on: in a four-thug fight you notice every incoming swing without looking at the bars, including from behind. Press counter in the last 0.35 s and both clips play to the end of the deflect, with a visible beat and the thug dazed. Mash counter early and the overlay shows the shrunken window and a failed counter. By automation: `Hawkeye.Counter.WindowAndPerfect`, `Hawkeye.Counter.AntiSpamShrinksAndResets`, `Hawkeye.Counter.PriorityOverFinisher`, `Hawkeye.Threat.ProgressMonotonic`; update `Hawkeye.HitContact.ParryGuardTelegraphUnchanged` and `Hawkeye.Melee.ParryWindowPerEnemy` deliberately, and `Fight.AnnoyanceAndTelegraphMetric` must still pass.

**Risks.** Moving the parry off the light button is a control change you will feel for a session; if the separate counter feels worse than contextual parry, keep the dedicated button and add a "counter on attack" accessibility option. If the screen gets noisy in big fights, cap simultaneous edge pulses at two and let the glyph carry the rest. If the clip pair cannot be authored convincingly by script, use the existing heavy hit reaction on the victim with the `Dazed` loop and a Kate deflect clip only.

### C6. Strikes with weight: anticipation, contact, follow-through, kicks, sound

**Goal and position.** Turn the shallow strikes into readable, weighty blows and give the chain kicks and a gap-closing opener. It comes now because C2 controls cut points, C4 guarantees contact is real, and C5 makes fights readable, so a better clip is judged on its own merit.

**Systems.**
Re-trim the Mixamo strikes in `manifest.json` to keep a real load: start each light 0.4 to 0.45 source seconds before its hit (today 0.265) and play at rate 1.0 (today 1.15), with blend-in cut to 0.05 s. Speed only the strike phase, not the whole clip: Insomniac split the swing into phases and sped up only the kick phase in traversal ([Game Watch on Coddington's talk, developer](https://game.watch.impress.co.jp/docs/news/1175860.html)); implement as a per-section play rate on the montage (slow load, fast strike into contact, hold, follow-through).
Chain cut points move: the next strike may start at `ComboOpen` only if its press arrived after the hit; a buffered press waits until `FollowThroughEnd`, so the recoil of each strike shows for at least a few frames.
Kicks: Light2 or Light3 become kick variants (front kick, side kick), and the move set picks by distance band so far targets get the kick's longer reach.
Gap-closer: a `GapClose` role chosen by distance band: under 2 m the normal light; 2 to 5 m a lunge strike clip; 5 to 10 m a leap or slide strike (C7 adds the grapple-arrow pull for 10 m and beyond). Motion Warping window on the travel phase, ending a few frames before the hit, Skew Warp with Facing rotation, scale clamped; if the clamp is exceeded, choose the next band's clip. The warp target updates every frame to the target's position minus contact distance, which is Chou's projected-distance idea applied to the warp. Pick range equals the longest band's reach, so nothing in range whiffs.
Hit-stop tiers in `UHawkeyeImpactTuning`, victim shaking during the freeze (Sakurai's technique 1 and 3), attacker kept moving at a small dilation rather than fully frozen (technique 7).
Camera: `UCameraShakeBase` Perlin assets for heavy, finisher and wall slam only; lights get the existing lens kick, raised slightly.
Audio: Kate gets a whoosh fired from the weapon or limb socket during the active swing, before contact, at a per-move offset; impacts use recorded or library-sourced layered sounds (low thump, flesh slap, high transient), seeked so the transient lands on the hit frame, as God of War aligns waveform apexes ([A Sound Effect, developer](https://www.asoundeffect.com/god-of-war-sound/)); different sets for punch, kick, elbow, heavy and head; the victim's hurt and stagger vocal is delayed 2 to 4 frames and ducked under heavies with a submix side-chain. Your memory notes prefer creating your own assets; a CC0 foley library is the fastest honest source for impacts, and the script pipeline can layer and normalise them.
Clip requirements for the script pipeline: each light must show at least 0.12 s of visible anticipation after the blend (weight onto the back foot, shoulder cocked 15 to 25 degrees, pelvis yaw 15 to 30 degrees, versus 11 in the authored jab); contact at full extension held 2 to 3 frames; a follow-through overshoot of 5 to 10 degrees past the contact pose before recovery; a root step of 30 to 60 cm for lights and 60 to 90 cm for lunges; the lunge's travel phase 0.2 to 0.3 s with the feet visibly driving.

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Light press-to-contact | 0.23 s | 0.28 s | estimate |
| Light trim before hit (source s) | 0.265 | 0.40 to 0.45 | estimate |
| Light play rate | 1.15 | 1.0, strike section 1.3 | estimate |
| Strike blend-in | 0.1 s | 0.05 s | estimate |
| Minimum follow-through shown in a chain | 0 to 0.1 s | 0.12 s | estimate |
| Light hit-stop | 0.062 s (weight 0.3) | 0.067 s (4 frames) | estimate, bracketed below SF's light 9 frames ([sonichurricane](https://sonichurricane.com/?p=1043), community, other genre) |
| Chain finisher hit-stop | 0.072 s | 0.10 s | estimate |
| Heavy hit-stop | 0.09 s | 0.13 s | estimate; SF heavy about 13 frames is 0.217 s (community, other genre), deliberately shorter for crowds |
| Finisher hit-stop | not in the tiered system | 0.18 s | estimate |
| Attacker dilation during freeze | 0.001 | 0.1 | estimate, from Sakurai's "keep the attacker moving slightly" (no number published) |
| Gap-close bands | single slide up to 253 cm | 0 to 2 m, 2 to 5 m, 5 to 10 m | estimate (notes' inference); Arkham reaches "across the room" ([ESPN](https://global.espn.com/gaming/story/_/id/44602369/batman-arkham-shadows-virtual-reality), developer) with no distance published |
| Warp scale clamp | slide cap 290 cm | 0.5x to 2.5x authored travel | estimate |
| Heavy camera shake | none on dealing a blow | Perlin, 0.15 s, blend in 0.02 s, out 0.08 s, pitch amplitude 1.0 at frequency 25, scale 0.5 | sourced: [UhiyamaLab recipe](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/), community |
| Light lens kick | 0.8 cm | 1.5 cm | estimate |
| Whoosh lead before contact | none | 0.06 to 0.1 s | estimate |
| Victim vocal delay | same frame | 0.05 s | estimate |
| Victim knock-back, light | 18 cm over 0.15 s | 30 cm over 0.15 s | estimate |

**Acceptance tests.** By play, at `slomo 0.25` with the overlay timeline: every light shows a visible load before it moves forward, a held contact pose, and some recoil before the next strike begins. Start a fight from 6 m with one press and Kate arrives and connects with her feet driving, not gliding. A full string contains at least one kick. Record the sound of a string with no music; each hit has a distinct whoosh-then-impact shape. By automation: `Hawkeye.MoveSet.GapCloseBandPick`, `Hawkeye.Melee.NoWhiffInsidePickRange`, `Hawkeye.Impact.HitStopTiers`, update `Hawkeye.Melee.KateLightDamageAndTiming` for the new timing, and `Hawkeye.Audit.MeleeFeel` limb-gap limits must still pass.

**Risks.** Longer startup can make the game feel slower; the buffer from C2 means presses are never lost, but if it still feels sluggish, keep the longer load on the first strike of a string only and shorten follow-ups (Arkham speeds up with combo length per a critic, [Twenty Sided](http://www.shamusyoung.com/twentysidedtale/?p=21722)). Mixamo clips may simply lack exaggeration; if re-trimming does not get there, author the three lights and two kicks in Blender by script with the pose numbers above, which your pipeline already does for the jab. The GASP docs warn that montage release plus motion warping can cause unwanted movement ([Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/game-animation-sample-project-in-unreal-engine)); test blend-out from warped strikes into locomotion on day one.

### C7. The bow inside the melee flow

**Goal and position.** Make arrows a one-button part of the brawl and make every arrow hit feel as precise and heavy as a punch. It comes after the melee core because the quick shot is a cancel out of melee recovery (C2's table) and its feedback reuses C6's impact tiers.

**Systems.**
Quick shot on its own button (gamepad R1 / RB, keyboard Q, rebindable), God of War's dedicated-button pattern: auto-targets with the targeting component's ranged scoring (angle to camera, distance, threat, line of sight, current melee target excluded unless alone), fires a fixed partial-draw arrow, and is cancellable into dodge from its release frame (Ragnarök's "less committed" Atreus).
Cancel table: quick shot from any melee `HitEnd`; melee from the quick shot's release; a dodge cancels a full draw at any time (already true).
Full aimed shot keeps hold-aim plus draw. Add a full-draw "pop": click sound, reticle tighten, haptic tick and adaptive trigger where supported, as Horizon Forbidden West does at maximum draw ([PlayStation Blog, McMullen, developer](https://blog.playstation.com/?p=355446)).
Arrow impact sends `FHawkeyeHitEvent`: victim-only hit-stop (the SF pattern that projectile hits freeze the victim but not the attacker, community), distinct headshot marker and sound (the HUD currently ignores `bHeadshot`, `UI/HawkeyeHudWidget.cpp:431`), reaction by charge (low charge an additive flinch, full charge a stagger), haptic pulse scaled by charge, a small camera kick for full-draw hits only.
Trick arrows as web analogues: grapple arrow on a thug pulls him to Kate into a melee follow-up (needs a `PulledIn` reaction and a warp target on Kate), and bola and putty enter the C3 `Dazed` state. Combos that set up a shot: a full string marks the thug, and an arrow on a marked thug gets a bonus (the Horizon Resonator Blast pattern, developer).
Flight: keep the projectile and the two-step aim (camera trace to the aim point, then hand to point, which the code already does in `ComputeAimPoint`); lower gravity so arrows read as fast and flat with a visible trail.
Combo counter counts arrows, melee and trick hits on one timer that breaks only when Kate is hit or idle (Spider-Man's rule, design analyst).

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Quick shot press-to-arrow | n/a (0.2 s draw plus a release press) | 0.15 s | estimate |
| Quick shot draw fraction | n/a | 0.5 | estimate |
| Full draw time (Kate) | 0.8 s | 0.65 s | estimate; no draw time published by any studio |
| Minimum draw fraction | 0.25 | 0.25 | existing |
| Perfect release window | 0.1 s | 0.12 s | estimate |
| Arrow speed at full draw | 6000 cm/s | 6000 cm/s | existing |
| Arrow gravity scale | 1.0 | 0.35 | estimate |
| Arrow victim hit-stop | none | 0.05 s, full-draw headshot 0.083 s | estimate; SF projectile about 12 frames victim-only ([sonichurricane](https://sonichurricane.com/?p=1043), community, other genre), shortened for crowds |
| Aim assist magnetism and bend (Normal) | 4 deg, bend 2 deg | unchanged, plus a 1 to 10 strength slider scaling all components | slider: TLOU2 lock-on strength 1 to 10 ([PlayStation Blog, Gallant](https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed), developer) |
| Aim camera trace | line trace | sphere trace radius 20 cm to 50 m for the aim point | sourced: [tinygame.dev](https://dev.to/tinygamedev/better-third-person-projectiles-3b20), community |
| Combo decay timer | existing tracker | 2.5 s | estimate |

**Acceptance tests.** By play: in the middle of a punch string, tap quick shot; the overlay shows the cancel at `HitEnd`, an arrow leaves within 0.15 s, and a dodge right after the release works. Full-draw headshot: you see and hear a distinct marker, the victim freezes briefly, and the hit reads heavier than a jab. Grapple a thug from 12 m; he arrives into your follow-up punch. By automation: `Hawkeye.Bow.QuickShotFromRecovery`, `Hawkeye.Bow.ArrowHitStopVictimOnly`, `Hawkeye.Combo.CountsAcrossArsenal`, existing `BowComponentTest` and `AimAssistTest` must pass.

**Risks.** A quick shot that auto-targets can feel like it shoots itself; if so, bias it hard to the stick direction and show its target with the melee target marker before the press. Lower gravity changes trick-arrow arcs that chapters or puzzles may depend on; put gravity scale per arrow definition and leave the grapple and puzzle arrows at their current values.

### C8. Dodge through, keep the flow

**Goal and position.** Deliver the Spider-Man moment of going under or past an opponent and chaining straight back into the combo, and finish the dodge's animation quality. It is last because it depends on everything before: the cancel table (C2), pressing thugs (C3), real contact (C4), counter priority (C5) and the chain (C6, C7).

**Systems.**
Dodge-through: when the dodge direction passes within a thug's capsule radius and he is attacking or pressed, choose a `DodgeUnder` (slide) or `DodgeOver` (vault) clip, set Kate's capsule to ignore that thug's Pawn channel for the clip's travel phase, and warp the exit to land behind him facing him.
Dodge-to-attack: an attack pressed during the last part of a dodge starts a `DodgeStrike` variant with a short warp to the nearest target, and the chain continues.
Trim the four Mixamo dodges, or author them by script, so the push-off starts within 2 frames and the clip ends on a combat-ready stance.
Perfect dodge: dodging inside the last part of an incoming wind-up gives a short slow motion and an enemy idle on the attacker (Insomniac extended perfect dodge to work at range and from any angle, per [Game Watch](https://game.watch.impress.co.jp/docs/news/1175860.html), developer).
Clip requirements: `DodgeUnder` is a low slide with the pelvis under 50 cm for 0.15 to 0.25 s and 300 to 400 cm of travel; `DodgeOver` is a hand-plant vault with apex 120 to 140 cm and 250 to 350 cm of travel; both end in a guard stance facing back along the travel direction.

**Target numbers.**

| Parameter | Current | Start at | Source |
|---|---|---|---|
| Dodge push-off delay | untrimmed clip | 2 frames or less | estimate |
| Dodge-through capsule ignore window | none | travel phase only, 0.15 to 0.3 s | estimate |
| Dodge i-frames | current `DodgeInvulnerableSeconds` (value not re-read) | first 0.25 s of 0.35 s | estimate |
| Attack accepted from dodge as `DodgeStrike` | refused | last 0.15 s of the dodge | estimate |
| Perfect dodge window | current perfect-dodge check | last 0.2 s before impact | estimate, mirrors the counter's perfect window |
| Perfect dodge slow motion | 0.1 s at 0.3 | 0.3 s at 0.3 | estimate |
| Attacker idle after a perfect dodge | none | 0.5 s | estimate; mechanism sourced to Spider-Man, length not published |

**Acceptance tests.** By play: a thug swings, you dodge toward him, Kate slides under or vaults over and lands facing his back, and the next light continues the chain (overlay shows chain step not reset). Perfect-dodge a swing and the attacker visibly hesitates. By automation: `Hawkeye.Dodge.ThroughIgnoresOnlyThatThug`, `Hawkeye.Dodge.StrikeKeepsChain`, `Hawkeye.Dodge.PerfectGivesIdle`, and `Hawkeye.Dodge.LateDodgeOutlastsTheSwing` must still pass.

**Risks.** Ignoring a capsule can tunnel Kate into walls or other thugs; sweep the dodge path first and fall back to the normal dodge if anything else is in the way. If vaults look wrong on thugs of different heights, keep only the slide.

## 6. Tuning reference table (parameter, starting value, source or estimate)

All values live in the data assets created in C1. "Current" is the C++ default read in the diagnosis notes; a Blueprint override was not checked.

| Parameter | Current | Starting value | Source or estimate |
|---|---|---|---|
| Input buffer lifetime, default | no expiry in chain | 0.15 s | sourced: Smash Ultimate 9 frames, [SmashWiki](https://www.ssbwiki.com/Buffer), community, other game |
| Input buffer lifetime, dodge | not buffered | 0.20 s | estimate |
| Buffer priority | if/else per function | Dodge > Counter > Special > Bow > Attack > Move | estimate, shaped by Smash 4's fixed order ([SmashWiki](https://www.ssbwiki.com/Buffer), community) |
| Dodge cancel availability | any swing phase | frame 0 of every standard attack, not finishers | sourced: [Game Developer, Spider-Man design analysis](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis), design analyst |
| Dodge input | crouch release | dedicated action, on press | estimate |
| Dodge distance / time | 300 cm / 0.4 s | 300 cm / 0.35 s | estimate |
| Dodge cooldown | 0.8 s | 0.15 s | estimate |
| Light press-to-contact | 0.23 s | 0.28 s | estimate |
| Light play rate | 1.15 | 1.0 (strike section 1.3) | estimate |
| Strike blend-in | 0.1 s | 0.05 s | estimate |
| Hit-stop light / chain end / heavy / finisher | 0.062 / 0.072 / 0.09 / n.a. s | 0.067 / 0.10 / 0.13 / 0.18 s | estimate; reference: SF 9/11/13 frames, [sonichurricane](https://sonichurricane.com/?p=1043), community, other genre |
| Hit-stop within 0.15 s of the last | 0.4 x | 0.4 x | existing project value |
| Attacker dilation during freeze | 0.001 | 0.1 | estimate |
| Arrow hit-stop (victim only) | none | 0.05 s, full-draw headshot 0.083 s | estimate; victim-only pattern sourced, [sonichurricane](https://sonichurricane.com/?p=1043), community |
| Heavy camera shake | none on dealing | Perlin 0.15 s, in 0.02 / out 0.08 s, pitch 1.0 at 25 Hz, scale 0.5 | sourced: [UhiyamaLab](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/), community |
| Light lens kick | 0.8 cm | 1.5 cm | estimate |
| Thug flinch | 0.5 s | 0.35 s | estimate |
| Thug daze | none | 1.0 s | estimate |
| Post-daze lockout | 0 | 0.4 s | estimate |
| Melee ring radius | 300 cm | 220 cm | estimate |
| Back-off | 200 cm after 2 swings | 120 cm after 3 | estimate |
| Thug combat rotation rate | 360 deg/s plus snaps | 540 deg/s | estimate |
| Melee budget, Normal, 2 attackers | 1 | 2 | estimate; Amalur example yields 2 to 3 engaged ([Game AI Pro ch. 28](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf), developer, other game) |
| Amalur reference weights | n/a | capacity 12, grunt 4, brute 8, attack capacity 10, attack costs 3 to 6 | sourced: [Game AI Pro ch. 28](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf), developer, other game (reference only) |
| Post-dodge enemy idle | none | 0.3 s (0.5 s on perfect) | estimate; mechanism sourced to [Spider-Man postmortem](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-), developer |
| Squad alert delay | 1.5 s | 0.4 s | estimate |
| Squad link distance | 1500 cm, no chaining | 2000 cm, transitive | estimate |
| Combat sight confirm | 0.6 s | 0.3 s | estimate; TLOU about 1 to 2 s out of combat ([Game AI Pro 2](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter34_Human_Enemy_AI_in_The_Last_of_Us.pdf), developer, other game) |
| Fists wind-up, Normal | 0.6 s | 0.7 s | estimate; Arkham counter "about a second" ([Twenty Sided](http://www.shamusyoung.com/twentysidedtale/?p=21722), critic) |
| Counter window | whole telegraph | last 0.35 s | estimate |
| Perfect counter / perfect dodge window | none / existing | last 0.2 s | sourced length: Sekiro 12 frames, [Fextralife](https://sekiroshadowsdietwice.wiki.fextralife.com/Deflection), community, other game |
| Counter anti-spam | none | window 0.067 s after a miss, reset after 0.5 s or a success | sourced: Sekiro 4 frames and 30 frames, [Fextralife](https://sekiroshadowsdietwice.wiki.fextralife.com/Deflection), community, other game |
| Counter beat | 0.067 s at 0.1 | 0.25 s at 0.25 | estimate |
| Glyph size / growth | 36 pt / +30% | 48 pt / +60% | estimate |
| Body telegraph emissive | step to 3 | ramp 0 to 8 | estimate |
| Telegraph audio gain | 0.2 | 0.6 | estimate |
| Telegraph rumble | none | 0.1 to 0.5 over last 0.3 s | estimate |
| Kate minimum hit reaction | 5 deg lean, 0.2 s | 15 deg additive, 0.3 s | estimate |
| Thug physical flinch | blend up to 0.5 over 0.4 s | 0.3 to 0.6 by weight over 0.25 s | estimate |
| Ragdoll get-up wait | fixed 3 s | settle, min 1.5 s, max 4 s | estimate |
| Physics substep | off | 1/60 s, 4 substeps | estimate |
| Gap-close bands | slide up to 253 cm | 0 to 2 / 2 to 5 / 5 to 10 m (grapple beyond) | estimate |
| Warp clamp | 290 cm slide | 0.5x to 2.5x authored travel | estimate |
| Quick shot press-to-arrow | n/a | 0.15 s | estimate |
| Full draw, Kate | 0.8 s | 0.65 s | estimate |
| Arrow speed | 6000 cm/s | 6000 cm/s | existing |
| Arrow gravity scale | 1.0 | 0.35 | estimate |
| Aim point trace | line, 20000 cm | sphere 20 cm radius to 5000 cm | sourced: [tinygame.dev](https://dev.to/tinygamedev/better-third-person-projectiles-3b20), community |
| Aim assist strength control | Off / Normal / Strong | 1 to 10 slider scaling all components | sourced idea: [TLOU2 accessibility](https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed), developer |
| Combo decay | existing tracker | 2.5 s, breaks on being hit | estimate; break rule sourced to [Spider-Man design analysis](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis), design analyst |

## 7. Open questions and unverified assumptions

**What was not done.** Nobody in this research watched your gameplay footage, played the game, built it, or ran a test. Every runtime statement in section 4 is inferred from code. Binary assets (montages, AnimBPs, physics assets, BP_Kate and BP_Thug overrides, data assets) were not opened, so constructor defaults are reported as "current" even though a Blueprint could override them. GDC talk videos (Noonchester's Spider-Man AI postmortem, Sheth's and McDonald's God of War talks, Darcey and Johnsen's Arkham Shadow talk, Weihs's aim assist talk) were not watched; only abstracts or write-ups were read, and these are the most likely places for real studio numbers. Claims seen only in search snippets (Vlambeer's "10 to 20 ms" freeze, God of War's per-difficulty aggression tokens and off-screen arrows, Apex's 0.6/0.4 aim assist values, Rocksteady's Arkham City Q&A, the Arkham Knight "enemies slow their animation" interview) were left out of the plan.

**Observations that confirm or kill each root cause.** Run these in the playtest block with the existing tools before C1 where possible, and with the C1 overlay afterwards.

| Complaint | Observation that confirms the root cause | Observation that would kill it |
|---|---|---|
| 4.1 thugs walk away | `hawkeye.DebugThugs 1` shows `Thug > Stunned` then `Thug > Attack > Melee > HoldRing` or `BackOff` on the thug walking away; `hawkeye.DebugTokens 1` shows him grey; the log line "backs off 200 cm after 2 swings" (`ThugAIController.cpp:1970`) coincides with walk-aways | He walks away while the overlay shows `Swing` or `Pressed`, or while he holds a red token line |
| 4.2 no parry animation | `ShowDebug Animation` on Kate during a parry shows `AM_Parry_Block` cut within a few frames by a strike montage; log "parry" line (`HawkeyeCharacter.cpp:2916`) fires on presses you thought were jabs | No parry log lines at all during fights (then the window or eligibility is the problem, not the presentation) |
| 4.3 punching downed thugs | Log "assist: the sweep missed ... it lands" (`MeleeComponent.cpp:1156`) or "swing hit ... its limb met him" on a knocked-down thug; `show collision` shows an upright capsule where he fell | Blows on a downed thug produce no log hit lines |
| 4.4 shallow strikes | `slomo 0.2` with `ShowDebug Animation`: first visible frame of `AM_Light1_Cross` is already mid-extension | The clips show a full load at slow motion (then the cause is the warp slide or the retarget) |
| 4.5 ragdoll inconsistency | Knockdown log names "clip", "ragdoll" or "no ragdoll" (`ThugCharacter.cpp:1050-1052`) varying by attack; recording the same fall at 30 and 120 fps differs | One path name for every fall and identical results across frame rates |
| 4.6 detection | Log "squad alert after 1.5 s: %d thug(s)" (`ThugAIController.cpp:733`) and `hawkeye.DebugThugs` showing squadmates in `Investigate`, not `Attack` | Squadmates never receive the alert at all (then `AlertGroup` values or the eye-line trace, possibly blocked by pawns, are the cause) |
| 4.7 no reactions on Kate | Log "hit reaction ... played" only on blows over 10 damage; hits inside grace log "did nothing" (`MeleeComponent.cpp:1187-1197`); check which difficulty you played (Story makes fists non-staggering) | Log says "played" on every blow but nothing is visible (then the Default Slot weight is the cause) |
| 4.8 telegraph | Screenshot mid-wind-up in a four-thug fight: the only strong cue is the 36 pt glyph | Glyph, emissive and sound are all clearly perceptible but you still get hit (then lead time, not loudness, is the problem) |
| 4.9 tokens | Log "takes ... token (1 of 1 out: the difficulty's 2 for 2 attackers)" in two-thug fights | Two tokens out at once with two thugs on Normal, or a token held by a thug in `Stunned` |
| 4.10 gap close | Whiff logs "too far" for picks between 320 and 350 cm | No "too far" whiffs in a session |
| 4.11 arrows in melee | Overlay or log shows fire presses refused while `IsMeleeAttacking` | Shots fire mid-string |
| 4.12 physics reactions | `pxvis collision` shows the driver flinch correct while the visible body diverges | Driver and visible body agree, and the flinch is simply small |
| 4.13 dodge | Overlay input history shows dodge firing on release, and chain step reset to 0 after every dodge | Dodge fires on press (a Blueprint may override; unverified) |
| 4.14 kicks | `ShowDebug Animation` never shows `Kick` role montages in a light string | Kicks appear in strings (a Blueprint override of the anim set) |
| 4.15 sound | Listening with music off: one punch sound for every light, no whoosh before contact | Distinct sounds already present (an asset override) |
| 4.16 daze | Overlay shows a new wind-up starting about 0.5 s after a flinch on a lone thug | Thugs already wait about 1 s (then the complaint is the missing daze clip only) |

**Unverified assumptions in the plan.** That UE 5.8 character movement rotates toward path-following acceleration under orient-to-movement, and that controller focus with desired rotation lets a thug strafe while facing (standard engine behaviour, not read in source). How UE 5.8 StateTree resolves the `Reposition` state for a melee thug with no qualifying child (likely falls through; unverified). Whether `SkewWarp` scales a near-zero authored root delta or adds translation linearly. Whether the Game Animation Sample AnimBP's Default Slot shows full-body montages at full weight; this one matters most, because if it does not, both "shallow strikes" and "no reactions on Kate" share an architectural cause that C1 must fix before C4 and C6. Whether the thugs' single-node animation graph has strafe and back-pedal motion for C3's facing change. The current `DodgeInvulnerableSeconds` value was not re-read. The heavy-hold threshold differs between `HawkeyeCharacter.h` (0.2 s) and `HawkeyeMeleePress.h` (0.4 s) per the dossier; the character copies its value in on every press, so 0.2 s is believed live. Whether the grapple arrow can already pull a thug was outside the notes' scope. Whether a pawn capsule blocks `ECC_Visibility` (which would let one thug hide another from the squad trace). Lyra's aim assist class names and defaults, the Physics Control component, and Contextual Animation's 5.8 status could not be read. Epic's docs served UE 5.9 pages; no 5.8 difference was confirmed for any feature cited.

**Open design questions for you.** Counter on a dedicated button or contextual on the attack button (the plan picks dedicated; you will know within one session). How grounded Kate should look: the sources say readable beats realistic, but the show's tone may want less than God of War's flips. Which difficulty you playtest on, since Story changes three of the diagnoses. Whether recorded CC0 foley is acceptable under your "create our own assets" preference for impact sounds.

## 8. Sources (with links)

Sixty-five linked sources are listed here. Thirty-six of them are cited inline in sections 1 to 7; the other twenty-nine were read during the research and informed the notes without being quoted. Each was opened by the researcher who cited it. An automated re-check of all 65 links from this machine was inconclusive: 27 answered and 38 could not be reached, among them github.com and youtube.com, which points at the checker's network access and not at the links.

Developer and studio sources:
- Game Developer, "Designing AI to do anything a spider can in Marvel's Spider-Man" (Noonchester, GDC 2019 write-up): https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-
- GDC Vault, Marvel's Spider-Man AI Postmortem: https://gdcvault.com/play/1025828/-Marvel-s-Spider-Man
- Game Watch (Japanese), Insomniac GDC 2019 animation talk (Coddington): https://game.watch.impress.co.jp/docs/news/1175860.html
- Game Developer, "Making Insomniac's Spider-Man do what a spider can": https://gamedeveloper.com/design/making-insomniac-s-i-spider-man-i-do-what-a-spider-can
- Game Informer, gadgets in Spider-Man: https://gameinformer.com/b/features/archive/2018/04/09/the-gadgets-suits-and-sidequests-of-spider-man.aspx
- Game Informer, how combat works in Spider-Man: https://gameinformer.com/b/features/archive/2018/04/11/how-combat-works-in-spider-man
- PlayStation Blog, "Game developers explain what makes God of War (2018)'s combat tick": https://blog.playstation.com/?p=370399
- GDC Vault, "Evolving Combat in 'God of War' for a New Perspective" (Sheth): https://gdcvault.com/play/1026423/Evolving-Combat-in-God-of
- Game Developer, redesigning combat for the new God of War (McDonald): https://www.gamedeveloper.com/design/video-redesigning-combat-for-the-new-i-god-of-war-i-
- A Sound Effect, God of War sound interview: https://www.asoundeffect.com/god-of-war-sound/
- PlayStation, "The Evolution of God of War's Atreus": https://www.playstation.com/en-us/editorial/god-of-war-ragnarok-evolution-of-atreus/
- Kotaku, DMC5 director Itsuno at GDC 2019: https://kotaku.com/devil-may-cry-5s-director-tells-us-how-they-made-combat-1833642299
- ESPN, Batman: Arkham Shadow (Payton, Darcey): https://global.espn.com/gaming/story/_/id/44602369/batman-arkham-shadows-virtual-reality
- Chou, "Melee AI in The Last of Us Part II", GDC 2021 slides: https://media.gdcvault.com/GDC+2021/Melee+AI+in+The+Last+of+Us+Part+II.pdf
- Game Developer, Naughty Dog melee attacks in TLOU2: https://www.gamedeveloper.com/design/how-naughty-dog-defined-melee-attacks-and-behaviors-in-i-the-last-of-us-part-ii-i-
- McIntosh, "Human Enemy AI in The Last of Us", Game AI Pro 2 ch. 34: http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter34_Human_Enemy_AI_in_The_Last_of_Us.pdf
- Dawe, "Beyond the Kung-Fu Circle", Game AI Pro ch. 28: http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf
- Karlsson, "Squad Coordination in Days Gone", Game AI Pro Online 2021 ch. 12: http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter12_Squad_Coordination_in_Days_Gone.pdf
- Game Developer, "Cyber Demons: The AI of DOOM (2016)": https://www.gamedeveloper.com/design/cyber-demons-the-ai-of-doom-2016-
- GDC Vault, "Embracing Push Forward Combat in DOOM": https://gdcvault.com/play/1024940/Embracing-Push-Forward-Combat-in
- GDC Vault, "Preparing AI Systems for God of War Ragnarök": https://gdcvault.com/play/1029286/Preparing-AI-Systems-for-God
- GDC Vault, "Techniques for Building Aim Assist in Console Shooters" (Weihs, Insomniac): https://gdcvault.com/play/1017942/Techniques-for-Building-Aim-Assist
- Game Developer, "Why Not Just Use Thumbsticks?" (Smart, quoting Bungie): https://gamedeveloper.com/design/why-not-just-use-thumbsticks-
- PlayStation Blog, TLOU2 accessibility features (Gallant): https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed
- PlayStation Blog, Horizon Forbidden West combat (McMullen, Zopfi): https://blog.playstation.com/?p=355446
- Gematsu, Horizon Forbidden West accessibility: https://gematsu.com/2022/02/horizon-forbidden-west-accessibility-features-detailed
- GamingBolt, Horizon Forbidden West weapons: https://gamingbolt.com/horizon-forbidden-west-weapons-feel-more-unique-satisfying-to-use-with-ps5-dualsense
- PlayStation, Ratchet & Clank: Rift Apart and PS5: https://www.playstation.com/en-au/editorial/how-ps5-helped-make-ratchet-and-clank-rift-apart-possible/
- PCGamesN, Apex Legends Season 22 aim assist change: https://www.pcgamesn.com/apex-legends/aim-assist-nerf-season-22
- Game Developer, War Robots auto-aim (Sharikov): https://gamedeveloper.com/design/how-to-create-a-fair-auto-aiming-system-in-a-robot-shooter-
- Game Developer, Vlambeer "The Art of Screenshake" write-up: https://gamedeveloper.com/design/vlambeer-co-founder-shares-advice-on-building-better-action-games
- GDC Vault, "Math for Game Programmers: Juicing Your Cameras With Math" (Eiserloh): https://gdcvault.com/play/1023146/Math-for-Game-Programmers-Juicing
- Activision Support, Sekiro game mechanics: https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics

Epic documentation and forum posts:
- Motion Warping: https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine
- Game Animation Sample: https://dev.epicgames.com/documentation/en-us/unreal-engine/game-animation-sample-project-in-unreal-engine
- Camera Shakes: https://dev.epicgames.com/documentation/en-us/unreal-engine/camera-shakes-in-unreal-engine
- Gameplay Camera System overview: https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-camera-system-overview
- Physics Driven Animation: https://dev.epicgames.com/documentation/unreal-engine/physics-driven-animation-in-unreal-engine
- Dynamic Asset Selection (Choosers): https://dev.epicgames.com/documentation/en-us/unreal-engine/dynamic-asset-selection-in-unreal-engine
- Rewind Debugger: https://dev.epicgames.com/documentation/unreal-engine/animation-rewind-debugger-in-unreal-engine
- Gameplay Debugger: https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-gameplay-debugger-in-unreal-engine
- Lyra input settings: https://dev.epicgames.com/documentation/unreal-engine/lyra-input-settings-in-unreal-engine
- Forum, AnimNotifies not reliable (Epic staff reply): https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832
- Forum, Chooser production readiness (Epic staff reply): https://forums.unrealengine.com/t/how-close-is-the-chooser-plugin-to-production-readiness/2709573
- Forum, combo with multiple input: https://forums.unrealengine.com/t/combo-with-multiple-input/2776040
- Forum, CustomTimeDilation and the camera: https://forums.unrealengine.com/t/is-there-a-good-way-to-modify-customtimedilation-without-affecting-all-components-in-the-actor/2404009
- Forum, Lyra ThirdPersonOffsetCurve: https://forums.unrealengine.com/t/what-does-the-x-axis-mean-in-the-thirdpersonoffsetcurve-in-the-lyra-project/1271726

Community sources, measurements and open-source projects:
- SmashWiki, Buffer: https://www.ssbwiki.com/Buffer
- Fextralife Sekiro wiki, Deflection: https://sekiroshadowsdietwice.wiki.fextralife.com/Deflection
- sonichurricane, "Impact Freeze": https://sonichurricane.com/?p=1043
- Nintendo Wire, Sakurai hit stop summary: https://nintendowire.com/news/2022/12/12/this-week-in-sakurai-12-5-12-11-fine-tuning-hit-stop-and-cheating-the-system/
- YouTube, Sakurai "Eight Hit Stop Techniques": https://www.youtube.com/watch?v=tycbMSjDDLg
- Game Developer, Marvel's Spider-Man design analysis (Costiuc): https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis
- Twenty Sided, Batman Arkham Origins over-analysis part 3: http://www.shamusyoung.com/twentysidedtale/?p=21722
- MajorSlack, Arkham Origins combat guide: https://majorslack.com/batman-arkham-origins-walkthrough/batman-arkham-origins-combos-freeflow-takedowns/
- UhiyamaLab, "Building Hit Feel in UE5": https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/
- tinygame.dev, "Better third person projectiles": https://dev.to/tinygamedev/better-third-person-projectiles-3b20
- Halopedia, Aim assist: https://www.halopedia.org/Aim_assist
- Fextralife Horizon Zero Dawn wiki, Concentration: https://horizonzerodawn.wiki.fextralife.com/Concentration
- Unity Cinemachine Third Person Follow: https://docs.unity3d.com/Packages/com.unity.cinemachine@3.1/manual/CinemachineThirdPersonFollow.html
- tranek, GASDocumentation: https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md
- Mason Stevenson, GAS for single player: https://masonstevenson-dev.github.io/posts/2023-09-23-GAS
- MeleeTrace (MIT): https://github.com/rlewicki/MeleeTrace
- MotionCombatSystem: https://github.com/kevinnewkevin/MotionCombatSystem
- vorixo, Contextual Animation guide: https://vorixo.github.io/devtricks/contextual-anim

Repository sources: `docs/research/CODEBASE_DOSSIER_COMBAT.md`, `docs/research/FEEL_NOTES_COMBAT.md`, and the source files cited by path and line in section 4.

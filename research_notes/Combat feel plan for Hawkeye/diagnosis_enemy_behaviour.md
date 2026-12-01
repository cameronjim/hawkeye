# Diagnosis: enemy behaviour in combat (four playtest complaints and the "dazed" wish)

Sources are repository files only. Citations are repo-relative `path:line`. Nothing was built, run or launched, so every
runtime statement below is an inference from the code unless it is quoted from a test; inferences are marked as such.
Numbers are the C++ defaults; no script sets any `AThugAIController` property (dossier, section 1, "Enemy and partner
AI", last line), so these are the shipped values unless a placement script or the boss fight overrides them (noted where
it does). Difficulty values are Story / Normal / Hard.

Shared mechanism that matters for several complaints: a thug's body never faces the player by an AI focus. The pawn uses
`bOrientRotationToMovement = true`, `bUseControllerDesiredRotation = false`, `RotationRate` yaw 360 deg/s and
`bUseControllerRotationYaw = false` ([Source/Hawkeye/World/ThugCharacter.cpp:250-263](Source/Hawkeye/World/ThugCharacter.cpp)),
so whenever he walks he turns to face his walking direction. The only thing that turns him to the player is
`AThugAIController::FaceTarget`, an instant `SetActorRotation` to her yaw
([Source/Hawkeye/World/ThugAIController.cpp:1980-1991](Source/Hawkeye/World/ThugAIController.cpp)), called only when he is
stopped (ring wait, swing in reach, burst, hide). `AimAtTarget` sets only the control rotation (aim and eyes), "The body
does not follow it" ([ThugAIController.cpp:1082-1093](Source/Hawkeye/World/ThugAIController.cpp)). A grep of
`Source/Hawkeye/World` finds no `SetFocus` or `ClearFocus` call, and the controller's own tick is off
(`PrimaryActorTick.bCanEverTick = false`, [ThugAIController.cpp:59](Source/Hawkeye/World/ThugAIController.cpp)).

## 1. "Enemies often turn away or start walking away mid fight while I'm punching them"

### Takeaway
Most likely cause: every punch staggers a melee thug for 0.5 s and takes his token away. When the stagger ends the tree
starts again from the root and puts him back in `HoldRing`. That task walks him out to a spot 300 cm from Kate on his
side of her, and orient-to-movement turns his back to her for the whole walk. The same walk follows every swing he
finishes (1.2 s cooldown), and after every second swing `BackOff` walks him 200 cm straight away. A gunner she closes on
backs away to 600 cm, and an archer zips off. No hit-stun state holds him facing her once the 0.5 s stagger is over.
Classification: ARCHITECTURAL first (the melee loop has no "engaged at close range" state, only ring, swing and back
off, and the body has no facing control while moving), TUNING second (ring radius 300, back-off 200 after 2 swings,
stagger 0.5 s, gap 0.45 s).

### Cited Findings
- What a hit does to a fists or bat thug: Kate's light punch is 15 damage with `bStagger = true`
  ([Source/Hawkeye/Player/HawkeyeCharacter.cpp:171-178](Source/Hawkeye/Player/HawkeyeCharacter.cpp)); melee damage above
  `StaggerThreshold` (10 by default, [Source/Hawkeye/Combat/HealthComponent.h:58](Source/Hawkeye/Combat/HealthComponent.h))
  fires `OnStaggered` ([Source/Hawkeye/Combat/HealthComponent.cpp:31-42](Source/Hawkeye/Combat/HealthComponent.cpp)), bound to
  `AThugCharacter::HandleStaggered`, which calls `HitReaction` for everyone except the heavy
  ([Source/Hawkeye/World/ThugCharacter.cpp:874-885](Source/Hawkeye/World/ThugCharacter.cpp)).
- `HitReaction` sets `StaggerRemaining = StaggerSeconds` (0.5 s,
  [Source/Hawkeye/World/ThugCharacter.h:617](Source/Hawkeye/World/ThugCharacter.h)), cancels his melee attack, calls
  `StopMovement`, plays a reaction clip by side, kicks the recoil springs, and applies a knock-back away from the hitter
  ([ThugCharacter.cpp:924-976](Source/Hawkeye/World/ThugCharacter.cpp)); decisive lines: `StaggerRemaining = StaggerSeconds;`
  (:924), `MeleeComponent->CancelAttack();` (:930), `MyController->StopMovement();` (:937). It then calls `AlertTo`
  (:979). It does not touch facing.
- The light knock-back is a root-motion constant force, 18 cm over 0.15 s light and 52 cm over 0.3 s heavy
  ([Source/Hawkeye/Combat/HitReactionComponent.cpp:450-459](Source/Hawkeye/Combat/HitReactionComponent.cpp);
  [claude-docs/gameplay-semantics.md:2642-2646](claude-docs/gameplay-semantics.md)). Kate's chain finisher adds a 150 cm
  knock-back ([HawkeyeCharacter.cpp:209-215](Source/Hawkeye/Player/HawkeyeCharacter.cpp)).
- The stagger counts down in the pawn's Tick ([ThugCharacter.cpp:373](Source/Hawkeye/World/ThugCharacter.cpp)), so during
  the hit-stop freeze (`FreezeDilation` 0.001, hit stop 0.05 to 0.09 s,
  [Source/Hawkeye/Combat/HitContactRules.h:163-168](Source/Hawkeye/Combat/HitContactRules.h), `:196`) it barely advances.
  Effective stagger is about 0.55 to 0.6 s (inference from the dilation applying to the pawn's DeltaSeconds).
- While staggered, `Senses(Stunned)` is true: `!bThinkingEnabled || bHeld || Thug->IsIncapacitated() || ...`
  ([ThugAIController.cpp:868-869](Source/Hawkeye/World/ThugAIController.cpp)); `IsIncapacitated` is staggered, knocked down
  or getting up ([ThugCharacter.h:530](Source/Hawkeye/World/ThugCharacter.h)). `Attack` leaves for the root on Stunned at
  High priority ([Source/Hawkeye/World/ThugTreeBuilder.cpp:214](Source/Hawkeye/World/ThugTreeBuilder.cpp)); `Stunned` is the
  first child of the root ([ThugTreeBuilder.cpp:140-143](Source/Hawkeye/World/ThugTreeBuilder.cpp)).
- Leaving `Attack` releases the token (`FHawkeyeThugEngageTask::ExitState`,
  [Source/Hawkeye/World/ThugStateTreeNodes.cpp:151-159](Source/Hawkeye/World/ThugStateTreeNodes.cpp)), and the Stunned
  task's only work is `StandDown("stunned")` on enter, which cancels burst and draw and releases the token
  ([ThugStateTreeNodes.cpp:34-42](Source/Hawkeye/World/ThugStateTreeNodes.cpp);
  [ThugAIController.cpp:1095-1100](Source/Hawkeye/World/ThugAIController.cpp)). It has no tick and no facing.
- Stunned exits on `Not(Stunned)` back to the root ([ThugTreeBuilder.cpp:143](Source/Hawkeye/World/ThugTreeBuilder.cpp)).
  The root then re-selects in order Reposition, Cover, Attack; under Attack the melee branch picks `BackOff` if
  `BackOffOwed`, `Swing` if `HoldsToken`, else `HoldRing` ([ThugTreeBuilder.cpp:254-266](Source/Hawkeye/World/ThugTreeBuilder.cpp)).
  Since the token was released, a melee thug comes back in `BackOff` or `HoldRing`.
- `HoldRing` each step: ticks cooldown, asks for a token with `bReady = IsReadyToSwing(distance)`, succeeds if granted,
  otherwise `WaitOnRing` ([Source/Hawkeye/World/ThugMeleeTasks.cpp:34-50](Source/Hawkeye/World/ThugMeleeTasks.cpp)).
- `WaitOnRing` sends him to radius `MeleeWaitRingDistance` (300 cm,
  [Source/Hawkeye/World/ThugAIController.h:236](Source/Hawkeye/World/ThugAIController.h)) at his slot yaw
  ([ThugAIController.cpp:1845-1870](Source/Hawkeye/World/ThugAIController.cpp)). The slot yaw starts from his own bearing
  from her (`OwnYaw = (Attacker - Centre).Rotation().Yaw`,
  [Source/Hawkeye/Combat/CombatTokenSubsystem.cpp:407](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp)), spread so waiters
  are at least 70 deg apart ([CombatTokenSubsystem.cpp:399-432](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp);
  `MeleeRingSeparationDegrees` 70, [ThugAIController.h:243](Source/Hawkeye/World/ThugAIController.h)).
- `CircleTarget` faces her only when not moving, then issues a move to the spot every 0.5 s if he is more than
  `ArriveDistance` (90 cm, [ThugAIController.h:589](Source/Hawkeye/World/ThugAIController.h)) from it:
  `if (GetMoveStatus() != EPathFollowingStatus::Moving) { FaceTarget(Me, GetToTarget()); }` then
  `RequestMoveToLocation(Spot, 30.f, WideNavSnap, GoalName);`
  ([ThugAIController.cpp:1921-1942](Source/Hawkeye/World/ThugAIController.cpp)).
- Melee thugs run at `RushSpeed` 450 cm/s while Alerted ([ThugAIController.cpp:496-507](Source/Hawkeye/World/ThugAIController.cpp);
  [ThugAIController.h:208](Source/Hawkeye/World/ThugAIController.h)).
- After a finished swing: `FinishSwing` releases the token, sets `MeleeCooldownRemaining = 1.2` and counts the swing
  ([ThugAIController.cpp:1944-1949](Source/Hawkeye/World/ThugAIController.cpp); `MeleeCooldownSeconds` 1.2,
  [ThugAIController.h:220](Source/Hawkeye/World/ThugAIController.h)). In cooldown `IsReadyToSwing` is false
  ([ThugAIController.cpp:1836-1843](Source/Hawkeye/World/ThugAIController.cpp)), so `HoldRing` sends him to the ring.
- `BackOff` after `MeleeSwingsBeforeBackOff` (2) finished swings ([ThugAIController.cpp:905-906](Source/Hawkeye/World/ThugAIController.cpp);
  [ThugAIController.h:224](Source/Hawkeye/World/ThugAIController.h)): `StartBackOff` moves him to a point 200 cm away from
  her along `-GetToTarget()` ([ThugAIController.cpp:1951-1973](Source/Hawkeye/World/ThugAIController.cpp)); the task runs
  while moving, up to 1.5 s ([ThugMeleeTasks.cpp:120-145](Source/Hawkeye/World/ThugMeleeTasks.cpp)). The count is not
  reset by a stagger (only by `SetState`, [ThugAIController.cpp:473](Source/Hawkeye/World/ThugAIController.cpp), and
  `EndBackOff`), so a thug punched after two swings comes out of the stagger straight into `BackOff`.
- A cancelled swing does not run `FinishSwing`: the Swing task has no `ExitState`
  ([ThugMeleeTasks.cpp:54-116](Source/Hawkeye/World/ThugMeleeTasks.cpp)), so a thug hit in his wind-up gets no cooldown
  and no swing count.
- Gunner: the top-level `Reposition` state is entered when `Engaged`; its child `BackAway` needs `Gunner` and `Crowded`
  ([ThugTreeBuilder.cpp:145-152](Source/Hawkeye/World/ThugTreeBuilder.cpp)); `Crowded` is distance under
  `RetreatTriggerDistance` 300 ([ThugAIController.cpp:886-887](Source/Hawkeye/World/ThugAIController.cpp);
  [ThugAIController.h:128](Source/Hawkeye/World/ThugAIController.h)). `BeginBackAway` walks to 600 cm from her and ends at
  550 cm, arrival or 3 s ([ThugAIController.cpp:1283-1330](Source/Hawkeye/World/ThugAIController.cpp)). The gunner has no
  melee branch ([ThugTreeBuilder.cpp:228-245](Source/Hawkeye/World/ThugTreeBuilder.cpp)).
- `BP_Thug`'s weapon is the C++ default `Pistol` unless a placement script sets it
  ([Source/Hawkeye/World/ThugCharacter.h:107](Source/Hawkeye/World/ThugCharacter.h) per the dossier; dossier section 1 table).
- Archer: `Crowded` for an archer is under 800 cm and `RoofWanted` sends him to `ArcherZip`
  ([ThugAIController.cpp:886-889](Source/Hawkeye/World/ThugAIController.cpp); [ThugTreeBuilder.cpp:153-156](Source/Hawkeye/World/ThugTreeBuilder.cpp), `:216`).
- The heavy shrugs off plain staggers, `AlertTo` and return ([ThugCharacter.cpp:878-883](Source/Hawkeye/World/ThugCharacter.cpp)),
  so his swing is never cancelled by a light punch.
- The intended behaviour in the doc says a waiting thug "holds his place on it facing her"
  ([claude-docs/gameplay-semantics.md:2184](claude-docs/gameplay-semantics.md)); in the code he faces her only once stopped.
- Tests: `Hawkeye.ThugTree.LeafFromSituation` checks the leaf for "alerted melee off the ring, no token" and "stunned
  mid-swing" ([Source/Hawkeye/Tests/ThugTreeTest.cpp:149-253](Source/Hawkeye/Tests/ThugTreeTest.cpp)); the token ring
  screenshot test is described as four thugs "all standing, each facing her" after 5 s with a still Kate
  ([gameplay-semantics.md:2211-2213](claude-docs/gameplay-semantics.md)). No test reads a thug's facing while he walks to
  the ring, or what he does after a stagger while Kate keeps attacking.

### Inferences
- Frame by frame for a fists thug Kate punches while he is on the ring or between swings (inference from the code above):
  t = 0 punch lands, hit-stop freeze about 0.05 to 0.09 s, reaction clip, 18 cm shove, token (if any) released;
  t of about 0.55 to 0.6 s stagger ends, tree re-enters at the root, `HoldRing`; he is about 66 to 90 cm from her
  (her light `Contact.ContactDistance` 66, [HawkeyeCharacter.cpp:183](Source/Hawkeye/Player/HawkeyeCharacter.cpp), plus the
  shove), his ring spot is about 210 to 230 cm further out on his own side; he is not moving, so `FaceTarget` snaps him to
  her for one tick, then the move starts and orient-to-movement turns him 180 deg at 360 deg/s (about 0.5 s) and he
  walks away from her at 450 cm/s. On arrival he snaps back to face her in one frame. If she follows (her assist slides
  up to 290 cm, [HawkeyeCharacter.cpp:185](Source/Hawkeye/Player/HawkeyeCharacter.cpp)) and punches him in the back, the
  loop repeats. This is the most likely reading of "turn away or start walking away mid fight".
- He skips the walk only if he is granted the token on his first `HoldRing` step: he must be within 450 cm, off cooldown,
  first in line, the budget must have room, and the gap since the last release on that budget must have passed (0.9 /
  0.45 / 0.3 s). Alone on Normal his own release at t = 0 means the gap has passed when the stagger ends, so a lone thug
  usually goes straight back to `Swing` (a fresh 0.6 s wind-up). With two or more thugs the group budget is 1 on Normal
  for two, and "the one who attacked last goes to the back", so a pressed thug usually walks out. On Story the 0.9 s
  gap is longer than the stagger, so even a lone thug walks out for a moment.
- Walking to the ring, then `BackOff` 200 cm after two swings, then the post-swing cooldown walk, all present the
  thug's back to the camera between attacks, even without being hit.
- The "turn" part has a second source: `FaceTarget` is an instant `SetActorRotation`, so arrivals produce a one-frame
  180 deg snap rather than a turn.
- Engine behaviour assumed, not verified in source: that `bOrientRotationToMovement` rotates toward path-following
  acceleration (so a walk away turns the body away), and that the root-motion knock-back does not rotate him.
- Change implied: architectural, a close-range engaged/pressure state (or keep-facing while moving: strafe or backpedal)
  for melee thugs being hit, plus tuning of ring radius, back-off and post-stagger behaviour.

### Gaps
- Not observed in the running game. What would confirm it: `hawkeye.DebugThugs 1` should show `Thug > Attack > Melee >
  HoldRing` (or `BackOff`) on a thug walking away right after `Thug > Stunned`; `hawkeye.DebugTokens 1` should show him grey
  ("cooling" or "waits #n") at that moment; the log line "backs off 200 cm after 2 swings"
  ([ThugAIController.cpp:1970](Source/Hawkeye/World/ThugAIController.cpp)) should coincide with some of the walk-aways.
- How UE 5.8 StateTree resolves `Reposition` for a melee thug (Engaged, but neither child qualifies) is engine behaviour;
  the most likely reading is that the selection falls through to the next sibling, but it is UNVERIFIED in source.
- Which placed thugs in the current block are gunners (and so back away instead of fighting) was not checked; placement
  scripts set the weapon per instance.
- Whether StateTree task instance data (`RepathRemaining`) is reset on each re-entry of `HoldRing` was not verified; if
  it is, the move is issued on the first tick after the stagger.

## 2. "Enemies don't detect me. If one detects me, all in the same area should detect me as well"

### Takeaway
Detection is a narrow cone plus a confirmation clock, and the squad alert does not do what the player expects: 1.5 s
after a thug goes Alerted, thugs of the same `AlertGroup` within 1500 cm of him with a clear eye-to-eye line become only
Suspicious, not Alerted. They then walk at 300 cm/s to where Kate was and must see her themselves for 0.6 s (three 0.25 s
thinks) before they fight. It fires once per Alerted transition, never from a Suspicious thug, and not at all if the
alerter is killed within 1.5 s. Fight noise does not exist as a stimulus: punches, hurt sounds and thug gunshots make no
AI noise. Classification: ARCHITECTURAL for the squad alert's result (Suspicious instead of Alerted, no shared target,
no chaining, no combat noise), TUNING for the cone, radius, delay and confirm times.

### Cited Findings
- Sight: radius 1500 cm, lose 1800, half-angle 35 deg, MaxAge 0, all affiliations; hearing range 1200 cm
  ([ThugAIController.cpp:63-81](Source/Hawkeye/World/ThugAIController.cpp); values at
  [ThugAIController.h:60-69](Source/Hawkeye/World/ThugAIController.h)).
- Eyes: Alerted looks along the control rotation, otherwise body yaw with `LookPitch`
  ([ThugAIController.cpp:326-336](Source/Hawkeye/World/ThugAIController.cpp)); a calm thug's body faces where he walks
  (orient-to-movement, [ThugCharacter.cpp:258-260](Source/Hawkeye/World/ThugCharacter.cpp)).
- Only player-controlled pawns are perceived: `!Cast<APawn>(Actor)->IsPlayerControlled()` returns early
  ([ThugAIController.cpp:513](Source/Hawkeye/World/ThugAIController.cpp)). Archers ignore perception sight and use their own
  3000 cm check ([ThugAIController.cpp:519-524](Source/Hawkeye/World/ThugAIController.cpp), `:648-672`).
- Clocks: a successful sight stimulus while Calm sets Suspicious ([ThugAIController.cpp:583-587](Source/Hawkeye/World/ThugAIController.cpp));
  `Think` every 0.25 s adds to `SeenSeconds` and goes Alerted at `SightConfirmSeconds` 0.6
  ([ThugAIController.cpp:831-846](Source/Hawkeye/World/ThugAIController.cpp); [ThugAIController.h:75](Source/Hawkeye/World/ThugAIController.h));
  "A sustained sighting is the only thing that promotes Suspicious to Alerted" (:842). Alerted drops to Suspicious after
  `LoseTargetSeconds` 5 unseen (:847-850). Suspicious returns to Calm after `InvestigateSeconds` 4 at the noise
  ([ThugAIController.h:79](Source/Hawkeye/World/ThugAIController.h); dossier section 2).
- Hearing: loudness at or above `GunshotLoudnessThreshold` 2 alerts at once; anything quieter only makes a Calm thug
  Suspicious ([ThugAIController.cpp:596-609](Source/Hawkeye/World/ThugAIController.cpp)). Kate's footsteps are 1.0 sprint,
  0.4 walk ([Source/Hawkeye/Player/HawkeyeCharacter.h:2070-2073](Source/Hawkeye/Player/HawkeyeCharacter.h)), heard within
  `HearingRange * Strength` with walls and doors checked ([ThugAIController.cpp:528-539](Source/Hawkeye/World/ThugAIController.cpp)).
  A takedown is 0.6 ([Source/Hawkeye/Combat/TakedownComponent.h:62](Source/Hawkeye/Combat/TakedownComponent.h)). A grep for
  `MakeNoise|ReportNoiseEvent` outside tests finds only the takedown, Kate's footsteps and `ArrowSwitch`
  ([TakedownComponent.cpp:361](Source/Hawkeye/Combat/TakedownComponent.cpp), [HawkeyeCharacter.cpp:404](Source/Hawkeye/Player/HawkeyeCharacter.cpp),
  [Source/Hawkeye/World/ArrowSwitch.cpp:87](Source/Hawkeye/World/ArrowSwitch.cpp)): no noise from punches, hits or thug gunfire.
- Being hit alerts only the victim: `AlertTo` reports a Hearing stimulus at gunshot loudness to his own brain and sets
  his target ([ThugCharacter.cpp:887-905](Source/Hawkeye/World/ThugCharacter.cpp)).
- Squad alert arming: entering Alerted sets `bSquadAlertPending = true; SquadAlertRemaining = SquadAlertDelay;`
  ([ThugAIController.cpp:481-486](Source/Hawkeye/World/ThugAIController.cpp)); `SquadAlertDelay` 1.5 s, `SquadAlertRadius`
  1500 cm ([ThugAIController.h:198](Source/Hawkeye/World/ThugAIController.h), `:202`). It runs from `Think`, before the
  Stunned early return ([ThugAIController.cpp:809-815](Source/Hawkeye/World/ThugAIController.cpp)).
- Squad alert send ([ThugAIController.cpp:689-735](Source/Hawkeye/World/ThugAIController.cpp)): once the delay is over,
  `bSquadAlertPending = false`; returns if the sender is no longer Alerted (:703); skips self, dead, limp, already
  Alerted, other `AlertGroup` (`Other->AlertGroup != Me->AlertGroup`), farther than 1500 cm from the sender (not from
  Kate) (:715-716), or any `ECC_Visibility` hit on the line eye to eye (:720-726). `Where` is the target's current
  location, else the last stimulus (:707).
- Squad alert receive ([ThugAIController.cpp:737-752](Source/Hawkeye/World/ThugAIController.cpp)): sets
  `LastStimulusLocation`, resets the investigate clock, and `if (Thug->GetAlertState() == EThugAlertState::Calm)
  { SetState(EThugAlertState::Suspicious); }`. It does not set `TargetActor`, does not set Alerted, and does not arm a
  further squad alert (only Alerted arms one).
- The receiver then runs `Investigate`: walks to the noise at base speed (rush is only for Alerted,
  [ThugAIController.cpp:505](Source/Hawkeye/World/ThugAIController.cpp)), base `MaxWalkSpeed` 300
  ([ThugCharacter.cpp:252](Source/Hawkeye/World/ThugCharacter.cpp)); [ThugStateTreeNodes.cpp:102-131](Source/Hawkeye/World/ThugStateTreeNodes.cpp).
- A dead alerter never sends: `OnUnPossess` clears the think timer
  ([ThugAIController.cpp:355-367](Source/Hawkeye/World/ThugAIController.cpp)), and death unpossesses
  ([ThugCharacter.cpp:1888-1892](Source/Hawkeye/World/ThugCharacter.cpp) per the dossier). `SetThinkingEnabled(false)` also
  clears it ([ThugAIController.cpp:303-315](Source/Hawkeye/World/ThugAIController.cpp)).
- Test: `Hawkeye.Thug.SquadAlertPropagation` asserts the 10 m thug with a line ends "suspicious", the 20 m one and the one
  behind a wall stay calm, and it is "Told once" ([Source/Hawkeye/Tests/EnemyTypesTest.cpp:506-543](Source/Hawkeye/Tests/EnemyTypesTest.cpp)).
  `Hawkeye.Interior.SquadAlertStaysInItsCrew` covers `AlertGroup` ([Source/Hawkeye/Tests/InteriorAITest.cpp:131](Source/Hawkeye/Tests/InteriorAITest.cpp)).
- The doc matches the code: "turn Suspicious toward the player's last seen position"
  ([claude-docs/gameplay-semantics.md:1519-1520](claude-docs/gameplay-semantics.md)).

### Inferences
- Earliest a squadmate fights: 1.5 s delay, plus his walk toward `Where` at 300 cm/s, plus 0.5 to 0.75 s of continuous
  sight (the confirm counts in 0.25 s think steps). A thug who is 10 m away and does not have her in his 35 deg cone on
  arrival waits longer, and gives up after 4 s at the spot. In a punch-up in the open this reads as "the others ignore
  me" (inference).
- Cases where nothing propagates: the alerter dies, is taken down or switched off within 1.5 s; the squadmate is past
  1500 cm from the alerter even if close to Kate; a wall, car, or (possibly) another pawn blocks the eye line; a
  different `AlertGroup`; the squadmate is already Suspicious (he only gets a new location); the one who notices is
  only Suspicious (no relay); Clint fighting thugs (not player-controlled, never perceived).
- Change implied: architectural, a shared squad/encounter awareness (alert directly to Alerted with a shared target,
  relays, combat noise as a stimulus), then tuning of cone, radius and confirm times.

### Gaps
- Whether a pawn capsule blocks `ECC_Visibility` in this project's collision profiles (which would let one thug hide
  another from the squad trace) was not checked.
- `AlertGroup` values per placed thug in the current block were not read.
- Not observed running; a log search for "squad alert after 1.5 s: %d thug(s)" and "squad alert from"
  ([ThugAIController.cpp:733](Source/Hawkeye/World/ThugAIController.cpp), `:750`) during a fight would confirm how many are
  told, and `hawkeye.DebugThugs 1` would show them in `Investigate` rather than `Attack`.

## 3. "When an enemy is about to hit me the indicator is not aggressive enough, like Insomniac's"

### Takeaway
The telegraph is four small, separate cues, all drawn only during the wind-up: a red emissive on the ski-mask region of
the body material (binary, intensity 3), a red-orange "!" glyph over the head (36 pt, growing to 1.3x with a 12% pulse
at 5 Hz), a quiet 0.12 s rising sine blip (amplitude 0.2, world attenuation), and an off-screen copy of the glyph on an
ellipse round Kate. There is no screen-space effect, no rumble, no slow-down, no outline or rim light, no audio
escalation and no glyph for archers. Melee lead time on screen is just the wind-up, 0.6 s for fists and bat at every
difficulty. Classification: mostly TUNING (size, colour, intensity, sound level, lead time are numbers and assets on a
working pipeline), with an ARCHITECTURAL part (no camera, controller, post-process or sound escalation channel exists,
and the cue does not vary with how soon the hit lands).

### Cited Findings
- Body: `UpdateMaterialPulse` writes the `Telegraph` scalar 1 while `MeleeComponent->IsWindingUp()` and 0 otherwise
  ([ThugCharacter.cpp:645-663](Source/Hawkeye/World/ThugCharacter.cpp)); parameter name `Telegraph`
  ([ThugCharacter.h:1101](Source/Hawkeye/World/ThugCharacter.h)). The material multiplies it by the head mask, colour
  (1.0, 0.04, 0.01), intensity 3.0 ([Tools/Editor/create_world_blueprints.py:63-64](Tools/Editor/create_world_blueprints.py),
  `:84-93`); the mask is the ski mask above 152 cm bind-pose height (`MASK_BOTTOM_CM`, :58). It is a step, not a ramp: no
  build-up toward the impact. Melee only; the gunner and archer use the glint.
- Gunner and archer glint: a small emissive sphere (scale 0.06 pistol, 0.1 bow) and a point light of 120 lumens,
  attenuation 150 cm, colours warm white (1, 0.85, 0.55) for the pistol, purple (0.6, 0.15, 1) for the bow
  ([ThugCharacter.cpp:245-248](Source/Hawkeye/World/ThugCharacter.cpp), `:831-872`; [ThugCharacter.h:178-190](Source/Hawkeye/World/ThugCharacter.h)).
  `SetTelegraphGlint(true)` plays `TelegraphSound` ([ThugCharacter.cpp:693-705](Source/Hawkeye/World/ThugCharacter.cpp)).
- Sound: the melee wind-up plays `WindupSound` when the wind-up is at least 0.3 s
  ([Source/Hawkeye/Combat/MeleeComponent.cpp:78-81](Source/Hawkeye/Combat/MeleeComponent.cpp);
  [MeleeComponent.h:313](Source/Hawkeye/Combat/MeleeComponent.h)). Both `windup_sound` and `telegraph_sound` on BP_Thug are
  `MS_Thug_Telegraph` ([Tools/Editor/create_blueprints.py:712-723](Tools/Editor/create_blueprints.py)), a synthesized "short
  rising blip: 600 to 1200 Hz over 0.12 s" at gain 0.2 with world attenuation
  ([Tools/Editor/create_audio.py:481-486](Tools/Editor/create_audio.py), `:726`).
- Glyph gate: `GetStrikeTelegraph` uses `ClassifyParry`, which returns None for archers, incapacitated thugs, wind-ups
  under 0.3 s and unblockable swings, and for gunners only while telegraphing
  ([Source/Hawkeye/Combat/MeleeRules.cpp:283-302](Source/Hawkeye/Combat/MeleeRules.cpp);
  [Source/Hawkeye/Combat/CombatReadability.cpp:131-156](Source/Hawkeye/Combat/CombatReadability.cpp)). The gunner glyph is
  shown only within `GunnerTelegraphRange` 600 cm of Kate ([CombatReadability.cpp:144](Source/Hawkeye/Combat/CombatReadability.cpp);
  [Source/Hawkeye/UI/HawkeyeThugOverheadWidget.h:160](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.h)).
- Glyph look: "!" (or "!!" unblockable) ([HawkeyeThugOverheadWidget.cpp:83-87](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.cpp)),
  `TelegraphFontSize` 36, colour (1, 0.16, 0.03), unblockable (1, 0.85, 0.05)
  ([HawkeyeThugOverheadWidget.h:133](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.h), `:140`, `:148`); outline one step
  heavier than the alert glyph ([HawkeyeThugOverheadWidget.cpp:191-198](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.cpp)).
  Scale `1 + 0.3 * Progress + Pulse`, pulse 0.12 at 5 Hz times the accessibility flash scale
  ([CombatReadability.cpp:114-124](Source/Hawkeye/Combat/CombatReadability.cpp);
  [CombatReadability.h:127-128](Source/Hawkeye/Combat/CombatReadability.h)). The colour can be replaced by the HUD palette's
  `Danger` ([Source/Hawkeye/UI/HawkeyeHudWidget.cpp:1291](Source/Hawkeye/UI/HawkeyeHudWidget.cpp)).
- The calm alert glyph is the same character "!" (cream, 20 pt) ([HawkeyeThugOverheadWidget.h:99](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.h),
  `:197`; [HawkeyeThugOverheadWidget.cpp:88-93](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.cpp)), so the strike cue differs
  from "he has noticed you" only by size and colour.
- Parry cue: an 18 x 3 px cream bar under the glyph while `CanParryNow`
  ([HawkeyeThugOverheadWidget.cpp:114](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.cpp), `:309-316`; `.h:152`).
- Off-screen: when the glyph would be off screen or behind the lens, it is drawn on an ellipse 0.16 x 0.24 of the
  screen round Kate's chest on his side, at 1.2x ([HawkeyeThugOverheadWidget.cpp:244-256](Source/Hawkeye/UI/HawkeyeThugOverheadWidget.cpp);
  `.h:185`, `:189`; [CombatReadability.cpp:181-191](Source/Hawkeye/Combat/CombatReadability.cpp)).
- No other channel: a grep of `Source/Hawkeye` (tests excluded) finds no `ForceFeedback` call and no subscriber to
  `OnAttackWindup` (the only `OnAttackWindup.AddDynamic` is in `Tests/MeleeCombatTest.cpp:112`).
- Lead time per weapon (wind-up = time from cue to hit): fists 0.6 s, bat 0.6 s, shield bash 0.8 s, heavy bat 1.0 s
  ([ThugCharacter.cpp:99-146](Source/Hawkeye/World/ThugCharacter.cpp)); gunner 0.8 s raised pistol
  ([Source/Hawkeye/World/ThugTypes.h:250](Source/Hawkeye/World/ThugTypes.h)); archer draw 1.5 / 1.2 / 1.0 s
  ([Source/Hawkeye/Settings/DifficultySubsystem.cpp:23](Source/Hawkeye/Settings/DifficultySubsystem.cpp)). Difficulty scales
  only thug damage, not wind-up ([ThugAIController.cpp:2040-2045](Source/Hawkeye/World/ThugAIController.cpp)). A thug granted
  off screen gets at least 1.2 / 1.0 / 0.8 s ([DifficultySubsystem.cpp:36](Source/Hawkeye/Settings/DifficultySubsystem.cpp);
  [CombatTokenSubsystem.cpp:218-226](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp);
  [ThugAIController.cpp:1883](Source/Hawkeye/World/ThugAIController.cpp)), and impact booking can push any wind-up later by
  0.6 / 0.45 / 0.35 s steps ([Source/Hawkeye/Combat/CombatTokenRules.cpp:34-50](Source/Hawkeye/Combat/CombatTokenRules.cpp)).
- Tests: `Hawkeye.Melee.HitStopAndTelegraphGlyph` and `Hawkeye.Melee.OffScreenTelegraphCue` cover the rules
  ([Source/Hawkeye/Tests/CombatReadabilityTest.cpp:210](Source/Hawkeye/Tests/CombatReadabilityTest.cpp), `:249`), not how loud
  or large the cue reads.

### Inferences
- On screen in a crowd, the main cue is a 36 pt glyph that grows 30% over 0.6 s; the body cue is a red tint on a black
  ski mask region only, and the audio is a short, quiet sine blip shared with the gunner's pistol raise. Nothing about
  the cue intensifies near impact or claims the whole screen, which is what Insomniac's spider-sense does. This fits
  "not aggressive enough" (inference; no visual check was possible).
- The wind-up being only 0.6 s means the cue's whole life is short; any escalation has to fit in it.
- Change implied: tuning of glyph size, colour, body emissive and sound, plus an architectural addition of an escalating
  screen-level threat channel (vignette or edge flash, rumble, audio sting timed to impact).

### Gaps
- Whether `MS_Thug_Telegraph` exists on disk at the expected level, how loud it is against the mix, and whether the
  mask emissive reads on the current body meshes (Quaternius bodies via `import_bodies.py`) were not checked; only the
  build scripts were read.
- The HUD `Danger` palette colour actually in use was not read.

## 4. "Not even sure if the tokens work properly"

### Takeaway
The token code is coherent and tested at the rule level, and the hypothesised leaks do not exist: a staggered, knocked
down or dead holder gives his token back at once (and a test checks it). What the player sees is the budget doing its
job in a way that reads as broken: with two melee thugs on Normal only one may attack (group share 0.5), so the other
circles at 300 cm; a thug who just attacked goes to the back of the line; each finished swing sends him back out to the
ring for a 1.2 s cooldown; and gunners only ask when they start a burst, so a gunner with no token just stands aiming.
Classification: mostly TUNING (budget, share, gap, ring radius) with an ARCHITECTURAL part (non-holders have no
behaviour except walking to and idling on a ring; no visible "my turn" read to the player).

### Cited Findings
- Budgets: melee 1 / 2 / 3, ranged 1 / 1 / 2, gap 0.9 / 0.45 / 0.3 s, group share 0.5, melee separation 90 / 60 / 45 deg,
  impact interval 0.6 / 0.45 / 0.35 s, off-screen telegraph 1.2 / 1.0 / 0.8 s
  ([DifficultySubsystem.cpp:33-39](Source/Hawkeye/Settings/DifficultySubsystem.cpp)).
- Group budget: `Clamp(ceil(attackers * share), 1, base)` ([CombatTokenRules.cpp:15-19](Source/Hawkeye/Combat/CombatTokenRules.cpp)),
  attackers being everyone who asked on that budget within `RosterSeconds` 3 and is not dead
  ([CombatTokenSubsystem.cpp:60-72](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp);
  [CombatTokenRules.h:130](Source/Hawkeye/Combat/CombatTokenRules.h)). Test: "Two thugs share one: never both always swinging",
  "Three: two" ([Source/Hawkeye/Tests/CombatTokenTest.cpp:654-672](Source/Hawkeye/Tests/CombatTokenTest.cpp)).
- Grant: not holding, ready, `Held < Budget` and gap passed since the last release on that budget, and first in the
  ranked line (or first separated waiter if a melee token is out)
  ([CombatTokenSubsystem.cpp:183-216](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp); [CombatTokenRules.cpp:8-13](Source/Hawkeye/Combat/CombatTokenRules.cpp)).
  A not-ready request resets his wait (`Entry.WaitSinceSeconds = -1.0`, [CombatTokenSubsystem.cpp:173-176](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp)).
- Ranking: overdue (4 s) first; then anyone but the most recent grantee; then on screen (within 50 deg) first; then
  nearer in 50 cm steps; then longest wait ([CombatTokenRules.cpp:69-124](Source/Hawkeye/Combat/CombatTokenRules.cpp);
  [CombatTokenRules.h:115-121](Source/Hawkeye/Combat/CombatTokenRules.h)).
- Lease: a silent entry (no ask for 0.75 s) and a holder past 6 s are dropped
  ([CombatTokenSubsystem.cpp:283-317](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp); [CombatTokenRules.h:124](Source/Hawkeye/Combat/CombatTokenRules.h), `:133`).
- Who requests, when: melee every `HoldRing` and `Swing` step ([ThugMeleeTasks.cpp:44](Source/Hawkeye/World/ThugMeleeTasks.cpp), `:88`);
  gunner only in `StartBurst`, with `bReady = true`, and renews only while a burst is active
  ([ThugAIController.cpp:1160-1179](Source/Hawkeye/World/ThugAIController.cpp), `:1136-1143`); refused, the burst task just
  holds still facing her and tries again next tick ([Source/Hawkeye/World/ThugGunnerTasks.cpp:86-107](Source/Hawkeye/World/ThugGunnerTasks.cpp));
  archer in `StartArcherDraw` (dossier section 2, [ThugAIController.cpp:1550-1578](Source/Hawkeye/World/ThugAIController.cpp)).
  The partner never requests (dossier section 6, "Partner combat AI"). The boss uses the same tree and tokens, with
  `MeleeSwingsBeforeBackOff = 1000` and no fidget ([Source/Hawkeye/Boss/BossFightSubsystem.cpp:486-491](Source/Hawkeye/Boss/BossFightSubsystem.cpp) per the dossier).
- Release on stagger and death: the Stunned task's `StandDown` and the Engage task's `ExitState` both release
  ([ThugStateTreeNodes.cpp:34-42](Source/Hawkeye/World/ThugStateTreeNodes.cpp), `:151-159`); `OnUnPossess` releases
  ([ThugAIController.cpp:367](Source/Hawkeye/World/ThugAIController.cpp)). Tests: "A staggered holder gives it back within one
  think", "A killed holder gives it back within one think" ([CombatTokenTest.cpp:629](Source/Hawkeye/Tests/CombatTokenTest.cpp), `:640`).
- What a non-holder does: walks to his ring spot at 300 cm, faces her once stopped, fidgets every 1.0 to 2.2 s (shift 25
  deg or 0.35 chance of a 120 cm feint over 0.9 s) ([ThugAIController.cpp:1845-1870](Source/Hawkeye/World/ThugAIController.cpp);
  [ThugTypes.h:151-202](Source/Hawkeye/World/ThugTypes.h) per the dossier). Slots exclude holders and are spread at least
  70 deg (or 360/n) by an isotonic fit to current bearings, falling back to even spacing round her
  ([CombatTokenSubsystem.cpp:399-432](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp); [CombatTokenRules.cpp:126-210](Source/Hawkeye/Combat/CombatTokenRules.cpp)).
- Swing failure paths: if he has not started his swing 1.5 s after the grant he gives it back and the task fails
  ([ThugMeleeTasks.cpp:98-104](Source/Hawkeye/World/ThugMeleeTasks.cpp)); if not swinging and the token is lost, the task
  fails (:89-92).
- Debug views: `hawkeye.DebugTokens 1` draws, for each attacker on the frame he asks, a red 3 px line from his head to
  the target if he holds a token or a grey 1 px line if not, labelled "TOKEN", "waits #n" or "cooling", and logs grants
  and returns at Log ([CombatTokenSubsystem.cpp:12-15](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp), `:237-240`, `:470-491`).
  `hawkeye.DebugThugs 1` draws the active state path (e.g. `Thug > Attack > Melee > HoldRing`) in cyan 130 cm over each
  thug ([Source/Hawkeye/World/ThugTreeComponent.cpp:11-12](Source/Hawkeye/World/ThugTreeComponent.cpp), `:31-57`).
  `GetPressure` counts peaks and grants per target ([CombatTokenSubsystem.cpp:74-93](Source/Hawkeye/Combat/CombatTokenSubsystem.cpp)).
- Test coverage: pure rules (`Hawkeye.Tokens.PriorityOrder`, `BackOfQueue`, `RingSlots`, `BudgetScalesWithGroup`,
  `ImpactStagger`, `WaitersFidget`), a headless four-fists-thugs run round a still Kate (`Hawkeye.Tokens.FourMeleeTakeTurns`,
  "The ring is 300 cm out", "Two melee thugs share one token on Normal: never together") and the leak checks above
  ([CombatTokenTest.cpp:290-822](Source/Hawkeye/Tests/CombatTokenTest.cpp)); `Hawkeye.ThugTree.OneFightTaskAtATime`
  ([ThugTreeTest.cpp:253-305](Source/Hawkeye/Tests/ThugTreeTest.cpp)).

### Inferences
- Visible "failures" that are the design working: on Normal with two melee thugs one stands off at all times; after his
  swing the attacker turns and walks out to 300 cm and the other steps in; a thug she is pressing loses his turn on
  every hit and usually walks out (section 1); thugs behind her are granted only when nobody on screen is asking, so the
  ring behind her idles. To a player this reads as thugs politely waiting, wandering, or "not working" (inference).
- A gunner with no ranged token (ranged budget is 1 on Normal) stands in `Burst` holding still facing her with no
  telegraph, which reads as a thug standing there doing nothing.
- `hawkeye.DebugTokens` only draws a thug on frames when he asks, so a thug in `BackOff`, `Stunned` or between bursts
  vanishes from the view; it does not show cooldown time, the gap clock or the group budget size on screen (only in
  the log line).
- Nothing found that would make tokens leak or deadlock in the code read. The rules have no test with Kate attacking
  or moving.
- Change implied: tuning of group share, budget and gap for small groups, plus an architectural decision on what
  non-holders do (pressure, strafing, feints that read as threats) and a player-facing read of whose turn it is.

### Gaps
- Not run: what the token log says in a real fight. Turning on `hawkeye.DebugTokens 1` and `hawkeye.DebugThugs 1` in the
  playtest block and watching for "takes ... token (1 of 1 out: the difficulty's 2 for 2 attackers)" would confirm the
  group-budget reading.
- `FHawkeyeRingFidget` timings were taken from the dossier and the doc, not re-read in `ThugTypes.h`.

## 5. Wish: "when an opponent is hit once, they are almost stunned for a sec and cannot hit back right away"

### Takeaway
Today one light punch on a fists or bat thug gives a 0.5 s stagger (plus about 0.05 to 0.09 s of hit-stop), cancels his
swing if he was winding up, and takes his token. There is no post-stagger recovery: no cooldown is applied and the tree
re-enters normally, so a lone thug can start a fresh 0.6 s wind-up the moment the stagger ends, about 1.1 to 1.2 s after
her hit. The heavy and bosses are not staggered by a light punch at all. Classification: TUNING for the duration
(`StaggerSeconds` is one number), ARCHITECTURAL for "dazed": there is no daze state with its own clip, facing and
attack lockout separate from the 0.5 s stagger.

### Cited Findings
- Light punch 15 damage, `bStagger` ([HawkeyeCharacter.cpp:171-178](Source/Hawkeye/Player/HawkeyeCharacter.cpp)) over
  threshold 10 ([HealthComponent.h:58](Source/Hawkeye/Combat/HealthComponent.h)); stagger 0.5 s
  ([ThugCharacter.h:617](Source/Hawkeye/World/ThugCharacter.h)); swing cancelled ([ThugCharacter.cpp:927-931](Source/Hawkeye/World/ThugCharacter.cpp)).
- Token released on the stagger ([ThugStateTreeNodes.cpp:34-42](Source/Hawkeye/World/ThugStateTreeNodes.cpp), `:151-159`).
- No cooldown on a cancelled swing: cooldown is set only in `FinishSwing`
  ([ThugAIController.cpp:1944-1949](Source/Hawkeye/World/ThugAIController.cpp)), reached only when a swing ends normally
  ([ThugMeleeTasks.cpp:78-82](Source/Hawkeye/World/ThugMeleeTasks.cpp)).
- The heavy ignores the stagger ([ThugCharacter.cpp:878-883](Source/Hawkeye/World/ThugCharacter.cpp)); a boss's
  `StaggerThreshold` comes from its definition, default 40 ([Source/Hawkeye/Boss/BossTypes.h:121](Source/Hawkeye/Boss/BossTypes.h);
  [BossFightSubsystem.cpp:481](Source/Hawkeye/Boss/BossFightSubsystem.cpp)), above both her light (15) and chain finisher (25).
- Re-staggering: each punch resets `StaggerRemaining` to 0.5 ([ThugCharacter.cpp:924](Source/Hawkeye/World/ThugCharacter.cpp));
  her light swing is 0.1 s wind-up and 0.2 s recover ([HawkeyeCharacter.cpp:173-174](Source/Hawkeye/Player/HawkeyeCharacter.cpp)).
- Test: "for 1.5 s" parry stagger and the boss's 0.6 s cap are tested
  ([Source/Hawkeye/Tests/MeleeDepthTest.cpp:346](Source/Hawkeye/Tests/MeleeDepthTest.cpp), [BossSolveTest.cpp:320](Source/Hawkeye/Tests/BossSolveTest.cpp));
  a parry already gives the "dazed" length (`ParryStaggerSeconds` 1.5, [HawkeyeCharacter.h:1513](Source/Hawkeye/Player/HawkeyeCharacter.h)).

### Inferences
- Numerically a lone thug cannot land a blow until about 1.1 to 1.2 s after her hit, close to the "for a sec" wish, but
  what the player sees is a 0.5 s flinch followed at once by either a new wind-up or the walk out to the ring
  (section 1), so it does not read as dazed.
- With Kate chaining every 0.3 s he stays staggered, which is a stunlock rather than a daze with a readable recovery.
- Change implied: tuning of `StaggerSeconds` and a post-stagger attack lockout, plus an architectural daze state (clip,
  hold facing, no ring walk) distinct from the flinch.

### Gaps
- The reaction clips' own lengths versus the 0.5 s stagger were not compared; if a clip outlasts the stagger, the AI
  resumes while the body still plays the reaction (unverified).

# Building melee and ranged combat in UE5 with the engine's own features

Research date 2026-11-30. Epic's docs site now serves **UE 5.9** pages by default. Every dev.epicgames.com page fetched below was the 5.9 version, so "5.9 docs" means the current page and not a confirmed 5.8 behaviour. I could not confirm a 5.8-specific difference for any feature listed. Several Epic pages (Lyra abilities, the Physics Control component page, the Contextual Animation page, the ProjectileMovementComponent API page) returned an empty table of contents to the fetch tool. Those topics are marked as gaps rather than filled in from memory.

## Combat state and abilities: GAS vs a hand-written state machine

### Takeaway
GAS gives tag-gated activation, block and cancel rules, cost and cooldown effects, gameplay cues, and montage and event tasks. Its main value is multiplayer prediction, and community opinion leans against it for single-player games because of the complexity. It also has **no built-in input buffer**: a buffer has to be written either way. For Hawkeye (single player, no GAS today), a C++ combat component with an explicit state machine plus Gameplay Tags gets most of the benefit without the GAS setup cost.

### Cited Findings
- **What GAS covers.** tranek's GASDocumentation (community) targets UE 5.3. It says GAS has been "battle tested in AAA commercial games such as Paragon and Fortnite". It covers level-based abilities "with optional costs and cooldowns", replicated montages and client-side prediction. — [GASDocumentation README](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Ability tag rules.** Cancel Abilities with Tag cancels matching abilities when this one activates. Block Abilities with Tag blocks matching abilities while this one is active. Activation Owned Tags are granted to the owner while the ability is active and are not replicated. — [GASDocumentation 4.6.9](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Cooldowns.** A cooldown is a `Duration` GameplayEffect with no modifiers that grants a unique tag per ability; the ability checks for the tag. The cost GE "should be an `Instant` `GameplayEffect`". — [GASDocumentation 4.5.14–4.5.15](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Gameplay cues.** Cues are for non-gameplay effects such as sound and particles, and their tags must start with `GameplayCue.`. Cue calls are replicated by default. Local cues avoid RPCs and are suggested for projectile impacts and montage-triggered effects. — [GASDocumentation 4.8](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Ability tasks.** The engine ships tasks for root motion, montages, attributes, effects and input. `WaitGameplayEvent` listens for event payloads. The sample's custom `PlayMontageAndWaitForEvent` lets montage notifies send events back to the ability, which is the standard GAS melee hit pattern. — [GASDocumentation 4.7](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Input binding.** "The `ASC` allows you to directly bind input actions to it". Abilities bound to input auto-activate if their tag requirements are met, and Confirm and Cancel are special generic inputs. In the sections read (0–200k of about 330k characters), the doc says nothing about input buffering or ability queueing. — [GASDocumentation 4.6.2](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Single-player policy.** Single-player games should use the `Server Only` net execution policy. The replication-mode table lists `Full` as the mode for single player. — [GASDocumentation 4.1.1, 4.6.8](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Stated GAS weaknesses.** The doc lists "Cannot predict the removal of `GameplayEffects`" and "Lack of boilerplate templates, multiplayer examples, and documentation". It also says multiply and divide modifiers lead "to some unexpected results". — [GASDocumentation intro, 4.5.4.1](https://raw.githubusercontent.com/tranek/GASDocumentation/master/README.md)
- **Community case against GAS for single player.** A 2023 blog by Mason Stevenson (community) agrees with the "consensus" to avoid GAS for single-player games: "you simply aren't getting enough value out of the system to justify the complexity cost". It calls the code "an extremely convoluted codebase" with one ability's logic fragmented across abilities, effects, tags and calculation classes. It says GAS "does not really provide any way to track the state of an ability outside of its lifetime". — [Mason Stevenson blog](https://masonstevenson-dev.github.io/posts/2023-09-23-GAS)
- **Epic on Fortnite and montages.** In a 2025 forum thread, Epic staff (Euan_Carmichael) said Fortnite triggers montages mainly through GAS. He said this may be why a NotifyState bug for non-GAS montages hadn't come up internally. — [Forum: AnimNotifies not reliable](https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832)
- **Third-party melee frameworks.** A third-party melee framework, MotionCombatSystem (UE 5.6+, community), stores attacks as DataTable rows. Each row holds a montage, a range window, a selection weight and an *optional* GAS tag. In other words, it treats GAS as optional. — [MotionCombatSystem README](https://github.com/kevinnewkevin/MotionCombatSystem)

### Inferences
- Everything GAS gives a single-player melee game can be rebuilt in a small C++ `UCombatComponent`: an enum or StateTree state, an `FGameplayTagContainer` for "what am I doing", and block and cancel tag lists per attack data asset. Gameplay cues map to a plain "play FX for tag" table. That rebuild stays readable and testable, which matters for a portfolio aimed at Insomniac.
- GAS's montage task and gameplay-event pattern is worth copying as a design without adopting the plugin. The montage owns timing, and notifies fire typed events into the combat logic.
- Lyra uses GAS throughout. Its input-tag-to-ability mapping is the reference if GAS is ever adopted, but I could not read Epic's Lyra abilities page (see Gaps).
- StateTree for the player is plausible because the project already uses it for AI. However, no source found shows Epic recommending StateTree for player combat state.

### Gaps
- The Lyra abilities doc page (`lyra-sample-game-abilities-in-unreal-engine`) returned no content. Activation policies, `ULyraInputConfig` and the ability tag relationship mapping are unconfirmed from a primary source.
- The Atomic Heart GAS tech blog (single-player GAS at scale) returned HTTP 403, so its content was not read.
- No Epic talk or doc found that explicitly advises for or against GAS in single-player melee.

## Input buffering and cancel windows

### Takeaway
Enhanced Input has no built-in combo or input buffer. Every project writes its own timestamped buffer, consumed while a montage NotifyState marks a window open. AnimNotifyState callbacks have documented reliability problems when montages restart or are cancelled. Use Branching Point, and drive cancel windows from montage time or curves rather than trusting begin and end pairs.

### Cited Findings
- **Buffer plus notify windows (community).** A 2026 forum reply says Enhanced Input lacks multi-input combos. It proposes a buffer of timestamped presses on the player controller, with stale entries dropped and the buffer cleared on mismatch. Notify states on the montage open and close the window for the next chain step. Presses are accepted only while a window is open, and buffering lets presses during recovery frames register. — [Forum: Combo with multiple input](https://forums.unrealengine.com/t/combo-with-multiple-input/2776040)
- **Known NotifyState bugs.** Users reported three problems:
  - Re-triggering the same montage breaks NotifyState begin and end, even with Branching Point.
  - A non-ability montage cancelling a GAS ability montage can deliver callbacks to the wrong listener, because non-ability montages don't increment `PlayInstanceId`.
  - Same-frame notifies can be lost on cancel.

  Epic staff (Euan_Carmichael, July 2025) confirmed the state-notify detection is "overly simplistic". He said a JIRA was being filed and notifies would be revisited for UAF. As of December 2025 there was no fix posted, and a user reported the next montage's NotifyBegin firing before the cancelled one's NotifyEnd. — [Forum thread](https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832)
- **Montage tick types.** The 5.7 docs, as quoted in the same thread, describe two montage notify tick types:
  - Queued: a "less precise, asynchronous, but more performant ticking method".
  - Branching Point: "a more precise, synchronous, and higher-cost ticking method".

  A community member argued Branching Point still doesn't guarantee timing and suggested animation curves or time-based checks. — [Forum thread](https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832)

### Inferences
- Recommended shape: a ring buffer of `{InputActionTag, WorldTime}` with a time-to-live of about 150–250 ms (a tuning value, unsourced). Each frame the combat component reads the current montage position (`Montage_GetPosition`) and compares it against per-attack cancel and combo window times stored in the attack data asset. NotifyStates then become authoring aids and visualisation, not the source of truth. This sidesteps the restart and cancel bugs above.
- If NotifyStates are used, set them to Branching Point. Always close windows on montage end or interrupt, not only on NotifyEnd.
- Enhanced Input triggers (Pressed, Hold, Tap) decide *what* was pressed. The buffer decides *when* it is consumed. Keep the two separate.

### Gaps
- No Epic sample or doc on input buffering was found. GASP has no combat. The Lyra source was not read.

## Animation: montages, motion matching, Motion Warping, Contextual Anim, Choosers

### Takeaway
GASP's motion-matching AnimBP has a Default Slot where montages are injected. Montages remain the tool for authored attacks, and motion matching stays on locomotion. Motion Warping (Skew Warp, Scale) steers montage root motion to targets through notify windows. Contextual Animation handles paired takedowns on top of Motion Warping. Chooser tables pick clips by context and Epic calls them production-ready, although the docs still say Experimental.

### Cited Findings
- **GASP and montages.** GASP's AnimGraph Default Slot node is where traversal montages are injected. While a default-slot montage plays, Offset Root rotation and translation are suppressed and Aim Offset is disabled. A `JustTraversed` check blends back to locomotion. — [GASP docs (5.9)](https://dev.epicgames.com/documentation/en-us/unreal-engine/game-animation-sample-project-in-unreal-engine)
- **GASP's Chooser and pose-search setup.** `Update_MotionMatching` evaluates the Chooser `CHT_PoseSearchDatabases` to choose which Pose Search Databases are active from gameplay-state enums. Interrupt Mode forces a blend when core states change. The Read Me says motion matching can also select montages and entry frames for gameplay actions. — [GASP docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/game-animation-sample-project-in-unreal-engine)
- **GASP scope and limits.** GASP contains no combat or attacks. Its listed limits:
  - Offset Root Bone is experimental, has no collision checks, and "montage release can cause unwanted motion". A known issue says montage release plus motion warping can cause unwanted movement.
  - Gameplay systems are deliberately simple.

  — [GASP docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/game-animation-sample-project-in-unreal-engine)
- **Motion Warping setup.** Motion Warping needs three things: the plugin, root motion enabled on the animation, and a Motion Warping Component. Warp windows are Anim Notify States (Add Notify State > Motion Warping) on the montage. — [Motion Warping docs (5.9)](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)
- **Motion Warping modifiers.**
  - Skew Warp makes the character's location and rotation match the target by the end of the window.
  - Scale alters the animation's scale uniformly.

  — [Motion Warping docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)
- **Motion Warping settings.** Settings per window: Warp Target Name, Warp Point Anim Provider (None, Static or Bone), Warp Translation, Ignore ZAxis, Warp Rotation, Rotation Type (Default or Facing) and Warp Rotation Time Multiplier. The Blueprint API includes Add or Update Warp Target, Add or Update Warp Target from Transform, Remove Warp Target, and Add Root Motion Modifier Skew Warp (a warp window from code). The page states no limits or known issues. — [Motion Warping docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)
- **Contextual Animation (community guide, UE 5.3+, March 2024).**
  - Every participant needs a `ContextualAnimSceneActorComponent`, and only the initiator needs a `MotionWarpingComponent`.
  - A Roles asset names the participants. Each AnimSet holds one montage per role. Multiple AnimSets are evaluated in random order and the first that passes its selection criteria plays.
  - Built-in criteria are Cone, Distance and Trigger Area, and custom criteria can be written.
  - `EarlyOutContextualAnimScene` ends a scene early.
  - Prediction is not supported.

  — [vorixo devtricks](https://vorixo.github.io/devtricks/contextual-anim)
- **Chooser tables.** Chooser Tables select assets by gameplay variables. Epic's example is a hit-reaction chooser picking an animation by hit location. The 5.9 page labels Choosers Experimental. — [Dynamic Asset Selection docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/dynamic-asset-selection-in-unreal-engine)
- **Chooser production status.** Epic staff (DDeVoe, February 2026) said Choosers are production ready and used across multiple Epic projects. Known issues: text-based diffs are hard to review, and enum and GameplayTagContainer columns can't bind to functions. The multi-output fix lands in 5.8. — [Forum: Chooser production readiness](https://forums.unrealengine.com/t/how-close-is-the-chooser-plugin-to-production-readiness/2709573)

### Inferences
- Attacks belong in montages played through GASP's existing Default Slot, possibly on an upper-body slot for bow draw while moving. Motion matching is the wrong tool for authored attack timing and hit frames, because it picks poses by cost and does not guarantee a specific clip or frame.
- A Chooser fits two jobs: picking hit-reaction montages by direction and strength, and picking attack variants by distance and angle. MotionCombatSystem's distance and angle scorer shows the same idea.
- The GASP warning about montage release plus motion warping is directly relevant to strikes. Test blend-out from warped strikes back into motion matching early.

### Gaps
- Epic's own Contextual Animation doc page returned no content, so plugin status (Experimental or Beta) in 5.8 is unconfirmed.
- No source found on root motion sources (`FRootMotionSource`) for combat, or on distance matching applied to attacks.
- Motion Warping known problems beyond the GASP note: no Epic source found.

## Hit detection

### Takeaway
The accepted pattern is a socket-to-socket sweep from last frame's position to this frame's, run only inside a notify window. This avoids missing hits at low frame rates. MeleeTrace (MIT) packages exactly this.

### Cited Findings
- **MeleeTrace (community).** MeleeTrace sphere-traces between a skeletal-mesh socket's previous-frame location and current-frame location, on the character or an attached weapon. It is set up "directly in your animation assets". Licence MIT. — [MeleeTrace](https://github.com/rlewicki/MeleeTrace)
- **Physics bodies for hit location.** Epic's physics-driven animation page uses a trace (instant hit) or projectile logic to find which *bone* was hit before running a physics reaction. — [Physics Driven Animation docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-driven-animation-in-unreal-engine)
- **Notify timing is unreliable.** NotifyState begin and end are unreliable on montage restart or cancel. — [Forum thread](https://forums.unrealengine.com/t/animnotifies-not-reliable-in-certain-circumstances/2657832)

### Inferences
- Fast swings at 30 fps can move a fist or bow limb tens of centimetres per frame. Sweeping the previous-to-current segment, and sub-dividing it when the arc is curved, removes most frame-rate dependence. Keep a per-swing "already hit" actor set so one swing deals one hit per target.
- Trace against the physics asset bodies (a dedicated trace channel on the mesh) rather than the capsule when the bone matters for reactions.

### Gaps
- No Epic doc found specifically on melee trace sub-stepping.

## Hit reactions and physics

### Takeaway
Epic documents the classic partial-ragdoll hit reaction: simulate bodies below the hit bone and ramp the physics blend weight up then down. The Physics Control plugin is the newer spring and damper approach, but its doc page could not be read here.

### Cited Findings
- **Epic's partial-ragdoll recipe.** Find the hit bone, then call `Set All Bodies Below Simulate Physics`. Ramp `Set All Bodies Below Physics Blend Weight` quickly toward 1.0, then back to 0.0, and turn simulation off when it returns to 0. It is usually updated every tick. The example is PhysicalAnimation.umap in Content Examples. — [Physics Driven Animation docs (5.9)](https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-driven-animation-in-unreal-engine)

### Inferences
- Combine a short directional hit-reaction montage (chosen by Chooser) with a small physics blend on the spine for variety.

### Gaps
- The Physics Control component doc page returned no content. Its status, how it compares with the Physical Animation Component, and Epic guidance on hit reactions with it are unconfirmed.
- No source read on get-up from ragdoll in 5.x.

## Camera

### Takeaway
Camera shakes (Perlin, Wave, Sequence and Composite patterns, plus distance-attenuated shake sources) are stable and documented. The Gameplay Camera System is still labelled Experimental in the 5.9 docs. It does have a StateTree director, which would suit lock-on and aim modes.

### Cited Findings
- **Shake patterns.** Shakes derive from `CameraShakeBase`, and Single Instance restarts rather than layers.
  - Perlin Noise is for strong rumbles and can shake location, rotation and FOV.
  - Wave Oscillator is for gentle motion.
  - Sequence plays a camera animation sequence.
  - Composite layers child patterns.

  — [Camera Shakes docs (5.9)](https://dev.epicgames.com/documentation/en-us/unreal-engine/camera-shakes-in-unreal-engine)
- **Shake sources and timing.** Shake sources attenuate (Linear or Quadratic) between Inner and Outer radii. The Start Camera Shake node takes Shake, Scale and Play Space. A duration of 0 or less loops. — [Camera Shakes docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/camera-shakes-in-unreal-engine)
- **Gameplay Camera System.**
  - Labelled "Experimental" with a shipping caution.
  - A Camera Asset holds rigs (node networks), transitions and a Camera Director.
  - Directors: Single, Blueprint and StateTree.
  - Enter and exit transitions are set per rig.
  - It is consumed by Gameplay Camera Component or Actor and comes with a Camera Debugger.

  — [Gameplay Camera System overview (5.9)](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-camera-system-overview)
- **Hit-feedback shake example (community, 2026).** A Perlin shake of 0.15 s, pitch only, played with Start Camera Shake at Scale 0.5 in Camera Local space. — [uhiyama-lab](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/)

### Inferences
- For a solo project the safer path is a spring arm plus custom C++ camera modes in the PlayerCameraManager, with short Perlin shakes per hit tier. The Experimental Gameplay Cameras plugin brings migration risk.

### Gaps
- Lyra camera modes, spring arm limits and lock-on implementations: no source read.
- Whether GASP uses Gameplay Cameras is suggested only by a search snippet of a forum thread I did not open.

## Hit-stop

### Takeaway
The common UE approach is per-actor `CustomTimeDilation` on the attacker and victim for about 50–100 ms, not global time dilation. Its main pitfalls: the camera freezes if it is a component of the dilated actor, and the save-and-restore value can be overwritten by other code.

### Cited Findings
- **Worked example (community).**
  - Sets the target's Custom Time Dilation to 0.05 for 0.07 s and leaves Global at 1, restoring it with a timer.
  - The timer is not slowed by Custom Time Dilation but is affected by Global dilation and pause.
  - A flag prevents a second hitstop overwriting the saved multiplier.
  - Other writers of the multiplier can leave it inconsistent.

  — [uhiyama-lab](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/)
- **Camera freezes with the actor.** Setting CustomTimeDilation to 0 on the player also froze the camera component. The suggested alternative is to pause mesh animations and movement-component ticking instead. — [Forum, March 2025](https://forums.unrealengine.com/t/is-there-a-good-way-to-modify-customtimedilation-without-affecting-all-components-in-the-actor/2404009)
- **Knockback.** The uhiyama example uses Launch Character (600 horizontal, 150 up), noting it "also changes the movement state". — [uhiyama-lab](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/)

### Inferences
- Pausing the montage (play rate 0) on both meshes for N ms isolates the freeze from the camera and from movement. Because hit detection runs off montage time, the trace window also pauses consistently. Avoid exact 0 dilation and centralise hit-stop in one subsystem that owns restore.

### Gaps
- No Epic doc on hit-stop.

## Tuning and tooling

### Takeaway
Attack data fits data assets and DataTables. Rewind Debugger (via Animation Insights) records anim graphs and notifies for scrubbing. The Gameplay Debugger is C++-extensible. A custom on-screen debug overlay toggled by a cvar is the community norm for combat state.

### Cited Findings
- **Rewind Debugger.**
  - Records gameplay segments with tracks for AnimBPs, variables and notifies.
  - Needs the Animation Insights plugin.
  - Supports custom tracks, with Pose Search as the example.
  - Can auto-record on PIE.

  — [Rewind Debugger docs (5.9)](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-rewind-debugger-in-unreal-engine)
- **Gameplay Debugger.** It opens with the apostrophe key, has five reserved project category slots, and its custom code is compiled out of Shipping and Test. The 5.9 page describes extension via `UGameplayDebuggingComponent` and `AGameplayDebuggingHUDComponent`. — [Gameplay Debugger docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-gameplay-debugger-in-unreal-engine)
- **Debug overlay example.** MotionCombatSystem has a debug overlay toggled by the console command `mcs.DebugOverlay`. — [MotionCombatSystem](https://github.com/kevinnewkevin/MotionCombatSystem)

### Inferences
- The Gameplay Debugger page's extension classes look like the pre-4.13 legacy API. Current engine code uses `FGameplayDebuggerCategory` subclasses registered through the module. That is from my memory and not confirmed from a source, so verify against engine source before use.

### Gaps
- Visual Logger: no source read.

## Public projects worth reading

### Takeaway
No Epic sample demonstrates third-person melee in UE5. GASP covers locomotion and traversal only, Lyra is a shooter, and ActionRPG (UE4, GAS melee) was not readable. The useful public code is small community repos.

### Cited Findings
- **MeleeTrace.** Socket-sweep melee traces, licence MIT. — [MeleeTrace](https://github.com/rlewicki/MeleeTrace)
- **MotionCombatSystem.** UE 5.6+, data-driven attack chooser and targeting subsystem. It has no formal licence and is early stage (20 commits, setup guide "Coming soon"). — [MotionCombatSystem](https://github.com/kevinnewkevin/MotionCombatSystem)
- **GASDocumentation.** Community reference, UE 5.3. — [GASDocumentation](https://github.com/tranek/GASDocumentation)
- **Contextual Animation guide.** Community, March 2024. — [vorixo](https://vorixo.github.io/devtricks/contextual-anim)

### Gaps
- Epic's ActionRPG melee page (UE 4.26) returned 403.
- slash-cpp-ue5, spiros-zer/Showcase and Unreal-Melee-Combat-System appeared only in search results and were not read. Their claims are unverified.

## Projectiles and aim assist

### Takeaway
I could not read primary sources this session, so most of this is a gap.

### Cited Findings
- **Lyra aim-assist modifiers.** Lyra implements gamepad sensitivity, dead zones and aim assist as Enhanced Input modifiers that read per-player settings. Its worked example is `ULyraInputModifierGamepadSensitivity`, and aim-assist mechanics are not described. — [Lyra Input Settings docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-input-settings-in-unreal-engine)

### Inferences
- For arrows, ProjectileMovementComponent with sweep collision plus sub-stepping is the usual choice. That is unsourced here, so confirm the property names (`bForceSubStepping`, `MaxSimulationTimeStep`) in engine headers.

### Gaps
- The ProjectileMovementComponent API page returned no content.
- Lyra's aim-assist class internals and hitscan hybrids: no source read.

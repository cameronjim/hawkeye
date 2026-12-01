# Ranged combat and bow feel in third-person games

Researched 2026-11-30. Every page cited below was opened and read, apart from the few noted as "search result only". Each finding is labelled:
- **[SRC]**: what the source says (quote or close paraphrase).
- **[COMMUNITY]**: a fan wiki, forum, or community measurement. Not a developer statement.
- **[INFERENCE]**: my own reasoning. It is not in any source.

Overall caveat: developers rarely publish aim assist numbers. Most of the primary material is GDC talk listings (abstracts only, since videos and slides sit behind the GDC Vault), PlayStation Blog posts, and accessibility option lists. Hard numbers come almost entirely from patch notes, community data mining, and engine or community sample code. The numbers needed for Hawkeye are mostly marked "no source found" and will have to be tuned in-engine.

---

## 1. Aim assist: components, implementation, tuning, gamepad vs mouse, numbers

### Takeaway
The standard toolkit is consistent across Insomniac, Bungie, Halo, Respawn and Naughty Dog. It has five parts:
- **Friction or slowdown:** look sensitivity drops near a target.
- **Magnetism or adhesion:** look input is nudged so the reticle tracks a moving target.
- **Centering or snap:** on aim, or with a stick tilt toward a target.
- **Bullet magnetism:** shot direction bends toward a target inside a cone. Usually applied on every input device, while friction and magnetism are controller only.
- **Shaping of the raw stick:** dead zones and acceleration.

Developers deliberately hide how much they help. The only public strength numbers are coarse ones from Apex patch notes and data mining.

### Cited Findings
- **[SRC]** Insomniac's GDC 2013 talk "Techniques for Building Aim Assist in Console Shooters", by Nick Weihs, covers the aiming controls of Resistance 3:
  - "basic camera movement", including camera acceleration and deadzoning;
  - aim assist systems "such as magnetism, centering, and friction";
  - how those systems interacted with the mission structure.

  — [GDC Vault listing](https://gdcvault.com/play/1017942/Techniques-for-Building-Aim-Assist). Only the abstract is public. The talk's numbers were not available to me.
- **[SRC]** Jibb Smart's Game Developer blog post (Sept 16, 2019) summarises the techniques:
  - a **cross-shaped dead zone**, where near-horizontal input is treated as exactly horizontal and near-vertical input as exactly vertical;
  - **vertical input slowed**, and diagonal turn speed slowed further;
  - **magnetism**, which he defines as nudging the input toward "the ideal input for tracking the target's movement" as the aim nears a target. He credits the term to Nick Weihs.

  He notes the trade-offs. The dead zone swallows small deliberate inputs, and magnetism can misread intent, for example by slowing the cursor over a target the player wants to pass. — [Game Developer, "Why Not Just Use Thumbsticks?"](https://gamedeveloper.com/design/why-not-just-use-thumbsticks-)
- **[SRC]** The same article quotes Bungie's Jaime Griesemer on Halo: the code assumes that slowing down near an enemy means the player is aiming at it, and the team "tried to conceal how much help we're giving the player". It quotes Stuart Moulder saying it "buffers your movements". — [Game Developer](https://gamedeveloper.com/design/why-not-just-use-thumbsticks-)
- **[COMMUNITY]** Halopedia's taxonomy for Halo:
  - **Auto-aim, or "bullet magnetism":** slightly adjusts shot direction toward an enemy that is not exactly under the reticle. The reticle turns red inside the "red reticle range".
  - **Magnetism, sometimes called "friction":** controller only. It "lowers the player's turning speed while an enemy is within a certain radius of the reticle" and makes the reticle follow a moving enemy slightly.
  - **Snap-to-target:** in Spartan Assault and Spartan Strike, aim snaps when the stick tilts toward an enemy within a tolerance.

  The page gives no numbers. — [Halopedia, Aim assist](https://www.halopedia.org/Aim_assist)
- **[COMMUNITY]** For Destiny, the community wiki and press split aim assist into:
  - bullet magnetism, which corrects the path of shots and applies on every platform;
  - reticle magnetism and reticle friction, which are controller only.

  The hidden "Aim Assistance" weapon stat widens the bullet magnetism cone. Ex-Bungie developer Jon Weisnewski is quoted on a podcast: "If your range is higher, your aim assist is going to be better." — search results summarising the [Destiny 2 wiki](https://d2.destinygamewiki.com/wiki/Aim_Assistance) and [IBTimes](https://ibtimes.com/destiny-2-guide-hidden-aim-assist-stat-explained-3331774). **Search result only; I did not open these pages, so treat the claims as unverified.** No official Bungie document was found.
- **[SRC] Numbers, Apex Legends:** Respawn's Season 22 patch (Aug 6, 2024):
  - reduced aim assist strength by **25%** for controller players in PC lobbies;
  - reduced it by **22%** for console players matched into PC lobbies in performance mode, and by **18%** outside performance mode;
  - left console-only lobbies unchanged.

  Respawn said aim assist "has been far too strong" and "will never be removed as it's a critical accessibility feature". — [PCGamesN](https://www.pcgamesn.com/apex-legends/aim-assist-nerf-season-22)
- **[COMMUNITY] Numbers, Apex game files:** console aim assist is reported as **0.6**, and controller on PC as **0.4**. These are a "sticky reticle" strength scalar. — search result summarising press coverage of the Season 11 accidental change. **Not opened; data-mined, not official.**
- **[SRC] Accessibility-grade lock-on (The Last of Us Part II):**
  - "Lock-On Aim": Off, On, or Auto-Target. Auto-Target locks onto the next enemy "even if they're offscreen".
  - "Lock-On Strength": a 1–10 slider that adjusts "the pull strength".
  - Lock-on targets the centre of the body by default, and the right stick moves it to the head or legs.
  - "Arc-Throw Lock-on" with its own 1–10 strength slider, for thrown objects.

  — [PlayStation Blog, Matthew Gallant (Lead Systems Designer, Naughty Dog), June 9, 2020](https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed)
- **[SRC]** Horizon Forbidden West has an "Aim Assist" toggle and optional gyro aiming for "micro-adjustments". Players can also lengthen Concentration and adjust how much the weapon wheel slows time. — [Gematsu, relaying the PlayStation Blog post by Brian Roberts, Feb 10, 2022](https://gematsu.com/2022/02/horizon-forbidden-west-accessibility-features-detailed)
- **[SRC] Target selection as a utility score:** War Robots (Pixonic, mobile) scores every visible target with `Utility = Π (criterion_U × factor)`. The criteria are distance, HP, distance from the crosshair, whether the target is behind cover, and shots already fired at it. Each U runs from 0 to 1, with designer-set weights.

  The original system was simpler. It split the screen into five vertical zones and picked targets only in the centre (green) zone, preferring the closest. A lock persisted through the green and yellow zones and broke in the red zones. A "sticky" mode keeps the crosshair on the current target during sustained fire.

  — [Game Developer, Kirill Sharikov, Dec 10, 2024](https://gamedeveloper.com/design/how-to-create-a-fair-auto-aiming-system-in-a-robot-shooter-)
- **[SRC] Lyra (Epic):** Epic's documentation says only that Enhanced Input "Input Modifiers" are "how Lyra applies settings such as gamepad sensitivity, dead zones, and even aim assist". The documented example is `ULyraInputModifierGamepadSensitivity`, which maps a user setting through `ULyraAimSensitivityData`. The page names no aim assist classes and gives no parameters. — [Epic, Lyra Input Settings](https://dev.epicgames.com/documentation/unreal-engine/lyra-input-settings-in-unreal-engine)
- **[COMMUNITY]** Battlefield 6's team reportedly called its approach "aim assist 2.0": less "sticky", and a consistent slowdown instead of a ramped one. The developer named is Matthew Nickerson. — [OpenCritic news](https://opencritic.com/news/21222/battlefield-6-devs-seek-to-emphasize-player-skill-by-tweaking-that-old-fps-bugbear-aim-assist). The page excerpt I could open did not contain the direct quotes. The "consistent vs ramped" detail comes from the search snippet only.

### Inferences
- **[INFERENCE]** For Hawkeye, implement aim assist as an Enhanced Input modifier on the look action, following Epic's documented Lyra pattern. The modifier has three stages:
  1. A cross-shaped or radial dead zone and response curve.
  2. Friction: scale look rate by `lerp(1, frictionMin, falloff(angleToTarget / frictionOuterAngle))`.
  3. Magnetism: add a term proportional to the target's angular velocity relative to the camera, scaled by the same falloff, and only while the player is giving look or move input. Halo and Smart both describe it as helping the player's own intent, not replacing it.

  Bullet magnetism goes in the fire path, not the input path, so it can stay on for mouse users, as Destiny and Halo reportedly do.
- **[INFERENCE]** The TLOU2 1–10 strength slider and the Apex 0.6/0.4 and −25% figures suggest exposing a single "assist strength" scalar that multiplies every component. That makes difficulty and accessibility presets cheap to build.
- **[INFERENCE]** For a bow mixed into melee, the War Robots utility scoring maps naturally onto Hawkeye's target selection. Use weights for angle to the crosshair, distance, threat or AI state, line of sight, and whether the enemy is currently Kate's melee target.

### Gaps
- No developer-published values were found for friction or magnetism cone angles, slowdown percentages, or ramp curves, for any of the named games. Weihs's talk likely contains them, but it sits behind the Vault.
- Lyra's actual aim assist class names and default values are in the Lyra C++ source, which needs an Epic account. **No public source found.**
- Gears of War, Ghost of Tsushima and Insomniac's Spider-Man aim assist internals: **no source found.**
- "Rotational adhesion" as a named term: **no source found** in a developer document. It appears only in community material.

---

## 2. Third-person aiming camera: offsets, FOV on aim, transitions, parallax correction, cover clipping

### Takeaway
The near-universal fix for crosshair-to-muzzle parallax is a two-step trace:
1. Trace from the camera along the crosshair to find the aim point.
2. Fire or trace from the muzzle or hand toward that point.

It fails when geometry sits between the muzzle and the aim point but not on the camera's line. Camera offsets in shipped games are rarely published. The engine samples (Lyra, Cinemachine) expose offsets as curves and parameters, not recommended values.

### Cited Findings
- **[COMMUNITY]** Unreal forum consensus: "trace from camera like usual, then trace from the muzzle socket to the hit location from first trace". A muzzle-only trace does not line up with the crosshair, and fails when the character is in cover behind a wall. A camera trace can also hit the player's own capsule unless the owner is ignored. — [UE forums, "Third Person Shooter – Aiming at Crosshair"](https://forums.unrealengine.com/t/third-person-shooter-aiming-at-crosshair/129180) (search result only).
- **[COMMUNITY]** A UE5 implementation for projectiles, from tinygame.dev (2023), works in three steps:
  1. Sphere-trace with a **20 uu radius** from the camera along the control rotation, out to **5000 uu (50 m)**, against world static, world dynamic and pawn. Ignore the owning pawn.
  2. Use the impact point if there is one, otherwise the end of the trace.
  3. Spawn the projectile at the hand or muzzle socket, rotated toward that point.

  The author notes the projectile can hit an obstacle near the character that the camera trace missed, and spawning from the camera would be perfectly accurate but looks wrong. — [DEV Community, "Better third person projectiles"](https://dev.to/tinygamedev/better-third-person-projectiles-3b20)
- **[SRC]** Unity Cinemachine's Third Person Follow rig:
  - Shoulder Offset (example values **X 0.7, Y 0.3, Z −0.5**), Vertical Arm Length (0.5), Camera Distance (2), and Camera Side (left or right, blendable).
  - Collision resolution that "bends and stretches to keep the camera outside the obstacle but always with the target in view", with separate damping into and out of collision.
  - A companion `CinemachineThirdPersonAim` extension that "re-adjusts the camera orientation to maintain a fixed point at the center of the screen" despite noise.

  The page states no defaults; these are example values. — [Unity docs](https://docs.unity3d.com/Packages/com.unity.cinemachine@3.1/manual/CinemachineThirdPersonFollow.html)
- **[COMMUNITY]** Lyra's `LyraCameraMode_ThirdPerson` uses a `ThirdPersonOffsetCurve`. Its X axis is **camera pitch in degrees** (45 = looking up, −90 = straight down). Y is a left/right offset in cm and Z an up/down offset. So the shoulder offset varies with pitch. — [UE forums](https://forums.unrealengine.com/t/what-does-the-x-axis-mean-in-the-thirdpersonoffsetcurve-in-the-lyra-project/1271726)
- **[COMMUNITY]** A forum suggestion for Lyra ADS: create a child camera mode with a slightly smaller FOV for a mild zoom, and let Lyra's camera mode stack blend between modes. — [UE forums, Lyra first person thread](https://forums.unrealengine.com/t/how-to-make-lyra-starter-game-first-person/526210/11) (search result only).
- **[SRC]** God of War (2018) uses a "further pulled-back camera" for a wider view of the fight and "significantly reduced camera shake". Christian Wohlwend (Naughty Dog) says the lost impact is made up by audio and animation. — [PlayStation Blog, Oct 4, 2022](https://blog.playstation.com/?p=370399). Note: other contributors to the same article describe the camera as very close to Kratos, so the article contradicts itself here.
- **[SRC]** Ragnarök: the team moved Atreus's quiver from his back to his waist "so players can see where they're aiming". The over-the-shoulder framing had to keep the aim line clear of the character model. — [PlayStation, "The Evolution of God of War's Atreus"](https://www.playstation.com/en-us/editorial/god-of-war-ragnarok-evolution-of-atreus/)
- **[SRC]** GDC 2019, Mihir Sheth (Santa Monica Studio), "Evolving Combat in 'God of War' for a New Perspective", covers adapting combat to the close camera. — [GDC Vault listing](https://gdcvault.com/play/1026423/Evolving-Combat-in-God-of) (search result; abstract only).

### Inferences
- **[INFERENCE]** Recommended Hawkeye scheme:
  - Camera trace from the camera along the crosshair, ignoring Kate.
  - Then a short "clearance" trace from the bow hand to the aim point.
  - If the clearance trace hits something within about 1–1.5 m of the hand that the camera ray did not, either let the arrow hit it (honest), or raise or shift the spawn point. Do not fire through it. The sources only flag the failure; this handling is my own.
  - Ignore the owner's capsule and mesh on both traces.
- **[INFERENCE]** Use a pitch-keyed offset curve, as Lyra does, so that aiming down from a rooftop (common in Hawkeye) moves the camera up and out and keeps Kate out of the sightline.
- **[INFERENCE]** Swap shoulders when a wall is on the camera side. Cinemachine exposes "Camera Side" as a blendable value for exactly this.

### Gaps
- Published FOV values on aim and aim-in transition times for Horizon, Tomb Raider, TLOU2, Gears and GoW: **no source found**.
- How Gears of War keeps shots from hitting the cover the character hides behind (a commonly cited design point): **no source found**.

---

## 3. Bow feel: draw, charge, quick-fire, release, arrow speed and arc, slow motion, animation and haptics

### Takeaway
Developer sources agree on the feel layer:
- trigger tension that rises with draw, and a "pop" at full draw (Horizon Forbidden West);
- arrow sound and trail doing much of the work (Horizon Zero Dawn);
- optional time slowdown while aiming (Horizon's Concentration, and TLOU2's accessibility slow-mo);
- accessibility alternatives to hold-to-draw (TLOU2's "Taps" mode).

No developer source gives draw times, arrow speeds or gravity values.

### Cited Findings
- **[SRC]** Horizon Forbidden West, lead systems designer David McMullen: "the increased adaptive trigger tension as you pull!" and "the pop of the adaptive trigger as you reach maximum draw with a bow". He also says "We even use the absence of adaptive tension to help communicate when you're out of ammo." — [PlayStation Blog, Bo de Vries, Oct 25, 2021](https://blog.playstation.com/?p=355446)
- **[SRC]** HFW's weapons are "designed to feel unique and play a specific role in combat" (game director Mathijs de Jonge). — [GamingBolt, Aug 20, 2020](https://gamingbolt.com/horizon-forbidden-west-weapons-feel-more-unique-satisfying-to-use-with-ps5-dualsense)
- **[COMMUNITY/press]** Reviewers say each HFW bow has its own trigger feel; the short-draw warrior bow feels very different from the high-tension Precision bow. — search result summarising press reviews. **Not opened.**
- **[SRC] Accessibility:**
  - HFW lets players extend Concentration ("temporarily slows down time when you aim your bow"), turn on Auto Concentration in tricky fights, adjust the weapon wheel slowdown, and disable adaptive triggers. — [Gematsu, Feb 10, 2022](https://gematsu.com/2022/02/horizon-forbidden-west-accessibility-features-detailed)
  - TLOU2 offers "Slow Motion: Off / While Aiming / Toggle" and "Bow Firing: Hold / Taps". In Taps mode the arrow is drawn automatically and a second tap fires it. — [PlayStation Blog, Gallant, June 9, 2020](https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed)
- **[COMMUNITY]** Horizon Zero Dawn Concentration:
  - It slows time while the bow is drawn and is activated with R3 while aiming. — [game8 search snippet; not opened]
  - Concentration+ adds **6 s**, for a **12 s maximum**, which implies a 6 s base. It costs 3 skill points and lengthens the recovery time. — [Fextralife wiki, Concentration+ page](https://horizonzerodawn.wiki.fextralife.com/Concentration)
  - The time-scale factor and the recharge time are **not given** on the page.
- **[COMMUNITY]** Hunter Reflexes in HZD: slow-motion aiming while jumping or sliding. — search snippet only, not opened.
- **[SRC via press, secondhand]** Guerrilla on why HZD's bow feels good: "the right feel at the right time", with sound design doing much of the work and emphasis on the trail an arrow leaves. Kotaku notes that Horizon's bow control scheme (L2 aim, R2 draw) borrowed from the Tomb Raider reboot. — search result summaries of [PlayStation Lifestyle](https://www.playstationlifestyle.net/?p=689989) and [Kotaku](https://kotaku.com/horizon-zero-dawns-little-details-are-polished-and-wel-1793056896). **Not opened; treat as unverified.**
- **[SRC] Ratchet & Clank: Rift Apart, the closest Insomniac analogue for charge and release:**
  - A partial trigger press fires a single-barrel blast and a full press fires both barrels. Trigger resistance tells the player which attack is coming.
  - Haptics let players "sense when a weapon finishes charging". Game director Mike Daly: "Adaptive Triggers open the door to trigger pulls that not only feel different but behave differently."

  — [PlayStation, "How PS5 helped make Ratchet & Clank: Rift Apart possible"](https://www.playstation.com/en-au/editorial/how-ps5-helped-make-ratchet-and-clank-rift-apart-possible/)
- **[SRC]** God of War Ragnarök:
  - Atreus's bow was designed for both ranged and melee use, "the same flow Kratos gets from his weapons".
  - Playable Atreus's attacks are "less committed" than Kratos's, so he can evade out of them more easily.
  - Sound design wanted "a sense of 'movement' in the sound of the arrows as they travel, land and implode".
  - Hex arrows chain at certain distances and grow when a second arrow hits the same spot.

  — [PlayStation, Evolution of Atreus](https://www.playstation.com/en-us/editorial/god-of-war-ragnarok-evolution-of-atreus/)
- **[SRC]** Tomb Raider (2013): Noah Hughes said the bow as "signature piece of gear was a major shift in combat". — search result summary only; no draw or speed mechanics found.

### Inferences
- **[INFERENCE]** Draw model for Kate:
  - `charge = clamp(heldTime / drawTime, 0, 1)` passed through an ease-out curve.
  - Arrow speed and damage lerp from a "snap shot" floor (about 40–60% of max) up to the full value at charge 1.
  - Allow a tap-fire. TLOU2 supports tap input for accessibility, and Rift Apart shows a partial press can be a distinct, deliberate attack.
  - At full draw, fire a one-shot "pop" event: an adaptive trigger effect where supported, plus a short haptic tick, an audio click and a reticle tighten. This mirrors HFW.
  - All of these numbers are placeholders; **no source gives draw times**.
- **[INFERENCE]** For a melee-heavy game, use a hybrid arrow:
  - Simulate a real projectile with low gravity (or a gravity scale under 1) and high speed, so it is visible and leaves a trail. HZD emphasises the trail.
  - Snap the hit result with the camera-ray scheme from §2.
  - Apply bullet-magnetism-style bending (§1) within a small cone at release.
- **[INFERENCE]** Implement slow-mo while aiming in mid-air (Concentration / Hunter Reflexes) with `UGameplayStatics::SetGlobalTimeDilation` plus a custom time dilation of 1 on the player for camera and input. It should be gauge-limited, as in HZD. Expose duration and strength as accessibility settings, as HFW and TLOU2 do.

### Gaps
- Draw times, charge-to-damage curves, arrow muzzle speeds and gravity values for Horizon, Tomb Raider, TLOU2, Ghost of Tsushima and GoW: **no source found**, developer or community.
- Concentration's time-scale factor: **no source found**.
- Ghost of Tsushima bow design (half bow, long bow, draw, headshots): **no source found** in a developer interview.
- Kate-specific draw and release animation layering (upper-body slot, additive recoil): **no source found** from these studios.

---

## 4. Impact feedback for ranged hits

### Takeaway
Developer statements stress four things:
- heavy impact audio;
- exaggerated enemy reactions;
- hit stop, which God of War uses in melee;
- controller vibration cues for "aiming at an enemy" and "landing a shot".

God of War deliberately reduces camera shake and lets audio and animation carry the impact. No source covers ranged-specific numbers such as hit-stop length or flinch thresholds.

### Cited Findings
- **[SRC]** Christian Wohlwend (Principal Game Designer, Naughty Dog), describing God of War: large, heavy impact sounds, big swing arcs and follow-through, exaggerated enemy reactions, and "hit stop", which holds Kratos and the target in the hit pose for a short moment. He says camera shake was significantly reduced and the lost impact was made up with audio and animation. — [PlayStation Blog, Oct 4, 2022](https://blog.playstation.com/?p=370399)
- **[SRC]** TLOU2 "Combat Vibration Cues" include cues for "Aiming at an enemy" and "Landing a shot on an enemy", and "Combat Audio Cues" include "Aiming at an enemy". — [PlayStation Blog, Gallant](https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed)
- **[COMMUNITY]** Halo turns the reticle red when auto-aim is fully engaged, giving target-acquired feedback before the shot. — [Halopedia](https://www.halopedia.org/Aim_assist)
- **[SRC]** HFW Valor is charged "through skillful actions such as hitting weak spots", so precision hits feed a meter as well as damage. — [PlayStation Blog, Oct 25, 2021](https://blog.playstation.com/?p=355446)
- **[SRC]** Ragnarök's arrow sounds are designed around travel, landing and "implode", and Hex arrows leave area-of-effect zones on surfaces. — [PlayStation, Evolution of Atreus](https://www.playstation.com/en-us/editorial/god-of-war-ragnarok-evolution-of-atreus/)

### Inferences
- **[INFERENCE]** Arrow hit pipeline for Hawkeye:
  1. A hit marker and sound right away. Use a different sound and marker for a headshot or weak spot.
  2. An enemy hit reaction picked by hit zone and arrow charge. A low charge gives an additive flinch only; a full charge gives a stagger montage.
  3. A very short hit stop on the victim only, roughly 2–4 frames, and only for a full-draw headshot or a stagger.
  4. A haptic pulse scaled by charge.
  5. An arrow mesh attached to the bone it hit (sticking arrows), capped per enemy.

  Most camera shake should be avoided, as in God of War. None of these numbers are sourced.

### Gaps
- Arrow-specific hit stop, flinch and stagger thresholds, sticking-arrow limits and headshot multipliers for any named game: **no source found**.
- How Horizon or Tomb Raider handle arrows sticking in bodies (persistence, caps): **no source found**.

---

## 5. Mixing melee and ranged

### Takeaway
Guerrilla and Santa Monica both state the goal as letting the player "go back and forth" between melee and ranged attacks:
- Horizon Forbidden West uses melee to charge the spear, places that energy on an enemy, then detonates it with an arrow.
- God of War gives Kratos weapons that work for both melee and ranged attacks, and puts Atreus's arrows on a dedicated button so support fire never interrupts Kratos's combo.
- Spider-Man borrows Ratchet & Clank's gadget wheel and lets gadgets combine with melee.

### Cited Findings
- **[SRC]** HFW lead combat designer Dennis Zopfi: the team wanted to "have the player go back and forth between melee and range, where she could use her precise bow skills". The Resonator Blast works like this: "you charge up the spear with melee hits and when fully powered up, the energy can be placed on enemies… followed up with a projectile – resulting in a big damaging explosion!" — [PlayStation Blog, Oct 25, 2021](https://blog.playstation.com/?p=355446)
- **[SRC]** Ragnarök combat design lead Mihir: "If you think of Kratos, his weapons are functional for both melee and ranged combat." Atreus was built the same way, with the bow used for both ranged and melee. "Anything we do in playable mode has to work as a companion, because he has the same skill tree in both." — [PlayStation, Evolution of Atreus](https://www.playstation.com/en-us/editorial/god-of-war-ragnarok-evolution-of-atreus/)
- **[SRC via press]** GoW 2018:
  - Design director Derek Daniels said the team called Atreus's command the "son button" from the start. — [Gamereactor](https://www.gamereactor.eu/?p=46796), search result only.
  - The Atreus problem was solved with a dedicated button that works with any play style. — [TweakTown](https://www.tweaktown.com/news/61383/new-god-war-trailer-shows-atreus-brought-life/news/index.html), search result only.
- **[SRC]** In the PlayStation Blog roundup:
  - Capcom's Morimasa Sato praises how the Leviathan Axe lets players "take out enemies who are far away and execute strong attacks in close quarters".
  - Guerrilla's David McMullen says companion Atreus was "fully autonomous and never passive" (crowd control, distraction, air juggles).

  — [PlayStation Blog, Oct 4, 2022](https://blog.playstation.com/?p=370399)
- **[SRC]** TLOU2 has a "Melee While Aiming" option that lets Square melee while aiming. It is an explicit control for switching between ranged and melee. — [PlayStation Blog, Gallant](https://blog.playstation.com/2020/06/09/the-last-of-us-part-ii-accessibility-features-detailed)
- **[SRC]** Spider-Man: Ryan Smith says Insomniac "leverage[d] the experience we had building [Ratchet and Clank] weapons and awesome gadgets", and wanted "different ways gadgets combined together". — [Game Developer, Oct 8, 2018](https://gamedeveloper.com/design/making-insomniac-s-i-spider-man-i-do-what-a-spider-can)
- **[SRC]** Bryan Intihar on Spider-Man's gadgets: "We want to give players a pretty big arsenal to take enemies down how they want to". A Web Bomb-frozen enemy can be swung around or punched in place. — [Game Informer, Apr 9, 2018](https://gameinformer.com/b/features/archive/2018/04/09/the-gadgets-suits-and-sidequests-of-spider-man.aspx)
- **[COMMUNITY]** Spider-Man combat uses three buttons (dodge, strike, web), with gadgets on a radial menu. — Wikipedia search snippet, not opened.

### Inferences
- **[INFERENCE]** For Kate, put a no-aim quick shot on its own face button (God of War's "son button" pattern). It auto-targets with the §1 utility scoring and can cancel out of any melee recovery window. Keep the full aimed shot on hold-aim plus the draw trigger.
- **[INFERENCE]** Build combos that set up a shot: a melee string tags an enemy, and an arrow pays it off, as with HFW's Resonator Blast. This gives the bow a reason to be used mid-melee, not instead of it.
- **[INFERENCE]** Make Kate's ranged attacks "less committed" (cancellable into a dodge), as Ragnarök did for Atreus, so a shot taken mid-melee does not leave her exposed.

### Gaps
- How Spider-Man's web shooter (R1) is buffered or cancelled within a melee combo, and its timing windows: **no source found**.
- The contents of the GoW 2018 GDC talks (Sheth; Jason McDonald, "Taking an Axe to 'God of War' Gameplay") on axe-throw aiming and recall timing: abstracts only, **details not found**.
- Sunset Overdrive and Ratchet & Clank auto-aim internals: **no source found**.

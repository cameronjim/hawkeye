# Impact feel in melee action games: hit-stop, reactions, stagger, camera, audio/VFX timing, exaggeration

Researched 2026-11-30. Labelling convention used in every "Cited Findings" list:

- **[SOURCE]**: what the linked page itself says (quote or close paraphrase). Developer statements are marked with the speaker's name and studio.
- **[COMMUNITY]**: a fan, blog or tutorial measurement or recipe, not a studio statement.
- My own reasoning lives only in the "Inferences" sections. Anything I saw only in a search-engine snippet and could not open is listed under "Gaps" as unverified, never as a finding.

Pages opened and read for these notes: PlayStation Blog God of War developer roundup; sonichurricane "Impact Freeze"; Nintendo Wire summary of Sakurai's hit stop videos; YouTube page for Sakurai's video (title only loaded); game.watch.impress.co.jp write-up of Insomniac's GDC 2019 Spider-Man animation talk; Epic "Physics Driven Animation" and "Camera Shakes" docs (UE 5.9 pages); Activision Sekiro mechanics page; Game Developer write-up of Naughty Dog's TLOU2 melee AI talk; A Sound Effect God of War sound interview; GDC Vault listing for Eiserloh's camera talk; Kotaku DMC5 Itsuno GDC write-up; Game Developer Vlambeer screenshake write-up; Game Informer Arkham Knight animation feature (text was thin); UhiyamaLab UE5 hit-feedback tutorial; Unreal forum hitstop tutorial post (metadata only).

---

## 1. Hit-stop (hit pause, freeze frames): duration, who freezes, scaling with weight, implementation

### Takeaway
The only hard per-strength numbers found are community frame counts for Street Fighter: about 9, 11 and 13 frames at 60 fps (150, 183 and 217 ms) for light, medium and heavy, and about 14 frames for everything in old SF2. God of War (2018) freezes both Kratos and the target on the first frame of the hit pose. Sakurai's eight techniques say the victim shakes during the freeze while the attacker keeps moving slightly. No studio-published millisecond values for God of War, Spider-Man, Arkham, DMC or Sekiro were found.

### Cited Findings
- [SOURCE] God of War (2018) "employs a rather subtle but powerful technique called 'hit stop' which on hit actually pops the target to the hit pose and holds both Kratos and the target in that first frame for a short duration." Christian Wohlwend (Principal Game Designer, Naughty Dog) says the hold is not realistic, but it emphasizes the swing's connection and suggests resistance in the follow-through. No duration is given. — [PlayStation Blog, "Game developers explain what makes God of War (2018)'s combat tick", 2022-10-04](https://blog.playstation.com/?p=370399)
- [SOURCE] In Sakurai's follow-up video, titled "Eight Hit Stop Techniques [Design Specifics]", Nintendo Wire lists the eight techniques:
  1. Shake the character being hit more.
  2. Keep the hitbox in place.
  3. Shake horizontally on the ground and vertically in the air.
  4. Gradually reduce the shake.
  5. Control the length of the hit stop.
  6. Interpolate frames into the damage pose.
  7. Keep the attacker moving slightly.
  8. Vary the shaking based on camera distance.

  The summary gives no frame counts. Sakurai's earlier first lesson covered "freeze-framing the game during weighty or impactful moments". — [Nintendo Wire, "This Week in Sakurai 12/5–12/11"](https://nintendowire.com/news/2022/12/12/this-week-in-sakurai-12-5-12-11-fine-tuning-hit-stop-and-cheating-the-system/); video title confirmed on [YouTube](https://www.youtube.com/watch?v=tycbMSjDDLg) (only the title loaded; I could not read the transcript or description)
- [SOURCE] Hideaki Itsuno (Capcom, DMC5 director) took his idea of impact from the baseball game *Famista*: the swing, the hit, and "a brief hit-stop that emphasized the powerful connection between bat and ball" (the author's paraphrase of his GDC 2019 talk). The article says heavy hits should be stressed with a hit-stop that holds part of the animation on screen longer, "even if the attack animation only took a few frames". Direct quote: "When you press a button, there should be a clear result on the screen… It should be visual, audio. You need to hear it." — [Kotaku, Heather Alexandra, 2019-03-28](https://kotaku.com/devil-may-cry-5s-director-tells-us-how-they-made-combat-1833642299)
- [COMMUNITY] Maj (sonichurricane, 2010):
  - "light attacks freeze around 9 frames, medium attacks around 11, hard attacks around 13".
  - "In the oldschool SF2 series they were all around 14 frames regardless of button strength."
  - A projectile hit freezes the victim about 12 frames, and "they cause impact freeze to the victim but not to the attacker".
  - Freeze is "generally the same regardless of whether the attack hits or gets blocked".
  - A commenter citing the SFIV Master Guide gives 8 frames for SFIV projectiles.
  - Method: frame-counting 60 fps video, using the start of pushback as the end of the freeze; claimed accuracy ±1 frame. — [sonichurricane, "Impact Freeze"](https://sonichurricane.com/?p=1043)
- [COMMUNITY] UE5 recipe that freezes only the victim: set the target actor's Custom Time Dilation to 0.05 for 0.07 s, leaving Global Time Dilation at 1, and suggest tuning down to 0.04 s.
  - The timer that ends the freeze "is not slowed by the dummy's Custom Time Dilation" but is still affected by Global Time Dilation and pause.
  - Save and restore the actor's previous dilation rather than writing 1.
  - Guard against re-entry with a bool.
  - The author says it "has not been verified on UE hardware". — [UhiyamaLab, "Building Hit Feel in UE5", updated 2026-09-06](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/)
- [COMMUNITY] A community Blueprint tutorial on hitstop exists (CobraCode, 2022-04-07), but the forum post only links out, so I did not read the method. — [Unreal forums](https://forums.unrealengine.com/t/community-tutorial-simple-hitstop-implementation/610601)
- [SOURCE] Jan Willem Nijman's "The Art of Screenshake" talk (Control Conference, Amsterdam) demonstrated about 30 small tweaks to a shooter. The write-up does not mention hit pause or give pause durations. — [Game Developer, Alex Wawro, 2014-01-02](https://gamedeveloper.com/design/vlambeer-co-founder-shares-advice-on-building-better-action-games)

### Inferences
- In the God of War case, the freeze lands on the target's first hit-pose frame, not on the contact frame of the swing. The target pops to the reaction pose and then holds. This differs from Sakurai's technique 6, which interpolates into the damage pose.
- Sakurai's "attacker keeps moving slightly" and God of War's "hold both" are two different defaults. For a UE5 game, per-actor `CustomTimeDilation` supports both: attacker at about 0.05–0.2 and victim at about 0. Global time dilation would also freeze cameras, VFX and timers, so avoid it.
- The SF numbers come from a 2D fighting game, where hit-stop also serves as a cancel-input window ("You have that entire 12-frame impact freeze window to complete the input", same source). A third-person brawler with crowds will probably want shorter values. As a first tuning bracket, I suggest 3–5 frames (50–80 ms) for lights, about 6–9 frames for heavies, and 10+ frames only for finishers. This bracket is my inference, not a sourced number.
- To keep input working during the freeze, buffer it while the freeze runs and run input and timers on unscaled or real time. The UE5 timer caveat above shows why.

### Gaps
- Published hit-stop durations for God of War 2018, Spider-Man (2018/MM/2), the Arkham series, DMC5 and Sekiro: no source found.
- Sakurai's own frame numbers: the video transcript did not load. Only the Nintendo Wire summary of technique names was read.
- Seen only in search snippets and not verified:
  - A Capcom SFV "SF Seminar" column with an 8-frame hit stop example.
  - A claim that Vlambeer freezes "10–20 ms" per hit (second-hand blog summary of a Rock Paper Shotgun interview).
  - Generic "2–5 frames" and "60–120 ms" advice from gamejuice and Godot tutorial pages.
  - A PC Gamer article on Avowed's per-animation hitstop tuning (the page body did not load).

---

## 2. Hit reactions: directional and locational reactions, additive versus full body, physical animation and active ragdoll, get-ups

### Takeaway
Studio statements stress exaggerated, readable reactions over realism, with paired attacker and victim animations and timeline events. Epic's documented physics route is a Physics Blend Weight ramp from 0 to 1 and back on the bones below the hit bone, combined with an impulse at the hit point. I found no public numbers from Insomniac, Rocksteady, Santa Monica or Naughty Dog on directional reaction sets, additive layering or ragdoll get-ups.

### Cited Findings
- [SOURCE] Wohlwend (Naughty Dog) on God of War: "Enemy reactions are allowed to break reality with huge pose changes, flips, and even air juggling." He pairs this with large swing arcs and powerful follow-throughs. — [PlayStation Blog](https://blog.playstation.com/?p=370399)
- [SOURCE] Leif Walter (Design Director, Torn Banner) on God of War: "Lots of attention is paid to hit reactions and impact kinetics." — [PlayStation Blog](https://blog.playstation.com/?p=370399)
- [SOURCE] Insomniac's GDC 2019 animation talk, given by Robert Coddington (Animation Director), per the Japanese write-up:
  - Enemy reactions change with the environment, for example near a wall.
  - Moves chain together, for example web attack, then pull, then throw into a wall.
  - Doctor Octopus needed over 200 new combat animations.
  - No frame counts are reported. — [Game Watch (Japanese)](https://game.watch.impress.co.jp/docs/news/1175860.html)
- [SOURCE] Naughty Dog, TLOU2 GDC 2021 talk by Allen Chou:
  - "A melee attack contains animations to be played by the attacker and the defender, or the target."
  - Attacks have start conditions (range, facing, a clear line of motion) and end conditions.
  - Events are "tags on the timeline of the animation", including hit frames, target tracking and invincibility windows.
  - The write-up does not cover hit reactions or stagger durations. — [Game Developer, 2021-07-21](https://www.gamedeveloper.com/design/how-naughty-dog-defined-melee-attacks-and-behaviors-in-i-the-last-of-us-part-ii-i-)
- [SOURCE] Epic, "Physics Driven Animation" (UE 5.9 page):
  1. Get the hit bone from a trace or projectile.
  2. Call Set All Bodies Below Simulate Physics on it.
  3. "Quickly animate [Physics Blend Weight] going up to 1.0 and then back down to 0.0", driven every tick.
  4. Turn simulation off once the weight returns to 0.

  This requires a Physics Asset. The page gives no durations, curves or profile strengths. Content Examples map PhysicalAnimation.umap, example 1.2, is the hit-reaction demo. — [Epic docs](https://dev.epicgames.com/documentation/unreal-engine/physics-driven-animation-in-unreal-engine)
- [SOURCE] Rocksteady's lead animator Zafer Coban talked about Arkham Knight combat moves and mocap in a video. The text of the article contains no specifics. — [Game Informer, 2014-03-10](https://www.gameinformer.com/b/features/archive/2014/03/10/batman-39-s-new-moves-the-animation-of-arkham-knight.aspx)

### Inferences
- Combine the two sourced ideas: a canned, exaggerated directional reaction (God of War, Insomniac) as the base layer, with a short partial physics blend (Epic) on the bones below the hit bone. This gives locational variation, such as a head snap on a face hit, without full ragdoll.
- A physics blend peaking well below 1.0 (around 0.3–0.6) over about 0.2–0.4 s is a reasonable starting point. These are my numbers, not Epic's.
- Naughty Dog's paired-animation and timeline-tag model fits UE5 directly: anim notifies or notify states for the hit frame, tracking window and invulnerability window.

### Gaps
- Public statements from Insomniac, Rocksteady, Santa Monica or Naughty Dog on these topics: no source found.
  - Directional reaction sets (how many directions, for example 4 or 8).
  - Additive versus full-body reaction layering.
  - Balance-recovery reactions for hits from behind.
  - Ragdoll-to-get-up blending and keeping ragdolls consistent.
- UE `PhysicalAnimationComponent` profile strength values: not in the docs page read.

---

## 3. Stagger and stun: lockout after a hit, hit-stun versus poise and super armour, juggle and knockdown

### Takeaway
Sekiro's published model is a posture meter: hits and deflects fill it, regeneration slows as the enemy's vitality drops, and a break gives a time-limited Deathblow window. Naughty Dog lengthened enemy tells in TLOU2 so players can react. No developer-published hit-stun durations, poise thresholds or juggle rules were found.

### Cited Findings
- [SOURCE] Activision's Sekiro guide:
  - The goal is to break the enemy's Posture, "or his fighting stance".
  - Hits, whether blocked or not, raise the Posture meter.
  - A deflect (guard pressed "just before" the hit) damages enemy posture.
  - "the lower the Vitality, the slower the Posture recovery".
  - A posture break makes the enemy "momentarily become exposed to a Deathblow".
  - "Deathblows can only be performed for a limited window, so attack quickly."
  - Some enemies need several deflects in a row before you can counter.
  - No frame or millisecond values are given. — [Activision Support, Sekiro game mechanics](https://support.activision.com/sekiro/articles/sekiro-shadows-die-twice-game-mechanics)
- [SOURCE] TLOU2 replaced the short, undodgeable tells of earlier games with longer, more obvious enemy tells, and added dodging (Allen Chou, GDC 2021). No durations are given. — [Game Developer](https://www.gamedeveloper.com/design/how-naughty-dog-defined-melee-attacks-and-behaviors-in-i-the-last-of-us-part-ii-i-)
- [SOURCE] Tokuda Yuya (Capcom) on God of War: "you can switch to powerful attacks depending on the state of your opponent, like when they are stunned". — [PlayStation Blog](https://blog.playstation.com/?p=370399)
- [SOURCE] Wohlwend: God of War reactions include "flips, and even air juggling". — [PlayStation Blog](https://blog.playstation.com/?p=370399)

### Inferences
- A Sekiro-style posture value per enemy (posture damage per hit, regeneration scaled by health fraction, break leading to a timed finisher window) is a clean, testable rules system. It fits the project's "tests for anything with rules" requirement.
- Hit-stun length should be at least the attacker's recovery plus one chained hit, so an enemy cannot retaliate between combo hits. Heavy or armoured enemies should instead use a poise threshold and only stagger when it is broken. This is a design inference; no studio number backs it.

### Gaps
- Hit-stun or stagger durations in seconds or frames for any of the named games: no source found.
- Poise and super-armour thresholds: no source found.
- Juggle and knockdown rules (launch heights, air gravity scaling, OTG rules) for DMC or God of War: no source found.
- Seen only in a search snippet: a 2015 Arkham Knight interview saying enemies "slow down their animation a little bit" to leave a counter window. The PC Gamer page did not load, so this is unverified.
- Seen only in a snippet: a guide claim that Sekiro's deflect window is "within a half second". Not verified.

---

## 4. Camera: shake design, framing, FOV and distance, slow motion on finishers

### Takeaway
God of War deliberately cut camera shake and kept the camera close for legibility, and made up for it with audio and animation. Insomniac's Spider-Man finishers push the camera in close and go into slow motion, with several camera positions per finisher. Eiserloh's GDC 2016 talk is the origin of the widely used "trauma" plus Perlin-noise shake model, but I could not open its slides. UE5's Perlin Noise shake asset supports per-axis amplitude and frequency, blend in and out, and radial attenuation.

### Cited Findings
- [SOURCE] Wohlwend on God of War:
  - "Camera shake is also significantly reduced. While this can hurt impact perception, it greatly improves legibility of targets and aids gameplay"; the loss is "made up for in audio and animation".
  - "God of War utilizes a further pulled back camera to enable greater field of view of the combat space."
  - In the same article, Hiroyuki Nishi (Team Ninja) describes the camera as staying close to Kratos, and Adam Coriglione (Insomniac) says "Pushing the camera in brought a new perspective". The article does not reconcile these.

  [PlayStation Blog](https://blog.playstation.com/?p=370399)
- [SOURCE] Insomniac's Spider-Man finishers pull the camera in close and go into slow motion, with variants for ground-to-ground, air-to-ground and air-to-air, and several camera positions per finisher. No values are given. — [Game Watch](https://game.watch.impress.co.jp/docs/news/1175860.html)
- [SOURCE] "Math for Game Programmers: Juicing Your Cameras With Math", Squirrel Eiserloh (SMU Guildhall), GDC 2016, Programming track. It covers framing, smoothed motion, camera shake and dynamic split-screen. The Vault listing is members-only and has no slide link. — [GDC Vault](https://gdcvault.com/play/1023146/Math-for-Game-Programmers-Juicing)
- [SOURCE] Nijman (Vlambeer) advised making the screen shake "slightly in the opposite direction of the player's gunfire". This is a directional kick, not random shake. — [Game Developer](https://gamedeveloper.com/design/vlambeer-co-founder-shares-advice-on-building-better-action-games)
- [SOURCE] UE 5.9 camera shake system:
  - Patterns: CameraShakeBase with Perlin Noise for strong effects, Wave Oscillator for gentle motion, Sequence for authored motion, and Composite to layer them.
  - Parameters: per-axis Amplitude and Frequency for Location, Rotation and FOV; Duration; and linear Blend In/Out.
  - Single Instance restarts the shake instead of stacking a second copy.
  - Play space can be Camera Local or World.
  - CameraShakeSourceComponent attenuates between an Inner and Outer Radius with Linear or Quadratic falloff. — [Epic docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/camera-shakes-in-unreal-engine)
- [COMMUNITY] UE5 hit shake recipe:
  - Perlin, Single Instance, duration 0.15 s, blend in 0.02 s and out 0.08 s.
  - Rotation pitch amplitude 1.0 at frequency 25; all other axes 0.
  - Played at Scale 0.5 in Camera Local space, with a suggested tune-down to 0.25. — [UhiyamaLab](https://uhiyama-lab.com/en/notes/ue/game-feel-hit-feedback/)

### Inferences
- God of War shows that a close third-person combat camera should shake little. Reserve shake for heavies, finishers and environmental slams, prefer a short directional pitch or rotation kick over translation noise, and scale it down when many hits land per second.
- In UE5, the trauma model can be built on a Single-Instance Perlin shake with Scale driven by trauma² and trauma decaying per second. This is my mapping; the trauma² exponent is not verified from Eiserloh.
- Slow motion on finishers (Spider-Man) belongs in global time dilation plus a camera cut or push-in. Per-hit hit-stop belongs in per-actor dilation, so the two do not collide.

### Gaps
- Eiserloh's own trauma formulas (shake = trauma² or trauma³, decay rate, max angle and offset values): no primary source opened. Bevy and Godot examples credit the talk and use exponent 2, but I saw those only in snippets.
- Spider-Man, Arkham and God of War values for combat FOV, distance or framing changes, and slow-motion scale or duration: no source found.
- Nijman's own hit-pause numbers: no source found.

---

## 5. Audio and VFX timing relative to impact

### Takeaway
The best-sourced material is God of War's sound team:
- The axe impact is "a brute force slam with lots of low end effort" ending on a high-frequency slash.
- Whooshes come from an emitter at the weapon tip.
- Side-chain compression ducks lesser sounds under big attacks.
- Sweeteners are seeked so their waveform peaks line up exactly with the hand-catch frame.

No source gives millisecond offsets between the impact sound, the spark and the reaction.

### Cited Findings
- [SOURCE] Wohlwend: "Hit impact sounds are huge." The axe "doesn't sound like it simply slices through, but rather has a brute force slam with lots of low end effort", then ends with a high-frequency slash. — [PlayStation Blog](https://blog.playstation.com/?p=370399)
- [SOURCE] Mike Niederquell (Sound Design Lead, PlayStation) on God of War:
  - Swing whooshes play from the end of the sword on armed humanoids.
  - "we utilized side-chain compression to pull down less significant sounds" during big Troll attacks, and lower-damage attacks are muted when something larger is happening.
  - The pillar slam uses surround channels for exterior echoes and "the LFE for a custom low-end boost".
  - The axe catch is a few layers, including a recorded baseball-bat hit and library "wood thwaps", pushed up in the mix. — [A Sound Effect, Jennifer Walden, 2018-07-12](https://www.asoundeffect.com/god-of-war-sound/)
- [SOURCE] Chris Clanin (Senior Sound Designer, Sony):
  - Axe-recall sweetener one-shots are seeked by distance so "the apex of the sweetener one-shots' waveforms would always sync with the handle hand-grab".
  - Throw and return loops have pitch and rate driven by distance RTPCs.
  - Everything fades out on the catch except some ice-magic tails. — [A Sound Effect](https://www.asoundeffect.com/god-of-war-sound/)
- [SOURCE] Roel Sanchez (sound designer):
  - Sounds use a modular Start/Loop/Release structure to cope with timing changes.
  - Animation hooks use scripted tags and events.
  - "the lack of a real-time animation previewer took away a lot of iteration time". — [A Sound Effect](https://www.asoundeffect.com/god-of-war-sound/)
- [SOURCE] Itsuno: feedback "should be visual, audio. You need to hear it. All of that creates a visceral response." — [Kotaku](https://kotaku.com/devil-may-cry-5s-director-tells-us-how-they-made-combat-1833642299)

### Inferences
- Clanin's "align the waveform apex to the contact frame" is the transferable rule. Fire the impact cue with its transient on the hit-notify frame. In practice the sound should start on the freeze's first frame, not after it, and the spark VFX should spawn on the same frame.
- Fire the whoosh at the weapon socket during the active swing, before contact.
- Layer a low-end slam, a body or flesh layer and a high transient tail, and duck the rest of the mix with side-chain on heavies.
- In UE5 these map to anim notifies for the whoosh and the impact, MetaSounds or Sound Classes with submix side-chain ducking, and Niagara spawned at the hit location. All of this is my synthesis.

### Gaps
- Millisecond offsets between the contact frame and the start of the sound, spark or reaction: no source found for any of the named games.
- Whether the spark and sound play through the hit-stop or wait until after it: no studio source found. Sakurai's eight-technique summary does not address it.
- Spider-Man, Arkham and Sekiro sound-design interviews on melee impacts: not opened, so no findings.

---

## 6. Exaggeration in combat animation: anticipation, overshoot, smears, pose to pose

### Takeaway
Developers say outright that combat reactions should break reality: huge pose changes, large arcs, powerful follow-throughs, and holding the impact pose. Itsuno ties the feel of a punch to knowing how a human moves plus tension in the motion. No studio source gave anticipation or recovery frame counts, or discussed smear frames.

### Cited Findings
- [SOURCE] Wohlwend: God of War swings use very large arcs with powerful follow-throughs, and enemy reactions "break reality with huge pose changes". The hit-stop hold is acknowledged as unrealistic but used for emphasis. — [PlayStation Blog](https://blog.playstation.com/?p=370399)
- [SOURCE] Itsuno: "You need to know how a human moves and why they move that way". He cited Ryu's shoryuken in *Super Street Fighter II Turbo* as an influence on Dante's and Nero's attacks, and said tension in a slow-motion punch is necessary for action to feel good. — [Kotaku](https://kotaku.com/devil-may-cry-5s-director-tells-us-how-they-made-combat-1833642299)
- [SOURCE] Insomniac added web pulls and instant zips to enemies to add a strong sense of speed. For traversal, the swing was split into phases and only the kick phase was sped up. This is a technique of speeding up a single phase rather than the whole move. — [Game Watch](https://game.watch.impress.co.jp/docs/news/1175860.html)
- [SOURCE] Sakurai's technique 6, "interpolate frames into the damage pose", and technique 7, "keep the attacker moving slightly". — [Nintendo Wire](https://nintendowire.com/news/2022/12/12/this-week-in-sakurai-12-5-12-11-fine-tuning-hit-stop-and-cheating-the-system/)

### Inferences
- Insomniac's "speed up only one phase" is the same idea as a fast strike between a slow anticipation and a slow recovery. In UE5 it maps to montage sections or a per-section play-rate curve: slow windup, fast strike into contact, hit-stop hold, then follow-through.
- Hawkeye's grounded tone may argue for less exaggeration than God of War. Still, the sourced lesson is that readable reactions beat realistic ones.

### Gaps
- Studio statements on smear frames, motion blur on strikes, or anticipation and recovery frame counts for Spider-Man, Arkham, God of War or DMC: no source found.
- Steve Swink's *Game Feel* and Game Maker's Toolkit videos were not opened, so they are not cited.

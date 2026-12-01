# Input buffering, cancel windows and attack structure in top third-person action games

Scope: Marvel's Spider-Man (Insomniac), Batman Arkham series (Rocksteady / WB Montreal), God of War (2018, Santa Monica Studio), Devil May Cry, Sekiro (FromSoftware), plus general practice.
Research date: 2026-11-30. Every page cited below was opened and read with WebFetch, except where a line says "search result only". Search snippets were not cited on their own.

Each finding is labelled one of three ways:
- **[SOURCE SAYS]**: a developer or publisher statement, or a quote or close paraphrase of the cited page.
- **[COMMUNITY-MEASURED]**: a number from a wiki, guide or player analysis, with no developer confirmation.
- **[INFERENCE]**: my reasoning. These lines appear only in the Inferences subsections.

Overall result: public developer sources with **frame numbers** for these five games are almost nonexistent. The numbers that exist come from community wikis (Sekiro) or from a well-documented adjacent action game (Super Smash Bros.). Developer statements are qualitative: what can cancel into what, and how enemy AI is paced around the player.

---

## 1. How long are input buffers, and how are they implemented?

### Takeaway
None of the five target games has a published buffer length. The best-documented number comes from an adjacent action game: Super Smash Bros. buffers any input pressed in the last **10 frames** of a move (Brawl), cut to **9 frames** in Ultimate, which is about 150–167 ms at 60 fps. In Brawl it keeps only the first distinct action buffered. In Smash 4 a priority order decides which buffered action runs.

### Cited Findings
- [COMMUNITY-MEASURED] Super Smash Bros. Brawl has "a window of 10 frames at the end of most moves and animations where the player can buffer any action". In Ultimate "the buffer window is now 9 frames, down from 10". The wiki cites no developer documentation; its only reference is a SmashBoards forum thread. — [SmashWiki: Buffer](https://www.ssbwiki.com/Buffer)
- [COMMUNITY-MEASURED] Which input wins: in Brawl, when several distinct actions are buffered in one window, "usually the game will only carry out the first of these actions". In Smash 4, buffered actions follow a priority order: specials, then shield, attacks, jumps, stick inputs. A stick input and a button input cannot be buffered at the same time. — [SmashWiki: Buffer](https://www.ssbwiki.com/Buffer)
- [COMMUNITY-MEASURED] Held versus pressed: in Ultimate, holding an input through the end of an animation buffers it, as long as the input is still held when the 9-frame window opens. Example: holding forward smash during freefall charges the move on landing. Smash 64 has "no universal buffer system"; stick actions have a 2–3 frame window that only works while the stick is held. — [SmashWiki: Buffer](https://www.ssbwiki.com/Buffer)
- [SOURCE SAYS, non-developer] Generic engineering pattern described in tutorial-grade writing: the input layer records the press, a buffer holds the request for a short window, and gameplay polls it each frame and consumes it once the current state allows the action. Not tied to any target game. (search result only; the pages themselves were not opened) — e.g. [Wayline: Mastering input buffering](https://www.wayline.io/blog/mastering-input-buffering-responsive-game-controls)
- "Commonly believed" numbers for which I found **no source**: Spider-Man's buffer length; God of War 2018's buffer length; Arkham's buffer length; DMC5's buffer length; Sekiro's attack-input buffer length. A GameDev.net article reported (in a search snippet) a 0.12 s jump buffer, but the page returned HTTP 403 and could not be read, so it is not cited. The Medium article "Input Buffering, Action Canceling, and also Forbidden Knowledge" also returned 403 and is not cited.

### Inferences
- [INFERENCE] A buffer of 9–10 frames at 60 fps (150–167 ms) is the best-sourced baseline. In a UE5 frame-rate-independent implementation, store a timestamp (`FPlatformTime::Seconds()` or world time) instead of a frame count, and expire buffered inputs after about 0.15 s. Expose this per action in a data asset (dodge may want longer, around 0.2 s; light attack shorter).
- [INFERENCE] Use a single-slot buffer per channel, not an unbounded queue. When two different actions arrive in the window, either "first wins" (Brawl) or a fixed priority (Smash 4: special > defence > attack > jump > move). For a melee and bow game, a reasonable mapping is: dodge/counter > special/gadget > attack > jump > movement.
- [INFERENCE] Buffering should only *open* during a defined window near the end of an action, Smash's "last N frames". Otherwise a mashed input pressed early in a long heavy attack fires unexpectedly, which feels worse than dropping it. This maps directly onto an AnimNotifyState ("BufferWindow") on montages.
- [INFERENCE] Supporting "held" inputs (hold to charge, hold to draw the bow) through the buffer means the buffer must store press time and whether the button is still down, not just a press event.

### Gaps
- No developer-stated buffer length for Spider-Man, Arkham, God of War (2018), DMC or Sekiro. GDC Vault talk videos (see section 6) may contain this, but they could not be watched here; only their abstracts were read.
- No Masahiro Sakurai "Creating Games" episode specifically on input buffering was found. Only an episode on input lag is confirmed by search results, and that video was not watched, so its content is not cited.

---

## 2. How do cancel windows work, and which states have priority?

### Takeaway
The clearest public rule is from Spider-Man (2018): **every standard combat animation can be cancelled into a dodge, but finishers cannot**, and the game hides that by having enemies not attack during finishers. Arkham shows the opposite trade-off. Players report that Origins removed Batman's ability to interrupt his own attack to counter, which they felt as a loss of responsiveness. Neither studio publicly uses the phrases "animation priority" or "input priority".

### Cited Findings
- [SOURCE SAYS, design analyst, not Insomniac] Spider-Man: "Absolutely every standard combat animation can be cancelled into a dodge, which is great." / "Finishers can't be cancelled, but enemies don't try to hit you during those." The finisher camera zoom and focus also help hide this. Author: Stanislav Costiuc (game designer and blogger), published on Game Developer. — [Game Developer: Marvel's Spider-Man Design Analysis](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis)
- [SOURCE SAYS, design analyst] Spider-Man: "the weapon wheel doesn't actually stop time, but just slows it down a bit, opening you up for attacks", so the gadget switch is itself an interruptible, risky state. — [Game Developer: Marvel's Spider-Man Design Analysis](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis)
- [SOURCE SAYS, Insomniac via Game Developer] When the player dodges, "there's a momentary enemy idle timer", and attacks are gated by "an attacker token" passed around the enemy group, so enemies don't mob Spider-Man all at once. This is from lead gameplay programmer Adam Noonchester's GDC AI postmortem talk. — [Game Developer: Designing AI to do anything a spider can in Marvel's Spider-Man](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-)
- [COMMUNITY-MEASURED / player analysis] Arkham Origins: Shamus Young (critic) writes that "the team took away Batman's ability to interrupt his own attacks". You can "finish your current attack and mash the counter button afterwards" but "sometimes there isn't enough time for that." In the comments, readers dispute this. One remembers "not being able to action cancel out of attacking" in earlier games; others say the attack animation "was just sped up when you countered if you were in the middle of an attack"; one says Origins "appears to be exactly the same". On Arkham City, a commenter reports that "if you start an attack after your counter window has begin, you cannot counter until that attack is complete." — [Twenty Sided: Batman Arkham Origins Over-Analysis Part 3](http://www.shamusyoung.com/twentysidedtale/?p=21722)
- [SOURCE SAYS, guide, not developer] DMC5 jump cancel: guides describe jump cancelling as skipping "a huge amount of recovery frames". Pressing too early cancels the move's hit frame, and pressing too late drops the character to the ground. (search result only; the pages themselves were not opened) — [Samurai Gamers DMC5 Advanced Combat Techniques](https://samurai-gamers.com/devil-may-cry-5/advanced-combat-techniques-guide/)
- "Animation priority vs input priority" as named design philosophies: **no source found** for any of the five studios using these terms publicly.

### Inferences
- [INFERENCE] The Spider-Man evidence suggests a simple, robust priority table: Dodge (and counter) can interrupt any standard attack from frame 1 or after a short commit. Finishers and scripted takedowns cannot be interrupted, and are made *safe* by the AI (no attack tokens issued while the player is in a finisher) instead of by i-frames alone. This is cheap to build in UE5: a gameplay tag `State.Uninterruptible` on finisher montages, which the enemy token manager checks before granting tokens.
- [INFERENCE] The Arkham Origins reaction suggests that making the defensive action (counter) unable to interrupt attacks is perceived as unresponsive, even when a buffer exists. Recommendation: counter/dodge gets the highest priority, and if a cancel is not allowed, *speed up the rest of the current animation* (the behaviour Arkham commenters describe) instead of dropping the input.
- [INFERENCE] Typical cancel classes to implement as montage notify windows: (a) **dodge-cancel window** (most of the attack, possibly excluding the first few startup frames for commitment); (b) **combo/link window** (late active plus early recovery, where the next attack in the string is accepted); (c) **recovery cancel** (late recovery, where movement, bow draw and any action may start); (d) **jump/hit cancel** (DMC style, only after the hit lands, so it cannot skip the hit frame).

### Gaps
- No Rocksteady statement on the exact interrupt rules for counters while attacking, in any Arkham game.
- No Santa Monica Studio statement on which God of War (2018) states cancel into which. The GDC talks listed in section 6 are the likely source but were not watchable.
- No developer statement on DMC cancel rules (Itsuno or the combat team).

---

## 3. What startup/active/recovery frame counts exist for light and heavy attacks?

### Takeaway
**No source found** with startup/active/recovery frame data for light or heavy attacks in Spider-Man, Arkham, God of War (2018), DMC5 or Sekiro, from developers or from a credible community frame-data table. That gap is itself a finding: these games are not documented the way fighting games are.

### Cited Findings
- [SOURCE SAYS, guide] The only DMC5 material reached was qualitative: jump cancel skips recovery frames, and timing it too early cancels the hit frame (search result only; the guide pages themselves were not opened). — [Samurai Gamers DMC5 Advanced Combat Techniques](https://samurai-gamers.com/devil-may-cry-5/advanced-combat-techniques-guide/)
- [SOURCE SAYS, developer commenting on GoW] Christian Wohlwend (Principal Game Designer, Naughty Dog, commenting on God of War 2018, not a GoW developer) describes the hit as snapping the target into its hit pose and holding "both Kratos and the target in that first frame for a short duration", that is, hitstop. No duration is given. — [PlayStation Blog: Game developers explain what makes God of War (2018)'s combat tick](https://blog.playstation.com/?p=370399)
- Light/heavy frame data for any of the five games: **no source found**.

### Inferences
- [INFERENCE] Without per-game data, the Smash buffer (9–10 frames) and Sekiro's deflect window (12 frames, see section 5) are the only measured anchors here. Hawkeye's light and heavy timings should therefore be tuned in-engine and recorded in data assets, not copied from a reference.
- [INFERENCE] The hitstop description gives an implementation hook: on confirmed hit, set the attacker's and victim's `CustomTimeDilation` near 0 for a short, tunable duration, with the victim already snapped to its hit pose. The duration must be tuned; no number from God of War (2018) was found.

### Gaps
- No frame data for any target game. A community frame-data spreadsheet for DMC5 may exist; one Google Sheets link appeared in search results but was not opened and is not cited.
- No hitstop duration for God of War (2018).

---

## 4. How are combo strings designed?

### Takeaway
Arkham deliberately avoided long input strings: Rocksteady framed FreeFlow around picking the right move, not memorising combos. In both Arkham and Spider-Man, the combo is a counter of hits strung across enemies that breaks when you are hit or idle, not a fixed button sequence. Spider-Man's combo also survives whiffed hits that do no damage.

### Cited Findings
- [SOURCE SAYS, design analyst] Spider-Man: "combos end only when you're hit or when a lot of time passes without you hitting anybody", "but it stays if you make a failed hit that doesn't do any damage." Air combat is "based a lot on dodging, jumping around, and launching enemies in the air to do air combos." — [Game Developer: Marvel's Spider-Man Design Analysis](https://gamedeveloper.com/design/marvel-s-spider-man-design-analysis)
- [SOURCE SAYS, Insomniac] Adam Coriglione (Senior Combat Designer, Insomniac Games), speaking about God of War (2018), praised "new innovative ways to string together combos between the different pieces of your arsenal". This is a cross-tool combo philosophy: melee, thrown axe and Atreus. — [PlayStation Blog: Game developers explain what makes God of War (2018)'s combat tick](https://blog.playstation.com/?p=370399)
- [COMMUNITY / critic] Arkham: "The longer you chain strikes together, the faster you go and the more damage you do"; a combo ends when "you stop moving or someone hits you." — [Twenty Sided: Batman Arkham Origins Over-Analysis Part 3](http://www.shamusyoung.com/twentysidedtale/?p=21722)
- [SOURCE SAYS, Rocksteady, via search results only, page not opened] Rocksteady's Arkham City Q&A answer said the team didn't want to overcomplicate FreeFlow and that its strength is choosing the right move, not long combos. **Not verified by opening the page**: [PlayStation Blog: Arkham City Q&A](https://blog.playstation.com/2011/10/14/arkham-city-qa-rocksteady-answers-your-questions/)
- Gap closers that open a string, mixing kicks and punches in a string, and Spider-Man's dodge-under/vault-over-enemy move: **no source found** that describes their design. The Spider-Man design analysis does not mention them.

### Inferences
- [INFERENCE] For Hawkeye, a FreeFlow-style "combo = hit counter across targets" fits well with melee and bow mixing: a bow shot, a melee hit and a trick arrow all add to one counter, which decays on a timer and breaks on taking damage. This matches the Spider-Man rule (whiffs don't break it) and the Coriglione point about combos spanning the whole arsenal.
- [INFERENCE] Per-attack string branching (light-light-pause-light, and similar) is a separate layer. Implement it as a data-driven graph of montage sections, keyed by the input accepted in each link window, rather than hard-coded chains.
- [INFERENCE] Arkham's speed-up with combo length suggests a combo-scaled play rate on attack montages as a cheap "momentum" signal.

### Gaps
- No developer source on gap closers (web-zip strike, Batman's long-range lunge), on dodge-under-enemy moves, or on how strings branch on pauses in any of the five games.

---

## 5. How long are dodge i-frames, perfect-dodge, deflect and counter windows?

### Takeaway
The only measured number found is Sekiro's deflect: a community wiki gives **12 frames (0.2 s)** by default, shrinking to **4 frames** (or **0**) with repeated presses. The anti-spam penalty clears after **30 frames** or immediately on a successful deflect. Arkham's counter window is described by a critic as "about a second" after the warning indicator appears, which is not a frame-accurate figure. No source gave dodge i-frame or perfect-dodge numbers for Spider-Man, God of War (2018) or DMC.

### Cited Findings
- [COMMUNITY-MEASURED] Sekiro: "The time window to deflect enemy attacks is actually 12 frames by default (0.2 seconds before the attack hits)". It "can shrink if the user has recently released the Guard button", "to as little as 4 frames", "even 0 frames if you spam it too fast". The penalty is removed "after a period of time (30 frames)" and immediately after a successful deflect. "holding the guard button down and releasing immediately before pressing it again to Deflect also accrues this penalty." No measurement method or source is given. — [Fextralife Sekiro Wiki: Deflection](https://sekiroshadowsdietwice.wiki.fextralife.com/Deflection)
  - Conflict note: a search-engine summary claimed Fextralife says "30 frames by default". The page actually says 12 frames, and 30 frames is the penalty decay time. Trust the page.
- [COMMUNITY / critic] Arkham Origins: you have "about a second to hit the counter button" after the warning lines appear. — [Twenty Sided: Batman Arkham Origins Over-Analysis Part 3](http://www.shamusyoung.com/twentysidedtale/?p=21722)
- [SOURCE SAYS, Insomniac via Game Developer] Spider-Man: off-screen enemies take longer to fire, giving "Spidey Sense" "a fraction of second longer" to warn the player. After a dodge there is "a momentary enemy idle timer". No durations are given. — [Game Developer: Designing AI to do anything a spider can](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-)
- [SOURCE SAYS, developers on GoW] God of War's yellow and red rings that mark required player responses inspired Ghost of Tsushima's blue and red glints for parryable and unblockable attacks (Ted Fishman, Lead Combat Designer, Sucker Punch). Yuya Tokuda (Capcom) highlights "attacks becoming more effective if you respond appropriately to your opponent's attacks". — [PlayStation Blog: Game developers explain what makes God of War (2018)'s combat tick](https://blog.playstation.com/?p=370399)
- Spider-Man perfect-dodge window; God of War (2018) dodge i-frames, Realm Shift / parry window; DMC Royal Guard and dodge i-frames; Arkham counter window in frames: **no source found**.

### Inferences
- [INFERENCE] Sekiro's design is a good template for a skill-based parry/deflect on Hawkeye's melee: a window of about 12 frames (200 ms) before impact, plus an anti-spam penalty that shrinks the window per recent press and resets after about 0.5 s (30 frames) or on success. The penalty is what stops mashing, and it is easy to unit test (it is a rule, so it falls under CLAUDE.md rule 4).
- [INFERENCE] Arkham's "about a second" and Spider-Man's "Spidey Sense" both point to a long, telegraph-driven *reaction* window for crowd combat, with the warning appearing well before impact. That is a different job from a Sekiro-style tight *timing* window. Hawkeye can use both: a generous counter/dodge for crowds (telegraph lead time around 0.5–1.0 s) and a tight "perfect" window inside it that grants a bonus (slow-mo, a trick-arrow refill, focus). This split is my proposal, not a documented design from these games.
- [INFERENCE] Spider-Man protects the player with AI pacing (attack tokens, post-dodge idle timers, slower off-screen ranged fire), not only with i-frames. For Hawkeye, a melee token system plus a post-dodge enemy idle is probably worth more to perceived fairness than tuning i-frame counts.

### Gaps
- No developer-confirmed window for any target game. The Sekiro numbers are unsourced wiki data, and the Arkham number is a critic's estimate.

---

## 6. What did the God of War (2018) and Insomniac Spider-Man designers say publicly about responsiveness?

### Takeaway
Three GDC 2019 talks cover God of War (2018) combat and are verified to exist. Insomniac's Adam Noonchester gave a GDC AI postmortem on Spider-Man's combat pacing. None of the readable abstracts or write-ups contained frame numbers or direct statements about input responsiveness; that material, if present, is inside the talk videos, which were not watched.

### Cited Findings
- [SOURCE SAYS] GDC 2019, "Evolving Combat in 'God of War' for a New Perspective", Mihir Sheth (Sony Santa Monica Studio), with Jeet Shroff joining for Q&A. Programming/Design track. The abstract says the closer, player-controlled camera changed the combat experience, earlier series techniques no longer worked, and the talk covers the design and technical challenges of the new combat systems. — [GDC Vault](https://gdcvault.com/play/1026423/Evolving-Combat-in-God-of)
- [SOURCE SAYS] GDC 2019 talk on God of War gameplay design by Jason McDonald (Sony Santa Monica), who "shares his experiences leading the gameplay design". The write-up has no detail on responsiveness. — [Game Developer: video, redesigning combat for the new God of War](https://www.gamedeveloper.com/design/video-redesigning-combat-for-the-new-i-god-of-war-i-). The session title "Taking an Axe to 'God of War' Gameplay" and the related talk "Raising Atreus for Battle in 'God of War'" (Hayato Yoshidome) appeared in search results; only the Atreus page URL was seen: [GDC Vault: Raising Atreus for Battle](https://gdcvault.com/play/1025768/Raising-Atreus-for-Battle-in) (not opened).
- [SOURCE SAYS] Insomniac's Adam Noonchester (lead gameplay programmer) gave a GDC AI postmortem on Marvel's Spider-Man. It covers attacker tokens, post-dodge idle timers and the off-screen ranged delay that gives Spidey Sense more lead time. — [Game Developer](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-)
- [SOURCE SAYS] Bryan Intihar (Creative Director, Insomniac) discusses Spider-Man's moves in a Game Informer video. The page text only summarises a "sense of experimentation and improvisation" and has no transcript. — [Game Informer: How Combat Works in Spider-Man](https://gameinformer.com/b/features/archive/2018/04/11/how-combat-works-in-spider-man)
- [SOURCE SAYS, other developers on GoW] Leif Walter (Torn Banner): "Animation responses and input handling ensure that every action feels rewarding in itself". Tymon Smektała (Techland): "the action-reaction loop ruthlessly polished till it's absolutely golden". Christian Wohlwend (Naughty Dog): describes the hit freeze and notes that "Camera shake is also significantly reduced" in GoW, which he says trades impact for legibility. — [PlayStation Blog](https://blog.playstation.com/?p=370399)
- Jason de Heras (Respawn; former God of War III combat designer) posted breakdowns of God of War (2018)'s first boss fight as tweets, per search results. **Not opened**, and there is no GDC talk by him on GoW 2018 (search result only).

### Inferences
- [INFERENCE] The most valuable next step for real numbers is watching the Sheth and McDonald GDC 2019 talks (GDC Vault; free or member access may vary) and Noonchester's Spider-Man AI talk. Those are the only primary developer sources likely to hold cancel rules and timings.
- [INFERENCE] The design message that recurs across developer quotes is "action-reaction": hitstop on hit, an immediate hit reaction, and reduced camera shake for readability in a close third-person camera. For Hawkeye's over-the-shoulder camera, the God of War camera-legibility trade-off applies directly.

### Gaps
- No direct quote from a God of War (2018) or Insomniac Spider-Man combat designer about input latency, buffer size or cancel windows was found in readable text.
- Noclip documentaries and Game Maker's Toolkit episodes on these games were not reached within the research budget.

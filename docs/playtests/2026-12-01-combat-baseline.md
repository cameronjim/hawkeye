# Combat baseline, 2026-12-01 (phase C2 of docs/research/PLAN_COMBAT.md)

Cameron's first session with the combat overlay (`hawkeye.DebugCombat 2`, `hawkeye.DebugTokens 1`), standalone, East
Village, at `8aea89e`. Nothing in this build changes combat behaviour; the session was to check the plan's diagnoses on
screen. Difficulty was not recorded.

| Checked | Seen | What it means for the plan |
|---|---|---|
| A thug walking away while being punched | His state path read `Reposition > BackAway` | That is the gunner's retreat (a gunner crowded inside 300 cm backs off to 600 cm), not the melee ring the diagnosis led with. `BP_Thug`'s default weapon is the pistol, so most street thugs are gunners. C5 must cover the gunner first. The melee ring chain is still unobserved. |
| Punching a downed thug | Could not hit downed thugs this session | The "punching air registers" complaint did not reproduce. C4 stays, but it starts by finding the case that does (a ragdoll knockdown against a clip knockdown, a thug getting up). |
| Mashing light | Many `refused` lines | Confirmed: presses are dropped during her own swing. C10. |
| The `clip` line during strikes | Names the montages | Kate's strike montages do play on her main anim instance. Whether they show at full weight was not judged. |
| Tokens with two thugs | Two holders at once | Consistent with one melee and one ranged token, or with the budget of two; the weapons were not noted. |
| Alerting | A thug with his back turned is not alerted by the sound of the fight; hitting one thug leaves another oblivious when Kate is out of his sight | Confirmed, and it is the behaviour C8 replaces. Nothing in C1 or C3 touched alerting. C8 must not depend on thugs seeing each other or seeing Kate. |

The overlay drew and the console worked once in control of Kate (it does not open from a menu).

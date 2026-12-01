#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Combat/CombatTokenRules.h"
#include "Perception/AIPerceptionTypes.h"
#include "World/ThugCharacter.h"
#include "World/ThugTypes.h"
#include "World/ThugAim.h"
#include "ThugAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Hearing;
class UAISenseConfig_Sight;
class UHawkeyeThugTreeComponent;
class UStateTree;

/** Where a stimulus came from, so tests can drive the senses without a perception system. */
UENUM(BlueprintType)
enum class EStimulusKind : uint8
{
	Sight,
	Hearing
};

/**
 * Thug brain, split in two. The controller is the senses and the hands: perception, the archer's own sight
 * check, smoke and the clocks that move Calm, Suspicious and Alerted run on a 0.25 s think;
 * moving, aiming, the pistol's burst, the bow and the swing are actuators. ST_Thug (the pawn's ThugStateTree,
 * built headless by UHawkeyeThugTreeBuilder) is the one place that decides what he does: its conditions ask
 * Senses, its tasks call the actuators, and it ticks every frame on UHawkeyeThugTreeComponent.
 *
 * Patrol      Calm: PatrolPoints, waiting PatrolWaitSeconds at each
 * Investigate Suspicious: walk to the last stimulus, wait InvestigateSeconds, back to Calm
 * Attack      Alerted, by weapon. Every attack waits for a token from UCombatTokenSubsystem. Fists and Bat
 *             hold a place on a ring MeleeWaitRingDistance round her until granted one (or hold their ground
 *             facing her while she presses them), then wind up inside MeleeEngageRange, close to
 *             MeleeCloseDistance, and back off after MeleeSwingsBeforeBackOff swings. The gunner fires 3-shot
 *             bursts after a 0.8 s telegraph and ducks into cover after a burst or when aimed at; pressed, or
 *             with her inside CloseQuartersRange, he pistol-whips her instead. The archer draws for 1.2 s and
 *             looses with lead at the chest.
 * Cover       the gunner at a cover point (EQS_CoverPoints, or a C++ ring of candidates): hides, peeks for
 *             a burst, and relocates every RelocateSeconds.
 * Reposition  the gunner backing off to RetreatToDistance, facing her, when she is inside
 *             RetreatTriggerDistance and he has had his say; the archer zipping to another roof's grapple
 *             anchor when she is inside ArcherCloseRange.
 *
 * Alerted drops to Suspicious after LoseTargetSeconds with no perception. Going Alerted by his own senses
 * or a hit shouts to the crew: after SquadAlertDelay, thugs of his AlertGroup within SquadAlertRadius who can hear him
 * are Alerted on her too (UHawkeyeShoutSubsystem).
 */
UCLASS(Blueprintable, BlueprintType)
class HAWKEYE_API AThugAIController : public AAIController
{
	GENERATED_BODY()

public:
	AThugAIController();

	// --- Perception tuning ----------------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Sight", meta = (ClampMin = "0.0"))
	float SightRadius = 1500.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Sight", meta = (ClampMin = "0.0"))
	float LoseSightRadius = 1800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Sight", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float SightHalfAngleDegrees = 35.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Hearing", meta = (ClampMin = "0.0"))
	float HearingRange = 1200.f;

	// --- Behaviour tuning -----------------------------------------------------------------------

	/** Seconds the player must stay visible before Suspicious becomes Alerted. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.0"))
	float SightConfirmSeconds = 0.6f;

	/** Seconds spent at the stimulus location before giving up and going back to Calm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.0"))
	float InvestigateSeconds = 4.f;

	/** Seconds without perceiving the player before Alerted drops back to Suspicious. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.0"))
	float LoseTargetSeconds = 5.f;

	/**
	 * The gunner's base scatter cone, degrees (gameplay-semantics.md, "Ranged thug accuracy"; was a flat 4):
	 * her sideways speed and the air widen it, the difficulty scales it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.0"))
	float AimSpreadDegrees = HawkeyeThugAim::GunnerBaseConeDegrees;

	/** The archer's base scatter cone, degrees, widened and scaled like the gunner's. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0"))
	float ArcherAimConeDegrees = HawkeyeThugAim::ArcherBaseConeDegrees;

	/** Inside this the thug shoots instead of closing the distance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.0"))
	float EngageRange = 1200.f;

	// --- Gunner --------------------------------------------------------------------------------------

	/** The telegraph (0.8 s, pistol raised, glint) and the burst (3 shots 0.25 s apart). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner")
	FHawkeyeBurstClock Burst;

	/** Between the end of one burst and the next telegraph when he stays in the open, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float BurstPauseSeconds = 1.f;

	/** Shots since he last took cover that send him back to it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "1"))
	int32 ShotsBeforeCover = 3;

	/** How far he looks for a cover point, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float CoverSearchRadius = 800.f;

	/** At the cover point this long before he peeks, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float CoverHideSeconds = 1.2f;

	/** After this long at one cover point he moves to another, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float RelocateSeconds = 6.f;

	/** She inside this crowds him: once he has had his say (and she is not pressing him) he backs off, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float RetreatTriggerDistance = 300.f;

	/** Where he backs off to, cm from her (600 until 2026-12-01). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float RetreatToDistance = 450.f;

	/** She inside this (or pressing him) and he fights her hand to hand with the pistol whip, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float CloseQuartersRange = 180.f;

	/** After a pistol whip ends (or a stagger cancels it), this long before the next, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float PistolWhipCooldownSeconds = 1.5f;

	/** The longest a retreat lasts, arrived or not, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float RetreatMaxSeconds = 3.f;

	/** Her aim (camera forward while aiming or drawing) within this of his chest counts as aimed at him, degrees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Gunner", meta = (ClampMin = "0.0"))
	float AimedAtToleranceDegrees = 6.f;

	// --- Archer --------------------------------------------------------------------------------------

	/** He only fights when she is this close and in his line of sight, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0"))
	float ArcherAggroRange = 3000.f;

	/** The near edge of the band he keeps, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0"))
	float ArcherMinRange = 1500.f;

	/** The far edge of the band, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0"))
	float ArcherMaxRange = 2500.f;

	/** She closes inside this and he zips to another roof, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0"))
	float ArcherCloseRange = 800.f;

	/**
	 * Between one arrow and the next draw, seconds. Below 0 (the default) it is drawn each time from the
	 * difficulty's ArcherShotGapMin/MaxSeconds (1.5 to 2.5 s at Normal); 0 or more fixes it (tests).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer")
	float ArcherShotCooldownSeconds = -1.f;

	/** Between one relocation and the next, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0"))
	float ArcherRelocateCooldownSeconds = 5.f;

	/** The zip's speed, cm/s: the partner's grapple zip speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "1.0"))
	float ArcherZipSpeed = 1800.f;

	/** How far above her capsule centre he aims: the chest, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer")
	float ChestHeight = 30.f;

	/**
	 * Losing his line mid-draw: he holds up to 2.5 s and looses 0.1 s after she shows again inside
	 * ArcherHoldConeDegrees; after every shot, 0.6 s in which he cannot draw.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer")
	FHawkeyeArcherHoldClock ArcherHold;

	/** Half-angle round the held aim inside which her reappearing draws his shot, degrees. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float ArcherHoldConeDegrees = 12.f;

	/** How often the hold and the loose window are checked while either runs, seconds. Faster than Think. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Archer", meta = (ClampMin = "0.01", ClampMax = "0.1"))
	float ArcherHoldTickSeconds = 0.05f;

	// --- Squad ---------------------------------------------------------------------------------------

	/** After going Alerted, this long before his shout goes out, seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Squad", meta = (ClampMin = "0.0"))
	float SquadAlertDelay = 0.4f;

	/** Crewmates this close who can hear him are told, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Squad", meta = (ClampMin = "0.0"))
	float SquadAlertRadius = 1500.f;

	// --- Melee rush (Fists and Bat) --------------------------------------------------------------

	/** Walking speed while Alerted with a melee weapon, cm/s. Calm and Suspicious walk at the pawn's own speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float RushSpeed = 450.f;

	/** Inside this he commits: the swing's wind-up starts while he is still closing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeEngageRange = 250.f;

	/** How close he gets before he stops and lets the swing land, centre to centre. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeCloseDistance = 120.f;

	/** Seconds after a swing ends before the next can start. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeCooldownSeconds = 1.2f;

	/** Swings in a row before he steps back (2 until 2026-12-01). A stagger starts the count again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "1"))
	int32 MeleeSwingsBeforeBackOff = 3;

	/** How far he steps back after MeleeSwingsBeforeBackOff swings, facing her, cm (200 until 2026-12-01). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeBackOffDistance = 120.f;

	/** The longest a back-off lasts before he comes again, arrived or not. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeBackOffMaxSeconds = 1.5f;

	/** Without an attack token he waits on a ring this far from her, centre to centre, cm (300 until 2026-12-01). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeWaitRingDistance = 220.f;

	/**
	 * Places on the waiting ring are at least this far apart round her, degrees: 70 (40 before the group pass), wider
	 * than Normal's 60 degree separation between two attackers at once, so neighbours on the ring can both come.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float MeleeRingSeparationDegrees = 70.f;

	/** Waiting on the ring he does not stand parked: he shifts along it and feints in and out (ThugTypes.h). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee")
	FHawkeyeRingFidget RingFidget;

	/** Off for a boss (the fight sets it): he waits on his place, still, as he always did. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Thug|Melee")
	bool bFidgetOnRing = true;

	/** Granted a token, he gives it back if his swing has not started in this long (she ran), seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Melee", meta = (ClampMin = "0.0"))
	float MeleeStepInMaxSeconds = 1.5f;

	// --- Staying in the fight (gameplay-semantics.md, "Staying in the fight") ---------------------------

	/** He is pressed while his target has hit him within this many seconds (and is within PressedRadius). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Fight", meta = (ClampMin = "0.0"))
	float PressedMemorySeconds = 1.5f;

	/** He is pressed only while the target who hit him is this close, cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Fight", meta = (ClampMin = "0.0"))
	float PressedRadius = 250.f;

	/** How fast he turns to face his target when stopped or back-pedalling, degrees a second: a turn, never a snap. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Fight", meta = (ClampMin = "1.0"))
	float CombatTurnRateDegreesPerSecond = 540.f;

	/** How fast he walks while moving away facing his target (the melee back-off, the gunner's back-away), cm/s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Fight", meta = (ClampMin = "0.0"))
	float BackPedalSpeed = 200.f;

	/** A downed target is circled at this distance, cm: nothing new is started on her (a swing under way finishes). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.0"))
	float StandOffDistance = 450.f;

	/** Degrees a second he walks round a downed target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour")
	float StandOffOrbitDegreesPerSecond = 18.f;

	/** How often the senses run. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Behaviour", meta = (ClampMin = "0.01"))
	float ThinkIntervalSeconds = 0.25f;

	/** Loudness at or above which a heard noise counts as a gunshot and alerts immediately. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug|Hearing", meta = (ClampMin = "0.0"))
	float GunshotLoudnessThreshold = 2.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Thug")
	TObjectPtr<UAIPerceptionComponent> ThugPerception;

	/** Runs ST_Thug every frame. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Thug")
	TObjectPtr<UHawkeyeThugTreeComponent> StateTreeComponent;

	/** The tree for a pawn that names none (a thug spawned from C++): ST_Thug, the asset BP_Thug names. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Thug")
	TSoftObjectPtr<UStateTree> DefaultStateTree;

	// --- Senses ----------------------------------------------------------------------------------------

	/**
	 * The one entry point for a stimulus. The perception callback funnels into this, and tests call it
	 * directly so the senses are exercisable without a perception system.
	 *
	 * Loudness is only meaningful for Hearing; a value at or above GunshotLoudnessThreshold is
	 * treated as a gunshot and alerts the thug on the spot.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void ReportStimulus(EStimulusKind Kind, FVector Location, bool bSuccessful, float Loudness = 1.f);

	/** One step of the senses and their clocks, DeltaSeconds long. Called on a timer; tests call it directly. */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void Think(float DeltaSeconds);

	/** One fact about the moment, for ST_Thug's conditions (FHawkeyeThugSenseCondition). */
	bool Senses(EThugSense Sense) const;

	UFUNCTION(BlueprintPure, Category = "Thug")
	AThugCharacter* GetThug() const;

	UFUNCTION(BlueprintPure, Category = "Thug")
	EThugAlertState GetAlertState() const;

	/** Last place a stimulus came from; where a Suspicious thug walks to. */
	UFUNCTION(BlueprintPure, Category = "Thug")
	FVector GetLastStimulusLocation() const { return LastStimulusLocation; }

	/** The pawn the thug is attacking while Alerted, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Thug")
	AActor* GetTarget() const { return TargetActor; }

	/** The active ST_Thug states, root first ("Thug", "Attack", "Melee", "HoldRing"); empty with no tree running. */
	TArray<FName> GetActiveStatePath() const;

	/** Seconds of the melee cooldown left before he may ask for a token again. */
	float GetMeleeCooldownRemaining() const { return MeleeCooldownRemaining; }

	/** Points him at Target, as a sighting would. A hit from the player does this too. */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void SetTarget(AActor* Target) { TargetActor = Target; }

	/**
	 * Keeps his relocations (the archer's zip to an anchor) on the ground he was put on: a landing more than Radius
	 * (flat) from Centre, or, with Ground set, a landing whose floor is not Ground, is never picked. Radius 0 clears
	 * it. A crime leashes its thugs to its spot (UCrimeDefinition::LeashRadius), so a rooftop crime's archer zips
	 * about his own roof and never to another one she cannot walk to.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void SetLeash(const FVector& Centre, float Radius, AActor* Ground = nullptr);

	UFUNCTION(BlueprintPure, Category = "Thug")
	bool IsLeashed() const { return LeashRadius > 0.f; }

	/** True when a relocation may land at Landing (always, unleashed). Ground is checked by a trace down. */
	bool IsInsideLeash(const FVector& Landing) const;

	/**
	 * Off: the think timer stops, he stands where he is (ST_Thug's Stunned), and perception is ignored. For
	 * scripted moments and the screenshot pass. On: the senses pick up where they left off.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void SetThinkingEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Thug")
	bool IsThinkingEnabled() const { return bThinkingEnabled; }

	/**
	 * A side challenge is running nearby (UChallengeSubsystem): he drops to Calm, lets go of his target,
	 * and neither sees, hears, nor takes a shout about anyone until cleared. He keeps patrolling.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void SetPacified(bool bInPacified);

	UFUNCTION(BlueprintPure, Category = "Thug")
	bool IsPacified() const { return bPacified; }

	/** True for a Hawkeye character who is downed or dead: no one attacks her. */
	static bool IsTargetDown(const AActor* Target);

	// --- Trick arrow states (claude-docs/gameplay-semantics.md, "trick arrows") ------------------

	/** Putty: while held he does nothing at all, not even think. AHeldEffect sets and clears it. */
	UFUNCTION(BlueprintCallable, Category = "Thug|Trick Arrows")
	void SetHeld(bool bInHeld);

	UFUNCTION(BlueprintPure, Category = "Thug|Trick Arrows")
	bool IsHeld() const { return bHeld; }

	/** EMP: his pistol will not fire for Seconds. A longer jam already running is kept. */
	UFUNCTION(BlueprintCallable, Category = "Thug|Trick Arrows")
	void Jam(float Seconds);

	UFUNCTION(BlueprintPure, Category = "Thug|Trick Arrows")
	bool IsJammed() const { return JamRemaining > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Thug|Trick Arrows")
	float GetJamRemaining() const { return JamRemaining; }

	/**
	 * Smoke: true while he stands in a cloud, his line of sight to the player runs through one, or
	 * the player is crouched inside one. He cannot see, so he neither confirms a sighting nor
	 * attacks; he loses the target after LoseTargetSeconds like any other time he cannot see her.
	 */
	UFUNCTION(BlueprintPure, Category = "Thug|Trick Arrows")
	bool IsBlinded() const { return bBlinded; }

	/** Re-checks IsBlinded against the smoke clouds. Think runs it; public for tests. */
	UFUNCTION(BlueprintCallable, Category = "Thug|Trick Arrows")
	void UpdateBlinded();

	/** True for a character crouched inside a smoke cloud: undetectable by sight or sound. */
	static bool IsHiddenInSmoke(const AActor* Actor);

	/**
	 * Any hit that cost him health: a burst or a draw in progress is broken, and a hit from his target is remembered
	 * (EThugSense::Pressed). The thug calls it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thug")
	void NotifyDamaged(AActor* By);

	/** A hit from By reached his damage path (a stagger included): remembered when By is his target, for Pressed. */
	void NotifyHitBy(AActor* By);

	/**
	 * He was staggered (or knocked down): the swing count toward the back-off starts again. No cooldown is set: he may
	 * ask for his turn as soon as the stagger ends. The thug calls it.
	 */
	void NotifyStaggered(AActor* By);

	/** Swings finished since he last stepped back (or was staggered). */
	int32 GetSwingsSinceBackOff() const { return SwingsSinceBackOff; }

	/** Seconds of the pistol whip's cooldown left. */
	float GetPistolWhipCooldownRemaining() const { return PistolWhipCooldownRemaining; }

	/**
	 * A crewmate's shout reached him (UHawkeyeShoutSubsystem): he becomes Alerted with Target as his own and Where as the
	 * last place she was, and does not shout in his turn. False, and nothing changes, when he cannot be told (CanBeTold).
	 */
	bool ReceiveShout(AActor* Target, FVector Where, AThugCharacter* From);

	/** Whether a shout can reach him: alive, thinking, not pacified, not limp or incapacitated, and not Alerted already. */
	bool CanBeTold() const;

	/** Sends his shout now, as a hit does: a pending one goes out, else one is made, unless he shouted in this alert. */
	void ShoutNow();

	/** Seconds until his shout goes out; below 0 when none is pending. */
	UFUNCTION(BlueprintPure, Category = "Thug|Squad")
	float GetShoutRemaining() const;

	/** Whether he has shouted (or has one pending) in this alert. */
	bool HasShouted() const { return bHasShouted; }

	/** Whether this alert came from a crewmate's shout rather than his own senses. */
	bool WasAlertedByShout() const { return bAlertedByShout; }

	// --- What ST_Thug is doing (read from its active states) --------------------------------------

	/** The top-level state ST_Thug is in. */
	UFUNCTION(BlueprintPure, Category = "Thug|Modes")
	EThugMode GetMode() const;

	/** True while his target is a downed or dead player: he circles instead of attacking. */
	UFUNCTION(BlueprintPure, Category = "Thug|Behaviour")
	bool IsStandingOff() const;

	/** Open, Covering (hiding or changing cover) or Peeking (stepping out for a burst). */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	EGunnerPhase GetGunnerPhase() const;

	/** True while the gunner backs away from her. */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	bool IsRetreating() const;

	/** True while the archer is on his zip to another roof. */
	UFUNCTION(BlueprintPure, Category = "Thug|Archer")
	bool IsZipping() const;

	// --- Gunner ----------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	bool IsTelegraphing() const { return Burst.IsTelegraphing(); }

	/** Seconds the raised pistol has been up, below 0 when it is not raised. */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	float GetTelegraphElapsed() const { return Burst.IsTelegraphing() ? Burst.GetElapsed() : -1.f; }

	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	bool IsBursting() const { return Burst.IsActive(); }

	/**
	 * Kate parried the raised pistol: the burst's first shot is deflected (fires nothing). Only while the
	 * telegraph is showing; false otherwise. The rest of the burst comes as usual.
	 */
	UFUNCTION(BlueprintCallable, Category = "Thug|Gunner")
	bool DeflectFirstShot();

	/** A parry is waiting to take the burst's first shot. */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	bool IsFirstShotDeflected() const { return bDeflectNextShot; }

	/** Shots a parry has deflected. */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	int32 GetDeflectedShots() const { return DeflectedShots; }

	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	bool HasCoverPoint() const { return bHasCover; }

	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	FVector GetCoverPoint() const { return CoverPoint; }

	/** Where his last back-away went. */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	FVector GetRetreatGoal() const { return RetreatGoal; }

	/** True when the player was aiming at him at the last think. */
	UFUNCTION(BlueprintPure, Category = "Thug|Gunner")
	bool IsAimedAt() const { return bAimedAt; }

	/**
	 * The nearest point within CoverSearchRadius that the line from Threat does not reach, through
	 * the pawn's CoverQuery (EQS) when there is one and the EQS manager exists, otherwise rings of
	 * candidates in C++. Points within 200 cm of Avoid (the cover he is leaving) are skipped.
	 */
	bool FindCoverPoint(const FVector& Threat, FVector& OutPoint, const FVector* Avoid = nullptr) const;

	// --- Ranged aim (gameplay-semantics.md, "Ranged thug accuracy") -----------------------------------

	/** Takes one look at the target for the tracking lag (the fast timer calls it; public for tests). */
	void RecordTargetSample();

	/** What he has seen of the target lately. */
	const FHawkeyeTargetTrack& GetTargetTrack() const { return TargetTrack; }

	/**
	 * Where a shot from From at ProjectileSpeed (0 for the pistol) with a BaseConeDegrees cone goes at the
	 * target now: the lagged lead, the cone, the forced miss after a jink. Logs a forced miss.
	 */
	FHawkeyeRangedAim ComputeRangedAim(const FVector& From, float ProjectileSpeed, float BaseConeDegrees);

	/** Shots sent wide on purpose because she jinked. */
	UFUNCTION(BlueprintPure, Category = "Thug|Ranged")
	int32 GetForcedMisses() const { return ForcedMisses; }

	/** The gap before an archer's next draw, from his last release, s. */
	UFUNCTION(BlueprintPure, Category = "Thug|Archer")
	float GetNextArcherGapSeconds() const { return NextArcherGapSeconds; }

	/** Picks the gap before his next draw (ArcherShotCooldownSeconds, or the difficulty's range). Each release and broken draw calls it. */
	void RollArcherGap();

	/** Replaces the aim scatter stream so a test gets the same shots every run. */
	void SetAimRandomStream(const FRandomStream& InStream) { AimStream = InStream; }

	// --- Archer ----------------------------------------------------------------------------------------

	/** Where his last zip lands. */
	UFUNCTION(BlueprintPure, Category = "Thug|Archer")
	FVector GetZipEnd() const { return ZipLanding; }

	/** Arrows this archer has loosed. */
	UFUNCTION(BlueprintPure, Category = "Thug|Archer")
	int32 GetArrowsLoosed() const;

	/** True while he holds a draw with no line, waiting for her to show. */
	UFUNCTION(BlueprintPure, Category = "Thug|Archer")
	bool IsHoldingDraw() const { return ArcherHold.IsHolding(); }

	/** True in the LooseSeconds after a shot: he cannot draw. */
	UFUNCTION(BlueprintPure, Category = "Thug|Archer")
	bool IsInLooseWindow() const { return ArcherHold.IsLoose(); }

	/** One step of the hold and the loose window. The fast timer calls it; public for tests. */
	UFUNCTION(BlueprintCallable, Category = "Thug|Archer")
	void TickArcherHold(float DeltaSeconds);

	// --- Rules (pure, tested) ------------------------------------------------------------------------

	/** Whether a view from ViewLocation along ViewDirection points within ToleranceDegrees of Point. */
	static bool IsAimedAtPoint(const FVector& ViewLocation, const FVector& ViewDirection, const FVector& Point,
		float ToleranceDegrees);

	/**
	 * Where to aim an arrow of ProjectileSpeed from From so it meets a target at TargetLocation moving
	 * at TargetVelocity: the intercept point, raised by the drop gravity (GravityZ, negative) causes
	 * over the flight. Falls back to the target itself when no intercept exists.
	 */
	static FVector ComputeLeadAimPoint(const FVector& From, const FVector& TargetLocation, const FVector& TargetVelocity,
		float ProjectileSpeed, float GravityZ);

	/** Hold, step back, approach or relocate for an archer Distance (2D) from his target. */
	static EArcherRangeAction ChooseArcherRangeAction(float Distance, float CloseRange, float MinRange, float MaxRange);

	/**
	 * The gunner's retreat: true when Player is inside TriggerDistance (2D) of Thug, with OutGoal
	 * RetreatDistance from Player on the line from her through him.
	 */
	static bool ComputeRetreatGoal(const FVector& Thug, const FVector& Player, float TriggerDistance, float RetreatDistance,
		FVector& OutGoal);

	/**
	 * The rate an archer's bow counts its draw at so that a bow whose full draw is FullDrawSeconds
	 * reaches it in WantedSeconds (the difficulty's 1.5 / 1.2 / 1.0). Pure.
	 */
	static float ComputeArcherDrawRate(float FullDrawSeconds, float WantedSeconds)
	{
		return FullDrawSeconds > 0.f ? FullDrawSeconds / FMath::Max(WantedSeconds, 0.1f) : 1.f;
	}

	/** A copy of Attack with the difficulty's thug damage multiplier on it. */
	FHawkeyeMeleeAttack ScaleAttackForDifficulty(const FHawkeyeMeleeAttack& Attack) const;

	/** Swings started in this thug's life: the heavy alternates bash and bat on it. */
	int32 GetSwingsStarted() const { return SwingsStarted; }

	/**
	 * Where his eyes are and look, for perception's sight. Alerted: along his aim (the control rotation).
	 * Otherwise along his body, pitched by LookPitch: this controller never ticks, so the control rotation
	 * does not follow a patrolling body, and a cone left on it looked where he spawned facing.
	 */
	virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;

	// --- Actuators: ST_Thug's tasks act through these -------------------------------------------------

	/**
	 * MoveToActor / MoveToLocation with the failure reported. A goal off the navmesh (she hangs off
	 * a ledge, lands a zip by a parapet, is down against a wall) is walked to its nearest navigable
	 * point within SnapExtent; with none, or no path from where he stands, he holds position and it
	 * is logged at Verbose. Only a world with no navigation data at all warns (once per controller):
	 * that is a missing NavMeshBoundsVolume, not a bad goal. True when a move was started.
	 */
	bool RequestMoveToActor(AActor* Goal, float AcceptanceRadius);
	bool RequestMoveToLocation(const FVector& Goal, float AcceptanceRadius, const FVector& SnapExtent = NarrowNavSnap,
		const TCHAR* GoalName = nullptr);

	/** How far a move goal is snapped onto the navmesh: 2 m for most, 3 m for cover, circling, noises and her. */
	static inline const FVector NarrowNavSnap = FVector(200.f, 200.f, 250.f);
	static inline const FVector WideNavSnap = FVector(300.f, 300.f, 300.f);

	/** Close enough to a move goal to count as there, cm. */
	static constexpr float ArriveDistance = 90.f;

	/**
	 * Turns a stopped thug to face ToTarget at once. For what is not his target (a noise, a patrol point's look);
	 * his target is turned to at CombatTurnRateDegreesPerSecond (TurnToward). Only ever called when he is not
	 * moving: while he is, the movement component orients him along his own velocity so the walk cycle points the
	 * way he is going.
	 */
	static void FaceTarget(APawn* Thug, const FVector& ToTarget);

	/** Yaw CurrentYaw turned toward WantedYaw by at most MaxStepDegrees, the short way round. Pure. */
	static float StepYawToward(float CurrentYaw, float WantedYaw, float MaxStepDegrees);

	/** Turns him toward Direction (flat) by CombatTurnRateDegreesPerSecond for DeltaSeconds: a turn, never a snap. */
	void TurnToward(const FVector& Direction, float DeltaSeconds);

	/** TurnToward his target. */
	void TurnTowardTarget(float DeltaSeconds) { TurnToward(GetToTarget(), DeltaSeconds); }

	/** He faces his target within ToleranceDegrees (flat). False without one. */
	bool IsFacingTarget(float ToleranceDegrees) const;

	/**
	 * A swing or a whip starts only when he faces her within this, degrees: the contact plan whiffs a strike that
	 * starts further round than its MaxTurnDegrees (75 for a thug's), so the wind-up waits for the turn.
	 */
	static constexpr float SwingFacingToleranceDegrees = 45.f;

	/** From him to his target, or zero without one. */
	FVector GetToTarget() const;

	/** Stops and turns toward his target for DeltaSeconds. */
	void HoldStillFacingTarget(float DeltaSeconds);

	/**
	 * Pressed: holds his ground turned to her. He steps in only when she is beyond Reach and still inside
	 * PressedRadius (never out after her), otherwise stands and turns.
	 */
	void HoldGroundFacingTarget(float DeltaSeconds, float Reach);

	/** How far his next swing reaches (its Range), cm. */
	float GetNextSwingReach() const;

	/**
	 * Back-pedal on: the movement no longer turns him to his path (bOrientRotationToMovement off), so a move away
	 * keeps him facing the way the caller turns him (TurnTowardTarget), and he walks at BackPedalSpeed. Off gives the
	 * movement back its turning and his usual speed (ApplyMoveSpeed).
	 */
	void SetBackPedal(bool bOn);

	bool IsBackPedalling() const { return bBackPedal; }

	/** False when he has no patrol points. */
	bool HasPatrolRoute() const;

	/** Walks toward the current patrol point; true once he is standing on it. */
	bool WalkToPatrolPoint();

	/** Waiting on a patrol point that says which way to look (a gunner over a hall): turns and pitches his gaze to it. */
	void LookFromPatrolPoint();

	/** Done waiting: the next patrol point, gaze level again. */
	void NextPatrolPoint();

	/** Sets the gaze pitch perception looks along while he is not Alerted. */
	void SetLookPitch(float Pitch) { LookPitch = Pitch; }

	/** Standing on the noise (or facing it) with nothing to show for it: after InvestigateSeconds he goes back to Calm. */
	void AdvanceInvestigation(float DeltaSeconds);

	/** Points his aim (the control rotation the weapons trace along) at his target. */
	void AimAtTarget();

	/** RushSpeed while Alerted with a melee weapon, the pawn's own walking speed otherwise. */
	void ApplyMoveSpeed();

	/** Drops the burst and the draw and gives back his token. */
	void StandDown(const TCHAR* Why);

	/** Asks for (or renews) a Kind token on the target (gameplay-semantics.md, "Attack tokens"). */
	FHawkeyeTokenGrant RequestAttackToken(EHawkeyeAttackKind Kind, bool bReady);

	/** Gives back his token, if he holds one, and leaves the queue. */
	void ReleaseAttackToken();

	/** His attack will land DesiredDelaySeconds from now: the delay to use, kept clear of other blows due on her. */
	float ScheduleAttackImpact(float DesiredDelaySeconds);

	/**
	 * Walks to the spot SlotYaw round the target at Radius (re-pathing at most every RingRepathSeconds, counted in
	 * RepathRemaining) and faces her: the stand-off's orbit and a melee thug waiting for a token.
	 */
	void CircleTarget(float DeltaSeconds, float Radius, float SlotYaw, float& RepathRemaining, const TCHAR* GoalName);

	/** Without a token: to his place on the ring round her (spread from the others waiting), facing her. */
	void WaitOnRing(float DeltaSeconds, float& RepathRemaining);

	/** The spot CircleTarget last walked him to (his place on the ring, or the stand-off's circle). */
	FVector GetCircleSpot() const { return CircleSpot; }

	/** The gunner's clocks that run while he fights: the pause between bursts, and the lease on his token mid-burst. */
	void TickGunnerClocks(float DeltaSeconds);

	/** True while the pause after his last burst runs. */
	bool IsBurstPaused() const { return BurstPauseRemaining > 0.f; }

	/** Jammed with the pistol up: lowers it, logged once a jam. */
	void HoldFireJammed();

	/** With a ranged token: raises the pistol, glint on, for a telegraph no shorter than the token's minimum. */
	bool StartBurst();

	/** Runs the burst on, firing the shots that came due. True once its last shot is gone (token back, pistol down). */
	bool AdvanceBurst(float DeltaSeconds);

	/** Stops a burst in progress: glint off, pistol down. */
	void CancelBurst(const TCHAR* Why);

	/** Picks a cover point away from the target and goes to it. False (and stays out) when there is none. */
	bool BeginCover(const TCHAR* Why, const FVector* Avoid = nullptr);

	/** Back behind cover after a peek: the shot count toward the next cover starts again. */
	void ResetShotsSinceCover() { ShotsSinceCover = 0; }

	/** At or on the way to his cover point: the cover clock runs, the pistol is down. */
	void HoldCover(float DeltaSeconds);

	/** No other cover to move to: this one counts as fresh again. */
	void RestartCoverClock() { CoverElapsed = 0.f; }

	/** The nearest spot beside CoverPoint with a line on the target, or CoverPoint itself. */
	FVector FindPeekPoint() const;

	/** Starts backing off to RetreatToDistance from her. False when she is not inside RetreatTriggerDistance. */
	bool BeginBackAway();

	/** True once the back-away has ended: far enough, there, or RetreatMaxSeconds (Elapsed) gone. Stops him. */
	bool FinishBackAway(float Elapsed);

	/** Inside ArcherMinRange, not drawing and standing: a few steps back on his roof. True when he set off. */
	bool StepBackFromTarget();

	/** Points the bow at where she will be when the arrow arrives; the aim point. */
	FVector AimBow();

	/** A clear line from his eyes to her chest. */
	bool HasLineToTarget() const;

	/** True once the gap since his last arrow (or broken draw) is over. */
	bool IsArcherGapOver() const;

	/** With a ranged token: starts the draw, its length from the difficulty and never shorter than the token's minimum. */
	bool StartArcherDraw();

	/** True while the bow is being drawn. */
	bool IsDrawingBow() const;

	/** True once the draw is full. */
	bool IsDrawFull() const;

	/** Looses a full draw at her now: lagged, led, scattered. */
	void LooseAtTarget();

	/** She went out of his line mid-draw: hold the draw where it points (ArcherHold). */
	void BeginArcherHold(const FVector& AimPoint);

	/** Lets the string down without shooting. */
	void CancelArcherDraw(const TCHAR* Why);

	/** The anchor whose landing is best for the band; false when there is none. Starts the relocation cooldown either way. */
	bool FindArcherRoof(FVector& OutLanding);

	/** Lifts off for a zip: no draw, no walking. */
	void BeginZip();

	/** Down on the new roof. */
	void EndZip();

	/** Counts the cooldown after a swing down. */
	void TickMeleeCooldown(float DeltaSeconds);

	/** Off cooldown, not swinging and on the ring: may be granted a melee token. */
	bool IsReadyToSwing(float Distance) const;

	/** Starts the next swing of his set, its wind-up no shorter than Token's minimum. True when it started. */
	bool StartSwing(const FHawkeyeTokenGrant& Token, float Distance);

	/** Gives back his token, counts a finished swing and starts the cooldown. */
	void FinishSwing();

	/**
	 * Steps back MeleeBackOffDistance from her, back-pedalling. False (and the swing count starts again) with nowhere
	 * to stand. With no navigation system at all (a test world) the goal is used as it is.
	 */
	bool StartBackOff();

	/** The back-off is over: the swing count starts again, the back-pedal ends. */
	void EndBackOff();

	/** Where the last back-off went, and how many he has started. */
	FVector GetBackOffGoal() const { return BackOffGoal; }
	int32 GetBackOffsStarted() const { return BackOffsStarted; }

	/** The point Distance further from Target than Thug, on the flat line from her through him. Pure. */
	static FVector ComputeBackOffGoal(const FVector& Thug, const FVector& Target, float Distance);

	// --- The gunner's pistol whip (gameplay-semantics.md, "Staying in the fight") ----------------------

	/** Counts the pistol whip's cooldown down. */
	void TickPistolWhipCooldown(float DeltaSeconds);

	/** Off the whip's cooldown, not swinging, and she is inside CloseQuartersRange: may be granted a melee token. */
	bool IsReadyToWhip(float Distance) const;

	/** True while his melee component swings the pistol whip. */
	bool IsWhipping() const;

	/** With a melee token: lowers the pistol and starts the whip, its wind-up no shorter than Token's minimum. */
	bool StartPistolWhip(const FHawkeyeTokenGrant& Token, float Distance);

	/** The whip is over: token back, its cooldown on, and it counts as his say for the back-away. */
	void FinishPistolWhip();

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	/** Timer body. */
	void TickThink();

	void ReportMoveResult(EPathFollowingRequestResult::Type Result, const FString& GoalDescription);
	/** Stops and logs, at Verbose, why the move to Goal was not started. */
	void HoldPosition(const FVector& Goal, const TCHAR* Why, const TCHAR* GoalName);
	/** True when there is a complete navmesh path from the pawn to Point (always true without navigation data). */
	bool IsReachable(const FVector& Point) const;

	/** One shot at TargetActor through the thug's weapon, scattered by AimSpreadDegrees. */
	void FireAtTarget();

	/** Looses the draw at Target now (a normal full draw, or a held one she stepped back into). */
	void LooseArcherDraw(const FVector& AimPoint, const TCHAR* Why);

	/** Runs TickArcherHold every ArcherHoldTickSeconds while a hold or a loose window is on. */
	void StartArcherHoldTimer();
	void TickArcherHoldTimer();

	/** The archer's own sight: she is within ArcherAggroRange and nothing is in the way. Think runs it. */
	void UpdateArcherSight();

	/** The gunner's read of whether she is aiming at him. Think runs it. */
	void UpdateAimedAt();

	/** Hands his shout to the world's shout subsystem, which owns it from here. */
	void QueueShout();

	/** A clear line from this pawn's eyes to Point, ignoring IgnoreActor. */
	bool HasLineTo(const FVector& Point, const AActor* IgnoreActor) const;

	/** The player's pawn, for the archer's sight when no target is set yet. */
	APawn* FindPlayerPawn() const;

	/** Where on Target he aims and looks: ChestHeight above her capsule centre, the centre itself crouched. */
	FVector GetAimPointOn(const AActor* Target) const;

	/** The navmesh is built at BeginPlay; a failed move in this many seconds after start is not reported. */
	static constexpr double NavigationGraceSeconds = 10.0;

	/** World seconds. */
	double GetNowSeconds() const;

	/** The EQS half of FindCoverPoint. False when there is no query or no manager, or nothing passed. */
	bool FindCoverPointEqs(FVector& OutPoint, const FVector* Avoid) const;

	/** The C++ half: three rings of twelve candidates, kept where the line from Threat is blocked. */
	bool FindCoverPointRing(const FVector& Threat, FVector& OutPoint, const FVector* Avoid) const;

	/** The archer may relocate: off cooldown, and not holding a draw or in the loose window after one. */
	bool CanArcherRelocate() const;

	/** True while ST_Thug has State on its active path. */
	bool IsInState(FName State) const;

	void SetState(EThugAlertState NewState);

	UPROPERTY(Transient)
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY(Transient)
	TObjectPtr<UAISenseConfig_Hearing> HearingConfig;

	UPROPERTY(Transient)
	TObjectPtr<AActor> TargetActor = nullptr;

	UPROPERTY(Transient)
	FVector LastStimulusLocation = FVector::ZeroVector;

	/** Index into the thug's PatrolPoints. */
	UPROPERTY(Transient)
	int32 PatrolIndex = 0;

private:
	/** True while the player is inside the sight cone right now and nothing blinds him. */
	bool bSeesTarget = false;

	/** What perception last said about the player, before smoke is taken into account. */
	bool bPerceivesTarget = false;

	/** Where the player was last seen (or glimpsed through smoke); the far end of the smoke check. */
	FVector LastSightLocation = FVector::ZeroVector;
	bool bHasSightLocation = false;

	bool bHeld = false;
	bool bBlinded = false;
	bool bPacified = false;
	float JamRemaining = 0.f;

	float SeenSeconds = 0.f;
	float UnseenSeconds = 0.f;
	float InvestigateElapsed = 0.f;

	/** Latches after the first failed move so a broken navmesh logs once, not four times a second. */
	bool bLoggedMoveFailure = false;

	bool bThinkingEnabled = true;

	/** Melee: swings since he last stepped back, every swing started, and the cooldown after the last. */
	int32 SwingsSinceBackOff = 0;
	int32 SwingsStarted = 0;
	float MeleeCooldownRemaining = 0.f;
	FVector BackOffGoal = FVector::ZeroVector;
	int32 BackOffsStarted = 0;
	FVector CircleSpot = FVector::ZeroVector;

	/** Staying in the fight: who last hit him and when (world seconds), and when she came inside his crowd distance. */
	TWeakObjectPtr<AActor> LastHitBy;
	double LastHitSeconds = -1000.0;
	double CrowdedSinceSeconds = -1.0;
	double LastWhipFinishedSeconds = -1000.0;
	float PistolWhipCooldownRemaining = 0.f;

	/** Back-pedalling, and what the movement's orient-to-movement was before it. */
	bool bBackPedal = false;
	bool bOrientBeforeBackPedal = true;

	/** Keeps CrowdedSinceSeconds: set when she comes inside RetreatTriggerDistance, cleared when she leaves it. Think runs it. */
	void UpdateCrowdedClock();

	/** The facts behind Pressed and HadHisSay. */
	bool IsPressed(float Distance) const;
	bool HasHadHisSay() const;

	/** The pawn's own MaxWalkSpeed, read at possession; the rush speed is laid over it. */
	float BaseWalkSpeed = 300.f;

	/** Gunner: shots toward the next cover, the pause after a burst, the cover point he holds and how long. */
	int32 ShotsSinceCover = 0;
	float BurstPauseRemaining = 0.f;
	bool bHasCover = false;
	FVector CoverPoint = FVector::ZeroVector;
	float CoverElapsed = 0.f;
	bool bAimedAt = false;
	bool bLoggedJamHold = false;
	bool bDeflectNextShot = false;
	int32 DeflectedShots = 0;
	/** A failed cover search is not repeated before this world time. */
	double NextCoverSearchSeconds = -1.0;
	FVector RetreatGoal = FVector::ZeroVector;

	/** Ranged aim state. */
	FHawkeyeTargetTrack TargetTrack;
	FRandomStream AimStream;
	/** The ring fidget's rolls: its own stream, so the ranged aim's sequence is the same as before. */
	FRandomStream FidgetStream;
	FTimerHandle TrackTimerHandle;
	int32 ForcedMisses = 0;
	float NextArcherGapSeconds = 0.f;

	/** Starts (or stops) the fast look at the target a gunner or an archer keeps for his aim. */
	void UpdateTrackTimer();

	/** Archer state. */
	double LastArrowSeconds = -100.0;
	double LastRelocateSeconds = -100.0;
	FVector ZipLanding = FVector::ZeroVector;
	bool bLoggedNoAnchor = false;
	/** SetLeash: where his relocations must land. Radius 0 is no leash. */
	FVector LeashCentre = FVector::ZeroVector;
	float LeashRadius = 0.f;
	TWeakObjectPtr<AActor> LeashGround;
	/** Where the held draw points: the last aim before she went out of his line. */
	FVector HeldAimPoint = FVector::ZeroVector;
	FTimerHandle ArcherHoldTimerHandle;

	/** A waiting look's pitch (a gunner over a hall looks down at it); 0 walking and once not calm. */
	float LookPitch = 0.f;

	/** Senses back on (thinking, a challenge over): what perception already sees counts now, not at its next change. */
	void ResyncPerception();

	/** Squad shout: whether he has made his one in this alert, and whether this alert was a crewmate's shout. */
	bool bHasShouted = false;
	bool bAlertedByShout = false;

	FTimerHandle ThinkTimerHandle;
};

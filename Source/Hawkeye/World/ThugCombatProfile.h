#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatTuning.h"
#include "Combat/MeleeComponent.h"
#include "ThugCombatProfile.generated.h"

class AThugAIController;
class AThugCharacter;

/**
 * One kind of thug's fight tuning. Every property has the name and type of the AThugCharacter or AThugAIController
 * property it sets (the profile copies by name onto both), so the meaning of each is there. The defaults here are never
 * used: an asset's values come from a capture of the thug's class or from Tools/Data/Combat/tuning.json.
 */
USTRUCT(BlueprintType)
struct HAWKEYE_API FThugCombatTuning
{
	GENERATED_BODY()

	// --- His attacks (AThugCharacter) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	FHawkeyeMeleeAttack FistsAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	FHawkeyeMeleeAttack BatAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	FHawkeyeMeleeAttack ShieldBashAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	FHawkeyeMeleeAttack HeavySwingAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	FHawkeyeMeleeAttack PistolWhipAttack;

	// --- Being hit (AThugCharacter) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float StaggerSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float HitShoveSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float HeavyHitShoveSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeavyReactionWeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float KnockdownSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float KnockdownLaunchSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float GetUpSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0.0"))
	float GetUpBlendSeconds = 0.f;

	// --- The daze (AThugCharacter) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daze", meta = (ClampMin = "0.0"))
	float DazeSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daze", meta = (ClampMin = "0.0"))
	float DazeGuardSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daze", meta = (ClampMin = "0.0"))
	float PostDazeLockoutSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daze", meta = (ClampMin = "1"))
	int32 DazeHitsNeeded = 1;

	// --- The melee fight (AThugAIController) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float RushSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeEngageRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeCloseDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeCooldownSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0"))
	int32 MeleeSwingsBeforeBackOff = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeBackOffDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeBackOffMaxSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeWaitRingDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeRingSeparationDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.0"))
	float MeleeStepInMaxSeconds = 0.f;

	// --- The gunner (AThugAIController) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float EngageRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float BurstPauseSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0"))
	int32 ShotsBeforeCover = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float RetreatTriggerDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float RetreatToDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float RetreatMaxSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float CloseQuartersRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner", meta = (ClampMin = "0.0"))
	float PistolWhipCooldownSeconds = 0.f;

	// --- Staying in the fight (AThugAIController) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fight", meta = (ClampMin = "0.0"))
	float PressedMemorySeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fight", meta = (ClampMin = "0.0"))
	float PressedRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fight", meta = (ClampMin = "0.0"))
	float CombatTurnRateDegreesPerSecond = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fight", meta = (ClampMin = "0.0"))
	float BackPedalSpeed = 0.f;

	// --- Noticing and telling the others (AThugAIController) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Alert", meta = (ClampMin = "0.0"))
	float SightConfirmSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Alert", meta = (ClampMin = "0.0"))
	float InvestigateSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Alert", meta = (ClampMin = "0.0"))
	float LoseTargetSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Alert", meta = (ClampMin = "0.0"))
	float SquadAlertDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Alert", meta = (ClampMin = "0.0"))
	float SquadAlertRadius = 0.f;
};

/**
 * One kind of thug's fight tuning as a data asset (DA_ThugProfile_Fists, _Bat, _Gunner, _Heavy, _Archer), tuned in the
 * editor with no rebuild (gameplay-semantics.md, "Combat tuning assets"). AThugCharacter::CombatProfiles names one per
 * weapon; a thug copies his over his own and his controller's properties when he begins play. It applies only to a thug
 * whose class is the one it was captured from: a child Blueprint with values of its own (a boss, a chapter's crew) keeps
 * them until it is given a profile of its own.
 */
UCLASS(BlueprintType)
class HAWKEYE_API UThugCombatProfile : public UHawkeyeTuningAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profile", meta = (ShowOnlyInnerProperties))
	FThugCombatTuning Tuning;

	/** The thug class these values were captured from, and the only one they apply to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profile")
	TSoftClassPtr<AThugCharacter> ThugClass;

	virtual const UScriptStruct* GetTuningStruct() const override { return FThugCombatTuning::StaticStruct(); }
	virtual void* GetTuningMemory() override { return &Tuning; }
	using UHawkeyeTuningAsset::GetTuningMemory;

	/** True when Thug's class is ThugClass exactly. */
	bool AppliesTo(const AThugCharacter& Thug) const;

	/**
	 * Copies the values onto Thug and Controller (either may be null: a thug not yet possessed, a controller taking him
	 * over later). Returns the names that matched a property on neither class.
	 */
	TArray<FName> ApplyToThug(AThugCharacter* Thug, AThugAIController* Controller) const;

	/**
	 * Fills the asset from InThugClass's defaults and its AI controller class's (Blueprints' included), and remembers the
	 * class. Returns how many values found no property on either.
	 */
	UFUNCTION(BlueprintCallable, Category = "Profile")
	int32 CaptureFromClass(TSubclassOf<AThugCharacter> InThugClass);

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};

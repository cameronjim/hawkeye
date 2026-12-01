#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatTuning.h"
#include "Combat/MeleeComponent.h"
#include "CombatMoveSet.generated.h"

class AHawkeyeCharacter;

/**
 * A playable character's melee, parry and dodge tuning. Every property has the name and type of the AHawkeyeCharacter
 * property it sets (UCombatMoveSet copies by name), so the meaning of each is on the character. The defaults here are
 * never used: an asset's values come from a capture of the character or from Tools/Data/Combat/tuning.json.
 */
USTRUCT(BlueprintType)
struct HAWKEYE_API FHawkeyeMoveSetTuning
{
	GENERATED_BODY()

	// --- The strikes ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strikes")
	FHawkeyeMeleeAttack LightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strikes")
	FHawkeyeMeleeAttack ComboFollowAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strikes")
	FHawkeyeMeleeAttack ComboFinishAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strikes")
	FHawkeyeMeleeAttack HeavyAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strikes", meta = (ClampMin = "0.0"))
	float ComboEnderFinisherSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strikes", meta = (ClampMin = "0.0"))
	float SoftTurnSeconds = 0.f;

	// --- Input ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0.0"))
	float LightBufferSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (ClampMin = "0.0"))
	float HeavyHoldSeconds = 0.f;

	// --- Target choice ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0"))
	float SoftLockRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float SoftLockAngleDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0"))
	float MeleeAssistRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float MeleeAssistAngleDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0"))
	float MeleeAssistNearRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0"))
	float MeleeAssistInputSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0"))
	float MeleeAssistTrackDegreesPerSecond = 0.f;

	// --- Parry ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parry", meta = (ClampMin = "0.0"))
	float ParryRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parry", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float ParryAngleDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parry", meta = (ClampMin = "0.0"))
	float ParryStaggerSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parry", meta = (ClampMin = "0.0"))
	float ParryHitStopSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parry", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float HitStopTimeDilation = 0.f;

	// --- Dodge ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float DodgeDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.05"))
	float DodgeSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float DodgeInvulnerableSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float DodgeCooldownSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float DodgeTapSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float PerfectDodgeRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float PerfectDodgeSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float PerfectDodgeDilation = 0.f;

	// --- Camera on a landed blow ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float LightCameraKickDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float HeavyCameraPunchDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float HeavyCameraPunchSeconds = 0.f;

	// --- Noise ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0.0"))
	float StrikeNoiseLoudness = 0.f;
};

/**
 * One playable character's move set as a data asset (DA_MoveSet_Kate, DA_MoveSet_Clint), so her strikes, parry and dodge
 * are tuned in the editor with no rebuild (gameplay-semantics.md, "Combat tuning assets"). AHawkeyeCharacter::MoveSet
 * names it and copies it over its own properties at BeginPlay; with none, the character keeps its constructor's values.
 */
UCLASS(BlueprintType)
class HAWKEYE_API UCombatMoveSet : public UHawkeyeTuningAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move set", meta = (ShowOnlyInnerProperties))
	FHawkeyeMoveSetTuning Tuning;

	virtual const UScriptStruct* GetTuningStruct() const override { return FHawkeyeMoveSetTuning::StaticStruct(); }
	virtual void* GetTuningMemory() override { return &Tuning; }
	using UHawkeyeTuningAsset::GetTuningMemory;

	/** Fills the asset from CharacterClass's defaults (a Blueprint's included). Returns how many values found no property. */
	UFUNCTION(BlueprintCallable, Category = "Move set")
	int32 CaptureFromClass(TSubclassOf<AHawkeyeCharacter> CharacterClass);

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};

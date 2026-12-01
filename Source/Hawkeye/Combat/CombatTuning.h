#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CombatTuning.generated.h"

/**
 * Copying tuning between a struct and an object by property name, so a data asset can hold the same numbers a character
 * or a controller has as properties without a line of copying code per number, and without the two lists drifting: every
 * name with no same-typed property on the other side is returned, and the tests fail on any.
 */
namespace HawkeyeTuning
{
	/** Copies each of Struct's properties (in StructMemory) onto Object's property of the same name and type. Returns the names that found none. */
	HAWKEYE_API TArray<FName> ApplyTo(const UScriptStruct* Struct, const void* StructMemory, UObject* Object);

	/** The other way: reads Object's properties into the struct. Returns the names that found none. */
	HAWKEYE_API TArray<FName> CaptureFrom(const UScriptStruct* Struct, void* StructMemory, const UObject* Object);
}

/**
 * A data asset of tuning values held in one struct (claude-docs/gameplay-semantics.md, "Combat tuning assets"). The
 * values are tuned in the editor; Tools/Editor/export_combat_tuning.py writes them to Tools/Data/Combat/tuning.json with
 * ExportTuningJson, and create_combat_data.py builds the asset on a fresh clone from that file with ImportTuningJson.
 * An asset that has never been given values (bHasValues false) applies nothing.
 */
UCLASS(Abstract, BlueprintType)
class HAWKEYE_API UHawkeyeTuningAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The struct this asset's values live in, and where. */
	virtual const UScriptStruct* GetTuningStruct() const PURE_VIRTUAL(UHawkeyeTuningAsset::GetTuningStruct, return nullptr;);
	virtual void* GetTuningMemory() PURE_VIRTUAL(UHawkeyeTuningAsset::GetTuningMemory, return nullptr;);
	const void* GetTuningMemory() const { return const_cast<UHawkeyeTuningAsset*>(this)->GetTuningMemory(); }

	/** The values as JSON, one key per property, in declaration order. */
	UFUNCTION(BlueprintCallable, Category = "Tuning")
	FString ExportTuningJson() const;

	/** Sets the values from JSON written by ExportTuningJson. False, and nothing changed, when it does not parse. */
	UFUNCTION(BlueprintCallable, Category = "Tuning")
	bool ImportTuningJson(const FString& Json);

	/** Copies the values onto Object's properties of the same names. Does nothing without values. Returns the names with no match. */
	TArray<FName> ApplyTo(UObject* Object) const;

	/** Reads the values from Object's properties of the same names and marks the asset as having values. */
	TArray<FName> CaptureFrom(const UObject* Object);

	/** True once the values came from a capture or an import: an empty asset must not zero a character. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tuning")
	bool bHasValues = false;
};

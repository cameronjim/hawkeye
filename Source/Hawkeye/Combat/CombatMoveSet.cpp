#include "Combat/CombatMoveSet.h"

#include "Hawkeye.h"
#include "Player/HawkeyeCharacter.h"

int32 UCombatMoveSet::CaptureFromClass(TSubclassOf<AHawkeyeCharacter> CharacterClass)
{
	const AHawkeyeCharacter* Defaults = CharacterClass ? CharacterClass->GetDefaultObject<AHawkeyeCharacter>() : nullptr;
	if (!Defaults)
	{
		return -1;
	}
	const TArray<FName> Unmatched = CaptureFrom(Defaults);
	for (const FName& Name : Unmatched)
	{
		UE_LOG(LogHawkeye, Error, TEXT("%s: move set value %s has no property of that name and type on %s."), *GetName(),
			*Name.ToString(), *CharacterClass->GetName());
	}
	return Unmatched.Num();
}

FPrimaryAssetId UCombatMoveSet::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("CombatMoveSet"), GetFName());
}

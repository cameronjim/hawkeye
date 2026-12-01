#include "World/ThugCombatProfile.h"

#include "Hawkeye.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"

bool UThugCombatProfile::AppliesTo(const AThugCharacter& Thug) const
{
	return bHasValues && !ThugClass.IsNull() && ThugClass.Get() == Thug.GetClass();
}

TArray<FName> UThugCombatProfile::ApplyToThug(AThugCharacter* Thug, AThugAIController* Controller) const
{
	if (!bHasValues)
	{
		return {};
	}
	// A value belongs to the pawn or to the controller: one of the two copies takes it.
	const UScriptStruct* Struct = GetTuningStruct();
	TArray<FName> Unmatched;
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		const FName Name = It->GetFName();
		const bool bOnPawn = AThugCharacter::StaticClass()->FindPropertyByName(Name) != nullptr;
		const bool bOnController = AThugAIController::StaticClass()->FindPropertyByName(Name) != nullptr;
		if (!bOnPawn && !bOnController)
		{
			Unmatched.Add(Name);
		}
	}
	if (Thug)
	{
		HawkeyeTuning::ApplyTo(Struct, GetTuningMemory(), Thug);
	}
	if (Controller)
	{
		HawkeyeTuning::ApplyTo(Struct, GetTuningMemory(), Controller);
	}
	return Unmatched;
}

int32 UThugCombatProfile::CaptureFromClass(TSubclassOf<AThugCharacter> InThugClass)
{
	const AThugCharacter* Defaults = InThugClass ? InThugClass->GetDefaultObject<AThugCharacter>() : nullptr;
	if (!Defaults)
	{
		return -1;
	}
	UClass* ControllerClass = Defaults->AIControllerClass && Defaults->AIControllerClass->IsChildOf(AThugAIController::StaticClass())
		? Defaults->AIControllerClass.Get() : AThugAIController::StaticClass();
	const AThugAIController* ControllerDefaults = ControllerClass->GetDefaultObject<AThugAIController>();
	// Each read reports what it did not find; a value is missing only when neither had it.
	const TSet<FName> NotOnPawn(CaptureFrom(Defaults));
	const TSet<FName> NotOnController(HawkeyeTuning::CaptureFrom(GetTuningStruct(), GetTuningMemory(), ControllerDefaults));
	int32 Missing = 0;
	for (const FName& Name : NotOnPawn)
	{
		if (NotOnController.Contains(Name))
		{
			UE_LOG(LogHawkeye, Error, TEXT("%s: profile value %s has no property of that name and type on %s or %s."), *GetName(),
				*Name.ToString(), *InThugClass->GetName(), *ControllerClass->GetName());
			++Missing;
		}
	}
	ThugClass = InThugClass.Get();
	return Missing;
}

FPrimaryAssetId UThugCombatProfile::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("ThugCombatProfile"), GetFName());
}

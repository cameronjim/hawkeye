#include "Combat/CombatTuning.h"

#include "Hawkeye.h"
#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"

namespace HawkeyeTuning
{
	/** bToObject: struct to object; else object to struct. */
	static TArray<FName> Copy(const UScriptStruct* Struct, void* StructMemory, UObject* Object, bool bToObject)
	{
		TArray<FName> Unmatched;
		if (!Struct || !StructMemory || !Object)
		{
			return Unmatched;
		}
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			const FProperty* Mine = *It;
			const FProperty* Theirs = Object->GetClass()->FindPropertyByName(Mine->GetFName());
			if (!Theirs || !Theirs->SameType(Mine))
			{
				Unmatched.Add(Mine->GetFName());
				continue;
			}
			void* InStruct = Mine->ContainerPtrToValuePtr<void>(StructMemory);
			void* InObject = Theirs->ContainerPtrToValuePtr<void>(Object);
			if (bToObject)
			{
				Theirs->CopyCompleteValue(InObject, InStruct);
			}
			else
			{
				Mine->CopyCompleteValue(InStruct, InObject);
			}
		}
		return Unmatched;
	}

	TArray<FName> ApplyTo(const UScriptStruct* Struct, const void* StructMemory, UObject* Object)
	{
		return Copy(Struct, const_cast<void*>(StructMemory), Object, /*bToObject=*/true);
	}

	TArray<FName> CaptureFrom(const UScriptStruct* Struct, void* StructMemory, const UObject* Object)
	{
		return Copy(Struct, StructMemory, const_cast<UObject*>(Object), /*bToObject=*/false);
	}
}

FString UHawkeyeTuningAsset::ExportTuningJson() const
{
	FString Json;
	const UScriptStruct* Struct = GetTuningStruct();
	if (Struct && GetTuningMemory())
	{
		FJsonObjectConverter::UStructToJsonObjectString(Struct, GetTuningMemory(), Json, 0, 0, 0, nullptr, /*bPrettyPrint=*/true);
	}
	return Json;
}

bool UHawkeyeTuningAsset::ImportTuningJson(const FString& Json)
{
	const UScriptStruct* Struct = GetTuningStruct();
	if (!Struct || !GetTuningMemory() || Json.IsEmpty())
	{
		return false;
	}
	// Into a copy first: a file that does not parse leaves the asset as it was.
	TArray<uint8> Scratch;
	Scratch.SetNumZeroed(Struct->GetStructureSize());
	Struct->InitializeStruct(Scratch.GetData());
	Struct->CopyScriptStruct(Scratch.GetData(), GetTuningMemory());
	TSharedPtr<FJsonObject> Object;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	const bool bParsed = FJsonSerializer::Deserialize(Reader, Object) && Object.IsValid()
		&& FJsonObjectConverter::JsonObjectToUStruct(Object.ToSharedRef(), Struct, Scratch.GetData(), 0, 0);
	if (bParsed)
	{
		Struct->CopyScriptStruct(GetTuningMemory(), Scratch.GetData());
		bHasValues = true;
	}
	else
	{
		UE_LOG(LogHawkeye, Warning, TEXT("%s: tuning JSON did not parse; the asset keeps its values."), *GetName());
	}
	Struct->DestroyStruct(Scratch.GetData());
	return bParsed;
}

TArray<FName> UHawkeyeTuningAsset::ApplyTo(UObject* Object) const
{
	return bHasValues ? HawkeyeTuning::ApplyTo(GetTuningStruct(), GetTuningMemory(), Object) : TArray<FName>();
}

TArray<FName> UHawkeyeTuningAsset::CaptureFrom(const UObject* Object)
{
	bHasValues = Object != nullptr;
	return HawkeyeTuning::CaptureFrom(GetTuningStruct(), GetTuningMemory(), Object);
}

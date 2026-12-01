#include "World/ThugShout.h"

#include "Combat/HealthComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Hawkeye.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"
#include "World/ThugHearing.h"

UHawkeyeShoutSubsystem* UHawkeyeShoutSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UHawkeyeShoutSubsystem>() : nullptr;
}

void UHawkeyeShoutSubsystem::Deinitialize()
{
	Pending.Reset();
	Super::Deinitialize();
}

TStatId UHawkeyeShoutSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHawkeyeShoutSubsystem, STATGROUP_Tickables);
}

void UHawkeyeShoutSubsystem::Tick(float DeltaTime)
{
	Advance(DeltaTime);
}

void UHawkeyeShoutSubsystem::Refresh(FPendingShout& Shout)
{
	const AThugCharacter* Thug = Shout.Shouter.Get();
	const AThugAIController* Brain = Shout.Brain.Get();
	// Only while he is himself: unpossessed (dead, taken down) he knows no more than he did.
	if (!Thug || !Brain || Brain->GetPawn() != Thug)
	{
		return;
	}
	Shout.Origin = Thug->GetActorLocation() + FVector(0.f, 0.f, HawkeyeThugHearing::EarHeight);
	Shout.Target = Brain->GetTarget();
	Shout.Where = IsValid(Brain->GetTarget()) ? Brain->GetTarget()->GetActorLocation() : Brain->GetLastStimulusLocation();
}

void UHawkeyeShoutSubsystem::Queue(AThugCharacter* Shouter, AThugAIController* Brain, float DelaySeconds, float Radius)
{
	if (!Shouter)
	{
		return;
	}
	FPendingShout Shout;
	Shout.Shouter = Shouter;
	Shout.Brain = Brain;
	Shout.Group = Shouter->AlertGroup;
	Shout.Radius = Radius;
	Shout.Remaining = FMath::Max(DelaySeconds, 0.f);
	Shout.Origin = Shouter->GetActorLocation() + FVector(0.f, 0.f, HawkeyeThugHearing::EarHeight);
	Refresh(Shout);
	Pending.Add(Shout);
	UE_LOG(LogHawkeye, Log, TEXT("%s: shouts to his crew in %.2f s (within %.0f cm, toward %s)."), *GetNameSafe(Shouter),
		Shout.Remaining, Radius, *Shout.Where.ToCompactString());
}

bool UHawkeyeShoutSubsystem::Expedite(const AThugCharacter* Shouter)
{
	for (int32 Index = 0; Index < Pending.Num(); ++Index)
	{
		if (Pending[Index].Shouter.Get() == Shouter)
		{
			FPendingShout Shout = Pending[Index];
			Pending.RemoveAt(Index);
			Refresh(Shout);
			++SentCount;
			LastToldCount = Send(Shout);
			return true;
		}
	}
	return false;
}

float UHawkeyeShoutSubsystem::GetRemaining(const AThugCharacter* Shouter) const
{
	for (const FPendingShout& Shout : Pending)
	{
		if (Shout.Shouter.Get() == Shouter)
		{
			return Shout.Remaining;
		}
	}
	return -1.f;
}

void UHawkeyeShoutSubsystem::Advance(float DeltaSeconds)
{
	// Sending tells thugs, who may queue a shout of their own through a hit; those wait for the next advance.
	if (bAdvancing || Pending.IsEmpty())
	{
		return;
	}
	TGuardValue<bool> Guard(bAdvancing, true);
	TArray<FPendingShout> Due;
	for (int32 Index = Pending.Num() - 1; Index >= 0; --Index)
	{
		FPendingShout& Shout = Pending[Index];
		Refresh(Shout);
		Shout.Remaining -= DeltaSeconds;
		if (Shout.Remaining <= 0.f)
		{
			Due.Insert(Shout, 0);
			Pending.RemoveAt(Index);
		}
	}
	for (const FPendingShout& Shout : Due)
	{
		++SentCount;
		LastToldCount = Send(Shout);
	}
}

int32 UHawkeyeShoutSubsystem::Send(const FPendingShout& Shout)
{
	UWorld* World = GetWorld();
	AThugCharacter* Me = Shout.Shouter.Get();
	if (!World)
	{
		return 0;
	}
	int32 Told = 0;
	for (TActorIterator<AThugCharacter> It(World); It; ++It)
	{
		AThugCharacter* Other = *It;
		AThugAIController* Brain = Other ? Cast<AThugAIController>(Other->GetController()) : nullptr;
		// Another crew (AlertGroup) is never told; a thug with none is a crew with the others who have none.
		if (!Other || Other == Me || !Brain || Other->AlertGroup != Shout.Group || !Brain->CanBeTold())
		{
			continue;
		}
		const FVector Ear = Other->GetActorLocation() + FVector(0.f, 0.f, HawkeyeThugHearing::EarHeight);
		if (FVector::Dist(Ear, Shout.Origin) > Shout.Radius)
		{
			continue;
		}
		const TArray<const AActor*> Ignore = { Me, Other };
		const HawkeyeThugHearing::FHeardNoise Heard = HawkeyeThugHearing::Hear(World, Shout.Origin, Ear, Shout.Radius, Ignore);
		if (!Heard.bHeard)
		{
			UE_LOG(LogHawkeye, Verbose, TEXT("%s: his crewmate %s does not hear him (path %.0f cm, %d closed door(s))."),
				*GetNameSafe(Me), *Other->GetName(), Heard.PathLength, Heard.ClosedDoors);
			continue;
		}
		if (Brain->ReceiveShout(Shout.Target.Get(), Shout.Where, Me))
		{
			++Told;
		}
	}
	UE_LOG(LogHawkeye, Log, TEXT("%s: his shout is heard by %d thug(s) within %.0f cm."), *GetNameSafe(Me), Told, Shout.Radius);
	return Told;
}

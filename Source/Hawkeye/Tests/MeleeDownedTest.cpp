#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "Combat/AnimNotifyState_HitWindow.h"
#include "Combat/FinisherComponent.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeleeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"
#include "Player/HawkeyeCharacter.h"
#include "Tests/HawkeyeTestUtils.h"
#include "World/ThugCharacter.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Standing strikes and downed thugs (claude-docs/gameplay-semantics.md, "Standing strikes and downed thugs"): her light,
 * chain and heavy cannot hurt a thug who is on the floor or getting up, by any route: the limb sweep, the capsule sweep of a
 * procedural swing, the forgiveness after a missed sweep, and a thug who goes down after she has picked him. A test world
 * has no anim instance, so a clip's swing is driven through its hit window notify, as the playing montage would.
 */
namespace HawkeyeDownedStrikeTest
{
	enum class EDown : uint8
	{
		Clip,
		Ragdoll,
		GettingUp,
	};

	static const TCHAR* DownName(EDown Down)
	{
		return Down == EDown::Clip ? TEXT("knocked down (clip)") : (Down == EDown::Ragdoll ? TEXT("knocked down (ragdoll)") : TEXT("getting up"));
	}

	static USkeletalMesh* LoadMannequin()
	{
		return LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Mannequin/Character/Mesh/SK_Mannequin"));
	}

	static AHawkeyeCharacter* SpawnKate(const FHawkeyeTestWorld& TestWorld)
	{
		return Cast<AHawkeyeCharacter>(TestWorld.SpawnActor(AHawkeyeAimTestCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	}

	static AThugCharacter* SpawnThug(const FHawkeyeTestWorld& TestWorld, const FVector& At)
	{
		AThugCharacter* Thug = Cast<AThugCharacter>(TestWorld.SpawnActor(AThugCharacter::StaticClass(), At, FRotator(0.f, 180.f, 0.f)));
		if (Thug)
		{
			Thug->Weapon = EThugWeapon::Fists;
			Thug->GetHealthComponent()->SetMaxHealth(500.f, true);
		}
		return Thug;
	}

	/** Puts him on the floor (or into his get-up) the way the game does; a ragdoll knockdown gets the mannequin's bodies. */
	static bool PutDown(AThugCharacter& Thug, AActor& By, EDown Down)
	{
		AHawkeyeCharacter* Kate = Cast<AHawkeyeCharacter>(&By);
		if (Down == EDown::Ragdoll)
		{
			USkeletalMesh* Mannequin = LoadMannequin();
			if (!Mannequin || !Thug.GetMesh())
			{
				return false;
			}
			Thug.GetMesh()->SetSkeletalMesh(Mannequin);
			if (Kate && Kate->GetMesh())
			{
				// Her hands are bones, so a clip's swing is found by its limbs.
				Kate->GetMesh()->SetSkeletalMesh(Mannequin);
			}
		}
		switch (Down)
		{
		case EDown::Clip:
			Thug.KnockdownFor(&By, 5.f);
			break;
		case EDown::Ragdoll:
			Thug.KnockdownFor(&By, 5.f, Thug.KnockdownLaunchSpeed * 2.f);
			break;
		default:
			Thug.BeginGetUpForTest(1.6f);
			break;
		}
		return true;
	}

	/** Lets the swing she has started land: a clip's through its hit window, a procedural one on its timer. */
	static void LandSwing(AHawkeyeCharacter& Kate, bool bClip)
	{
		UMeleeComponent* Melee = Kate.GetMeleeComponent();
		if (bClip)
		{
			UAnimNotifyState_HitWindow* HitWindow = NewObject<UAnimNotifyState_HitWindow>(GetTransientPackage());
			const FAnimNotifyEventReference Event;
			HitWindow->NotifyBegin(Kate.GetMesh(), nullptr, 0.1f, Event);
			Melee->AdvanceAttack(0.02f);
			HitWindow->NotifyEnd(Kate.GetMesh(), nullptr, Event);
		}
		else
		{
			Melee->AdvanceAttack(2.f);
		}
	}

	/** One case's result: the health the thug lost. */
	struct FCaseResult
	{
		float Damage = 0.f;
		int32 Forgiven = 0;
		bool bSkipped = false;
	};

	enum class EWay : uint8
	{
		Press,  ///< the light or heavy press, with the assist's pick and the finisher routing
		Direct, ///< the swing started on the melee component with him set as the target at the press
	};

	static FCaseResult RunCase(EDown Down, bool bHeavy, bool bBeside, bool bClip, EWay Way)
	{
		FCaseResult Result;
		FHawkeyeTestWorld TestWorld;
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
		AThugCharacter* Thug = SpawnThug(TestWorld, bBeside ? FVector(40.f, 80.f, 0.f) : FVector(100.f, 0.f, 0.f));
		if (!Kate || !Thug || !PutDown(*Thug, *Kate, Down))
		{
			Result.bSkipped = true;
			return Result;
		}
		UMeleeComponent* Melee = Kate->GetMeleeComponent();
		const float Before = Thug->GetHealthComponent()->GetCurrentHealth();
		if (bClip)
		{
			Melee->ForceNotifyTimingForTest();
		}
		if (Way == EWay::Press)
		{
			if (bHeavy)
			{
				Kate->StartHeavyAttack();
			}
			else
			{
				Kate->StartLightAttack();
			}
		}
		else
		{
			Melee->SetNextAttackDirection(FVector::ForwardVector);
			Melee->SetNextAttackTarget(Thug);
			Melee->StartAttack(bHeavy ? static_cast<AHawkeyeAimTestCharacter*>(Kate)->TestGetHeavyAttack() : Kate->GetComboAttack(0));
		}
		LandSwing(*Kate, bClip);
		Result.Damage = Before - Thug->GetHealthComponent()->GetCurrentHealth();
		Result.Forgiven = Melee->GetForgivenHitCount();
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleeNoHitOnDownedFromStanding, "Hawkeye.Melee.NoHitOnDownedFromStanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHawkeyeMeleeNoHitOnDownedFromStanding::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	int32 Ran = 0;
	for (const EDown Down : { EDown::Clip, EDown::Ragdoll, EDown::GettingUp })
	{
		for (const bool bHeavy : { false, true })
		{
			for (const bool bBeside : { false, true })
			{
				for (const bool bClip : { false, true })
				{
					for (const EWay Way : { EWay::Press, EWay::Direct })
					{
						if (Way == EWay::Direct && bBeside)
						{
							continue;
						}
						const FCaseResult Result = RunCase(Down, bHeavy, bBeside, bClip, Way);
						const FString Name = FString::Printf(TEXT("%s, %s, %s, %s swing, %s"), DownName(Down), bHeavy ? TEXT("heavy") : TEXT("light"),
							bBeside ? TEXT("beside him") : TEXT("in front"), bClip ? TEXT("clip") : TEXT("procedural"),
							Way == EWay::Press ? TEXT("pressed") : TEXT("target set at the press"));
						if (Result.bSkipped)
						{
							AddWarning(FString::Printf(TEXT("Skipped (no mannequin or spawn): %s"), *Name));
							continue;
						}
						++Ran;
						AddInfo(FString::Printf(TEXT("%s: damage %.0f, forgiven %d"), *Name, Result.Damage, Result.Forgiven));
						TestEqual(*FString::Printf(TEXT("No damage: %s"), *Name), Result.Damage, 0.f);
						TestEqual(*FString::Printf(TEXT("Not forgiven: %s"), *Name), Result.Forgiven, 0);
					}
				}
			}
		}
	}
	TestTrue(TEXT("The cases ran"), Ran > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleeNoForgivenessOnDowned, "Hawkeye.Melee.NoForgivenessOnDowned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** He is the pick at the press and goes down (somebody else knocked him over) before the hit window: she misses him. */
bool FHawkeyeMeleeNoForgivenessOnDowned::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	for (const EDown Down : { EDown::Clip, EDown::Ragdoll })
	{
		for (const bool bHeavy : { false, true })
		{
			for (const bool bClip : { false, true })
			{
				for (const bool bSteppedBack : { false, true })
				{
					FHawkeyeTestWorld TestWorld;
					AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
					AThugCharacter* Thug = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
					AThugCharacter* Other = SpawnThug(TestWorld, FVector(2000.f, 0.f, 0.f));
					const FString Name = FString::Printf(TEXT("%s mid-swing, %s, %s swing, %s"), DownName(Down), bHeavy ? TEXT("heavy") : TEXT("light"),
						bClip ? TEXT("clip") : TEXT("procedural"), bSteppedBack ? TEXT("he is 250 cm off") : TEXT("he is where he was"));
					if (!Kate || !Thug || !Other)
					{
						AddError(TEXT("Failed to spawn Kate and the thugs."));
						return false;
					}
					UMeleeComponent* Melee = Kate->GetMeleeComponent();
					if (bClip)
					{
						Melee->ForceNotifyTimingForTest();
					}
					const bool bStarted = bHeavy ? Kate->StartHeavyAttack() : Kate->StartLightAttack();
					TestTrue(*FString::Printf(TEXT("The swing starts: %s"), *Name), bStarted);
					TestTrue(*FString::Printf(TEXT("He is the pick while he stands: %s"), *Name), Melee->GetSwingTarget() == Thug);
					const float Before = Thug->GetHealthComponent()->GetCurrentHealth();
					if (!PutDown(*Thug, *Other, Down))
					{
						AddWarning(FString::Printf(TEXT("Skipped (no mannequin): %s"), *Name));
						continue;
					}
					if (bSteppedBack)
					{
						Thug->SetActorLocation(FVector(250.f, 0.f, 0.f));
					}
					LandSwing(*Kate, bClip);
					const float Damage = Before - Thug->GetHealthComponent()->GetCurrentHealth();
					AddInfo(FString::Printf(TEXT("%s: damage %.0f, forgiven %d"), *Name, Damage, Melee->GetForgivenHitCount()));
					TestEqual(*FString::Printf(TEXT("A thug who goes down mid-swing is missed: %s"), *Name), Damage, 0.f);
					TestEqual(*FString::Printf(TEXT("Not forgiven: %s"), *Name), Melee->GetForgivenHitCount(), 0);
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleeNoHitOnDownedChainLight, "Hawkeye.Melee.NoHitOnDownedChainLight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** The chain's next light was pressed while he stood and starts after he has gone down: it does not touch him. */
bool FHawkeyeMeleeNoHitOnDownedChainLight::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
	AThugCharacter* Thug = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
	if (!Kate || !Thug)
	{
		AddError(TEXT("Failed to spawn Kate and a thug."));
		return false;
	}
	UMeleeComponent* Melee = Kate->GetMeleeComponent();
	UHealthComponent* Health = Thug->GetHealthComponent();
	TestTrue(TEXT("The first light starts"), Kate->StartLightAttack());
	Melee->AdvanceAttack(Melee->GetCurrentAttack().WindupSeconds + 0.01f);
	TestTrue(TEXT("It hits him while he stands"), Health->GetCurrentHealth() < 500.f);
	TestTrue(TEXT("The next light is held for the chain"), Kate->StartLightAttack());
	// Somebody else puts him down in the recovery.
	Thug->KnockdownFor(nullptr, 5.f);
	const float Before = Health->GetCurrentHealth();
	Melee->AdvanceAttack(1.f);
	Kate->AdvanceMeleeFlow(0.01f);
	Melee->AdvanceAttack(2.f);
	TestEqual(TEXT("The chain's light does not hurt him on the floor"), Health->GetCurrentHealth(), Before);
	TestEqual(TEXT("Not forgiven"), Melee->GetForgivenHitCount(), 0);
	return true;
}

#endif

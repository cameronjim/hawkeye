#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "Combat/AnimNotifyState_HitWindow.h"
#include "Combat/FinisherComponent.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeleeComponent.h"
#include "Combat/MeleeRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"
#include "Partner/HawkeyePartnerController.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleePickSkipsDowned, "Hawkeye.Melee.PickSkipsDowned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** The assist's pick and the soft lock never choose a thug on the floor or getting up; a standing one behind him is chosen. */
bool FHawkeyeMeleePickSkipsDowned::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	for (const EDown Down : { EDown::Clip, EDown::Ragdoll, EDown::GettingUp })
	{
		FHawkeyeTestWorld TestWorld;
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
		AThugCharacter* Downed = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
		if (!Kate || !Downed || !PutDown(*Downed, *Kate, Down))
		{
			AddWarning(FString::Printf(TEXT("Skipped (no mannequin): %s"), DownName(Down)));
			continue;
		}
		TestNull(FString::Printf(TEXT("Only him near, %s: nobody is picked"), DownName(Down)), Kate->FindMeleeAssistTarget());
		TestNull(FString::Printf(TEXT("Only him near, %s: no soft lock"), DownName(Down)), Kate->FindSoftLockTarget());
		TestTrue(TEXT("Unless the strike says it may hit one"), Kate->FindMeleeAssistTarget(true) == Downed);

		AThugCharacter* Standing = SpawnThug(TestWorld, FVector(300.f, 0.f, 0.f));
		TestTrue(FString::Printf(TEXT("A standing thug behind him, %s: he is the pick, though further"), DownName(Down)),
			Kate->FindMeleeAssistTarget() == Standing);
		TestTrue(TEXT("And the soft lock"), Kate->FindSoftLockTarget() == Standing);

		// Her light goes at the standing thug (the strike wins); the one on the floor is untouched.
		UHealthComponent* DownedHealth = Downed->GetHealthComponent();
		TestTrue(TEXT("The light starts"), Kate->StartLightAttack());
		TestTrue(TEXT("Aimed at the standing one"), Kate->GetMeleeComponent()->GetSwingTarget() == Standing);
		TestFalse(TEXT("It is not the finisher"), Kate->IsPerformingFinisher());
		Kate->GetMeleeComponent()->AdvanceAttack(2.f);
		TestEqual(TEXT("He on the floor is untouched"), DownedHealth->GetCurrentHealth(), 500.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleeLightOnDownedIsFinisher, "Hawkeye.Melee.LightOnDownedThugIsTheFinisher",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** A light or heavy press with only a thug the finisher is open on in reach is the finisher, as F is. */
bool FHawkeyeMeleeLightOnDownedIsFinisher::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	for (const bool bHeavy : { false, true })
	{
		FHawkeyeTestWorld TestWorld;
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
		AThugCharacter* Downed = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
		if (!Kate || !Downed || !PutDown(*Downed, *Kate, EDown::Clip))
		{
			AddError(TEXT("Failed to spawn Kate and a thug."));
			return false;
		}
		const TCHAR* Press = bHeavy ? TEXT("heavy") : TEXT("light");
		TestTrue(*FString::Printf(TEXT("A %s on the thug on the floor starts"), Press), bHeavy ? Kate->StartHeavyAttack() : Kate->StartLightAttack());
		TestTrue(*FString::Printf(TEXT("The %s press is the finisher"), Press), Kate->IsPerformingFinisher());
		TestFalse(TEXT("No strike winds up"), Kate->GetMeleeComponent()->IsAttacking());
		TestEqual(TEXT("It is the one finisher"), Kate->GetFinisherComponent()->GetFinisherCount(), 1);
		Kate->GetFinisherComponent()->AdvanceFinisher(2.f);
		TestFalse(TEXT("And it takes him"), Downed->GetHealthComponent()->IsAlive());
	}

	// Getting up the finisher is not open: the press is a strike that finds nobody.
	{
		FHawkeyeTestWorld TestWorld;
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
		AThugCharacter* Rising = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
		if (!Kate || !Rising)
		{
			AddError(TEXT("Failed to spawn Kate and a thug."));
			return false;
		}
		Rising->BeginGetUpForTest(1.6f);
		TestTrue(TEXT("A light at a thug getting up starts"), Kate->StartLightAttack());
		TestFalse(TEXT("It is not a finisher"), Kate->IsPerformingFinisher());
		TestNull(TEXT("And has nobody to aim at"), Kate->GetMeleeComponent()->GetSwingTarget());
		Kate->GetMeleeComponent()->AdvanceAttack(2.f);
		TestEqual(TEXT("He is untouched"), Rising->GetHealthComponent()->GetCurrentHealth(), 500.f);
	}

	// The key itself is as it was.
	{
		FHawkeyeTestWorld TestWorld;
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
		AThugCharacter* Downed = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
		if (!Kate || !Downed || !PutDown(*Downed, *Kate, EDown::Clip))
		{
			AddError(TEXT("Failed to spawn Kate and a thug."));
			return false;
		}
		TestTrue(TEXT("F takes him"), Kate->TryFinisher());
		TestTrue(TEXT("The finisher runs"), Kate->IsPerformingFinisher());
	}

	// A parry-staggered thug who stands is a valid pick: the strike wins, as before.
	{
		FHawkeyeTestWorld TestWorld;
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
		AThugCharacter* Staggered = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
		if (!Kate || !Staggered)
		{
			AddError(TEXT("Failed to spawn Kate and a thug."));
			return false;
		}
		Staggered->Parried(Kate, 1.5f);
		TestTrue(TEXT("A light at a parried thug starts"), Kate->StartLightAttack());
		TestFalse(TEXT("A strike, not the finisher"), Kate->IsPerformingFinisher());
		TestTrue(TEXT("At him"), Kate->GetMeleeComponent()->GetSwingTarget() == Staggered);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleeMayStrikeDowned, "Hawkeye.Melee.MayStrikeDownedFlagAndRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** Only a move that says so may hurt a downed thug; nobody else's strike is bound by the rule; the partner is bound like Kate. */
bool FHawkeyeMeleeMayStrikeDowned::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	TestFalse(TEXT("No attack may by default"), FHawkeyeMeleeAttack().bMayStrikeDowned);
	TestTrue(TEXT("A null target is not hurt-proof"), UHawkeyeMeleeRules::CanStrikeHurt(true, nullptr, false));

	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
	AThugCharacter* Downed = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
	AThugCharacter* Standing = SpawnThug(TestWorld, FVector(1000.f, 0.f, 0.f));
	if (!Kate || !Downed || !Standing || !PutDown(*Downed, *Kate, EDown::Clip))
	{
		AddError(TEXT("Failed to spawn Kate and the thugs."));
		return false;
	}
	TestFalse(TEXT("Kate's strike cannot hurt him"), UHawkeyeMeleeRules::CanStrikeHurt(true, Downed, false));
	TestTrue(TEXT("Unless it may"), UHawkeyeMeleeRules::CanStrikeHurt(true, Downed, true));
	TestTrue(TEXT("A thug's own strike is unchanged"), UHawkeyeMeleeRules::CanStrikeHurt(false, Downed, false));
	TestTrue(TEXT("A standing thug is hurt as ever"), UHawkeyeMeleeRules::CanStrikeHurt(true, Standing, false));
	TestTrue(TEXT("Kate herself is hurt as ever"), UHawkeyeMeleeRules::CanStrikeHurt(false, Kate, false));
	TestTrue(TEXT("A thug getting up is down for it"), [&]()
	{
		Standing->BeginGetUpForTest(1.6f);
		return UHawkeyeMeleeRules::IsDownedForStrike(Standing);
	}());

	// A swing whose attack may strike a downed thug lands on him, as every swing did before.
	FHawkeyeMeleeAttack Ground = Kate->GetComboAttack(0);
	Ground.bMayStrikeDowned = true;
	UMeleeComponent* Melee = Kate->GetMeleeComponent();
	Melee->SetNextAttackDirection(FVector::ForwardVector);
	Melee->SetNextAttackTarget(Downed);
	TestTrue(TEXT("The ground strike starts"), Melee->StartAttack(Ground));
	TestTrue(TEXT("Aimed at him"), Melee->GetSwingTarget() == Downed);
	Melee->AdvanceAttack(2.f);
	TestTrue(TEXT("It lands on him"), Downed->GetHealthComponent()->GetCurrentHealth() < 500.f);

	// A thug's own swing is not bound: a thug striking another thug's downed body is not asked.
	AThugCharacter* Striker = SpawnThug(TestWorld, FVector(0.f, 500.f, 0.f));
	TestTrue(TEXT("A thug's melee is not bound by the rule"), Striker && Striker->GetMeleeComponent()->CanHurtInPosture(Downed, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeMeleePartnerBoundNoFinisher, "Hawkeye.Melee.PartnerStrikesBoundNoFinisherPress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** Clint as the partner runs the same strike code: he misses a downed thug too, and his press is never a finisher. */
bool FHawkeyeMeleePartnerBoundNoFinisher::RunTest(const FString& Parameters)
{
	using namespace HawkeyeDownedStrikeTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld);
	AHawkeyeCharacter* Clint = SpawnKate(TestWorld);
	AThugCharacter* Downed = SpawnThug(TestWorld, FVector(100.f, 0.f, 0.f));
	if (!Kate || !Clint || !Downed)
	{
		AddError(TEXT("Failed to spawn Kate, Clint and a thug."));
		return false;
	}
	AHawkeyePartnerController* Brain = Cast<AHawkeyePartnerController>(
		TestWorld.SpawnActor(AHawkeyePartnerController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	if (!Brain)
	{
		AddError(TEXT("Failed to spawn the partner's controller."));
		return false;
	}
	Brain->Possess(Clint);
	Brain->SetLeader(Kate);
	Downed->KnockdownFor(Kate, 5.f);
	Clint->StartLightAttack();
	TestFalse(TEXT("His press is not a finisher"), Clint->IsPerformingFinisher());
	Clint->GetMeleeComponent()->AdvanceAttack(2.f);
	TestEqual(TEXT("His light does not hurt a thug on the floor"), Downed->GetHealthComponent()->GetCurrentHealth(), 500.f);
	return true;
}

#endif

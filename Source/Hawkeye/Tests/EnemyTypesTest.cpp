#include "Combat/ArrowDefinition.h"
#include "Combat/ArrowProjectile.h"
#include "Combat/BowComponent.h"
#include "Combat/BowDefinition.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeleeComponent.h"
#include "Combat/Takedownable.h"
#include "Combat/WeaponComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Perception/AIPerceptionSystem.h"
#include "EngineUtils.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "Misc/AutomationTest.h"
#include "Player/HawkeyeCharacter.h"
#include "Player/InventoryComponent.h"
#include "Tests/HawkeyeTestUtils.h"
#include "World/GrappleAnchor.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"
#include "World/ThugShout.h"
#include "World/ThugTreeBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The enemy types (docs/plans/03-core-systems.md, "Combat, finished"): the gunner's cover, burst,
 * telegraph and retreat; the archer's band, draw telegraph, lead and arrows; the squad alert; the
 * mode priority ST_Thug keeps. Definitions are built in code.
 */
namespace HawkeyeEnemyTest
{
	static constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static AThugAIController* SpawnThug(const FHawkeyeTestWorld& TestWorld, const FVector& Location, EThugWeapon Weapon,
		AThugCharacter*& OutThug)
	{
		OutThug = Cast<AThugCharacter>(TestWorld.SpawnActor(AThugCharacter::StaticClass(), Location, FRotator::ZeroRotator));
		AThugAIController* Brain = Cast<AThugAIController>(
			TestWorld.SpawnActor(AThugAIController::StaticClass(), Location, FRotator::ZeroRotator));
		if (!OutThug || !Brain)
		{
			return nullptr;
		}
		OutThug->Weapon = Weapon;
		Brain->Possess(OutThug);
		return Brain;
	}

	/** BP_Archer's numbers: DA_Bow_Archer (1.2 s, 5000 cm/s, no perfect bonus, no headshot) and DA_Arrow_Trickshot. */
	static void ArmArcher(AThugCharacter* Thug, UArrowDefinition* Standard = nullptr)
	{
		UBowDefinition* Bow = NewObject<UBowDefinition>(Thug);
		Bow->FullDrawSeconds = 1.2f;
		Bow->MaxSpeed = 5000.f;
		Bow->PerfectBonus = 0.f;
		Bow->HeadshotMultiplier = 1.f;
		UArrowDefinition* Arrow = NewObject<UArrowDefinition>(Thug);
		Arrow->Slot = 1;
		Arrow->Damage = 30.f;
		Arrow->bRecoverable = true;
		Arrow->RecoverAs = Standard;
		Arrow->PickupToast = FText::FromString(TEXT("Trickshot's arrow"));
		Thug->GetBowComponent()->OwnBow = Bow;
		Thug->GetBowComponent()->OwnArrow = Arrow;
	}

	static void Alert(AThugAIController* Brain, AActor* Target)
	{
		Brain->SetTarget(Target);
		Brain->ReportStimulus(EStimulusKind::Hearing, Target->GetActorLocation(), true, Brain->GunshotLoudnessThreshold);
	}

	static AHawkeyeCharacter* SpawnKate(const FHawkeyeTestWorld& TestWorld, const FVector& Location)
	{
		return Cast<AHawkeyeCharacter>(TestWorld.SpawnActor(AHawkeyeCharacter::StaticClass(), Location, FRotator::ZeroRotator));
	}

	/** Kate under a player controller with a player state: what makes her the player to the thugs' hit rule. */
	static AHawkeyeCharacter* SpawnPlayerKate(const FHawkeyeTestWorld& TestWorld, const FVector& Location)
	{
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld, Location);
		APlayerController* PC = Cast<APlayerController>(
			TestWorld.SpawnActor(APlayerController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
		if (Kate && PC)
		{
			if (!PC->PlayerState)
			{
				PC->InitPlayerState();
			}
			PC->Possess(Kate);
		}
		return Kate;
	}

	/** A thug of a crew. */
	static AThugAIController* SpawnCrew(const FHawkeyeTestWorld& TestWorld, const FVector& Location, EThugWeapon Weapon, FName Group,
		AThugCharacter*& OutThug)
	{
		AThugAIController* Brain = SpawnThug(TestWorld, Location, Weapon, OutThug);
		if (OutThug)
		{
			OutThug->AlertGroup = Group;
		}
		return Brain;
	}

	/** Lets time pass for the shouts the world holds (a headless test world does not tick them). */
	static void Shout(const FHawkeyeTestWorld& TestWorld, float Seconds)
	{
		if (UHawkeyeShoutSubsystem* Shouts = UHawkeyeShoutSubsystem::Get(TestWorld.Get()))
		{
			Shouts->Advance(Seconds);
		}
	}

	static bool HasLine(UWorld* World, const FVector& A, const FVector& B, const TArray<const AActor*>& Ignore)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShoutTestLine), false);
		for (const AActor* Actor : Ignore)
		{
			Params.AddIgnoredActor(Actor);
		}
		return !World->LineTraceTestByChannel(A, B, ECC_Visibility, Params);
	}

	/**
	 * Runs what world ticks would for perception: the noise events, then (a stimulus is delivered on the tick after the one
	 * that made it, by the world's clock, which a test moves by hand) the stimuli they gave the listeners.
	 */
	static void TickPerception(const FHawkeyeTestWorld& TestWorld, float Seconds)
	{
		UWorld* World = TestWorld.Get();
		if (UAIPerceptionSystem* Perception = UAIPerceptionSystem::GetCurrent(World))
		{
			for (int32 Step = 0; Step < 3; ++Step)
			{
				Perception->Tick(Seconds);
				TestWorld.AdvanceClock(Seconds);
			}
		}
	}
}

// --- Gunner ----------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerCoverBlocksLine, "Hawkeye.Gunner.CoverBlocksLine", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerCoverBlocksLine::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Gunner = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Pistol, Gunner);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(1000.f, 0.f, 0.f));
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the gunner and Kate."));
		return false;
	}
	Brain->SetTarget(Kate);

	FVector Cover;
	TestFalse(TEXT("Open ground: no cover to be had"), Brain->FindCoverPoint(Kate->GetActorLocation(), Cover));

	// A crate between them, off to his left.
	AHawkeyeTestBlocker* Crate = Cast<AHawkeyeTestBlocker>(
		TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(300.f, 350.f, 0.f), FRotator::ZeroRotator));
	Crate->SetExtent(FVector(100.f, 150.f, 200.f));
	if (!TestTrue(TEXT("Behind the crate is cover"), Brain->FindCoverPoint(Kate->GetActorLocation(), Cover)))
	{
		return false;
	}
	TestTrue(TEXT("Within 800 cm"), FVector::Dist2D(Cover, Gunner->GetActorLocation()) <= 800.f + 1.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GunnerCoverTest), false, Kate);
	Params.AddIgnoredActor(Gunner);
	TestTrue(TEXT("Her line to it is blocked"), TestWorld.Get()->LineTraceTestByChannel(
		Kate->GetActorLocation() + FVector(0.f, 0.f, 60.f), Cover, ECC_Visibility, Params));
	TestEqual(TEXT("The nearest ring that works: 320 cm"), static_cast<float>(FVector::Dist2D(Cover, Gunner->GetActorLocation())), 320.f, 1.f);

	FVector Other;
	TestTrue(TEXT("Relocating skips the cover he is leaving"), Brain->FindCoverPoint(Kate->GetActorLocation(), Other, &Cover));
	TestTrue(TEXT("A different point"), FVector::Dist2D(Other, Cover) >= 200.f);

	// After a burst he goes there.
	Alert(Brain, Kate);
	Gunner->GetWeaponComponent()->SetTestTimeSeconds(0.0);
	float Clock = 0.f;
	for (int32 Step = 0; Step < 12 && Brain->GetGunnerPhase() == EGunnerPhase::Open; ++Step)
	{
		Clock += 0.25f;
		Gunner->GetWeaponComponent()->SetTestTimeSeconds(Clock);
		ThinkThug(Brain, 0.25f);
	}
	TestEqual(TEXT("Three shots, then cover"), Gunner->GetWeaponComponent()->CurrentAmmo, 9);
	TestEqual(TEXT("He is covering"), Brain->GetGunnerPhase(), EGunnerPhase::Covering);
	TestEqual(TEXT("The mode is Cover"), Brain->GetMode(), EThugMode::Cover);

	// The aim rule.
	TestTrue(TEXT("Dead on is aimed at"),
		AThugAIController::IsAimedAtPoint(FVector::ZeroVector, FVector(1.f, 0.f, 0.f), FVector(1000.f, 50.f, 0.f), 6.f));
	TestFalse(TEXT("Ten degrees off is not"),
		AThugAIController::IsAimedAtPoint(FVector::ZeroVector, FVector(1.f, 0.f, 0.f), FVector(1000.f, 180.f, 0.f), 6.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerBurstClock, "Hawkeye.Gunner.BurstClock", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerBurstClock::RunTest(const FString& Parameters)
{
	FHawkeyeBurstClock Burst;
	TestEqual(TEXT("Nothing before it starts"), Burst.Advance(5.f), 0);
	Burst.Start();
	TestTrue(TEXT("Telegraphing"), Burst.IsTelegraphing());
	TestEqual(TEXT("No shot at 0.79 s"), Burst.Advance(0.79f), 0);
	TestEqual(TEXT("The first at 0.8 s"), Burst.Advance(0.02f), 1);
	TestTrue(TEXT("Firing"), Burst.IsFiring());
	TestEqual(TEXT("The second 0.25 s later"), Burst.Advance(0.25f), 1);
	TestEqual(TEXT("The third"), Burst.Advance(0.25f), 1);
	TestFalse(TEXT("And it is over"), Burst.IsActive());
	TestEqual(TEXT("One burst done"), Burst.GetBurstsCompleted(), 1);
	Burst.Start();
	TestEqual(TEXT("A long step still fires only three"), Burst.Advance(10.f), 3);
	Burst.Start();
	Burst.Advance(0.5f);
	Burst.Cancel();
	TestEqual(TEXT("Cancelled: nothing more"), Burst.Advance(5.f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerBurstTelegraph, "Hawkeye.Gunner.BurstTimingAndTelegraph", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerBurstTelegraph::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Gunner = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Pistol, Gunner);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(600.f, 0.f, 0.f));
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the gunner and Kate."));
		return false;
	}
	UWeaponComponent* Pistol = Gunner->GetWeaponComponent();
	TestEqual(TEXT("12 a shot"), Pistol->Damage, 12.f);
	TestEqual(TEXT("6 degree base cone (widened by her sideways speed)"), Brain->AimSpreadDegrees, 6.f);
	TestEqual(TEXT("0.8 s telegraph"), Brain->Burst.TelegraphSeconds, 0.8f);
	TestEqual(TEXT("3-shot bursts"), Brain->Burst.ShotsPerBurst, 3);

	Alert(Brain, Kate);
	float Clock = 0.f;
	auto Step = [&]()
	{
		Clock += 0.25f;
		Pistol->SetTestTimeSeconds(Clock);
		// The world's clock too: a burst's attack token comes back with a gap timed on it.
		TestWorld.AdvanceClock(0.25f);
		ThinkThug(Brain, 0.25f);
	};
	Step();
	TestTrue(TEXT("He telegraphs"), Brain->IsTelegraphing());
	TestTrue(TEXT("Pistol raised"), Gunner->IsWeaponRaised());
	TestTrue(TEXT("Muzzle glint on"), Gunner->IsTelegraphGlintOn());
	Step();
	Step();
	Step();
	TestEqual(TEXT("Nothing in the first 0.75 s of it"), Pistol->CurrentAmmo, 12);
	TestTrue(TEXT("Still telegraphing at 0.75 s"), Brain->IsTelegraphing());
	Step();
	TestEqual(TEXT("The first shot once 0.8 s are up"), Pistol->CurrentAmmo, 11);
	TestFalse(TEXT("The glint goes out when he fires"), Gunner->IsTelegraphGlintOn());
	Step();
	TestEqual(TEXT("The second"), Pistol->CurrentAmmo, 10);
	Step();
	TestEqual(TEXT("The third"), Pistol->CurrentAmmo, 9);
	TestFalse(TEXT("The burst is over"), Brain->IsBursting());
	TestFalse(TEXT("Pistol down"), Gunner->IsWeaponRaised());
	// No cover here: he pauses and comes again.
	Step();
	Step();
	Step();
	TestEqual(TEXT("A pause between bursts"), Pistol->CurrentAmmo, 9);
	Step();
	Step();
	TestTrue(TEXT("Then the next telegraph"), Brain->IsTelegraphing());

	// A hit breaks it: the arrow staggers him and the burst is gone.
	Kate->GetHealthComponent()->SetMaxHealth(100.f, true);
	Gunner->GetHealthComponent()->ApplyDamage(20.f, Kate);
	Gunner->GetHealthComponent()->Stagger(Kate);
	TestFalse(TEXT("The hit broke the burst"), Brain->IsBursting());
	TestFalse(TEXT("Glint out"), Gunner->IsTelegraphGlintOn());
	TestTrue(TEXT("Staggered"), Gunner->IsStaggered());
	const int32 Ammo = Pistol->CurrentAmmo;
	Step();
	Step();
	TestEqual(TEXT("No shot while staggered"), Pistol->CurrentAmmo, Ammo);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerRetreat, "Hawkeye.Gunner.RetreatRule", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerRetreat::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FVector Goal;
	TestFalse(TEXT("At 300 cm, no retreat"),
		AThugAIController::ComputeRetreatGoal(FVector(300.f, 0.f, 0.f), FVector::ZeroVector, 300.f, 450.f, Goal));
	TestTrue(TEXT("At 200 cm, retreat"),
		AThugAIController::ComputeRetreatGoal(FVector(200.f, 0.f, 0.f), FVector::ZeroVector, 300.f, 450.f, Goal));
	TestTrue(TEXT("To 450 cm from her, away along the same line"), Goal.Equals(FVector(450.f, 0.f, 0.f), 0.1f));

	// 200 cm: inside his crowd distance, outside close quarters, and she does not hit him. He does not walk off at once
	// (since 2026-12-01, gameplay-semantics.md, "Staying in the fight"): he has his say first, PressedMemorySeconds of her
	// standing there, then backs off to 450 cm (600 before).
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Gunner = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(200.f, 0.f, 0.f), EThugWeapon::Pistol, Gunner);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the gunner and Kate."));
		return false;
	}
	Kate->GetHealthComponent()->SetInvulnerable(true);
	TestEqual(TEXT("He backs off to 450 cm"), Brain->RetreatToDistance, 450.f);
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);
	float Clock = 0.f;
	float RetreatAt = -1.f;
	for (int32 Step = 0; Step < 16 && RetreatAt < 0.f; ++Step)
	{
		Clock += 0.25f;
		Gunner->GetWeaponComponent()->SetTestTimeSeconds(Clock);
		TestWorld.AdvanceClock(0.25f);
		ThinkThug(Brain, 0.25f);
		RetreatAt = Brain->IsRetreating() ? Clock : -1.f;
	}
	AddInfo(FString::Printf(TEXT("He backed away %.2f s after she was inside 300 cm."), RetreatAt));
	if (!TestTrue(TEXT("He backs off in the end"), RetreatAt > 0.f))
	{
		return false;
	}
	TestTrue(TEXT("Not before PressedMemorySeconds of her standing there unhit"), RetreatAt >= Brain->PressedMemorySeconds);
	TestEqual(TEXT("Reposition"), Brain->GetMode(), EThugMode::Reposition);
	TestEqual(TEXT("To 450 cm from her"), static_cast<float>(FVector::Dist2D(Brain->GetRetreatGoal(), Kate->GetActorLocation())), 450.f, 1.f);
	TestFalse(TEXT("No telegraph while backing off"), Brain->IsTelegraphing());
	TestTrue(TEXT("Back-pedalling: facing her, not his path"), Brain->IsBackPedalling());

	Gunner->SetActorLocation(FVector(430.f, 0.f, 0.f));
	ThinkThug(Brain, 0.25f);
	TestFalse(TEXT("At 430 cm he is done"), Brain->IsRetreating());
	TestFalse(TEXT("And no longer back-pedalling"), Brain->IsBackPedalling());
	ThinkThug(Brain, 0.25f);
	TestEqual(TEXT("And back to the fight"), Brain->GetMode(), EThugMode::Attack);
	return true;
}

namespace HawkeyeEnemyTest
{
	/** What a gunner did while a close-quarters test stepped him. */
	struct FCloseQuartersLog
	{
		TSet<FName> Leaves;
		bool bTelegraphedWhip = false;
		bool bFiredOrRaised = false;
		float WhipLandedAt = -1.f;
		float WhipEndedAt = -1.f;
		float RetreatAt = -1.f;
		bool bBackPedalled = false;
	};

	/** Steps the world's clock, his stagger, think, tree, swing and pistol by 0.05 s for Seconds (or until he backs away). */
	static FCloseQuartersLog StepGunner(const FHawkeyeTestWorld& TestWorld, AThugAIController* Brain, const AHawkeyeCharacter* Kate,
		float Seconds, bool bUntilRetreat, float& Clock)
	{
		FCloseQuartersLog Log;
		AThugCharacter* Gunner = Brain->GetThug();
		const float StartHealth = Kate->GetHealthComponent()->GetCurrentHealth();
		bool bWasWhipping = false;
		const float Dt = 0.05f;
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += Dt)
		{
			Clock += Dt;
			TestWorld.AdvanceClock(Dt);
			Gunner->GetWeaponComponent()->SetTestTimeSeconds(Clock);
			Gunner->UpdateStaggerForTest(Dt);
			ThinkThug(Brain, Dt);
			Gunner->GetMeleeComponent()->AdvanceAttack(Dt);
			const TArray<FName> Path = Brain->GetActiveStatePath();
			Log.Leaves.Add(Path.IsEmpty() ? NAME_None : Path.Last());
			const bool bWhipping = Brain->IsWhipping();
			Log.bTelegraphedWhip |= bWhipping && Gunner->GetMeleeComponent()->IsWindingUp();
			Log.bFiredOrRaised |= Brain->IsBursting() || Gunner->IsWeaponRaised();
			if (Log.WhipLandedAt < 0.f && Kate->GetHealthComponent()->GetCurrentHealth() < StartHealth)
			{
				Log.WhipLandedAt = Elapsed;
			}
			if (bWasWhipping && !bWhipping && Log.WhipEndedAt < 0.f)
			{
				Log.WhipEndedAt = Elapsed;
			}
			bWasWhipping = bWhipping;
			if (Brain->IsRetreating() && Log.RetreatAt < 0.f)
			{
				Log.RetreatAt = Elapsed;
				Log.bBackPedalled = Brain->IsBackPedalling() && !Gunner->GetCharacterMovement()->bOrientRotationToMovement;
			}
			if (bUntilRetreat && Log.RetreatAt >= 0.f)
			{
				break;
			}
		}
		return Log;
	}

	static FString Describe(const TSet<FName>& Leaves)
	{
		return FString::JoinBy(Leaves, TEXT(", "), [](const FName& Name) { return Name.ToString(); });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerCloseQuartersPressed, "Hawkeye.Gunner.CloseQuartersWhenPressed", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerCloseQuartersPressed::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Gunner = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(130.f, 0.f, 0.f), EThugWeapon::Pistol, Gunner);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the gunner and Kate."));
		return false;
	}
	TestEqual(TEXT("Close quarters inside 180 cm"), Brain->CloseQuartersRange, 180.f);
	TestEqual(TEXT("The whip: 10 damage"), Gunner->PistolWhipAttack.Damage, 10.f);
	TestEqual(TEXT("After a 0.5 s wind-up"), Gunner->PistolWhipAttack.WindupSeconds, 0.5f);
	TestFalse(TEXT("Parryable"), Gunner->PistolWhipAttack.bUnblockable);
	TestFalse(TEXT("No knockdown"), Gunner->PistolWhipAttack.bKnockdown);
	TestTrue(TEXT("A stagger"), Gunner->PistolWhipAttack.bStagger);
	Gunner->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Brain->LoseTargetSeconds = 1000.f;
	Kate->GetHealthComponent()->SetMaxHealth(100.f, true);
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);

	// She hits him: pressed, so not crowded, and no back-away.
	Gunner->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("Pressed"), Brain->Senses(EThugSense::Pressed));
	TestFalse(TEXT("A pressed gunner is not crowded"), Brain->Senses(EThugSense::Crowded));
	TestTrue(TEXT("He is in close quarters"), Brain->Senses(EThugSense::CloseQuarters));
	float Clock = 0.f;
	// While she presses him: the window ends a little before her hit is forgotten (PressedMemorySeconds), after which, his say
	// had, he may back away. (The window was the whole memory when a stagger lasted 0.5 s and the whip could not end inside it;
	// at 0.35 s it can, and the very last step is past the memory.)
	const FCloseQuartersLog Log = StepGunner(TestWorld, Brain, Kate, Brain->PressedMemorySeconds - 0.15f, /*bUntilRetreat=*/false, Clock);
	AddInfo(FString::Printf(TEXT("Leaves: %s; whip landed %.2f s, ended %.2f s after her hit."), *Describe(Log.Leaves),
		Log.WhipLandedAt, Log.WhipEndedAt));
	TestTrue(TEXT("He fights in CloseQuarters"), Log.Leaves.Contains(HawkeyeThugStates::CloseQuarters));
	TestFalse(TEXT("And never backs away while she presses him"), Log.Leaves.Contains(HawkeyeThugStates::BackAway));
	TestTrue(TEXT("The whip is telegraphed (a wind-up)"), Log.bTelegraphedWhip);
	TestTrue(TEXT("And lands"), Log.WhipLandedAt >= 0.f);
	TestEqual(TEXT("For 10, through her health"), Kate->GetHealthComponent()->GetCurrentHealth(), 90.f, 0.01f);
	TestFalse(TEXT("No burst, the pistol never raised to fire, in close quarters"), Log.bFiredOrRaised);
	TestEqual(TEXT("The pistol is still full"), Gunner->GetWeaponComponent()->CurrentAmmo, 12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerCloseQuartersThenBack, "Hawkeye.Gunner.CloseQuartersThenBackAway", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerCloseQuartersThenBack::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Gunner = nullptr;
	// 130 cm from her with his back to her: crowded, not pressed.
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(130.f, 0.f, 0.f), EThugWeapon::Pistol, Gunner);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the gunner and Kate."));
		return false;
	}
	Brain->LoseTargetSeconds = 1000.f;
	Kate->GetHealthComponent()->SetMaxHealth(100.f, true);
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);
	float Clock = 0.f;
	const FCloseQuartersLog Log = StepGunner(TestWorld, Brain, Kate, 4.f, /*bUntilRetreat=*/true, Clock);
	AddInfo(FString::Printf(TEXT("Leaves: %s; whip landed %.2f s, ended %.2f s; backed away at %.2f s."), *Describe(Log.Leaves),
		Log.WhipLandedAt, Log.WhipEndedAt, Log.RetreatAt));
	TestFalse(TEXT("Not pressed: she never hit him"), Brain->Senses(EThugSense::Pressed));
	TestTrue(TEXT("He turned round and whipped her first"), Log.WhipLandedAt >= 0.f && Log.WhipEndedAt >= 0.f);
	if (!TestTrue(TEXT("Then backed away"), Log.RetreatAt >= 0.f))
	{
		return false;
	}
	TestTrue(TEXT("Only after the whip was over"), Log.RetreatAt >= Log.WhipEndedAt);
	TestFalse(TEXT("No burst at arm's length"), Log.bFiredOrRaised);
	TestTrue(TEXT("Back-pedalling as he goes"), Log.bBackPedalled);
	TestEqual(TEXT("To 450 cm from her"), static_cast<float>(FVector::Dist2D(Brain->GetRetreatGoal(), Kate->GetActorLocation())), 450.f, 1.f);

	// Turned off his line (a walk would turn a thug to his path), he keeps turning back to her while he goes.
	Gunner->SetActorRotation(FRotator(0.f, 0.f, 0.f));
	for (int32 Step = 0; Step < 8 && Brain->IsRetreating(); ++Step)
	{
		Clock += 0.05f;
		TestWorld.AdvanceClock(0.05f);
		ThinkThug(Brain, 0.05f);
	}
	TestTrue(TEXT("Still backing away"), Brain->IsRetreating());
	const FVector To = (Kate->GetActorLocation() - Gunner->GetActorLocation()).GetSafeNormal2D();
	TestTrue(TEXT("Facing her as he goes"),
		FMath::Abs(FMath::FindDeltaAngleDegrees(Gunner->GetActorRotation().Yaw, To.Rotation().Yaw)) <= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeGunnerWhipCancelled, "Hawkeye.Gunner.CloseQuartersWhipCancelled", HawkeyeEnemyTest::Flags)

bool FHawkeyeGunnerWhipCancelled::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Gunner = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(130.f, 0.f, 0.f), EThugWeapon::Pistol, Gunner);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the gunner and Kate."));
		return false;
	}
	Gunner->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Brain->LoseTargetSeconds = 1000.f;
	Kate->GetHealthComponent()->SetInvulnerable(true);
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);
	float Clock = 0.f;
	for (int32 Step = 0; Step < 30 && !Brain->IsWhipping(); ++Step)
	{
		StepGunner(TestWorld, Brain, Kate, 0.05f, false, Clock);
	}
	if (!TestTrue(TEXT("He winds up a whip"), Brain->IsWhipping()))
	{
		return false;
	}
	Gunner->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestFalse(TEXT("Her punch cuts it short"), Brain->IsWhipping());
	TestEqual(TEXT("And sets no cooldown: he may whip again once the stagger ends"), Brain->GetPistolWhipCooldownRemaining(), 0.f);
	return true;
}

// --- Archer ----------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeArcherLead, "Hawkeye.Archer.LeadCalculation", HawkeyeEnemyTest::Flags)

bool FHawkeyeArcherLead::RunTest(const FString& Parameters)
{
	const FVector Still = AThugAIController::ComputeLeadAimPoint(FVector::ZeroVector, FVector(2000.f, 0.f, 0.f),
		FVector::ZeroVector, 5000.f, 0.f);
	TestTrue(TEXT("A still target, no gravity: aim at her"), Still.Equals(FVector(2000.f, 0.f, 0.f), 0.1f));

	// Running across at 500 cm/s, 2000 cm away: t solves |(2000, 500 t)| = 5000 t.
	const FVector From = FVector::ZeroVector;
	const FVector Target(2000.f, 0.f, 0.f);
	const FVector Velocity(0.f, 500.f, 0.f);
	const FVector Aim = AThugAIController::ComputeLeadAimPoint(From, Target, Velocity, 5000.f, 0.f);
	const float T = static_cast<float>(Aim.Y) / 500.f;
	TestTrue(TEXT("Leads her the way she runs"), Aim.Y > 0.f);
	TestEqual(TEXT("The arrow and she arrive together"), static_cast<float>(FVector::Dist(From, Aim)), 5000.f * T, 0.5f);
	TestEqual(TEXT("t = 2000 / sqrt(5000^2 - 500^2)"), T, 2000.f / FMath::Sqrt(5000.f * 5000.f - 500.f * 500.f), 0.001f);

	// Gravity: aim high by the drop over the flight.
	const FVector Drop = AThugAIController::ComputeLeadAimPoint(From, Target, FVector::ZeroVector, 5000.f, -980.f);
	TestEqual(TEXT("0.5 g t^2 above her at t = 0.4 s"), static_cast<float>(Drop.Z), 0.5f * 980.f * 0.4f * 0.4f, 0.1f);

	// Faster than the arrow and running away: no intercept, aim at her.
	const FVector Hopeless = AThugAIController::ComputeLeadAimPoint(From, Target, FVector(6000.f, 0.f, 0.f), 5000.f, 0.f);
	TestTrue(TEXT("No intercept: straight at her"), Hopeless.Equals(Target, 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeArcherRange, "Hawkeye.Archer.RangeKeeping", HawkeyeEnemyTest::Flags)

bool FHawkeyeArcherRange::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	using ERange = EArcherRangeAction;
	TestEqual(TEXT("600 cm: relocate"), AThugAIController::ChooseArcherRangeAction(600.f, 800.f, 1500.f, 2500.f), ERange::Relocate);
	TestEqual(TEXT("1200 cm: step back"), AThugAIController::ChooseArcherRangeAction(1200.f, 800.f, 1500.f, 2500.f), ERange::StepBack);
	TestEqual(TEXT("2000 cm: hold"), AThugAIController::ChooseArcherRangeAction(2000.f, 800.f, 1500.f, 2500.f), ERange::Hold);
	TestEqual(TEXT("1500 and 2500 are in the band"), AThugAIController::ChooseArcherRangeAction(1500.f, 800.f, 1500.f, 2500.f), ERange::Hold);
	TestEqual(TEXT("2500 is in"), AThugAIController::ChooseArcherRangeAction(2500.f, 800.f, 1500.f, 2500.f), ERange::Hold);
	TestEqual(TEXT("2800 cm: approach"), AThugAIController::ChooseArcherRangeAction(2800.f, 800.f, 1500.f, 2500.f), ERange::Approach);

	// She is on top of him: he zips to the anchor that lands him back in the band.
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Archer = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Bow, Archer);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(500.f, 0.f, 0.f));
	AGrappleAnchor* Near = Cast<AGrappleAnchor>(TestWorld.SpawnActor(AGrappleAnchor::StaticClass(), FVector(-300.f, 0.f, 0.f), FRotator::ZeroRotator));
	AGrappleAnchor* Band = Cast<AGrappleAnchor>(TestWorld.SpawnActor(AGrappleAnchor::StaticClass(), FVector(-1500.f, 0.f, 0.f), FRotator::ZeroRotator));
	if (!Brain || !Kate || !Near || !Band)
	{
		AddError(TEXT("Could not spawn the archer, Kate and two anchors."));
		return false;
	}
	ArmArcher(Archer);
	Alert(Brain, Kate);
	ThinkThug(Brain, 0.25f);
	if (!TestTrue(TEXT("Inside 800 cm he relocates"), Brain->IsZipping()))
	{
		return false;
	}
	TestTrue(TEXT("To the anchor 2000 cm from her, not the one 800 cm away"),
		FVector::Dist2D(Brain->GetZipEnd(), Band->GetLandingLocation()) < 5.f);
	TestFalse(TEXT("No draw while he goes"), Archer->GetBowComponent()->IsDrawing());
	for (int32 Step = 0; Step < 8 && Brain->IsZipping(); ++Step)
	{
		ThinkThug(Brain, 0.25f);
	}
	TestFalse(TEXT("Landed"), Brain->IsZipping());
	const float Distance = FVector::Dist2D(Archer->GetActorLocation(), Kate->GetActorLocation());
	TestTrue(TEXT("Back in the 1500 to 2500 cm band"), Distance >= 1500.f && Distance <= 2500.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeArcherLeash, "Hawkeye.Archer.LeashKeepsHimOnHisRoof", HawkeyeEnemyTest::Flags)

/**
 * Found by Hawkeye.Lap.CrimeRooftop (2026-11-10): the rooftop crime's archer zipped to an anchor on another roof, out of
 * her reach on foot, and the lap either walked off the roof after him or stood aiming at him until it timed out. A
 * leashed archer relocates only to landings inside his leash's radius and, with a ground, on that ground.
 */
bool FHawkeyeArcherLeash::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Archer = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Bow, Archer);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(500.f, 0.f, 0.f));
	// Unleashed he would pick Away (on another roof, nearer the middle of his band); Home is on his own roof.
	AGrappleAnchor* Home = Cast<AGrappleAnchor>(TestWorld.SpawnActor(AGrappleAnchor::StaticClass(), FVector(-1100.f, 0.f, 0.f), FRotator::ZeroRotator));
	AGrappleAnchor* Away = Cast<AGrappleAnchor>(TestWorld.SpawnActor(AGrappleAnchor::StaticClass(), FVector(-1200.f, 1200.f, 0.f), FRotator::ZeroRotator));
	if (!Brain || !Kate || !Home || !Away)
	{
		AddError(TEXT("Could not spawn the archer, Kate and two anchors."));
		return false;
	}
	auto RoofUnder = [&TestWorld](const AGrappleAnchor* Anchor)
	{
		AHawkeyeTestBlocker* Roof = Cast<AHawkeyeTestBlocker>(TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(),
			Anchor->GetLandingLocation() - FVector(0.f, 0.f, 70.f), FRotator::ZeroRotator));
		if (Roof)
		{
			Roof->SetExtent(FVector(150.f, 150.f, 50.f));
		}
		return Roof;
	};
	AHawkeyeTestBlocker* HomeRoof = RoofUnder(Home);
	AHawkeyeTestBlocker* AwayRoof = RoofUnder(Away);
	if (!HomeRoof || !AwayRoof)
	{
		AddError(TEXT("Could not spawn the two roofs."));
		return false;
	}
	ArmArcher(Archer);
	Alert(Brain, Kate);

	FVector Landing;
	TestTrue(TEXT("Unleashed, he has somewhere to go"), Brain->FindArcherRoof(Landing));
	TestTrue(TEXT("Unleashed, the other roof's anchor is his pick"), FVector::Dist2D(Landing, Away->GetLandingLocation()) < 5.f);

	Brain->SetLeash(FVector::ZeroVector, 5000.f, HomeRoof);
	TestTrue(TEXT("Leashed to his roof, he is leashed"), Brain->IsLeashed());
	TestFalse(TEXT("The other roof's landing is outside the leash"), Brain->IsInsideLeash(Away->GetLandingLocation()));
	TestTrue(TEXT("His own roof's landing is inside"), Brain->IsInsideLeash(Home->GetLandingLocation()));
	TestTrue(TEXT("Leashed to his roof, he still relocates"), Brain->FindArcherRoof(Landing));
	TestTrue(TEXT("To the anchor on his own roof"), FVector::Dist2D(Landing, Home->GetLandingLocation()) < 5.f);

	Brain->SetLeash(FVector::ZeroVector, 800.f);
	TestFalse(TEXT("A radius both anchors are outside of leaves him nowhere to go"), Brain->FindArcherRoof(Landing));

	Brain->SetLeash(FVector::ZeroVector, 0.f);
	TestFalse(TEXT("Radius 0 clears the leash"), Brain->IsLeashed());
	TestTrue(TEXT("And he may go anywhere again"), Brain->FindArcherRoof(Landing) && FVector::Dist2D(Landing, Away->GetLandingLocation()) < 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeArcherTelegraph, "Hawkeye.Archer.TelegraphInterrupt", HawkeyeEnemyTest::Flags)

bool FHawkeyeArcherTelegraph::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(2000.f, 0.f, 0.f));
	AThugCharacter* Archer = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Bow, Archer);
	AThugCharacter* Second = nullptr;
	AThugAIController* SecondBrain = SpawnThug(TestWorld, FVector(0.f, 600.f, 0.f), EThugWeapon::Bow, Second);
	if (!Brain || !SecondBrain || !Kate)
	{
		AddError(TEXT("Could not spawn two archers and Kate."));
		return false;
	}
	ArmArcher(Archer);
	ArmArcher(Second);
	UBowComponent* Bow = Archer->GetBowComponent();
	Bow->SetTestTimeSeconds(0.0);
	Alert(Brain, Kate);
	ThinkThug(Brain, 0.25f);
	TestTrue(TEXT("In the band he draws"), Bow->IsDrawing());
	TestTrue(TEXT("The purple glint is on"), Archer->IsTelegraphGlintOn());
	Bow->SetTestTimeSeconds(0.7);
	ThinkThug(Brain, 0.25f);
	TestTrue(TEXT("Still drawing at 0.7 s of 1.2"), Bow->IsDrawing());

	Archer->GetHealthComponent()->ApplyDamage(5.f, Kate);
	TestFalse(TEXT("Any hit breaks the draw"), Bow->IsDrawing());
	TestFalse(TEXT("Glint out"), Archer->IsTelegraphGlintOn());
	TestEqual(TEXT("No arrow left the bow"), Brain->GetArrowsLoosed(), 0);

	// Left alone, the second draws for the full 1.2 s and looses: once the gap after the first's broken draw has
	// passed, since the two take turns on her ranged token.
	TestWorld.AdvanceClock(1.f);
	UBowComponent* SecondBow = Second->GetBowComponent();
	SecondBow->SetTestTimeSeconds(0.0);
	Alert(SecondBrain, Kate);
	ThinkThug(SecondBrain, 0.25f);
	SecondBow->SetTestTimeSeconds(1.1);
	ThinkThug(SecondBrain, 0.25f);
	TestEqual(TEXT("Nothing before 1.2 s"), SecondBrain->GetArrowsLoosed(), 0);
	SecondBow->SetTestTimeSeconds(1.21);
	ThinkThug(SecondBrain, 0.25f);
	TestEqual(TEXT("Loosed at full draw"), SecondBrain->GetArrowsLoosed(), 1);
	TestFalse(TEXT("And the glint is out"), Second->IsTelegraphGlintOn());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeArcherArrowPickup, "Hawkeye.Archer.ArrowPickedUpAsStandard", HawkeyeEnemyTest::Flags)

bool FHawkeyeArcherArrowPickup::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(0.f, 0.f, 100.f));
	AHawkeyeTestBlocker* Wall = Cast<AHawkeyeTestBlocker>(
		TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(1000.f, 0.f, 100.f), FRotator::ZeroRotator));
	AThugCharacter* Archer = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(0.f, 2000.f, 0.f), EThugWeapon::Bow, Archer);
	if (!Kate || !Wall || !Brain)
	{
		AddError(TEXT("Could not spawn the scene."));
		return false;
	}
	Wall->SetExtent(FVector(20.f, 300.f, 300.f));
	UInventoryComponent* Inventory = Kate->GetInventoryComponent();
	UArrowDefinition* Standard = Inventory->GetStandardArrowDefinition();
	Inventory->AddArrows(Standard, 10);
	ArmArcher(Archer, Standard);
	UArrowDefinition* Trickshot = Archer->GetBowComponent()->OwnArrow;
	Trickshot->bOverrideColors = true;

	auto Stick = [&](const FVector& At)
	{
		AArrowProjectile* Arrow = Cast<AArrowProjectile>(TestWorld.SpawnActor(AArrowProjectile::StaticClass(), At, FRotator::ZeroRotator));
		Arrow->InitArrow(Trickshot, Archer->GetBowComponent()->OwnBow, 30.f, Archer, Archer->GetBowComponent());
		Arrow->LaunchWithVelocity(FVector(5000.f, 0.f, 0.f));
		for (float Elapsed = 0.f; !Arrow->IsStuck() && Elapsed < 1.f; Elapsed += 0.01f)
		{
			Arrow->AdvanceFlight(0.01f);
		}
		return Arrow;
	};
	AArrowProjectile* First = Stick(FVector(700.f, 0.f, 100.f));
	AArrowProjectile* SecondArrow = Stick(FVector(700.f, 60.f, 100.f));
	TestTrue(TEXT("His arrows stick like hers"), First->IsStuck() && SecondArrow->IsStuck());

	Kate->SetActorLocation(First->GetActorLocation() - FVector(120.f, 0.f, 0.f));
	TestFalse(TEXT("Not picked up before"), Inventory->HasPickedUp(Trickshot));
	TestTrue(TEXT("Picked up within 150 cm"), First->TryRecoverBy(Kate));
	TestEqual(TEXT("As a standard arrow in slot 1"), Inventory->GetArrowCount(1), 11);
	TestTrue(TEXT("Trickshot's arrow noted (the toast shows once)"), Inventory->HasPickedUp(Trickshot));
	TestFalse(TEXT("The toast does not show twice"), Inventory->NoteFirstPickup(Trickshot));
	TestTrue(TEXT("The second one too"), SecondArrow->TryRecoverBy(Kate));
	TestEqual(TEXT("12 standard"), Inventory->GetArrowCount(1), 12);
	return true;
}

// --- Squad and modes -------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeSquadAlert, "Hawkeye.Thug.SquadAlertPropagation", HawkeyeEnemyTest::Flags)

bool FHawkeyeSquadAlert::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	UWorld* World = TestWorld.Get();
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(0.f, -800.f, 0.f));
	AThugCharacter* Spotter = nullptr;
	AThugAIController* SpotterBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, TEXT("hall"), Spotter);
	AThugCharacter* Mate = nullptr;
	AThugAIController* MateBrain = SpawnCrew(TestWorld, FVector(1000.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Mate);
	// Low counters between them: they stop the eye (the visibility channel) and not the shout, which a person hears over them.
	AHawkeyeTestBlocker* AcrossCounter = Cast<AHawkeyeTestBlocker>(
		TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(500.f, 0.f, 60.f), FRotator::ZeroRotator));
	AHawkeyeTestBlocker* KateCounter = Cast<AHawkeyeTestBlocker>(
		TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(0.f, -400.f, 60.f), FRotator::ZeroRotator));
	if (!Kate || !SpotterBrain || !MateBrain || !AcrossCounter || !KateCounter)
	{
		AddError(TEXT("Could not spawn the crew."));
		return false;
	}
	AcrossCounter->SetExtent(FVector(20.f, 500.f, 60.f));
	KateCounter->SetExtent(FVector(300.f, 20.f, 60.f));
	const FVector Lift(0.f, 0.f, 60.f);
	const FVector Over(0.f, 0.f, 300.f);
	const TArray<const AActor*> Bodies = { Spotter, Mate, Kate };
	TestFalse(TEXT("Premise: the spotter has no line to his mate"), HasLine(World, Spotter->GetActorLocation() + Lift, Mate->GetActorLocation() + Lift, Bodies));
	TestFalse(TEXT("Premise: nor to Kate"), HasLine(World, Spotter->GetActorLocation() + Lift, Kate->GetActorLocation() + Lift, Bodies));
	TestFalse(TEXT("Premise: his mate has none to Kate"), HasLine(World, Mate->GetActorLocation() + Lift, Kate->GetActorLocation() + Lift, Bodies));
	TestTrue(TEXT("Control: above the counters the same pairs see each other"),
		HasLine(World, Spotter->GetActorLocation() + Over, Mate->GetActorLocation() + Over, Bodies)
		&& HasLine(World, Spotter->GetActorLocation() + Over, Kate->GetActorLocation() + Over, Bodies));

	Alert(SpotterBrain, Kate);
	TestEqual(TEXT("The spotter is alerted"), Spotter->GetAlertState(), EThugAlertState::Alerted);
	TestEqual(TEXT("His shout goes out in 0.4 s"), SpotterBrain->GetShoutRemaining(), 0.4f, 0.001f);
	TestTrue(TEXT("He has shouted, once"), SpotterBrain->HasShouted());
	Shout(TestWorld, 0.3f);
	TestEqual(TEXT("Nobody told after 0.3 s"), Mate->GetAlertState(), EThugAlertState::Calm);
	Shout(TestWorld, 0.15f);
	TestEqual(TEXT("After 0.4 s, the mate 10 m off with no line to anyone: alerted"), Mate->GetAlertState(), EThugAlertState::Alerted);
	TestTrue(TEXT("On Kate, the spotter's target"), MateBrain->GetTarget() == Kate);
	TestTrue(TEXT("Heading for where the spotter had her"), MateBrain->GetLastStimulusLocation().Equals(Kate->GetActorLocation(), 1.f));
	TestTrue(TEXT("Told, not alerted by his own senses"), MateBrain->WasAlertedByShout());
	TestFalse(TEXT("So he does not shout"), MateBrain->HasShouted());
	TestEqual(TEXT("At his rush speed"), Mate->GetCharacterMovement()->MaxWalkSpeed, MateBrain->RushSpeed);
	ThinkThug(MateBrain, 0.f);
	TestEqual(TEXT("He attacks"), MateBrain->GetMode(), EThugMode::Attack);
	TestTrue(TEXT("The shout is spent"), SpotterBrain->GetShoutRemaining() < 0.f);
	TestEqual(TEXT("One shout sent"), UHawkeyeShoutSubsystem::Get(World)->GetSentCount(), 1);

	// With no sight of her he drops to suspicious after LoseTargetSeconds, and walks to where she was.
	ThinkThug(MateBrain, MateBrain->LoseTargetSeconds + 0.1f);
	TestEqual(TEXT("Never sees her: suspicious after LoseTargetSeconds"), Mate->GetAlertState(), EThugAlertState::Suspicious);
	TestFalse(TEXT("That alert is over"), MateBrain->WasAlertedByShout());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeShoutReach, "Hawkeye.Thug.ShoutReachesItsCrewWhoHearIt", HawkeyeEnemyTest::Flags)

bool FHawkeyeShoutReach::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(0.f, -800.f, 0.f));
	AThugCharacter* Spotter = nullptr;
	AThugAIController* SpotterBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, TEXT("hall"), Spotter);
	AThugCharacter* Told = nullptr;
	AThugAIController* ToldBrain = SpawnCrew(TestWorld, FVector(1000.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Told);
	AThugCharacter* Stranger = nullptr;
	SpawnCrew(TestWorld, FVector(-600.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("dock"), Stranger);
	AThugCharacter* Far = nullptr;
	SpawnCrew(TestWorld, FVector(-1600.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Far);
	AThugCharacter* Off = nullptr;
	AThugAIController* OffBrain = SpawnCrew(TestWorld, FVector(300.f, 300.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Off);
	AThugCharacter* Pacified = nullptr;
	AThugAIController* PacifiedBrain = SpawnCrew(TestWorld, FVector(300.f, -300.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Pacified);
	AThugCharacter* Down = nullptr;
	SpawnCrew(TestWorld, FVector(-300.f, 300.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Down);
	AThugCharacter* Dead = nullptr;
	SpawnCrew(TestWorld, FVector(-300.f, -300.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Dead);
	AThugCharacter* Already = nullptr;
	AThugAIController* AlreadyBrain = SpawnCrew(TestWorld, FVector(600.f, 600.f, 0.f), EThugWeapon::Fists, TEXT("hall"), Already);
	AThugCharacter* Bystander = nullptr;
	SpawnCrew(TestWorld, FVector(0.f, 0.f, 3000.f), EThugWeapon::Fists, TEXT("hall"), Bystander);
	if (!Kate || !SpotterBrain || !ToldBrain || !OffBrain || !PacifiedBrain || !AlreadyBrain || !Down || !Dead || !Stranger || !Far
		|| !Bystander)
	{
		AddError(TEXT("Could not spawn the crews."));
		return false;
	}
	OffBrain->SetThinkingEnabled(false);
	PacifiedBrain->SetPacified(true);
	Down->HitReaction(nullptr);
	TestTrue(TEXT("Premise: he is staggered, out of the fight"), Down->IsIncapacitated());
	Dead->GetHealthComponent()->ApplyDamage(9999.f, Kate);
	// One who is already fighting someone else keeps his own target; his own shout is held back so it tells nobody first.
	AActor* Other = TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(900.f, 900.f, 0.f), FRotator::ZeroRotator);
	AlreadyBrain->SquadAlertDelay = 100.f;
	Alert(AlreadyBrain, Other);

	Alert(SpotterBrain, Kate);
	Shout(TestWorld, 0.5f);
	TestEqual(TEXT("His crew within the radius, in the open: told"), Told->GetAlertState(), EThugAlertState::Alerted);
	TestTrue(TEXT("On Kate"), ToldBrain->GetTarget() == Kate);
	TestEqual(TEXT("Another crew, as near: calm"), Stranger->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("His crew beyond 1500 cm: calm"), Far->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("Thinking off: not told"), Off->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("Pacified: not told"), Pacified->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("Staggered: not told"), Down->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("Dead: not told"), Dead->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("Thirty metres up: out of range, not told"), Bystander->GetAlertState(), EThugAlertState::Calm);
	TestTrue(TEXT("Already alerted on another: unchanged"), AlreadyBrain->GetTarget() == Other);
	TestFalse(TEXT("And not marked as told"), AlreadyBrain->WasAlertedByShout());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeShoutWalls, "Hawkeye.Thug.ShoutIsHeardNotSeen", HawkeyeEnemyTest::Flags)

bool FHawkeyeShoutWalls::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(0.f, -800.f, 0.f));
	AThugCharacter* Spotter = nullptr;
	AThugAIController* SpotterBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, NAME_None, Spotter);
	AThugCharacter* Behind = nullptr;
	SpawnCrew(TestWorld, FVector(0.f, 1000.f, 0.f), EThugWeapon::Fists, NAME_None, Behind);
	AThugCharacter* Open = nullptr;
	SpawnCrew(TestWorld, FVector(1000.f, 0.f, 0.f), EThugWeapon::Fists, NAME_None, Open);
	AHawkeyeTestBlocker* Wall = Cast<AHawkeyeTestBlocker>(
		TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(0.f, 500.f, 0.f), FRotator::ZeroRotator));
	if (!Kate || !SpotterBrain || !Wall)
	{
		AddError(TEXT("Could not spawn the crew and the wall."));
		return false;
	}
	// Floor to ceiling, as the interior hearing test's wall is: no line, no line overhead, no navmesh to go round by.
	Wall->SetExtent(FVector(300.f, 10.f, 300.f));
	Alert(SpotterBrain, Kate);
	Shout(TestWorld, 0.5f);
	TestEqual(TEXT("Through the wall, where the hearing rule stops a noise: not told"), Behind->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("In the open, the same distance: told"), Open->GetAlertState(), EThugAlertState::Alerted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeShoutOutlivesShouter, "Hawkeye.Thug.ShoutOutlivesTheShouter", HawkeyeEnemyTest::Flags)

bool FHawkeyeShoutOutlivesShouter::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(0.f, -800.f, 0.f));
	AThugCharacter* Killed = nullptr;
	AThugAIController* KilledBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, TEXT("a"), Killed);
	AThugCharacter* MateOfKilled = nullptr;
	AThugAIController* MateOfKilledBrain = SpawnCrew(TestWorld, FVector(800.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("a"), MateOfKilled);
	AThugCharacter* Dropped = nullptr;
	AThugAIController* DroppedBrain = SpawnCrew(TestWorld, FVector(0.f, 3000.f, 0.f), EThugWeapon::Bat, TEXT("b"), Dropped);
	AThugCharacter* MateOfDropped = nullptr;
	AThugAIController* MateOfDroppedBrain = SpawnCrew(TestWorld, FVector(800.f, 3000.f, 0.f), EThugWeapon::Fists, TEXT("b"), MateOfDropped);
	if (!Kate || !KilledBrain || !MateOfKilledBrain || !DroppedBrain || !MateOfDroppedBrain)
	{
		AddError(TEXT("Could not spawn the crews."));
		return false;
	}

	Alert(KilledBrain, Kate);
	Alert(DroppedBrain, Kate);
	Shout(TestWorld, 0.2f);
	// He dies inside the delay; the other loses his controller.
	Killed->GetHealthComponent()->ApplyDamage(9999.f, Kate);
	DroppedBrain->UnPossess();
	TestFalse(TEXT("Premise: the killed shouter is gone from the fight"), Killed->GetHealthComponent()->IsAlive());
	TestTrue(TEXT("Premise: the other has no pawn"), DroppedBrain->GetPawn() == nullptr);
	TestEqual(TEXT("Nobody told yet"), MateOfKilled->GetAlertState(), EThugAlertState::Calm);
	Shout(TestWorld, 0.3f);
	TestEqual(TEXT("The dead man's shout is still sent"), MateOfKilled->GetAlertState(), EThugAlertState::Alerted);
	TestTrue(TEXT("With his target"), MateOfKilledBrain->GetTarget() == Kate);
	TestEqual(TEXT("So is the unpossessed one's"), MateOfDropped->GetAlertState(), EThugAlertState::Alerted);
	TestTrue(TEXT("With his target"), MateOfDroppedBrain->GetTarget() == Kate);
	TestEqual(TEXT("Nothing is left pending"), UHawkeyeShoutSubsystem::Get(TestWorld.Get())->GetPendingCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeShoutNoChain, "Hawkeye.Thug.ToldThugDoesNotShout", HawkeyeEnemyTest::Flags)

bool FHawkeyeShoutNoChain::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	UHawkeyeShoutSubsystem* Shouts = UHawkeyeShoutSubsystem::Get(TestWorld.Get());
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(0.f, -800.f, 0.f));
	AThugCharacter* First = nullptr;
	AThugAIController* FirstBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, NAME_None, First);
	AThugCharacter* Second = nullptr;
	AThugAIController* SecondBrain = SpawnCrew(TestWorld, FVector(1200.f, 0.f, 0.f), EThugWeapon::Fists, NAME_None, Second);
	AThugCharacter* Third = nullptr;
	SpawnCrew(TestWorld, FVector(2400.f, 0.f, 0.f), EThugWeapon::Fists, NAME_None, Third);
	if (!Kate || !FirstBrain || !SecondBrain || !Shouts)
	{
		AddError(TEXT("Could not spawn the crew."));
		return false;
	}
	Alert(FirstBrain, Kate);
	Shout(TestWorld, 0.5f);
	TestEqual(TEXT("The second is told"), Second->GetAlertState(), EThugAlertState::Alerted);
	TestEqual(TEXT("The third is in range of the second but not of the first: calm"), Third->GetAlertState(), EThugAlertState::Calm);
	Shout(TestWorld, 5.f);
	TestEqual(TEXT("And stays calm: the second did not shout"), Third->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("One shout in all"), Shouts->GetSentCount(), 1);
	TestEqual(TEXT("None waiting"), Shouts->GetPendingCount(), 0);

	// Alerting again later, by his own senses, shouts again: the second loses her, then sees her.
	ThinkThug(SecondBrain, SecondBrain->LoseTargetSeconds + 0.1f);
	TestEqual(TEXT("Premise: he lost her"), Second->GetAlertState(), EThugAlertState::Suspicious);
	Alert(SecondBrain, Kate);
	TestTrue(TEXT("Alerted by his own senses this time: he shouts"), SecondBrain->HasShouted());
	TestFalse(TEXT("Not marked as told"), SecondBrain->WasAlertedByShout());
	Shout(TestWorld, 0.5f);
	TestEqual(TEXT("His shout is heard by the third"), Third->GetAlertState(), EThugAlertState::Alerted);
	TestEqual(TEXT("Two shouts in all"), Shouts->GetSentCount(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeShoutOnHit, "Hawkeye.Thug.HitThugShoutsAtOnce", HawkeyeEnemyTest::Flags)

bool FHawkeyeShoutOnHit::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	UHawkeyeShoutSubsystem* Shouts = UHawkeyeShoutSubsystem::Get(TestWorld.Get());
	AHawkeyeCharacter* Kate = SpawnPlayerKate(TestWorld, FVector(0.f, -800.f, 0.f));
	AThugCharacter* Victim = nullptr;
	AThugAIController* VictimBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, NAME_None, Victim);
	AThugCharacter* Mate = nullptr;
	AThugAIController* MateBrain = SpawnCrew(TestWorld, FVector(700.f, 0.f, 0.f), EThugWeapon::Fists, NAME_None, Mate);
	AThugCharacter* Second = nullptr;
	AThugAIController* SecondBrain = SpawnCrew(TestWorld, FVector(-700.f, 0.f, 0.f), EThugWeapon::Fists, NAME_None, Second);
	AThugCharacter* Bully = nullptr;
	SpawnCrew(TestWorld, FVector(0.f, 700.f, 0.f), EThugWeapon::Fists, TEXT("elsewhere"), Bully);
	if (!Kate || !Kate->IsPlayerControlled() || !VictimBrain || !MateBrain || !SecondBrain || !Shouts)
	{
		AddError(TEXT("Could not spawn the crew and a player-controlled Kate."));
		return false;
	}

	// Somebody who is not the player hits him: nothing.
	Victim->GetHealthComponent()->ApplyDamage(5.f, Bully);
	TestEqual(TEXT("A blow from another thug is no shout"), Shouts->GetSentCount(), 0);
	TestEqual(TEXT("And no mate is told"), Mate->GetAlertState(), EThugAlertState::Calm);

	// Calm, and she hits him: he is alerted on her and shouts with no delay.
	Victim->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestEqual(TEXT("He is alerted"), Victim->GetAlertState(), EThugAlertState::Alerted);
	TestTrue(TEXT("On her"), VictimBrain->GetTarget() == Kate);
	TestTrue(TEXT("He has shouted"), VictimBrain->HasShouted());
	TestEqual(TEXT("At once: one shout sent with no time passed"), Shouts->GetSentCount(), 1);
	TestEqual(TEXT("A mate is alerted"), Mate->GetAlertState(), EThugAlertState::Alerted);
	TestTrue(TEXT("On her"), MateBrain->GetTarget() == Kate);
	TestEqual(TEXT("So is the other"), Second->GetAlertState(), EThugAlertState::Alerted);
	TestEqual(TEXT("Nothing pending"), Shouts->GetPendingCount(), 0);

	// Again in the same alert: no second shout.
	Victim->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestEqual(TEXT("A second hit in the same alert is not a second shout"), Shouts->GetSentCount(), 1);
	TestEqual(TEXT("Nothing pending"), Shouts->GetPendingCount(), 0);

	// Alerted by his own senses with the shout still waiting: a hit sends that one now, not another.
	AThugCharacter* Sentry = nullptr;
	AThugAIController* SentryBrain = SpawnCrew(TestWorld, FVector(0.f, 3000.f, 0.f), EThugWeapon::Bat, TEXT("post"), Sentry);
	AThugCharacter* Pal = nullptr;
	SpawnCrew(TestWorld, FVector(600.f, 3000.f, 0.f), EThugWeapon::Fists, TEXT("post"), Pal);
	Alert(SentryBrain, Kate);
	TestEqual(TEXT("Premise: his shout waits"), SentryBrain->GetShoutRemaining(), 0.4f, 0.001f);
	TestEqual(TEXT("Premise: the pal is calm"), Pal->GetAlertState(), EThugAlertState::Calm);
	Sentry->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestEqual(TEXT("A hit sends the pending shout at once"), Pal->GetAlertState(), EThugAlertState::Alerted);
	TestEqual(TEXT("It was the one shout"), Shouts->GetSentCount(), 2);
	TestEqual(TEXT("Nothing pending"), Shouts->GetPendingCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeShoutSilentKills, "Hawkeye.Thug.StealthKillsTellNobody", HawkeyeEnemyTest::Flags)

bool FHawkeyeShoutSilentKills::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	UHawkeyeShoutSubsystem* Shouts = UHawkeyeShoutSubsystem::Get(TestWorld.Get());
	AHawkeyeCharacter* Kate = SpawnPlayerKate(TestWorld, FVector(-100.f, 0.f, 0.f));
	AThugCharacter* Taken = nullptr;
	AThugAIController* TakenBrain = SpawnCrew(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, NAME_None, Taken);
	AThugCharacter* Shot = nullptr;
	AThugAIController* ShotBrain = SpawnCrew(TestWorld, FVector(0.f, 600.f, 0.f), EThugWeapon::Bat, NAME_None, Shot);
	AThugCharacter* Mate = nullptr;
	AThugAIController* MateBrain = SpawnCrew(TestWorld, FVector(700.f, 300.f, 0.f), EThugWeapon::Fists, NAME_None, Mate);
	if (!Kate || !Kate->IsPlayerControlled() || !TakenBrain || !ShotBrain || !MateBrain || !Shouts)
	{
		AddError(TEXT("Could not spawn the crew and a player-controlled Kate."));
		return false;
	}
	TestTrue(TEXT("Premise: he can be taken down"), ITakedownable::Execute_CanBeTakenDown(Taken, Kate));
	ITakedownable::Execute_OnTakedown(Taken, Kate);
	TestFalse(TEXT("Taken down: out"), Taken->GetHealthComponent()->IsAlive());
	Shot->GetHealthComponent()->ApplyDamage(500.f, Kate);
	TestFalse(TEXT("One arrow kills the other"), Shot->GetHealthComponent()->IsAlive());
	Shout(TestWorld, 5.f);
	TestEqual(TEXT("Nobody shouted"), Shouts->GetSentCount(), 0);
	TestEqual(TEXT("Nothing pending"), Shouts->GetPendingCount(), 0);
	TestEqual(TEXT("The mate is calm"), Mate->GetAlertState(), EThugAlertState::Calm);
	TestEqual(TEXT("Neither was ever alerted"), Taken->GetAlertState(), EThugAlertState::Calm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeStrikeNoise, "Hawkeye.Thug.LandedStrikeIsHeard", HawkeyeEnemyTest::Flags)

bool FHawkeyeStrikeNoise::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	UWorld* World = TestWorld.Get();
	// A bare test world has no AI system: without one MakeNoise reaches nobody, so this test gives it one before the thugs register.
	World->CreateAISystem();
	AHawkeyeCharacter* Kate = SpawnPlayerKate(TestWorld, FVector::ZeroVector);
	AThugCharacter* Victim = nullptr;
	AThugAIController* VictimBrain = SpawnCrew(TestWorld, FVector(100.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("victim"), Victim);
	// Backs to the fight, one within hearing (1200 cm x 1.0) and one beyond.
	AThugCharacter* Near = nullptr;
	AThugAIController* NearBrain = SpawnCrew(TestWorld, FVector(700.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("bystanders"), Near);
	AThugCharacter* Far = nullptr;
	SpawnCrew(TestWorld, FVector(1800.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("bystanders"), Far);
	if (!Kate || !Kate->IsPlayerControlled() || !VictimBrain || !NearBrain)
	{
		AddError(TEXT("Could not spawn Kate and the thugs."));
		return false;
	}
	Near->SetActorRotation(FRotator::ZeroRotator);
	Far->SetActorRotation(FRotator::ZeroRotator);
	TestEqual(TEXT("A landed strike makes a noise of loudness 1"), Kate->GetStrikeNoiseLoudness(), 1.f);
	TestTrue(TEXT("Below a gunshot, so a calm thug is made suspicious, not alerted"), Kate->GetStrikeNoiseLoudness() < NearBrain->GunshotLoudnessThreshold);
	// Settle the world's perception (the thugs register as listeners) before the blow.
	TickPerception(TestWorld, 0.1f);

	TestTrue(TEXT("The light starts"), Kate->StartLightAttack());
	Kate->AdvanceMeleeFlow(0.1f);
	Kate->GetMeleeComponent()->AdvanceAttack(0.11f);
	TestTrue(TEXT("Premise: it landed"), Victim->GetHealthComponent()->GetCurrentHealth() < 100.f);
	TickPerception(TestWorld, 0.1f);
	TestEqual(TEXT("The thug with his back to the fight, 7 m off, turns suspicious"), Near->GetAlertState(), EThugAlertState::Suspicious);
	TestTrue(TEXT("Toward the blow"), FVector::Dist2D(NearBrain->GetLastStimulusLocation(), FVector(100.f, 0.f, 0.f)) < 150.f);
	TestEqual(TEXT("The one 18 m off hears nothing"), Far->GetAlertState(), EThugAlertState::Calm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeParryNoise, "Hawkeye.Thug.ParryIsHeard", HawkeyeEnemyTest::Flags)

bool FHawkeyeParryNoise::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	TestWorld.Get()->CreateAISystem();
	AHawkeyeCharacter* Kate = SpawnPlayerKate(TestWorld, FVector::ZeroVector);
	AThugCharacter* Swinger = nullptr;
	AThugAIController* SwingerBrain = SpawnCrew(TestWorld, FVector(100.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("swinger"), Swinger);
	AThugCharacter* Near = nullptr;
	AThugAIController* NearBrain = SpawnCrew(TestWorld, FVector(700.f, 0.f, 0.f), EThugWeapon::Fists, TEXT("bystanders"), Near);
	if (!Kate || !Kate->IsPlayerControlled() || !SwingerBrain || !NearBrain)
	{
		AddError(TEXT("Could not spawn Kate and the thugs."));
		return false;
	}
	Swinger->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Near->SetActorRotation(FRotator::ZeroRotator);
	TickPerception(TestWorld, 0.1f);

	TestTrue(TEXT("He winds up a swing"), Swinger->GetMeleeComponent()->StartAttack(Swinger->GetMeleeAttack()));
	TestTrue(TEXT("She parries it"), Kate->TryParry());
	TickPerception(TestWorld, 0.1f);
	TestEqual(TEXT("A parry is the same noise: the thug 6 m off with his back to it turns suspicious"), Near->GetAlertState(),
		EThugAlertState::Suspicious);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugModePriority, "Hawkeye.Thug.ModePriority", HawkeyeEnemyTest::Flags)

bool FHawkeyeThugModePriority::RunTest(const FString& Parameters)
{
	using namespace HawkeyeEnemyTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Bat, Thug);
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector(1000.f, 0.f, 0.f));
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the thug and Kate."));
		return false;
	}
	ThinkThug(Brain, 0.f);
	TestEqual(TEXT("Calm: patrol"), Brain->GetMode(), EThugMode::Patrol);
	Brain->ReportStimulus(EStimulusKind::Hearing, Kate->GetActorLocation(), true, 1.f);
	ThinkThug(Brain, 0.f);
	TestEqual(TEXT("Suspicious: investigate"), Brain->GetMode(), EThugMode::Investigate);
	Alert(Brain, Kate);
	ThinkThug(Brain, 0.f);
	TestEqual(TEXT("Alerted: attack"), Brain->GetMode(), EThugMode::Attack);
	Brain->SetHeld(true);
	ThinkThug(Brain, 0.f);
	TestEqual(TEXT("Held beats everything"), Brain->GetMode(), EThugMode::Stunned);
	Brain->SetHeld(false);
	Brain->SetThinkingEnabled(false);
	ThinkThug(Brain, 0.f);
	TestEqual(TEXT("Switched off: stunned"), Brain->GetMode(), EThugMode::Stunned);
	Brain->SetThinkingEnabled(true);
	Thug->Knockdown(Kate);
	ThinkThug(Brain, 0.f);
	TestEqual(TEXT("On the floor: stunned"), Brain->GetMode(), EThugMode::Stunned);

	// The cover query the builder writes: a donut of candidates, a blocked-trace filter, nearest first.
	UEnvQuery* Query = NewObject<UEnvQuery>(GetTransientPackage());
	UHawkeyeThugTreeBuilder::FillCoverQuery(Query, 800.f);
	TestEqual(TEXT("EQS_CoverPoints shape"), UHawkeyeThugTreeBuilder::DescribeCoverQuery(Query),
		FString(TEXT("generator Donut (outer 800 cm), tests Trace+Distance")));
	return true;
}

#endif

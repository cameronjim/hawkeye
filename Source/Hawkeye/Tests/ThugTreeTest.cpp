#include "Combat/ArrowDefinition.h"
#include "Combat/BowComponent.h"
#include "Combat/BowDefinition.h"
#include "Combat/CombatTokenSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeleeComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/WeaponComponent.h"
#include "Misc/AutomationTest.h"
#include "Player/HawkeyeCharacter.h"
#include "StateTree.h"
#include "Tests/HawkeyeTestUtils.h"
#include "World/GrappleAnchor.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"
#include "World/ThugTreeBuilder.h"
#include "World/ThugTreeComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * ST_Thug is the one place a thug's decisions live (claude-docs/architecture.md, "Thugs"): the tree compiles and
 * matches what the builder writes, every thug runs it, each sensed situation lands on the leaf the design names,
 * and a thug never runs two fight tasks at once.
 */
namespace HawkeyeThugTreeTest
{
	static constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static const TCHAR* TreePath = TEXT("/Game/Blueprints/AI/Thug/ST_Thug.ST_Thug");

	/** The leaves a fight runs; a thug's active path holds at most one. */
	static const FName FightLeaves[] = { HawkeyeThugStates::BackAway, HawkeyeThugStates::ArcherZip, HawkeyeThugStates::Hide,
		HawkeyeThugStates::Relocate, HawkeyeThugStates::StepOut, HawkeyeThugStates::PeekBurst, HawkeyeThugStates::HoldFire,
		HawkeyeThugStates::StandOff, HawkeyeThugStates::CloseQuarters, HawkeyeThugStates::Approach, HawkeyeThugStates::TakeCover,
		HawkeyeThugStates::Burst, HawkeyeThugStates::Draw, HawkeyeThugStates::BackOff, HawkeyeThugStates::Swing,
		HawkeyeThugStates::Pressed, HawkeyeThugStates::HoldRing };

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

	static AHawkeyeCharacter* SpawnKate(const FHawkeyeTestWorld& TestWorld, const FVector& Location)
	{
		return Cast<AHawkeyeCharacter>(TestWorld.SpawnActor(AHawkeyeCharacter::StaticClass(), Location, FRotator::ZeroRotator));
	}

	static void Alert(AThugAIController* Brain, AActor* Target)
	{
		Brain->SetTarget(Target);
		Brain->ReportStimulus(EStimulusKind::Hearing, Target->GetActorLocation(), true, Brain->GunshotLoudnessThreshold);
	}

	static FName LeafOf(const AThugAIController* Brain)
	{
		const TArray<FName> Path = Brain->StateTreeComponent->GetActiveStatePath();
		return Path.IsEmpty() ? NAME_None : Path.Last();
	}

	static FString PathOf(const AThugAIController* Brain)
	{
		TArray<FString> Names;
		for (const FName& Name : Brain->StateTreeComponent->GetActiveStatePath())
		{
			Names.Add(Name.ToString());
		}
		return FString::Join(Names, TEXT(" > "));
	}

	/** Thinks in 0.25 s steps until Leaf is active or MaxSteps run out; true when it was reached. */
	static bool StepUntil(AThugAIController* Brain, FName Leaf, int32 MaxSteps)
	{
		for (int32 Step = 0; Step < MaxSteps && LeafOf(Brain) != Leaf; ++Step)
		{
			ThinkThug(Brain, 0.25f);
		}
		return LeafOf(Brain) == Leaf;
	}

	/** An invulnerable Kate facing +X, so a thug's blow on her is no part of what a test is about. */
	static AHawkeyeCharacter* SpawnSafeKate(const FHawkeyeTestWorld& TestWorld, const FVector& Location)
	{
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld, Location);
		if (Kate && Kate->GetHealthComponent())
		{
			Kate->GetHealthComponent()->SetInvulnerable(true);
		}
		return Kate;
	}

	/** An invulnerable Kate under a player controller: the player to a thug's daze rule (the hit must be hers). */
	static AHawkeyeCharacter* SpawnPlayerKate(const FHawkeyeTestWorld& TestWorld, const FVector& Location)
	{
		AHawkeyeCharacter* Kate = SpawnSafeKate(TestWorld, Location);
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

	/**
	 * One step of Dt as the game runs it for a thug: the world's clock, his stagger, his think and tree, his swing.
	 * Returns his leaf after it.
	 */
	static FName StepFight(const FHawkeyeTestWorld& TestWorld, AThugAIController* Brain, float Dt)
	{
		TestWorld.AdvanceClock(Dt);
		AThugCharacter* Thug = Brain->GetThug();
		Thug->UpdateStaggerForTest(Dt);
		ThinkThug(Brain, Dt);
		Thug->GetMeleeComponent()->AdvanceAttack(Dt);
		return LeafOf(Brain);
	}

	/** How far (degrees, flat) his facing is from the way to Target. */
	static float FacingError(const AActor* Thug, const AActor* Target)
	{
		const FVector To = (Target->GetActorLocation() - Thug->GetActorLocation()).GetSafeNormal2D();
		return FMath::Abs(FMath::FindDeltaAngleDegrees(Thug->GetActorRotation().Yaw, To.Rotation().Yaw));
	}

	/** BP_Archer's bow, as EnemyTypesTest arms him. */
	static void ArmArcher(AThugCharacter* Thug)
	{
		UBowDefinition* Bow = NewObject<UBowDefinition>(Thug);
		Bow->FullDrawSeconds = 1.2f;
		Bow->MaxSpeed = 5000.f;
		UArrowDefinition* Arrow = NewObject<UArrowDefinition>(Thug);
		Arrow->Slot = 1;
		Arrow->Damage = 30.f;
		Thug->GetBowComponent()->OwnBow = Bow;
		Thug->GetBowComponent()->OwnArrow = Arrow;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTreeCompiles, "Hawkeye.ThugTree.Compiles", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTreeCompiles::RunTest(const FString& Parameters)
{
	UStateTree* Built = NewObject<UStateTree>(GetTransientPackage());
	if (!TestTrue(TEXT("The builder's tree compiles (errors are in LogHawkeye)"), UHawkeyeThugTreeBuilder::FillThugStateTree(Built)))
	{
		return false;
	}
	TestTrue(TEXT("And is ready to run"), Built->IsReadyToRun());
	TestEqual(TEXT("Its shape: priority at the root, the fight by weapon under Attack"),
		UHawkeyeThugTreeBuilder::DescribeThugStateTree(Built),
		FString(TEXT("Thug(Stunned, Dazed, Reposition(BackAway, ArcherZip), Cover(Hide, Relocate, Peek(StepOut, PeekBurst)), "
					 "Attack(HoldFire, StandOff, Gunner(CloseQuarters, Approach, TakeCover, Burst), Archer(Draw), "
					 "Melee(BackOff, Swing, Pressed, HoldRing)), "
					 "Investigate, Patrol)")));

	UStateTree* Asset = LoadObject<UStateTree>(nullptr, HawkeyeThugTreeTest::TreePath);
	if (!TestNotNull(TEXT("ST_Thug exists"), Asset))
	{
		return false;
	}
	TestTrue(TEXT("ST_Thug is ready to run"), Asset->IsReadyToRun());
	TestEqual(TEXT("ST_Thug on disk is what the builder writes (if not, run Tools/Editor/create_enemies.py)"),
		UHawkeyeThugTreeBuilder::DescribeThugStateTree(Asset), UHawkeyeThugTreeBuilder::DescribeThugStateTree(Built));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTreeCppThug, "Hawkeye.ThugTree.CppThugRunsTree", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTreeCppThug::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, EThugWeapon::Fists, Thug);
	if (!Brain)
	{
		AddError(TEXT("Could not spawn a thug."));
		return false;
	}
	TestNull(TEXT("A thug spawned from C++ names no tree of his own"), Thug->ThugStateTree.Get());
	TestTrue(TEXT("He runs a tree all the same"), Brain->StateTreeComponent->IsRunning());
	TestEqual(TEXT("ST_Thug"), Brain->DefaultStateTree.ToSoftObjectPath().ToString(), FString(TreePath));
	ThinkThug(Brain, 0.25f);
	TestEqual(TEXT("Calm, he patrols"), PathOf(Brain), FString(TEXT("Thug > Patrol")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTreeLeaves, "Hawkeye.ThugTree.LeafFromSituation", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTreeLeaves::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	struct FSituation
	{
		const TCHAR* Name;
		EThugWeapon Weapon;
		FVector Kate;
		/** Sets the scene after the thug, Kate (and her anchors) are in; false when it could not. */
		TFunction<bool(const FHawkeyeTestWorld&, AThugAIController*, AThugCharacter*, AHawkeyeCharacter*)> Setup;
		FName Leaf;
	};
	const TArray<FSituation> Situations = {
		{ TEXT("calm"), EThugWeapon::Bat, FVector(1000.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld&, AThugAIController*, AThugCharacter*, AHawkeyeCharacter*) { return true; },
			HawkeyeThugStates::Patrol },
		{ TEXT("suspicious"), EThugWeapon::Bat, FVector(1000.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld&, AThugAIController* Brain, AThugCharacter*, AHawkeyeCharacter* Kate)
			{
				Brain->ReportStimulus(EStimulusKind::Hearing, Kate->GetActorLocation(), true, 1.f);
				return true;
			},
			HawkeyeThugStates::Investigate },
		{ TEXT("alerted melee off the ring, no token"), EThugWeapon::Bat, FVector(1000.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld&, AThugAIController* Brain, AThugCharacter*, AHawkeyeCharacter* Kate)
			{
				Alert(Brain, Kate);
				return true;
			},
			HawkeyeThugStates::HoldRing },
		{ TEXT("alerted melee in reach, given the token"), EThugWeapon::Bat, FVector(200.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld&, AThugAIController* Brain, AThugCharacter*, AHawkeyeCharacter* Kate)
			{
				Alert(Brain, Kate);
				return true;
			},
			HawkeyeThugStates::Swing },
		{ TEXT("target down"), EThugWeapon::Bat, FVector(200.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld&, AThugAIController* Brain, AThugCharacter* Thug, AHawkeyeCharacter* Kate)
			{
				Alert(Brain, Kate);
				ThinkThug(Brain, 0.25f);
				Kate->GetHealthComponent()->ApplyDamage(1000.f, Thug);
				return AThugAIController::IsTargetDown(Kate);
			},
			HawkeyeThugStates::StandOff },
		{ TEXT("stunned mid-swing"), EThugWeapon::Bat, FVector(200.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld&, AThugAIController* Brain, AThugCharacter*, AHawkeyeCharacter* Kate)
			{
				Alert(Brain, Kate);
				const bool bSwinging = StepUntil(Brain, HawkeyeThugStates::Swing, 4);
				Brain->SetHeld(true);
				return bSwinging;
			},
			HawkeyeThugStates::Stunned },
		{ TEXT("gunner in the open, aimed at"), EThugWeapon::Pistol, FVector(-500.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld& TestWorld, AThugAIController* Brain, AThugCharacter*, AHawkeyeCharacter* Kate)
			{
				// A crate off to his side to duck behind; she faces him and raises her aim.
				AHawkeyeTestBlocker* Crate = Cast<AHawkeyeTestBlocker>(
					TestWorld.SpawnActor(AHawkeyeTestBlocker::StaticClass(), FVector(-200.f, 350.f, 0.f), FRotator::ZeroRotator));
				Crate->SetExtent(FVector(100.f, 150.f, 200.f));
				Kate->StartAim();
				Alert(Brain, Kate);
				ThinkThug(Brain, 0.25f);
				return Brain->IsAimedAt();
			},
			HawkeyeThugStates::Hide },
		{ TEXT("archer crowded"), EThugWeapon::Bow, FVector(500.f, 0.f, 0.f),
			[](const FHawkeyeTestWorld& TestWorld, AThugAIController* Brain, AThugCharacter* Thug, AHawkeyeCharacter* Kate)
			{
				ArmArcher(Thug);
				TestWorld.SpawnActor(AGrappleAnchor::StaticClass(), FVector(-1500.f, 0.f, 0.f), FRotator::ZeroRotator);
				Alert(Brain, Kate);
				return true;
			},
			HawkeyeThugStates::ArcherZip },
	};

	for (const FSituation& Situation : Situations)
	{
		FHawkeyeTestWorld TestWorld;
		AThugCharacter* Thug = nullptr;
		AThugAIController* Brain = SpawnThug(TestWorld, FVector::ZeroVector, Situation.Weapon, Thug);
		AHawkeyeCharacter* Kate = SpawnKate(TestWorld, Situation.Kate);
		if (!Brain || !Kate)
		{
			AddError(FString::Printf(TEXT("%s: could not spawn the thug and Kate."), Situation.Name));
			continue;
		}
		// She faces him, so her aim (when she raises it) is on him.
		Kate->SetActorRotation((Thug->GetActorLocation() - Kate->GetActorLocation()).Rotation());
		if (!TestTrue(FString::Printf(TEXT("%s: the scene is set"), Situation.Name), Situation.Setup(TestWorld, Brain, Thug, Kate)))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: %s within 2 s (at %s)"), Situation.Name, *Situation.Leaf.ToString(), *PathOf(Brain)),
			StepUntil(Brain, Situation.Leaf, 8));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTreeOneTask, "Hawkeye.ThugTree.OneFightTaskAtATime", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTreeOneTask::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AHawkeyeCharacter* Kate = SpawnKate(TestWorld, FVector::ZeroVector);
	const EThugWeapon Weapons[] = { EThugWeapon::Fists, EThugWeapon::Bat, EThugWeapon::Fists, EThugWeapon::Pistol };
	TArray<AThugAIController*> Brains;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Weapons); ++Index)
	{
		AThugCharacter* Thug = nullptr;
		const FVector At = FRotator(0.f, Index * 90.f, 0.f).Vector() * (Weapons[Index] == EThugWeapon::Pistol ? 700.f : 250.f);
		if (AThugAIController* Brain = SpawnThug(TestWorld, At, Weapons[Index], Thug))
		{
			Brains.Add(Brain);
		}
	}
	if (!Kate || Brains.Num() != UE_ARRAY_COUNT(Weapons))
	{
		AddError(TEXT("Could not spawn Kate and four thugs."));
		return false;
	}
	for (AThugAIController* Brain : Brains)
	{
		Alert(Brain, Kate);
	}

	int32 Violations = 0;
	TSet<FName> Seen;
	for (int32 Step = 0; Step < 40; ++Step)
	{
		TestWorld.AdvanceClock(0.25f);
		for (AThugAIController* Brain : Brains)
		{
			ThinkThug(Brain, 0.25f);
			const TArray<FName> Path = Brain->StateTreeComponent->GetActiveStatePath();
			int32 FightTasks = 0;
			for (const FName& Name : Path)
			{
				FightTasks += UE_ARRAY_COUNT(FightLeaves) > 0 && TArrayView<const FName>(FightLeaves).Contains(Name) ? 1 : 0;
			}
			Seen.Add(Path.IsEmpty() ? NAME_None : Path.Last());
			if (FightTasks > 1)
			{
				++Violations;
				AddError(FString::Printf(TEXT("Step %d: %s runs %d fight tasks (%s)."), Step, *GetNameSafe(Brain->GetPawn()), FightTasks,
					*PathOf(Brain)));
			}
		}
	}
	TestEqual(TEXT("No thug ever runs two fight tasks"), Violations, 0);
	TestTrue(TEXT("The melee thugs took turns: some held the ring while one swung"),
		Seen.Contains(HawkeyeThugStates::HoldRing) && Seen.Contains(HawkeyeThugStates::Swing));
	return true;
}

// --- Staying in the fight (gameplay-semantics.md, "Staying in the fight") ------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTreePressedHolds, "Hawkeye.ThugTree.PressedHoldsHisGround", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTreePressedHolds::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	// 150 cm from her, his back to her (he faces +X, she is at the origin).
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(150.f, 0.f, 0.f), EThugWeapon::Fists, Thug);
	AHawkeyeCharacter* Kate = SpawnSafeKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the thug and Kate."));
		return false;
	}
	Brain->LoseTargetSeconds = 1000.f;
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);
	// Three swings done: without the new rules the stagger would end in BackOff (and the cooldown on HoldRing's walk).
	for (int32 Swing = 0; Swing < 3; ++Swing)
	{
		Brain->FinishSwing();
	}
	TestTrue(TEXT("Three swings: a back-off is owed"), Brain->Senses(EThugSense::BackOffOwed));

	// Her punch lands.
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("He is staggered"), Thug->IsStaggered());
	TestEqual(TEXT("The stagger starts the swing count again"), Brain->GetSwingsSinceBackOff(), 0);
	TestTrue(TEXT("He is pressed: her hit, and she is within 250 cm"), Brain->Senses(EThugSense::Pressed));

	const float StartDistance = static_cast<float>(FVector::Dist2D(Thug->GetActorLocation(), Kate->GetActorLocation()));
	float FarthestDistance = StartDistance;
	TSet<FName> Seen;
	bool bPressedAfterStagger = false;
	for (float Elapsed = 0.f; Elapsed < 1.4f; Elapsed += 0.05f)
	{
		const FName Leaf = StepFight(TestWorld, Brain, 0.05f);
		Seen.Add(Leaf);
		bPressedAfterStagger |= !Thug->IsStaggered() && Leaf == HawkeyeThugStates::Pressed;
		FarthestDistance = FMath::Max(FarthestDistance,
			static_cast<float>(FVector::Dist2D(Thug->GetActorLocation(), Kate->GetActorLocation())));
	}
	AddInfo(FString::Printf(TEXT("Leaves seen: %s; facing off by %.1f deg."),
		*FString::JoinBy(Seen, TEXT(", "), [](const FName& Name) { return Name.ToString(); }), FacingError(Thug, Kate)));
	TestTrue(TEXT("Out of the stagger he is in Pressed"), bPressedAfterStagger);
	TestFalse(TEXT("Never HoldRing: no walk out to the ring"), Seen.Contains(HawkeyeThugStates::HoldRing));
	TestFalse(TEXT("Never BackOff"), Seen.Contains(HawkeyeThugStates::BackOff));
	TestTrue(TEXT("His distance to her does not grow"), FarthestDistance <= StartDistance + 1.f);
	TestTrue(TEXT("He ends up facing her (within 3 degrees)"), FacingError(Thug, Kate) <= 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTreePressedSwings, "Hawkeye.ThugTree.PressedThugSwingsAgain", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTreePressedSwings::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(-150.f, 0.f, 0.f), EThugWeapon::Fists, Thug);
	AHawkeyeCharacter* Kate = SpawnSafeKate(TestWorld, FVector::ZeroVector);
	const UCombatTokenSubsystem* Tokens = UCombatTokenSubsystem::Get(TestWorld.Get());
	if (!Brain || !Kate || !Tokens)
	{
		AddError(TEXT("Could not spawn the thug and Kate."));
		return false;
	}
	Brain->LoseTargetSeconds = 1000.f;
	// A shorter cooldown than the default 1.2 s, so it runs out inside the 1.5 s she keeps him pressed: the test is about
	// what he does when his turn comes back while she is on him, not about the cooldown's length.
	Brain->MeleeCooldownSeconds = 0.5f;
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);
	UMeleeComponent* Melee = Thug->GetMeleeComponent();

	// His first swing, start to end.
	bool bSwung = false;
	for (int32 Step = 0; Step < 60 && !(bSwung && !Melee->IsAttacking()); ++Step)
	{
		StepFight(TestWorld, Brain, 0.05f);
		bSwung |= Melee->IsAttacking();
	}
	if (!TestTrue(TEXT("He swings first, and it ends"), bSwung && !Melee->IsAttacking()))
	{
		return false;
	}
	// The tree sees it end: token back, cooldown on.
	StepFight(TestWorld, Brain, 0.05f);
	TestTrue(TEXT("The finished swing started the cooldown"), Brain->GetMeleeCooldownRemaining() > 0.f);

	// She hits him as it ends.
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TSet<FName> Seen;
	bool bSwungAgain = false;
	bool bHeldToken = false;
	for (float Elapsed = 0.f; Elapsed < 1.5f && !bSwungAgain; Elapsed += 0.05f)
	{
		Seen.Add(StepFight(TestWorld, Brain, 0.05f));
		bHeldToken |= Tokens->HoldsToken(Thug);
		bSwungAgain |= Melee->IsAttacking();
	}
	AddInfo(FString::Printf(TEXT("Leaves seen: %s."), *FString::JoinBy(Seen, TEXT(", "), [](const FName& Name) { return Name.ToString(); })));
	TestTrue(TEXT("Pressed, he held his ground"), Seen.Contains(HawkeyeThugStates::Pressed));
	TestFalse(TEXT("And never walked to the ring"), Seen.Contains(HawkeyeThugStates::HoldRing));
	TestTrue(TEXT("He was given a token"), bHeldToken);
	TestTrue(TEXT("And swung again while she pressed him"), bSwungAgain);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugStaggerResets, "Hawkeye.Thug.StaggerResetsTheBackOff", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugStaggerResets::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(150.f, 0.f, 0.f), EThugWeapon::Fists, Thug);
	AHawkeyeCharacter* Kate = SpawnSafeKate(TestWorld, FVector::ZeroVector);
	const UCombatTokenSubsystem* Tokens = UCombatTokenSubsystem::Get(TestWorld.Get());
	if (!Brain || !Kate || !Tokens)
	{
		AddError(TEXT("Could not spawn the thug and Kate."));
		return false;
	}
	// Facing her this time.
	Thug->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Brain->LoseTargetSeconds = 1000.f;
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);
	Brain->FinishSwing();
	Brain->FinishSwing();
	TestEqual(TEXT("Two swings counted"), Brain->GetSwingsSinceBackOff(), 2);
	// Past the cooldown those two left, then into his third swing.
	UMeleeComponent* Melee = Thug->GetMeleeComponent();
	for (int32 Step = 0; Step < 60 && !Melee->IsWindingUp(); ++Step)
	{
		StepFight(TestWorld, Brain, 0.05f);
	}
	if (!TestTrue(TEXT("He winds up a third swing"), Melee->IsWindingUp()))
	{
		return false;
	}
	TestEqual(TEXT("Nothing on the cooldown while he swings"), Brain->GetMeleeCooldownRemaining(), 0.f);

	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestFalse(TEXT("Her punch cancels the swing"), Melee->IsAttacking());
	TestEqual(TEXT("The cancelled swing sets no cooldown: he may ask again once the stagger ends"),
		Brain->GetMeleeCooldownRemaining(), 0.f);
	TestEqual(TEXT("And the count toward the back-off starts again"), Brain->GetSwingsSinceBackOff(), 0);
	TestFalse(TEXT("No back-off is owed"), Brain->Senses(EThugSense::BackOffOwed));
	StepFight(TestWorld, Brain, Brain->ThinkIntervalSeconds);
	TestFalse(TEXT("He still gives the token back when staggered"), Tokens->HoldsToken(Thug));

	// Who hit him matters: someone who is not his target does not press him.
	AHawkeyeCharacter* Stranger = SpawnSafeKate(TestWorld, FVector(150.f, 100.f, 0.f));
	if (!TestNotNull(TEXT("A stranger"), Stranger))
	{
		return false;
	}
	Brain->NotifyHitBy(Stranger);
	TestFalse(TEXT("A hit from someone who is not his target does not press him"), Brain->Senses(EThugSense::Pressed));
	Brain->NotifyHitBy(Kate);
	TestTrue(TEXT("His target's does"), Brain->Senses(EThugSense::Pressed));
	Kate->SetActorLocation(FVector(-200.f, 0.f, 0.f));
	TestFalse(TEXT("Not once she is past PressedRadius (350 cm off)"), Brain->Senses(EThugSense::Pressed));
	Kate->SetActorLocation(FVector::ZeroVector);
	TestWorld.AdvanceClock(Brain->PressedMemorySeconds + 0.05f);
	TestFalse(TEXT("Nor PressedMemorySeconds after her hit"), Brain->Senses(EThugSense::Pressed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugTurnsAtARate, "Hawkeye.Thug.TurnsAtARate", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugTurnsAtARate::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	TestEqual(TEXT("A step toward: clamped to the step"), AThugAIController::StepYawToward(0.f, 90.f, 54.f), 54.f, 0.01f);
	TestEqual(TEXT("The short way round"), AThugAIController::StepYawToward(170.f, -170.f, 54.f), -170.f, 0.01f);
	TestEqual(TEXT("Within the step: there"), AThugAIController::StepYawToward(10.f, 30.f, 54.f), 30.f, 0.01f);

	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	// On the ring already (220 cm out), his back to her; in his cooldown, so he waits there and turns.
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(220.f, 0.f, 0.f), EThugWeapon::Fists, Thug);
	AHawkeyeCharacter* Kate = SpawnSafeKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the thug and Kate."));
		return false;
	}
	TestEqual(TEXT("540 degrees a second"), Brain->CombatTurnRateDegreesPerSecond, 540.f);
	Brain->bFidgetOnRing = false;
	Brain->LoseTargetSeconds = 1000.f;
	Alert(Brain, Kate);
	Brain->FinishSwing();
	const float Dt = 0.05f;
	// The first step only enters the tree's states (their tasks start with no time gone); the turn is in the next.
	StepFight(TestWorld, Brain, Dt);
	TestTrue(TEXT("Waiting on the ring"), LeafOf(Brain) == HawkeyeThugStates::HoldRing);
	const float Before = Thug->GetActorRotation().Yaw;
	TestEqual(TEXT("She is 180 degrees behind him"), FacingError(Thug, Kate), 180.f, 0.5f);
	StepFight(TestWorld, Brain, Dt);
	const float Turned = FMath::Abs(FMath::FindDeltaAngleDegrees(Before, Thug->GetActorRotation().Yaw));
	AddInfo(FString::Printf(TEXT("Turned %.1f deg in one %.2f s tick."), Turned, Dt));
	TestTrue(TEXT("One tick turns him no more than the rate allows"), Turned <= Brain->CombatTurnRateDegreesPerSecond * Dt + 0.1f);
	TestTrue(TEXT("But he does turn"), Turned > 1.f);
	for (int32 Step = 0; Step < 8; ++Step)
	{
		StepFight(TestWorld, Brain, Dt);
	}
	TestTrue(TEXT("A third of a second later he faces her"), FacingError(Thug, Kate) <= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeThugRingAndBackOff, "Hawkeye.Thug.RingAndBackOff", HawkeyeThugTreeTest::Flags)

bool FHawkeyeThugRingAndBackOff::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = SpawnThug(TestWorld, FVector(200.f, 0.f, 0.f), EThugWeapon::Fists, Thug);
	AHawkeyeCharacter* Kate = SpawnSafeKate(TestWorld, FVector::ZeroVector);
	if (!Brain || !Kate)
	{
		AddError(TEXT("Could not spawn the thug and Kate."));
		return false;
	}
	TestEqual(TEXT("The ring is 220 cm out"), Brain->MeleeWaitRingDistance, 220.f);
	TestEqual(TEXT("He backs off after three swings"), Brain->MeleeSwingsBeforeBackOff, 3);
	TestEqual(TEXT("By 120 cm"), Brain->MeleeBackOffDistance, 120.f);
	Thug->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Brain->bFidgetOnRing = false;
	Brain->LoseTargetSeconds = 1000.f;
	Alert(Brain, Kate);
	TestWorld.AdvanceClock(1.f);

	// Not pressed, in his cooldown: to the ring.
	Brain->FinishSwing();
	StepFight(TestWorld, Brain, 0.05f);
	TestFalse(TEXT("Nobody has hit him: not pressed"), Brain->Senses(EThugSense::Pressed));
	TestTrue(TEXT("He holds the ring"), LeafOf(Brain) == HawkeyeThugStates::HoldRing);
	TestEqual(TEXT("His place on it is 220 cm from her"),
		static_cast<float>(FVector::Dist2D(Brain->GetCircleSpot(), Kate->GetActorLocation())), 220.f, 1.f);

	// Two more swings of his own make three: he backs off 120 cm, straight back from her.
	const int32 BackOffsBefore = Brain->GetBackOffsStarted();
	const float Distance = static_cast<float>(FVector::Dist2D(Thug->GetActorLocation(), Kate->GetActorLocation()));
	UMeleeComponent* Melee = Thug->GetMeleeComponent();
	int32 Swings = 0;
	bool bWasSwinging = false;
	for (int32 Step = 0; Step < 240 && Brain->GetBackOffsStarted() == BackOffsBefore; ++Step)
	{
		StepFight(TestWorld, Brain, 0.05f);
		Swings += Melee->IsAttacking() && !bWasSwinging ? 1 : 0;
		bWasSwinging = Melee->IsAttacking();
		if (Brain->GetBackOffsStarted() == BackOffsBefore)
		{
			TestTrue(TEXT("No back-off before the third swing"), LeafOf(Brain) != HawkeyeThugStates::BackOff);
		}
	}
	TestEqual(TEXT("Two more swings"), Swings, 2);
	TestEqual(TEXT("After three swings he backs off"), Brain->GetBackOffsStarted(), BackOffsBefore + 1);
	TestEqual(TEXT("120 cm further from her"),
		static_cast<float>(FVector::Dist2D(Brain->GetBackOffGoal(), Kate->GetActorLocation())), Distance + 120.f, 1.f);
	// The test world has no navigation, so the move ends where it starts: the back-pedal is the actuator's, checked here.
	TestFalse(TEXT("Over (no navmesh to walk), the movement has its turning back"), Brain->IsBackPedalling());
	TestTrue(TEXT("And orients to movement again"), Thug->GetCharacterMovement()->bOrientRotationToMovement);
	Brain->FinishSwing();
	Brain->FinishSwing();
	Brain->FinishSwing();
	TestTrue(TEXT("A back-off starts"), Brain->StartBackOff());
	TestTrue(TEXT("Back-pedalling: the movement does not turn him to his path"),
		Brain->IsBackPedalling() && !Thug->GetCharacterMovement()->bOrientRotationToMovement);
	TestEqual(TEXT("At BackPedalSpeed, 200 cm/s, not the rush"), Thug->GetCharacterMovement()->MaxWalkSpeed, 200.f);
	Thug->SetActorRotation(FRotator(0.f, 0.f, 0.f));
	for (int32 Step = 0; Step < 8; ++Step)
	{
		Brain->TurnTowardTarget(0.05f);
	}
	TestTrue(TEXT("He turns to face her as he goes"), FacingError(Thug, Kate) <= 1.f);
	Brain->EndBackOff();
	TestTrue(TEXT("Done, the movement turns him again"), !Brain->IsBackPedalling() && Thug->GetCharacterMovement()->bOrientRotationToMovement);
	TestEqual(TEXT("And he is back at his rush speed"), Thug->GetCharacterMovement()->MaxWalkSpeed, Brain->RushSpeed);
	return true;
}

// --- The daze (gameplay-semantics.md, "The daze") --------------------------------------------------------------------

namespace HawkeyeThugTreeTest
{
	/** A thug 150 cm from a player Kate at the origin, his back to her, alerted to her; false when anything did not spawn. */
	static bool SetUpDaze(const FHawkeyeTestWorld& TestWorld, EThugWeapon Weapon, AThugCharacter*& OutThug,
		AThugAIController*& OutBrain, AHawkeyeCharacter*& OutKate)
	{
		OutBrain = SpawnThug(TestWorld, FVector(150.f, 0.f, 0.f), Weapon, OutThug);
		OutKate = SpawnPlayerKate(TestWorld, FVector::ZeroVector);
		if (!OutBrain || !OutKate || !OutKate->IsPlayerControlled())
		{
			return false;
		}
		OutBrain->LoseTargetSeconds = 1000.f;
		Alert(OutBrain, OutKate);
		TestWorld.AdvanceClock(1.f);
		return true;
	}

	/** Steps until the thug's stagger is over (at most 2 s); the seconds that took. */
	static float StepOutOfStagger(const FHawkeyeTestWorld& TestWorld, AThugAIController* Brain)
	{
		float Elapsed = 0.f;
		while (Brain->GetThug()->IsStaggered() && Elapsed < 2.f)
		{
			StepFight(TestWorld, Brain, 0.05f);
			Elapsed += 0.05f;
		}
		return Elapsed;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeAfterFlinch, "Hawkeye.Daze.FlinchThenDazeThenBreath", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeAfterFlinch::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	const UCombatTokenSubsystem* Tokens = UCombatTokenSubsystem::Get(TestWorld.Get());
	if (!SetUpDaze(TestWorld, EThugWeapon::Fists, Thug, Brain, Kate) || !Tokens)
	{
		AddError(TEXT("Could not spawn the thug and a player-controlled Kate."));
		return false;
	}
	TestEqual(TEXT("A hit stagger is 0.35 s"), Thug->StaggerSeconds, 0.35f);
	TestEqual(TEXT("A daze is 1 s"), Thug->DazeSeconds, 1.f);
	TestEqual(TEXT("Guarded 4 s"), Thug->DazeGuardSeconds, 4.f);
	TestEqual(TEXT("With a 0.4 s breath after"), Thug->PostDazeLockoutSeconds, 0.4f);
	TestEqual(TEXT("One hit dazes an ordinary thug"), Thug->DazeHitsNeeded, 1);
	UMeleeComponent* Melee = Thug->GetMeleeComponent();

	// His back is to her. One light hit.
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("A flinch"), Thug->IsStaggered());
	TestEqual(TEXT("Of 0.35 s"), Thug->GetStaggerRemaining(), 0.35f, 0.001f);
	TestFalse(TEXT("Not dazed yet"), Thug->IsDazed());
	TestTrue(TEXT("But the daze is coming"), Thug->IsDazePending());
	TestFalse(TEXT("The flinch holds no token"), Tokens->HoldsToken(Thug));

	const float Flinch = StepOutOfStagger(TestWorld, Brain);
	TestEqual(TEXT("The flinch lasted 0.35 s"), Flinch, 0.35f, 0.06f);
	TestTrue(TEXT("Then he is dazed"), Thug->IsDazed());
	TestFalse(TEXT("The daze is no longer pending"), Thug->IsDazePending());
	TestTrue(TEXT("He senses it"), Brain->Senses(EThugSense::Dazed));
	TestFalse(TEXT("And he is not stunned: a daze is not an incapacity"), Brain->Senses(EThugSense::Stunned));
	TestFalse(TEXT("Nor incapacitated"), Thug->IsIncapacitated());

	// The daze, step by step.
	float DazeSeen = 0.f;
	bool bAlwaysDazedLeaf = true;
	bool bEverHeld = false;
	bool bEverAttacked = false;
	StepFight(TestWorld, Brain, 0.05f);
	DazeSeen += 0.05f;
	while (Thug->IsDazed() && DazeSeen < 2.f)
	{
		bAlwaysDazedLeaf &= LeafOf(Brain) == HawkeyeThugStates::Dazed;
		bEverHeld |= Tokens->HoldsToken(Thug);
		bEverAttacked |= Melee->IsAttacking();
		if (Thug->GetDazeRemaining() < 0.2f && Thug->GetDazeRemaining() > 0.f)
		{
			const FHawkeyeTokenBudgetView View = Tokens->GetBudgetView(Kate, EHawkeyeAttackKind::Melee);
			TestTrue(TEXT("Late in the daze he is not even asking"), View.Waiters.IndexOfByKey(Thug) == INDEX_NONE);
		}
		StepFight(TestWorld, Brain, 0.05f);
		DazeSeen += 0.05f;
	}
	TestEqual(TEXT("The daze lasted 1 s"), DazeSeen, 1.f, 0.11f);
	TestTrue(TEXT("The tree was in Dazed throughout"), bAlwaysDazedLeaf);
	TestFalse(TEXT("He held no token"), bEverHeld);
	TestFalse(TEXT("And started no swing"), bEverAttacked);
	TestTrue(TEXT("Facing her by the end (he began with his back turned)"), FacingError(Thug, Kate) <= 3.f);
	TestTrue(TEXT("The tree has left Dazed"), LeafOf(Brain) != HawkeyeThugStates::Dazed);

	// The breath: he may move and face but is granted nothing.
	TestTrue(TEXT("Now the breath"), Thug->IsInDazeLockout());
	TestTrue(TEXT("Sensed"), Brain->Senses(EThugSense::DazeLockout));
	float Breath = 0.f;
	bool bGrantedInBreath = false;
	bool bSwungInBreath = false;
	while (Thug->IsInDazeLockout() && Breath < 1.f)
	{
		StepFight(TestWorld, Brain, 0.05f);
		Breath += 0.05f;
		bGrantedInBreath |= Thug->IsInDazeLockout() && Tokens->HoldsToken(Thug);
		bSwungInBreath |= Thug->IsInDazeLockout() && Melee->IsAttacking();
	}
	TestEqual(TEXT("The breath is 0.4 s"), Breath, 0.4f, 0.11f);
	TestFalse(TEXT("No token in the breath"), bGrantedInBreath);
	TestFalse(TEXT("No swing in the breath"), bSwungInBreath);

	// After it he may be granted a token and swing.
	bool bGranted = false;
	bool bSwung = false;
	for (float Elapsed = 0.f; Elapsed < 1.5f && !bSwung; Elapsed += 0.05f)
	{
		StepFight(TestWorld, Brain, 0.05f);
		bGranted |= Tokens->HoldsToken(Thug);
		bSwung |= Melee->IsAttacking();
	}
	TestTrue(TEXT("Then he is granted a token"), bGranted);
	TestTrue(TEXT("And swings"), bSwung);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeHitDuring, "Hawkeye.Daze.AHitDuringTheDazeFlinchesAndDoesNotExtendIt",
	HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeHitDuring::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Fists, Thug, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the thug and a player-controlled Kate."));
		return false;
	}
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	StepOutOfStagger(TestWorld, Brain);
	if (!TestTrue(TEXT("Dazed"), Thug->IsDazed()))
	{
		return false;
	}
	// Count the daze from its start; 0.4 s in, she hits him again.
	float SinceDaze = 0.f;
	while (SinceDaze < 0.4f)
	{
		StepFight(TestWorld, Brain, 0.05f);
		SinceDaze += 0.05f;
	}
	const float Left = Thug->GetDazeRemaining();
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("The second hit flinches him"), Thug->IsStaggered());
	TestEqual(TEXT("Still dazed, with what was left"), Thug->GetDazeRemaining(), Left, 0.001f);
	TestFalse(TEXT("No second daze waits behind it"), Thug->IsDazePending());
	StepFight(TestWorld, Brain, 0.05f);
	SinceDaze += 0.05f;
	TestTrue(TEXT("He is in Stunned for the flinch"), LeafOf(Brain) == HawkeyeThugStates::Stunned);
	bool bBackInDazed = false;
	while (Thug->IsDazed() && SinceDaze < 3.f)
	{
		StepFight(TestWorld, Brain, 0.05f);
		SinceDaze += 0.05f;
		bBackInDazed |= !Thug->IsStaggered() && Thug->IsDazed() && LeafOf(Brain) == HawkeyeThugStates::Dazed;
	}
	TestTrue(TEXT("Out of the flinch and still dazed, he went back to Dazed"), bBackInDazed);
	TestEqual(TEXT("The daze ended when it would have, 1 s after it began"), SinceDaze, 1.f, 0.11f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeGuard, "Hawkeye.Daze.NotAgainForFourSeconds", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeGuard::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Fists, Thug, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the thug and a player-controlled Kate."));
		return false;
	}
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	StepOutOfStagger(TestWorld, Brain);
	TestTrue(TEXT("The first hit dazes him"), Thug->IsDazed());
	// From the start of that daze: 2 s on, another hit.
	float SinceDaze = 0.f;
	for (; SinceDaze < 2.f; SinceDaze += 0.05f)
	{
		StepFight(TestWorld, Brain, 0.05f);
	}
	TestFalse(TEXT("The first daze is over"), Thug->IsDazed());
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("A flinch"), Thug->IsStaggered());
	TestFalse(TEXT("But no second daze: he was dazed 2 s ago"), Thug->IsDazePending());
	SinceDaze += StepOutOfStagger(TestWorld, Brain);
	TestFalse(TEXT("And he is not dazed when it ends"), Thug->IsDazed());
	// Past 4 s from the start of the first.
	for (; SinceDaze < 4.2f; SinceDaze += 0.05f)
	{
		StepFight(TestWorld, Brain, 0.05f);
	}
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("A flinch again"), Thug->IsStaggered());
	TestTrue(TEXT("And a daze behind it: 4 s are up"), Thug->IsDazePending());
	StepOutOfStagger(TestWorld, Brain);
	TestTrue(TEXT("Dazed again"), Thug->IsDazed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeHeavy, "Hawkeye.Daze.TheHeavyNeedsThreeAndDoesNotFlinch", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeHeavy::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Heavy = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Shield, Heavy, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the heavy and a player-controlled Kate."));
		return false;
	}
	// BP_Thug_Heavy sets this (create_enemies.py); a C++ spawn has the class default of 1.
	Heavy->DazeHitsNeeded = 3;
	Heavy->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestFalse(TEXT("He does not flinch"), Heavy->IsStaggered());
	TestFalse(TEXT("One hit does not daze him"), Heavy->IsDazed());
	StepFight(TestWorld, Brain, 0.5f);
	Heavy->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestFalse(TEXT("Two do not"), Heavy->IsDazed() || Heavy->IsStaggered());
	StepFight(TestWorld, Brain, 0.5f);
	Heavy->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("The third inside 4 s dazes him at once"), Heavy->IsDazed());
	TestFalse(TEXT("With no flinch"), Heavy->IsStaggered());
	TestEqual(TEXT("For a full second"), Heavy->GetDazeRemaining(), 1.f, 0.001f);
	StepFight(TestWorld, Brain, 0.05f);
	StepFight(TestWorld, Brain, 0.05f);
	TestTrue(TEXT("The tree is in Dazed"), LeafOf(Brain) == HawkeyeThugStates::Dazed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeHeavyWindow, "Hawkeye.Daze.TheHeavysHitsMustBeInsideTheGuardTime", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeHeavyWindow::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Heavy = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Shield, Heavy, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the heavy and a player-controlled Kate."));
		return false;
	}
	Heavy->DazeHitsNeeded = 3;
	UHealthComponent* Health = Heavy->GetHealthComponent();
	Health->ApplyMeleeDamage(15.f, Kate, true);
	TestWorld.AdvanceClock(2.f);
	Health->ApplyMeleeDamage(15.f, Kate, true);
	TestWorld.AdvanceClock(2.5f);
	// The first is 4.5 s old: only two inside the time.
	Health->ApplyMeleeDamage(15.f, Kate, true);
	TestFalse(TEXT("Three hits spread over 4.5 s do not daze him"), Heavy->IsDazed());
	TestWorld.AdvanceClock(0.5f);
	Health->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("Three inside 4 s do"), Heavy->IsDazed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeBossNever, "Hawkeye.Daze.AThugWhoseHitsNeverStaggerIsNeverDazed", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeBossNever::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Boss = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Bat, Boss, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the boss and a player-controlled Kate."));
		return false;
	}
	// A boss's stagger threshold: a light strike (15) does not clear it.
	Boss->GetHealthComponent()->StaggerThreshold = 40.f;
	for (int32 Hit = 0; Hit < 5; ++Hit)
	{
		Boss->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
		StepFight(TestWorld, Brain, 0.5f);
		TestFalse(TEXT("No flinch"), Boss->IsStaggered());
		TestFalse(TEXT("No daze"), Boss->IsDazed() || Boss->IsDazePending());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeNotFor, "Hawkeye.Daze.ParriesOthersAndABlindThugDoNotDaze", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeNotFor::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Fists, Thug, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the thug and a player-controlled Kate."));
		return false;
	}
	// A parry's stagger is its own: its length, no daze.
	Thug->Parried(Kate, 1.5f);
	TestEqual(TEXT("Staggered for the parry's 1.5 s"), Thug->GetStaggerRemaining(), 1.5f, 0.001f);
	TestFalse(TEXT("No daze waits behind it"), Thug->IsDazePending());
	StepOutOfStagger(TestWorld, Brain);
	TestFalse(TEXT("And none starts"), Thug->IsDazed());

	// Another pawn's blow is no daze: a thug's, and a Kate no player drives.
	AThugCharacter* Bully = nullptr;
	SpawnThug(TestWorld, FVector(300.f, 0.f, 0.f), EThugWeapon::Fists, Bully);
	AHawkeyeCharacter* Stranger = SpawnSafeKate(TestWorld, FVector(150.f, 200.f, 0.f));
	if (!TestNotNull(TEXT("A bully"), Bully) || !TestNotNull(TEXT("A second pawn"), Stranger))
	{
		return false;
	}
	TestWorld.AdvanceClock(5.f);
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Bully, true);
	TestTrue(TEXT("He flinches from a thug's blow"), Thug->IsStaggered());
	TestFalse(TEXT("But it is no daze"), Thug->IsDazePending());
	StepOutOfStagger(TestWorld, Brain);
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Stranger, true);
	TestTrue(TEXT("He flinches from a pawn no player drives"), Thug->IsStaggered());
	TestFalse(TEXT("And that is no daze either"), Thug->IsDazePending());
	StepOutOfStagger(TestWorld, Brain);
	TestFalse(TEXT("Not dazed"), Thug->IsDazed());

	// Thinking off: nobody is home to be dazed.
	Brain->SetThinkingEnabled(false);
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestFalse(TEXT("A thug with thinking off is not dazed"), Thug->IsDazePending() || Thug->IsDazed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeDazeEnds, "Hawkeye.Daze.AKnockdownOrDeathEndsIt", HawkeyeThugTreeTest::Flags)

bool FHawkeyeDazeEnds::RunTest(const FString& Parameters)
{
	using namespace HawkeyeThugTreeTest;
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = nullptr;
	AThugAIController* Brain = nullptr;
	AHawkeyeCharacter* Kate = nullptr;
	if (!SetUpDaze(TestWorld, EThugWeapon::Fists, Thug, Brain, Kate))
	{
		AddError(TEXT("Could not spawn the thug and a player-controlled Kate."));
		return false;
	}
	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	StepOutOfStagger(TestWorld, Brain);
	StepFight(TestWorld, Brain, 0.05f);
	TestTrue(TEXT("Dazed"), Thug->IsDazed());
	Thug->Knockdown(Kate);
	TestTrue(TEXT("Knocked down"), Thug->IsKnockedDown());
	TestFalse(TEXT("The knockdown ends the daze"), Thug->IsDazed());
	TestFalse(TEXT("With no breath after it"), Thug->IsInDazeLockout());

	// A daze under way, and he is killed.
	AThugCharacter* Other = nullptr;
	AThugAIController* OtherBrain = SpawnThug(TestWorld, FVector(150.f, 400.f, 0.f), EThugWeapon::Fists, Other);
	if (!OtherBrain)
	{
		AddError(TEXT("Could not spawn the second thug."));
		return false;
	}
	OtherBrain->LoseTargetSeconds = 1000.f;
	Alert(OtherBrain, Kate);
	Other->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	StepOutOfStagger(TestWorld, OtherBrain);
	TestTrue(TEXT("A second thug is dazed"), Other->IsDazed());
	Other->GetHealthComponent()->ApplyDamage(1000.f, Kate);
	TestFalse(TEXT("Killing him ends it"), Other->IsDazed());
	TestFalse(TEXT("And nothing is pending"), Other->IsDazePending());
	return true;
}

#endif

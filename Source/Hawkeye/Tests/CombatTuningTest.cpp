#include "Combat/CombatMoveSet.h"
#include "Combat/CombatTuning.h"
#include "Misc/AutomationTest.h"
#include "Player/HawkeyeCharacter.h"
#include "Tests/HawkeyeTestUtils.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"
#include "World/ThugCombatProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The combat tuning assets (claude-docs/gameplay-semantics.md, "Combat tuning assets"): that every value names a property
 * of the character or thug, that the JSON round-trips, and when an asset applies.
 */
namespace HawkeyeCombatTuningTest
{
	static constexpr EAutomationTestFlags Flags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static AHawkeyeAimTestCharacter* SpawnKate(const FHawkeyeTestWorld& TestWorld)
	{
		return Cast<AHawkeyeAimTestCharacter>(
			TestWorld.SpawnActor(AHawkeyeAimTestCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	}

	static AThugCharacter* SpawnThug(const FHawkeyeTestWorld& TestWorld, EThugWeapon Weapon)
	{
		AThugCharacter* Thug = Cast<AThugCharacter>(
			TestWorld.SpawnActor(AThugCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
		if (Thug)
		{
			Thug->Weapon = Weapon;
		}
		return Thug;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatTuningMoveSetNames, "Hawkeye.CombatTuning.MoveSetNamesMatchTheCharacter",
	HawkeyeCombatTuningTest::Flags)

bool FHawkeyeCombatTuningMoveSetNames::RunTest(const FString& Parameters)
{
	UCombatMoveSet* MoveSet = NewObject<UCombatMoveSet>(GetTransientPackage());
	TestEqual(TEXT("Every value names a property of the character"), MoveSet->CaptureFromClass(AHawkeyeCharacter::StaticClass()), 0);
	TestTrue(TEXT("A capture gives the asset values"), MoveSet->bHasValues);

	const AHawkeyeAimTestCharacter* Defaults = GetDefault<AHawkeyeAimTestCharacter>();
	TestEqual(TEXT("Dodge distance"), MoveSet->Tuning.DodgeDistance, Defaults->TestGetDodgeDistance());
	TestEqual(TEXT("Parry range"), MoveSet->Tuning.ParryRange, Defaults->TestGetParryRange());
	TestEqual(TEXT("Light attack damage"), MoveSet->Tuning.LightAttack.Damage, Defaults->TestGetLightDamage());
	TestEqual(TEXT("Heavy attack damage"), MoveSet->Tuning.HeavyAttack.Damage, Defaults->TestGetHeavyDamage());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatTuningThugNames, "Hawkeye.CombatTuning.ThugProfileNamesMatch",
	HawkeyeCombatTuningTest::Flags)

bool FHawkeyeCombatTuningThugNames::RunTest(const FString& Parameters)
{
	UThugCombatProfile* Profile = NewObject<UThugCombatProfile>(GetTransientPackage());
	TestEqual(TEXT("Every value names a property of the thug or his controller"),
		Profile->CaptureFromClass(AThugCharacter::StaticClass()), 0);
	TestTrue(TEXT("The class is remembered"), Profile->ThugClass.Get() == AThugCharacter::StaticClass());
	TestTrue(TEXT("A capture gives the asset values"), Profile->bHasValues);
	TestEqual(TEXT("A pawn value"), Profile->Tuning.StaggerSeconds, GetDefault<AThugCharacter>()->StaggerSeconds);
	TestEqual(TEXT("A controller value"), Profile->Tuning.MeleeWaitRingDistance,
		GetDefault<AThugAIController>()->MeleeWaitRingDistance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatTuningJson, "Hawkeye.CombatTuning.JsonRoundTrip",
	HawkeyeCombatTuningTest::Flags)

bool FHawkeyeCombatTuningJson::RunTest(const FString& Parameters)
{
	UCombatMoveSet* MoveSet = NewObject<UCombatMoveSet>(GetTransientPackage());
	MoveSet->CaptureFromClass(AHawkeyeCharacter::StaticClass());
	const float Original = MoveSet->Tuning.DodgeDistance;
	const float OriginalDamage = MoveSet->Tuning.LightAttack.Damage;
	const FString Exported = MoveSet->ExportTuningJson();
	TestFalse(TEXT("The export is not empty"), Exported.IsEmpty());

	MoveSet->Tuning.DodgeDistance = Original + 123.f;
	MoveSet->Tuning.LightAttack.Damage = OriginalDamage + 7.f;
	TestTrue(TEXT("The export imports"), MoveSet->ImportTuningJson(Exported));
	TestEqual(TEXT("The value is back"), MoveSet->Tuning.DodgeDistance, Original);
	TestEqual(TEXT("So is a nested one"), MoveSet->Tuning.LightAttack.Damage, OriginalDamage);

	MoveSet->Tuning.DodgeDistance = Original + 5.f;
	TestFalse(TEXT("Garbage does not import"), MoveSet->ImportTuningJson(TEXT("{ this is not json")));
	TestFalse(TEXT("Nor does nothing"), MoveSet->ImportTuningJson(FString()));
	TestEqual(TEXT("And changes nothing"), MoveSet->Tuning.DodgeDistance, Original + 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatTuningEmpty, "Hawkeye.CombatTuning.EmptyAssetAppliesNothing",
	HawkeyeCombatTuningTest::Flags)

bool FHawkeyeCombatTuningEmpty::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AHawkeyeAimTestCharacter* Kate = HawkeyeCombatTuningTest::SpawnKate(TestWorld);
	if (!TestNotNull(TEXT("Kate spawned"), Kate))
	{
		return false;
	}
	const float Dodge = Kate->TestGetDodgeDistance();
	UCombatMoveSet* MoveSet = NewObject<UCombatMoveSet>(GetTransientPackage());
	TestFalse(TEXT("A new asset has no values"), MoveSet->bHasValues);
	Kate->TestSetMoveSet(MoveSet);
	Kate->TestApplyMoveSet();
	TestEqual(TEXT("Her dodge is as it was"), Kate->TestGetDodgeDistance(), Dodge);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatTuningApplies, "Hawkeye.CombatTuning.MoveSetAppliesToTheCharacter",
	HawkeyeCombatTuningTest::Flags)

bool FHawkeyeCombatTuningApplies::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AHawkeyeAimTestCharacter* Kate = HawkeyeCombatTuningTest::SpawnKate(TestWorld);
	if (!TestNotNull(TEXT("Kate spawned"), Kate))
	{
		return false;
	}
	UCombatMoveSet* MoveSet = NewObject<UCombatMoveSet>(GetTransientPackage());
	MoveSet->CaptureFromClass(AHawkeyeCharacter::StaticClass());
	const float NewDodge = Kate->TestGetDodgeDistance() + 111.f;
	const float NewDamage = Kate->TestGetLightDamage() + 9.f;
	MoveSet->Tuning.DodgeDistance = NewDodge;
	MoveSet->Tuning.LightAttack.Damage = NewDamage;
	Kate->TestSetMoveSet(MoveSet);
	Kate->TestApplyMoveSet();
	TestEqual(TEXT("The dodge distance is the asset's"), Kate->TestGetDodgeDistance(), NewDodge);
	TestEqual(TEXT("The light attack's damage is the asset's"), Kate->TestGetLightDamage(), NewDamage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatTuningProfile, "Hawkeye.CombatTuning.ProfileAppliesOnlyToItsClassAndOnce",
	HawkeyeCombatTuningTest::Flags)

bool FHawkeyeCombatTuningProfile::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = HawkeyeCombatTuningTest::SpawnThug(TestWorld, EThugWeapon::Fists);
	if (!TestNotNull(TEXT("The thug spawned"), Thug))
	{
		return false;
	}
	AThugAIController* Brain = Cast<AThugAIController>(
		TestWorld.SpawnActor(AThugAIController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	if (!TestNotNull(TEXT("The controller spawned"), Brain))
	{
		return false;
	}
	if (AController* Existing = Thug->GetController())
	{
		Existing->UnPossess();
	}
	Brain->Possess(Thug);

	UThugCombatProfile* Profile = NewObject<UThugCombatProfile>(GetTransientPackage());
	Profile->CaptureFromClass(AThugCharacter::StaticClass());
	const float NewStagger = Thug->StaggerSeconds + 1.25f;
	const float NewRing = Brain->MeleeWaitRingDistance + 55.f;
	Profile->Tuning.StaggerSeconds = NewStagger;
	Profile->Tuning.MeleeWaitRingDistance = NewRing;

	// Not applied before he is given the map.
	Thug->ApplyCombatProfile();
	TestNotEqual(TEXT("With no profile in his map, nothing is applied"), Thug->StaggerSeconds, NewStagger);
	Thug->CombatProfiles.Add(EThugWeapon::Fists, Profile);
	TestTrue(TEXT("The profile is his"), Thug->GetCombatProfile() == Profile);
	Thug->Weapon = EThugWeapon::Bat;
	TestNull(TEXT("No entry for his weapon, no profile"), Thug->GetCombatProfile());
	Thug->Weapon = EThugWeapon::Fists;

	Thug->ApplyCombatProfile();
	TestEqual(TEXT("His stagger is the profile's"), Thug->StaggerSeconds, NewStagger);
	TestEqual(TEXT("So is his controller's ring"), Brain->MeleeWaitRingDistance, NewRing);

	// A boss fight changes a value after he spawns: a second application must not undo it.
	Thug->StaggerSeconds = 9.f;
	Brain->MeleeWaitRingDistance = 777.f;
	Thug->ApplyCombatProfile();
	TestEqual(TEXT("His stagger survives a second application"), Thug->StaggerSeconds, 9.f);
	TestEqual(TEXT("So does his controller's ring"), Brain->MeleeWaitRingDistance, 777.f);

	// A profile captured from another class is not his, and applies nothing.
	AThugCharacter* Child = Cast<AThugCharacter>(
		TestWorld.SpawnActor(AHawkeyeTestThug::StaticClass(), FVector(500.f, 0.f, 0.f), FRotator::ZeroRotator));
	if (!TestNotNull(TEXT("The child thug spawned"), Child))
	{
		return false;
	}
	Child->Weapon = EThugWeapon::Fists;
	if (AController* Existing = Child->GetController())
	{
		Existing->UnPossess();
	}
	const float ChildStagger = Child->StaggerSeconds;
	Child->CombatProfiles.Add(EThugWeapon::Fists, Profile);
	TestNull(TEXT("A profile captured from his parent class is not his"), Child->GetCombatProfile());
	Child->ApplyCombatProfile();
	TestEqual(TEXT("It changes nothing on him"), Child->StaggerSeconds, ChildStagger);

	UThugCombatProfile* Own = NewObject<UThugCombatProfile>(GetTransientPackage());
	Own->CaptureFromClass(AHawkeyeTestThug::StaticClass());
	Own->Tuning.StaggerSeconds = ChildStagger + 3.f;
	Child->CombatProfiles.Add(EThugWeapon::Fists, Own);
	TestTrue(TEXT("His own class's profile is his"), Child->GetCombatProfile() == Own);
	Own->Tuning.MeleeWaitRingDistance = 444.f;
	// Possession applies it, so the controller's values are in before it reads them.
	AThugAIController* ChildBrain = Cast<AThugAIController>(
		TestWorld.SpawnActor(AThugAIController::StaticClass(), FVector(500.f, 0.f, 0.f), FRotator::ZeroRotator));
	if (!TestNotNull(TEXT("The child's controller spawned"), ChildBrain))
	{
		return false;
	}
	ChildBrain->Possess(Child);
	TestEqual(TEXT("Possessing him applies it to him"), Child->StaggerSeconds, ChildStagger + 3.f);
	TestEqual(TEXT("And to his controller"), ChildBrain->MeleeWaitRingDistance, 444.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

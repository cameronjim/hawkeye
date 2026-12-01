#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Player/LocomotionAnim.h"
#include "Tests/HawkeyeTestUtils.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Thug footwork (phase C6 of docs/research/PLAN_COMBAT.md; gameplay-semantics.md, "Thug footwork"): which strafe clip a thug
 * who holds his facing plays for his direction of travel, and at what rate. The clips are placeholders here; the rules are
 * HawkeyeLocomotion::GetTravelAngleDegrees, ChooseStrafeDirection, PickStrafeClip and ComputeStrafePlayRate.
 */
namespace HawkeyeFootworkTest
{
	using HawkeyeLocomotion::EStrafeDirection;
	static constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeFootworkAngle, "Hawkeye.Footwork.TravelAngle", HawkeyeFootworkTest::Flags)

bool FHawkeyeFootworkAngle::RunTest(const FString& Parameters)
{
	const FVector Facing(1.f, 0.f, 0.f);
	TestEqual(TEXT("Straight ahead is 0"), HawkeyeLocomotion::GetTravelAngleDegrees(FVector(300.f, 0.f, 0.f), Facing), 0.f, 0.01f);
	TestEqual(TEXT("To his right (+Y when he faces +X) is +90"),
		HawkeyeLocomotion::GetTravelAngleDegrees(FVector(0.f, 100.f, 0.f), Facing), 90.f, 0.01f);
	TestEqual(TEXT("To his left is -90"),
		HawkeyeLocomotion::GetTravelAngleDegrees(FVector(0.f, -100.f, 0.f), Facing), -90.f, 0.01f);
	TestEqual(TEXT("Straight back is 180"),
		FMath::Abs(HawkeyeLocomotion::GetTravelAngleDegrees(FVector(-200.f, 0.f, 0.f), Facing)), 180.f, 0.01f);
	TestEqual(TEXT("Height is ignored"),
		HawkeyeLocomotion::GetTravelAngleDegrees(FVector(100.f, 0.f, 500.f), Facing), 0.f, 0.01f);
	TestEqual(TEXT("It follows his facing, not the world"),
		HawkeyeLocomotion::GetTravelAngleDegrees(FVector(0.f, 100.f, 0.f), FVector(0.f, 1.f, 0.f)), 0.f, 0.01f);
	TestEqual(TEXT("Standing still has no angle"),
		HawkeyeLocomotion::GetTravelAngleDegrees(FVector::ZeroVector, Facing), 0.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeFootworkBuckets, "Hawkeye.Footwork.DirectionBuckets", HawkeyeFootworkTest::Flags)

bool FHawkeyeFootworkBuckets::RunTest(const FString& Parameters)
{
	using namespace HawkeyeLocomotion;
	const EStrafeDirection F = EStrafeDirection::Forward;

	// With no memory (the previous bucket is the one the angle falls in) the boundaries are the 45 degree ones.
	TestTrue(TEXT("0 is forward"), ChooseStrafeDirection(0.f, F) == EStrafeDirection::Forward);
	TestTrue(TEXT("90 is right"), ChooseStrafeDirection(90.f, EStrafeDirection::Right) == EStrafeDirection::Right);
	TestTrue(TEXT("-90 is left"), ChooseStrafeDirection(-90.f, EStrafeDirection::Left) == EStrafeDirection::Left);
	TestTrue(TEXT("180 is back"), ChooseStrafeDirection(180.f, EStrafeDirection::Back) == EStrafeDirection::Back);
	TestTrue(TEXT("-170 is back"), ChooseStrafeDirection(-170.f, EStrafeDirection::Back) == EStrafeDirection::Back);

	// Coming from somewhere else, the angle past the margin takes the new bucket at once.
	TestTrue(TEXT("From forward, 60 degrees is right"), ChooseStrafeDirection(60.f, F) == EStrafeDirection::Right);
	TestTrue(TEXT("From forward, -60 degrees is left"), ChooseStrafeDirection(-60.f, F) == EStrafeDirection::Left);
	TestTrue(TEXT("From forward, 150 is back"), ChooseStrafeDirection(150.f, F) == EStrafeDirection::Back);
	TestTrue(TEXT("From back, 100 is right"), ChooseStrafeDirection(100.f, EStrafeDirection::Back) == EStrafeDirection::Right);
	TestTrue(TEXT("From right, -100 is left (the sign flips the side at once)"),
		ChooseStrafeDirection(-100.f, EStrafeDirection::Right) == EStrafeDirection::Left);

	// Hysteresis: a bucket is kept for StrafeHysteresisDegrees past its edge.
	const float H = StrafeHysteresisDegrees;
	TestTrue(TEXT("Forward holds just past 45"), ChooseStrafeDirection(45.f + H - 1.f, F) == EStrafeDirection::Forward);
	TestTrue(TEXT("Forward lets go past the margin"), ChooseStrafeDirection(45.f + H + 1.f, F) == EStrafeDirection::Right);
	TestTrue(TEXT("Right holds just under 45"),
		ChooseStrafeDirection(45.f - H + 1.f, EStrafeDirection::Right) == EStrafeDirection::Right);
	TestTrue(TEXT("Right lets go under the margin"),
		ChooseStrafeDirection(45.f - H - 1.f, EStrafeDirection::Right) == EStrafeDirection::Forward);
	TestTrue(TEXT("Left holds just under 45"),
		ChooseStrafeDirection(-(45.f - H + 1.f), EStrafeDirection::Left) == EStrafeDirection::Left);
	TestTrue(TEXT("Right holds just past 135"),
		ChooseStrafeDirection(135.f + H - 1.f, EStrafeDirection::Right) == EStrafeDirection::Right);
	TestTrue(TEXT("Right lets go to back past the margin"),
		ChooseStrafeDirection(135.f + H + 1.f, EStrafeDirection::Right) == EStrafeDirection::Back);
	TestTrue(TEXT("Back holds just under 135"),
		ChooseStrafeDirection(135.f - H + 1.f, EStrafeDirection::Back) == EStrafeDirection::Back);
	TestTrue(TEXT("Back lets go under the margin"),
		ChooseStrafeDirection(135.f - H - 1.f, EStrafeDirection::Back) == EStrafeDirection::Right);

	// A thug sitting on a boundary does not flicker: an angle that wobbles 3 degrees either side of 45 or 135 stays put.
	for (const EStrafeDirection Start : {EStrafeDirection::Forward, EStrafeDirection::Right})
	{
		EStrafeDirection Now = Start;
		for (int32 Step = 0; Step < 20; ++Step)
		{
			Now = ChooseStrafeDirection(45.f + (Step % 2 ? 3.f : -3.f), Now);
			TestTrue(TEXT("On the 45 degree edge he stays in his bucket"), Now == Start);
		}
	}
	for (const EStrafeDirection Start : {EStrafeDirection::Back, EStrafeDirection::Left})
	{
		EStrafeDirection Now = Start;
		const float Sign = Start == EStrafeDirection::Left ? -1.f : 1.f;
		for (int32 Step = 0; Step < 20; ++Step)
		{
			Now = ChooseStrafeDirection(Sign * (135.f + (Step % 2 ? 3.f : -3.f)), Now);
			TestTrue(TEXT("On the 135 degree edge he stays in his bucket"), Now == Start);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeFootworkPickAndRate, "Hawkeye.Footwork.ClipAndRate", HawkeyeFootworkTest::Flags)

bool FHawkeyeFootworkPickAndRate::RunTest(const FString& Parameters)
{
	using namespace HawkeyeLocomotion;
	UAnimSequence* Back = NewObject<UAnimSequence>();
	UAnimSequence* Left = NewObject<UAnimSequence>();
	UAnimSequence* Right = NewObject<UAnimSequence>();

	TestTrue(TEXT("Back picks its clip"), PickStrafeClip(EStrafeDirection::Back, Back, Left, Right) == Back);
	TestTrue(TEXT("Left picks its clip"), PickStrafeClip(EStrafeDirection::Left, Back, Left, Right) == Left);
	TestTrue(TEXT("Right picks its clip"), PickStrafeClip(EStrafeDirection::Right, Back, Left, Right) == Right);
	TestNull(TEXT("Forward is no strafe: the walk or run"), PickStrafeClip(EStrafeDirection::Forward, Back, Left, Right));
	TestNull(TEXT("A missing back clip is none"), PickStrafeClip(EStrafeDirection::Back, nullptr, Left, Right));
	TestNull(TEXT("A missing left clip is none"), PickStrafeClip(EStrafeDirection::Left, Back, nullptr, Right));
	TestNull(TEXT("A missing right clip is none"), PickStrafeClip(EStrafeDirection::Right, Back, Left, nullptr));

	TestEqual(TEXT("At the authored speed the rate is 1"), ComputeStrafePlayRate(200.f, 200.f), 1.f, 0.001f);
	TestEqual(TEXT("Faster plays faster"), ComputeStrafePlayRate(260.f, 200.f), 1.3f, 0.001f);
	TestEqual(TEXT("Slower plays slower"), ComputeStrafePlayRate(150.f, 200.f), 0.75f, 0.001f);
	TestEqual(TEXT("Never faster than the maximum"), ComputeStrafePlayRate(900.f, 200.f), StrafeMaxPlayRate, 0.001f);
	TestEqual(TEXT("Never slower than the minimum"), ComputeStrafePlayRate(30.f, 200.f), StrafeMinPlayRate, 0.001f);
	TestEqual(TEXT("A clip with no authored speed plays at 1"), ComputeStrafePlayRate(300.f, 0.f), 1.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeFootworkThug, "Hawkeye.Footwork.ThugPlaysTheStrafe", HawkeyeFootworkTest::Flags)

bool FHawkeyeFootworkThug::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AThugCharacter* Thug = Cast<AThugCharacter>(TestWorld.SpawnActor(
		AThugCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	AThugAIController* Brain = Cast<AThugAIController>(TestWorld.SpawnActor(
		AThugAIController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	if (!TestNotNull(TEXT("Thug and brain spawned"), Thug) || !Brain)
	{
		return false;
	}
	Brain->Possess(Thug);
	UCharacterMovementComponent* Movement = Thug->GetCharacterMovement();
	if (!TestNotNull(TEXT("Thug has movement"), Movement))
	{
		return false;
	}

	Thug->IdleAnim = NewObject<UAnimSequence>();
	Thug->WalkAnim = NewObject<UAnimSequence>();
	UAnimSequence* Back = NewObject<UAnimSequence>();
	UAnimSequence* Left = NewObject<UAnimSequence>();
	UAnimSequence* Right = NewObject<UAnimSequence>();
	Thug->StrafeBackAnim = Back;
	Thug->StrafeLeftAnim = Left;
	Thug->StrafeRightAnim = Right;
	TestEqual(TEXT("The strafe clips are authored at the back-pedal's speed"), Thug->StrafeAnimSpeed, Brain->BackPedalSpeed);

	// Facing +X (the mesh faces the way the actor does, Hawkeye.Thug.FacesTravelDirection), his right is +Y.
	const auto Update = [&](const FVector& Velocity) {
		Movement->Velocity = Velocity;
		Thug->UpdateLocomotionAnimation();
		return Thug->GetCurrentLocomotionAnim();
	};

	// Not holding his facing: today's behaviour, whichever way he moves.
	TestFalse(TEXT("Not back-pedalling"), Thug->IsHoldingFacing());
	TestTrue(TEXT("Walking backwards without holding his facing is the walk (he turns to his path then)"),
		Update(FVector(-200.f, 0.f, 0.f)) == Thug->WalkAnim.Get());
	TestEqual(TEXT("At rate 1"), Thug->GetLocomotionPlayRate(), 1.f);

	Brain->SetBackPedal(true);
	TestTrue(TEXT("Back-pedalling holds his facing"), Thug->IsHoldingFacing());
	TestTrue(TEXT("Backward is the back-pedal"), Update(FVector(-200.f, 0.f, 0.f)) == Back);
	TestEqual(TEXT("At 200 cm/s the clip plays at 1"), Thug->GetLocomotionPlayRate(), 1.f, 0.001f);
	TestTrue(TEXT("Faster is the same clip"), Update(FVector(-300.f, 0.f, 0.f)) == Back);
	TestEqual(TEXT("At 300 cm/s at 1.5"), Thug->GetLocomotionPlayRate(), 1.5f, 0.001f);
	TestTrue(TEXT("Slower is the same clip"), Update(FVector(-120.f, 0.f, 0.f)) == Back);
	TestEqual(TEXT("At 120 cm/s at 0.6 (held at the minimum)"), Thug->GetLocomotionPlayRate(), 0.6f, 0.001f);
	TestTrue(TEXT("To his right is the right shuffle"), Update(FVector(0.f, 200.f, 0.f)) == Right);
	TestTrue(TEXT("To his left is the left shuffle"), Update(FVector(0.f, -200.f, 0.f)) == Left);
	TestTrue(TEXT("Forward along his facing is the walk"), Update(FVector(200.f, 0.f, 0.f)) == Thug->WalkAnim.Get());
	TestEqual(TEXT("And the walk plays at 1"), Thug->GetLocomotionPlayRate(), 1.f, 0.001f);
	TestTrue(TEXT("Back-left of him is the back-pedal"), Update(FVector(-200.f, -120.f, 0.f)) == Back);
	TestTrue(TEXT("Exactly 135 degrees off, coming from the back-pedal, he keeps it (no flicker)"),
		Update(FVector(-100.f, -100.f, 0.f)) == Back);
	TestTrue(TEXT("A creep under the walk threshold is the idle"), Update(FVector(-5.f, 0.f, 0.f)) == Thug->IdleAnim.Get());

	// A missing clip falls back to what he would have played.
	Thug->StrafeBackAnim = nullptr;
	TestTrue(TEXT("No back-pedal clip: the walk"), Update(FVector(-200.f, 0.f, 0.f)) == Thug->WalkAnim.Get());
	TestEqual(TEXT("At rate 1"), Thug->GetLocomotionPlayRate(), 1.f, 0.001f);
	TestTrue(TEXT("The other clips still play"), Update(FVector(0.f, 200.f, 0.f)) == Right);
	Thug->StrafeRightAnim = nullptr;
	TestTrue(TEXT("No right clip: the walk"), Update(FVector(0.f, 200.f, 0.f)) == Thug->WalkAnim.Get());

	// With the clips back, then the back-pedal ending: the walk again.
	Thug->StrafeBackAnim = Back;
	TestTrue(TEXT("The clip is back"), Update(FVector(-200.f, 0.f, 0.f)) == Back);
	Brain->SetBackPedal(false);
	TestTrue(TEXT("The back-pedal over, the walk"), Update(FVector(-200.f, 0.f, 0.f)) == Thug->WalkAnim.Get());
	TestEqual(TEXT("At rate 1"), Thug->GetLocomotionPlayRate(), 1.f, 0.001f);
	return true;
}

#endif

#include "Player/LocomotionAnim.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"

bool HawkeyeLocomotion::PlayIfChanged(
	USkeletalMeshComponent* Mesh, UAnimSequence* Wanted, TObjectPtr<UAnimSequence>& Current)
{
	if (!Wanted || Wanted == Current)
	{
		// Re-playing the same sequence every frame would hold it on its first pose forever.
		return false;
	}

	Current = Wanted;

	if (!Mesh || !Mesh->GetSkeletalMeshAsset())
	{
		return true;
	}

	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Mesh->PlayAnimation(Wanted, /*bLooping=*/true);
	return true;
}

FVector HawkeyeLocomotion::GetMeshFacing(const USkeletalMeshComponent* Mesh)
{
	// Right, not forward: the -90 degree yaw every character mounts the mannequin at turns the
	// component's +Y into the actor's +X.
	return Mesh ? Mesh->GetRightVector() : FVector::ForwardVector;
}

float HawkeyeLocomotion::GetFacingAlongVelocity(const USkeletalMeshComponent* Mesh, const FVector& Velocity)
{
	const FVector Direction = Velocity.GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return 1.f;
	}
	return FVector::DotProduct(Direction, GetMeshFacing(Mesh).GetSafeNormal2D());
}

float HawkeyeLocomotion::GetTravelAngleDegrees(const FVector& Velocity, const FVector& Facing)
{
	const FVector Direction = Velocity.GetSafeNormal2D();
	const FVector Forward = Facing.GetSafeNormal2D();
	if (Direction.IsNearlyZero() || Forward.IsNearlyZero())
	{
		return 0.f;
	}
	// Right of the facing in this engine's left-handed axes (X forward, Y right, Z up).
	const FVector Right(-Forward.Y, Forward.X, 0.f);
	return FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Direction, Right), FVector::DotProduct(Direction, Forward)));
}

HawkeyeLocomotion::EStrafeDirection HawkeyeLocomotion::ChooseStrafeDirection(float AngleDegrees, EStrafeDirection Previous)
{
	const float Abs = FMath::Abs(AngleDegrees);
	const bool bRightSide = AngleDegrees >= 0.f;
	const EStrafeDirection Side = bRightSide ? EStrafeDirection::Right : EStrafeDirection::Left;

	// The bucket each angle falls in with no memory.
	auto Bucket = [Side](float A) {
		return A < 45.f ? EStrafeDirection::Forward : (A > 135.f ? EStrafeDirection::Back : Side);
	};
	const EStrafeDirection Fresh = Bucket(Abs);
	if (Fresh == Previous)
	{
		return Fresh;
	}

	// Keep the previous bucket while the angle is still within the margin of its edge.
	const float H = StrafeHysteresisDegrees;
	switch (Previous)
	{
	case EStrafeDirection::Forward:
		if (Abs < 45.f + H) { return EStrafeDirection::Forward; }
		break;
	case EStrafeDirection::Back:
		if (Abs > 135.f - H) { return EStrafeDirection::Back; }
		break;
	case EStrafeDirection::Left:
		if (!bRightSide && Abs >= 45.f - H && Abs <= 135.f + H) { return EStrafeDirection::Left; }
		break;
	case EStrafeDirection::Right:
		if (bRightSide && Abs >= 45.f - H && Abs <= 135.f + H) { return EStrafeDirection::Right; }
		break;
	}
	return Fresh;
}

UAnimSequence* HawkeyeLocomotion::PickStrafeClip(
	EStrafeDirection Direction, UAnimSequence* Back, UAnimSequence* Left, UAnimSequence* Right)
{
	switch (Direction)
	{
	case EStrafeDirection::Back:
		return Back;
	case EStrafeDirection::Left:
		return Left;
	case EStrafeDirection::Right:
		return Right;
	default:
		return nullptr;
	}
}

float HawkeyeLocomotion::ComputeStrafePlayRate(float GroundSpeed, float AuthoredSpeed)
{
	if (AuthoredSpeed <= KINDA_SMALL_NUMBER)
	{
		return 1.f;
	}
	return FMath::Clamp(GroundSpeed / AuthoredSpeed, StrafeMinPlayRate, StrafeMaxPlayRate);
}

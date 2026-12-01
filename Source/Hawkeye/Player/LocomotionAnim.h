#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
class USkeletalMeshComponent;

/**
 * Idle/walk switching without an AnimBP. The mannequin pack's ThirdPerson_AnimBP does not
 * compile in a headless editor, so every character here drives the sequences directly; this is
 * the one copy of that, shared by the thugs and by the player's third-person body.
 */
namespace HawkeyeLocomotion
{
	/**
	 * Plays Wanted through Mesh and writes it to Current, unless it is already playing.
	 * Returns true when the animation changed. A component with no mesh asset still updates
	 * Current: a greybox character tracks what it would be playing.
	 */
	HAWKEYE_API bool PlayIfChanged(
		USkeletalMeshComponent* Mesh, UAnimSequence* Wanted, TObjectPtr<UAnimSequence>& Current);

	/**
	 * Which way the character the mesh is drawing actually faces, in world space.
	 *
	 * The mannequin is authored facing its own +Y, so every character here mounts it at a -90
	 * degree yaw; the component's right vector is therefore the direction the body looks. Taking
	 * it from the component rather than from the actor is the point: it catches a mesh mounted at
	 * the wrong yaw, which is what "the guards walk backwards" looked like.
	 */
	HAWKEYE_API FVector GetMeshFacing(const USkeletalMeshComponent* Mesh);

	/**
	 * cos(angle) between the way a pawn is moving and the way its mesh faces: 1 walking forwards,
	 * -1 moonwalking. Returns 1 when the pawn is not moving, because a standing character cannot
	 * be facing the wrong way along a direction it does not have.
	 */
	HAWKEYE_API float GetFacingAlongVelocity(const USkeletalMeshComponent* Mesh, const FVector& Velocity);

	/**
	 * Footwork while a character holds his facing and moves (a thug's back-pedal): which way he is going relative to the
	 * way he faces. Forward is the ordinary walk or run; the other three are the strafe clips.
	 */
	enum class EStrafeDirection : uint8
	{
		Forward,
		Back,
		Left,
		Right,
	};

	/** Beyond this many degrees of the buckets' 45 degree boundaries the previous bucket is kept (no flicker). */
	constexpr float StrafeHysteresisDegrees = 10.f;

	/** The play rate is the ground speed over the clip's authored speed, held between these. */
	constexpr float StrafeMinPlayRate = 0.6f;
	constexpr float StrafeMaxPlayRate = 1.5f;

	/**
	 * Signed angle in degrees from the facing to the direction of travel on the ground: 0 forward, +90 to his right,
	 * -90 to his left, 180 straight back. Zero for a velocity with no ground direction or a facing with none.
	 */
	HAWKEYE_API float GetTravelAngleDegrees(const FVector& Velocity, const FVector& Facing);

	/**
	 * The bucket for a travel angle: Forward within 45 degrees of straight ahead, Back within 45 of straight back, Left
	 * and Right between. Previous is the bucket chosen last time; it is kept while the angle is within
	 * StrafeHysteresisDegrees past a boundary, so a thug sitting on one does not flip between two clips.
	 */
	HAWKEYE_API EStrafeDirection ChooseStrafeDirection(float AngleDegrees, EStrafeDirection Previous);

	/**
	 * The sequence a strafe bucket plays, or null for "none of the strafes": null for Forward, and for a bucket whose clip is
	 * missing (the caller then plays the idle, walk or run it would have, as before the clips).
	 */
	HAWKEYE_API UAnimSequence* PickStrafeClip(
		EStrafeDirection Direction, UAnimSequence* Back, UAnimSequence* Left, UAnimSequence* Right);

	/** Ground speed over the clip's authored speed, clamped to the min and max rates; 1 for a clip with no authored speed. */
	HAWKEYE_API float ComputeStrafePlayRate(float GroundSpeed, float AuthoredSpeed);
}

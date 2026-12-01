#include "World/ThugGunnerTasks.h"

#include "Hawkeye.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"
#include "World/ThugAIController.h"

using HawkeyeThugNodes::GetBrain;

// --- Stance ----------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerStanceTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	if (AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this)))
	{
		Brain->TickGunnerClocks(DeltaTime);
	}
	return EStateTreeRunStatus::Running;
}

// --- Approach --------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerApproachTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	if (AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this)))
	{
		Brain->CancelBurst(TEXT("out of range"));
	}
	return Tick(Context, 0.f);
}

EStateTreeRunStatus FHawkeyeGunnerApproachTask::Tick(FStateTreeExecutionContext& Context, const float /*DeltaTime*/) const
{
	if (AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this)))
	{
		Brain->RequestMoveToActor(Brain->GetTarget(), /*AcceptanceRadius=*/Brain->EngageRange * 0.8f);
	}
	return EStateTreeRunStatus::Running;
}

// --- Take cover ------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerTakeCoverTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this));
	if (!Brain)
	{
		return EStateTreeRunStatus::Failed;
	}
	// With her inside his crowd distance he does not turn his back to walk to cover: he stays out (and backs away,
	// facing her, once he has had his say). gameplay-semantics.md, "Staying in the fight".
	if (Brain->Senses(EThugSense::Crowded))
	{
		return EStateTreeRunStatus::Failed;
	}
	const bool bOwed = Brain->Senses(EThugSense::CoverOwed);
	if (Brain->BeginCover(bOwed ? TEXT("fired a burst") : TEXT("aimed at")))
	{
		return EStateTreeRunStatus::Succeeded;
	}
	// Nowhere to go: he stays out, and the shots that earned the cover are spent.
	if (bOwed)
	{
		Brain->ResetShotsSinceCover();
	}
	return EStateTreeRunStatus::Failed;
}

// --- Burst -----------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerBurstTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	return Step(Context, 0.f);
}

EStateTreeRunStatus FHawkeyeGunnerBurstTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	return Step(Context, DeltaTime);
}

void FHawkeyeGunnerBurstTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& /*Transition*/) const
{
	if (AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this)))
	{
		Brain->CancelBurst(TEXT("interrupted"));
	}
}

EStateTreeRunStatus FHawkeyeGunnerBurstTask::Step(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this));
	if (!Brain || !IsValid(Brain->GetTarget()))
	{
		return EStateTreeRunStatus::Failed;
	}
	// His shots follow his aim, not his body: he turns to her through the telegraph.
	Brain->HoldStillFacingTarget(DeltaTime);
	if (Brain->IsBursting())
	{
		return Brain->AdvanceBurst(DeltaTime) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
	}
	if (Brain->IsJammed())
	{
		Brain->HoldFireJammed();
	}
	else if (!Brain->IsBurstPaused())
	{
		Brain->StartBurst();
	}
	return EStateTreeRunStatus::Running;
}

// --- Back away -------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerBackAwayTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	Data.Elapsed = 0.f;
	return Brain && Brain->BeginBackAway() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FHawkeyeGunnerBackAwayTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	Data.Elapsed += DeltaTime;
	if (!Brain || Brain->FinishBackAway(Data.Elapsed))
	{
		return EStateTreeRunStatus::Succeeded;
	}
	// A back-pedal: he goes facing her.
	Brain->TurnTowardTarget(DeltaTime);
	return EStateTreeRunStatus::Running;
}

void FHawkeyeGunnerBackAwayTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& /*Transition*/) const
{
	if (AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this)))
	{
		Brain->SetBackPedal(false);
	}
}

// --- Close quarters --------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerCloseQuartersTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	Data.bWasWhipping = Brain && Brain->IsWhipping();
	if (Brain)
	{
		// No shot at arm's length: a burst under way is dropped, the pistol comes down.
		Brain->CancelBurst(TEXT("close quarters"));
	}
	return Step(Context, 0.f);
}

EStateTreeRunStatus FHawkeyeGunnerCloseQuartersTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	return Step(Context, DeltaTime);
}

void FHawkeyeGunnerCloseQuartersTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& /*Transition*/) const
{
	// A token asked for and not used goes back; a whip under way keeps its own until it ends (or a stagger takes it).
	if (AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this)); Brain && !Brain->IsWhipping())
	{
		Brain->ReleaseAttackToken();
	}
}

EStateTreeRunStatus FHawkeyeGunnerCloseQuartersTask::Step(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	if (!Brain || !IsValid(Brain->GetTarget()))
	{
		return EStateTreeRunStatus::Failed;
	}
	Brain->TickPistolWhipCooldown(DeltaTime);
	const bool bWhipping = Brain->IsWhipping();
	if (Data.bWasWhipping && !bWhipping)
	{
		// The whip is done: his say is had. The tree picks again (the back-away, another whip, the pistol).
		Brain->FinishPistolWhip();
		return EStateTreeRunStatus::Succeeded;
	}
	Data.bWasWhipping = bWhipping;
	const float Distance = Brain->GetToTarget().Size2D();
	if (bWhipping)
	{
		// The lease on the token is renewed while the whip runs; he stands into it, turned to her.
		Brain->RequestAttackToken(EHawkeyeAttackKind::Melee, /*bReady=*/true);
		Brain->HoldStillFacingTarget(DeltaTime);
		return EStateTreeRunStatus::Running;
	}
	if (!Brain->Senses(EThugSense::CloseQuarters))
	{
		// She stepped out and is not pressing him: back to the pistol.
		return EStateTreeRunStatus::Succeeded;
	}
	const FHawkeyeTokenGrant Token = Brain->RequestAttackToken(EHawkeyeAttackKind::Melee, Brain->IsReadyToWhip(Distance));
	if (Token.bGranted && Distance <= Brain->CloseQuartersRange
		&& Brain->IsFacingTarget(AThugAIController::SwingFacingToleranceDegrees))
	{
		Data.bWasWhipping = Brain->StartPistolWhip(Token, Distance);
	}
	Brain->HoldGroundFacingTarget(DeltaTime, Brain->CloseQuartersRange);
	return EStateTreeRunStatus::Running;
}

// --- Hide ------------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerHideTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.Elapsed = 0.f;
	if (AThugAIController* Brain = GetBrain(Data); Brain && Brain->Senses(EThugSense::CoverOwed))
	{
		// Back from a peek: behind the same cover.
		UE_LOG(LogHawkeye, Log, TEXT("%s: back into cover after a burst."), *GetNameSafe(Brain->GetPawn()));
		Brain->ResetShotsSinceCover();
		Brain->RequestMoveToLocation(Brain->GetCoverPoint(), 40.f, AThugAIController::WideNavSnap, TEXT("cover"));
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FHawkeyeGunnerHideTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	APawn* Thug = Brain ? Brain->GetPawn() : nullptr;
	if (!Thug || !IsValid(Brain->GetTarget()))
	{
		return EStateTreeRunStatus::Running;
	}
	Brain->HoldCover(DeltaTime);
	if (FVector::Dist2D(Thug->GetActorLocation(), Brain->GetCoverPoint()) > AThugAIController::ArriveDistance)
	{
		if (Brain->GetMoveStatus() != EPathFollowingStatus::Moving)
		{
			Brain->RequestMoveToLocation(Brain->GetCoverPoint(), 40.f, AThugAIController::WideNavSnap, TEXT("cover"));
		}
		// Never stuck on the way: after the relocation time he gives up on this one.
		if (!Brain->Senses(EThugSense::CoverStale))
		{
			return EStateTreeRunStatus::Running;
		}
	}
	Brain->TurnTowardTarget(DeltaTime);
	Data.Elapsed += DeltaTime;
	return Data.Elapsed < Brain->CoverHideSeconds ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

// --- Relocate --------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerRelocateTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	AThugAIController* Brain = GetBrain(Context.GetInstanceData(*this));
	if (!Brain)
	{
		return EStateTreeRunStatus::Failed;
	}
	const FVector Old = Brain->GetCoverPoint();
	if (Brain->BeginCover(TEXT("relocating"), &Old))
	{
		UE_LOG(LogHawkeye, Log, TEXT("%s: relocates after %.1f s at %s."), *GetNameSafe(Brain->GetPawn()), Brain->RelocateSeconds,
			*Old.ToCompactString());
		return EStateTreeRunStatus::Succeeded;
	}
	Brain->RestartCoverClock();
	return EStateTreeRunStatus::Failed;
}

// --- Step out --------------------------------------------------------------------------------------

EStateTreeRunStatus FHawkeyeGunnerStepOutTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& /*Transition*/) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	if (!Brain)
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.PeekPoint = Brain->FindPeekPoint();
	Brain->RequestMoveToLocation(Data.PeekPoint, 40.f);
	UE_LOG(LogHawkeye, Log, TEXT("%s: peeks from cover at %s."), *GetNameSafe(Brain->GetPawn()), *Data.PeekPoint.ToCompactString());
	return Tick(Context, 0.f);
}

EStateTreeRunStatus FHawkeyeGunnerStepOutTask::Tick(FStateTreeExecutionContext& Context, const float /*DeltaTime*/) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	AThugAIController* Brain = GetBrain(Data);
	const APawn* Thug = Brain ? Brain->GetPawn() : nullptr;
	if (!Thug)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (FVector::Dist2D(Thug->GetActorLocation(), Data.PeekPoint) <= AThugAIController::ArriveDistance)
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (Brain->GetMoveStatus() != EPathFollowingStatus::Moving)
	{
		Brain->RequestMoveToLocation(Data.PeekPoint, 40.f);
	}
	return EStateTreeRunStatus::Running;
}

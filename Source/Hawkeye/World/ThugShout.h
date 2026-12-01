#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ThugShout.generated.h"

class AActor;
class AThugAIController;
class AThugCharacter;

/**
 * The squad alert's shouts in a running world (claude-docs/gameplay-semantics.md, "The squad alert is a shout").
 * A thug who goes Alerted queues a shout here; SquadAlertDelay later every living thug of his AlertGroup within
 * SquadAlertRadius who can hear him (HawkeyeThugHearing, so walls and shut doors stop it) is told to join the fight.
 *
 * The shout belongs to this subsystem, not to the thug, so it is sent when its delay ends even if he has been killed,
 * taken down or unpossessed meanwhile. Until then it follows him: his head, his target and where he last had her are
 * refreshed from him each time it is advanced, so what is sent is what he knew when he was last able to know it.
 * It is dropped with the world, so nothing fires in a world that is tearing down.
 */
UCLASS()
class HAWKEYE_API UHawkeyeShoutSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UHawkeyeShoutSubsystem* Get(const UObject* WorldContext);

	/** Starts Shouter's shout: sent after DelaySeconds to his crew within Radius cm. Brain holds what he knows. */
	void Queue(AThugCharacter* Shouter, AThugAIController* Brain, float DelaySeconds, float Radius);

	/** Sends Shouter's pending shout now. False when he has none pending (never made one, or already sent). */
	bool Expedite(const AThugCharacter* Shouter);

	/** Counts every pending shout down by DeltaSeconds and sends the ones that are due. Tick runs it; public for tests. */
	void Advance(float DeltaSeconds);

	/** Seconds until Shouter's shout goes out; below 0 when none is pending. */
	float GetRemaining(const AThugCharacter* Shouter) const;

	/** How many shouts are waiting. */
	int32 GetPendingCount() const { return Pending.Num(); }

	/** How many shouts have been sent in this world. */
	int32 GetSentCount() const { return SentCount; }

	/** How many thugs the last sent shout told. */
	int32 GetLastToldCount() const { return LastToldCount; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

private:
	struct FPendingShout
	{
		TWeakObjectPtr<AThugCharacter> Shouter;
		TWeakObjectPtr<AThugAIController> Brain;
		/** His head when he last could, and his crew. */
		FVector Origin = FVector::ZeroVector;
		FName Group;
		float Radius = 0.f;
		float Remaining = 0.f;
		/** Her and where he last had her. */
		TWeakObjectPtr<AActor> Target;
		FVector Where = FVector::ZeroVector;
	};

	/** Takes what the shouter knows now, while he is still himself. */
	static void Refresh(FPendingShout& Shout);

	/** Tells the crew; returns how many joined. */
	int32 Send(const FPendingShout& Shout);

	TArray<FPendingShout> Pending;
	int32 SentCount = 0;
	int32 LastToldCount = 0;
	bool bAdvancing = false;
};

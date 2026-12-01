#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatDebugSubsystem.generated.h"

class AHawkeyeCharacter;
class APlayerController;
class AThugCharacter;
class UCanvas;

/**
 * The combat overlay (hawkeye.DebugCombat) and the token lines (hawkeye.DebugTokens). It reads what the character, the
 * thugs and the token subsystem already expose and draws it; it changes nothing. The text is built by the Build* functions
 * (the tests read those), the wording by HawkeyeCombatDebug. Also hawkeye.SpawnDuel, which stands thugs in front of Kate.
 */
UCLASS()
class HAWKEYE_API UCombatDebugSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** How far from Kate a thug is listed and drawn, cm. */
	static constexpr float ThugRange = 1500.f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	/** Level 1: Kate's state, her montage's timeline, her target, her chain, then her last presses, newest first. */
	TArray<FString> BuildPlayerLines(const AHawkeyeCharacter& Kate) const;

	/** Level 2: the token budgets on Kate, then one line per living thug within ThugRange, nearest first. */
	TArray<FString> BuildThugLines(const AHawkeyeCharacter& Kate) const;

	/** "TOKEN", "waits #2", "cooling 0.8s" or "no ask": where Thug stands on Kate's budgets now. */
	FString DescribeToken(const AThugCharacter& Thug, const AHawkeyeCharacter& Kate) const;

	/**
	 * Stands Count thugs with Weapon on a line in front of Kate, facing her and alerted to her, and returns how many
	 * spawned. Class is the thug Blueprint to use (null: the bare C++ thug, which is what a test world has).
	 */
	int32 SpawnDuel(AHawkeyeCharacter& Kate, UClass* ThugClass, FName Weapon, int32 Count);

private:
	void Draw(UCanvas* Canvas, APlayerController* PlayerController);
	void DrawTokenLines(const AHawkeyeCharacter& Kate) const;
	AHawkeyeCharacter* FindKate() const;

	/** The living thugs within ThugRange of Kate, nearest first. */
	TArray<AThugCharacter*> FindThugsNear(const AHawkeyeCharacter& Kate) const;

	FDelegateHandle DrawHandle;

	/** The forgiven-hit count last frame and when it last rose, for "forgiven 0.4s ago" on the target line. */
	mutable int32 LastForgivenCount = 0;
	mutable double LastForgivenSeconds = -1.0;
};

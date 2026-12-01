#include "Combat/CombatDebugSubsystem.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimTypes.h"
#include "CanvasItem.h"
#include "Combat/AnimNotifyState_ComboWindow.h"
#include "Combat/AnimNotifyState_HitWindow.h"
#include "Combat/BowComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatTokenSubsystem.h"
#include "Combat/HealthComponent.h"
#include "Combat/HitReactionComponent.h"
#include "Combat/MeleeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Debug/DebugDrawService.h"
#include "DrawDebugHelpers.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Hawkeye.h"
#include "Player/HawkeyeCharacter.h"
#include "World/ThugAIController.h"
#include "World/ThugCharacter.h"

static TAutoConsoleVariable<FString> CVarHawkeyeDuelThugClass(TEXT("hawkeye.DuelThugClass"),
	TEXT("/Game/Blueprints/AI/BP_Thug.BP_Thug_C"),
	TEXT("The thug class hawkeye.SpawnDuel spawns for fists, bat and pistol."), ECVF_Default);

static TAutoConsoleVariable<FString> CVarHawkeyeDuelHeavyClass(TEXT("hawkeye.DuelHeavyClass"),
	TEXT("/Game/Blueprints/AI/BP_Thug_Heavy.BP_Thug_Heavy_C"),
	TEXT("The thug class hawkeye.SpawnDuel spawns for heavy."), ECVF_Default);

static FAutoConsoleCommandWithWorldAndArgs GHawkeyeSpawnDuelCommand(
	TEXT("hawkeye.SpawnDuel"),
	TEXT("hawkeye.SpawnDuel [fists|bat|pistol|heavy] [count]: stands that many thugs in front of the player, alerted to her. ")
	TEXT("Defaults: fists, 1."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UCombatDebugSubsystem* Debug = World ? World->GetSubsystem<UCombatDebugSubsystem>() : nullptr;
		APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		AHawkeyeCharacter* Kate = Player ? Cast<AHawkeyeCharacter>(Player->GetPawn()) : nullptr;
		if (!Debug || !Kate)
		{
			UE_LOG(LogHawkeye, Warning, TEXT("hawkeye.SpawnDuel: no player character in this world."));
			return;
		}
		const FName Weapon = Args.Num() > 0 ? FName(*Args[0].ToLower()) : FName(TEXT("fists"));
		const int32 Count = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 8) : 1;
		const FString Path = Weapon == FName(TEXT("heavy")) ? CVarHawkeyeDuelHeavyClass.GetValueOnGameThread()
			: CVarHawkeyeDuelThugClass.GetValueOnGameThread();
		UClass* Class = Path.IsEmpty() ? nullptr : LoadClass<AThugCharacter>(nullptr, *Path);
		const int32 Spawned = Debug->SpawnDuel(*Kate, Class, Weapon, Count);
		UE_LOG(LogHawkeye, Log, TEXT("hawkeye.SpawnDuel: %d %s thug(s) from %s."), Spawned, *Weapon.ToString(),
			Class ? *Class->GetName() : TEXT("the C++ class"));
	}));

namespace HawkeyeCombatDebugDraw
{
	static const TCHAR* PhaseName(EMeleePhase Phase)
	{
		switch (Phase)
		{
		case EMeleePhase::Windup:
			return TEXT("WINDUP");
		case EMeleePhase::Recover:
			return TEXT("RECOVER");
		default:
			return TEXT("idle");
		}
	}

	static const TCHAR* AlertName(EThugAlertState State)
	{
		switch (State)
		{
		case EThugAlertState::Alerted:
			return TEXT("Alerted");
		case EThugAlertState::Suspicious:
			return TEXT("Suspicious");
		default:
			return TEXT("Calm");
		}
	}

	static const TCHAR* WeaponName(EThugWeapon Weapon)
	{
		switch (Weapon)
		{
		case EThugWeapon::Fists:
			return TEXT("fists");
		case EThugWeapon::Bat:
			return TEXT("bat");
		case EThugWeapon::Pistol:
			return TEXT("pistol");
		case EThugWeapon::Bow:
			return TEXT("bow");
		default:
			return TEXT("heavy");
		}
	}

	/** The montage's hit and combo windows, in montage seconds. */
	static void GatherWindows(const UAnimMontage& Montage, TArray<FCombatDebugWindow>& OutWindows)
	{
		for (const FAnimNotifyEvent& Event : Montage.Notifies)
		{
			const UAnimNotifyState* State = Event.NotifyStateClass;
			if (!State)
			{
				continue;
			}
			const bool bHit = State->IsA<UAnimNotifyState_HitWindow>();
			if (!bHit && !State->IsA<UAnimNotifyState_ComboWindow>())
			{
				continue;
			}
			FCombatDebugWindow& Window = OutWindows.AddDefaulted_GetRef();
			Window.StartSeconds = Event.GetTriggerTime();
			Window.EndSeconds = Event.GetEndTriggerTime();
			Window.Glyph = bHit ? TEXT('H') : TEXT('C');
		}
		// Hit windows last, so the hit shows where it meets a combo window.
		OutWindows.StableSort([](const FCombatDebugWindow& A, const FCombatDebugWindow& B) { return A.Glyph < B.Glyph; });
	}

	/** The montage Mesh's main instance is playing, with its position; null when none. */
	static const UAnimMontage* FindActiveMontage(const USkeletalMeshComponent* Mesh, float& OutPosition)
	{
		const UAnimInstance* Instance = Mesh ? Mesh->GetAnimInstance() : nullptr;
		const UAnimMontage* Montage = Instance ? Instance->GetCurrentActiveMontage() : nullptr;
		OutPosition = Montage ? Instance->Montage_GetPosition(Montage) : 0.f;
		return Montage;
	}
}

void UCombatDebugSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	DrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &UCombatDebugSubsystem::Draw));
}

void UCombatDebugSubsystem::Deinitialize()
{
	UDebugDrawService::Unregister(DrawHandle);
	DrawHandle.Reset();
	Super::Deinitialize();
}

bool UCombatDebugSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UCombatDebugSubsystem::IsTickable() const
{
	return !IsTemplate() && UCombatTokenSubsystem::IsDebugEnabled();
}

TStatId UCombatDebugSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCombatDebugSubsystem, STATGROUP_Tickables);
}

void UCombatDebugSubsystem::Tick(float /*DeltaTime*/)
{
	if (const AHawkeyeCharacter* Kate = FindKate())
	{
		DrawTokenLines(*Kate);
	}
}

AHawkeyeCharacter* UCombatDebugSubsystem::FindKate() const
{
	const UWorld* World = GetWorld();
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	return Player ? Cast<AHawkeyeCharacter>(Player->GetPawn()) : nullptr;
}

TArray<AThugCharacter*> UCombatDebugSubsystem::FindThugsNear(const AHawkeyeCharacter& Kate) const
{
	TArray<AThugCharacter*> Thugs;
	const FVector Here = Kate.GetActorLocation();
	for (TActorIterator<AThugCharacter> It(GetWorld()); It; ++It)
	{
		const UHealthComponent* Health = It->GetHealthComponent();
		if (Health && Health->IsAlive() && FVector::Dist(It->GetActorLocation(), Here) <= ThugRange)
		{
			Thugs.Add(*It);
		}
	}
	Thugs.Sort([Here](const AThugCharacter& A, const AThugCharacter& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here);
	});
	return Thugs;
}

TArray<FString> UCombatDebugSubsystem::BuildPlayerLines(const AHawkeyeCharacter& Kate) const
{
	using namespace HawkeyeCombatDebugDraw;
	TArray<FString> Lines;
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	const UMeleeComponent* Melee = Kate.GetMeleeComponent();
	const UBowComponent* Bow = Kate.GetBowComponent();
	const UHitReactionComponent* Reaction = Kate.GetHitReactionComponent();
	const FHawkeyeCombatDebugState State = Kate.GetCombatDebugState();

	// 1: what she is doing.
	FString Doing = FString::Printf(TEXT("KATE  melee %s"), Melee ? PhaseName(Melee->GetPhase()) : TEXT("none"));
	if (Melee && Melee->GetPhase() != EMeleePhase::Idle)
	{
		Doing += FString::Printf(TEXT(" [%s] %.2fs left%s%s"), *Melee->GetCurrentAttack().Name.ToString(), Melee->GetPhaseRemaining(),
			Melee->IsHitWindowOpen() ? TEXT(" HIT-WINDOW") : TEXT(""), Melee->IsComboWindowOpen() ? TEXT(" COMBO-WINDOW") : TEXT(""));
	}
	if (State.DodgeRemaining > 0.f)
	{
		Doing += FString::Printf(TEXT(" | DODGE %.2fs (invulnerable %.2fs)"), State.DodgeRemaining, State.DodgeInvulnerableRemaining);
	}
	else if (State.DodgeCooldownRemaining > 0.f)
	{
		Doing += FString::Printf(TEXT(" | dodge cooldown %.2fs"), State.DodgeCooldownRemaining);
	}
	if (State.StaggerRemaining > 0.f)
	{
		Doing += FString::Printf(TEXT(" | STAGGERED %.2fs"), State.StaggerRemaining);
	}
	if (Bow && Bow->IsDrawing())
	{
		Doing += FString::Printf(TEXT(" | DRAW %.0f%%%s"), Bow->GetDrawFraction() * 100.f, Bow->IsInPerfectWindow() ? TEXT(" PERFECT") : TEXT(""));
	}
	if (Reaction && Reaction->IsHitStopped())
	{
		Doing += TEXT(" | HIT-STOP");
	}
	if (State.bDowned)
	{
		Doing += TEXT(" | DOWNED");
	}
	if (State.bScriptedLock)
	{
		Doing += TEXT(" | scripted lock");
	}
	const float Dilation = World && World->GetWorldSettings() ? World->GetWorldSettings()->GetEffectiveTimeDilation() : 1.f;
	if (!FMath::IsNearlyEqual(Dilation, 1.f))
	{
		Doing += FString::Printf(TEXT(" | world time x%.2f"), Dilation);
	}
	Lines.Add(Doing);

	// 2: the montage on her body and its windows.
	float Position = 0.f;
	if (const UAnimMontage* Montage = FindActiveMontage(Kate.GetMesh(), Position))
	{
		TArray<FCombatDebugWindow> Windows;
		GatherWindows(*Montage, Windows);
		Lines.Add(FString::Printf(TEXT("clip  %s %.2f/%.2fs  %s  (H hit, C combo)"), *Montage->GetName(), Position,
			Montage->GetPlayLength(), *HawkeyeCombatDebug::FormatTimeline(Position, Montage->GetPlayLength(), Windows)));
	}
	else
	{
		Lines.Add(TEXT("clip  none"));
	}

	// 3: who a strike would go for, and whether the last hit was a forgiven one.
	const int32 Forgiven = Melee ? Melee->GetForgivenHitCount() : 0;
	if (Forgiven != LastForgivenCount)
	{
		LastForgivenSeconds = Forgiven > LastForgivenCount ? Now : -1.0;
		LastForgivenCount = Forgiven;
	}
	FString Target = TEXT("target  none in reach");
	if (const AActor* Pick = Kate.FindMeleeAssistTarget())
	{
		const AThugCharacter* Thug = Cast<AThugCharacter>(Pick);
		Target = FString::Printf(TEXT("target  %s %.0f cm%s"), *Pick->GetName(), FVector::Dist2D(Pick->GetActorLocation(), Kate.GetActorLocation()),
			Thug && Thug->IsKnockedDown() ? TEXT(" DOWNED") : (Thug && Thug->IsGettingUp() ? TEXT(" getting up") : TEXT(" standing")));
	}
	Target += FString::Printf(TEXT("  | forgiven hits %d"), Forgiven);
	if (LastForgivenSeconds >= 0.0 && Now - LastForgivenSeconds < 2.0)
	{
		Target += FString::Printf(TEXT(" (FORGIVEN %.1fs ago)"), Now - LastForgivenSeconds);
	}
	Lines.Add(Target);

	// 4: the chain and what is waiting.
	Lines.Add(FString::Printf(TEXT("chain  next step %d, combo %d, chain %s%s%s"), State.NextChainStep, State.ComboCount,
		State.bChainOpen ? TEXT("open") : TEXT("closed"), State.bLightBuffered ? TEXT(" | LIGHT BUFFERED") : TEXT(""),
		State.ParryBufferRemaining > 0.f ? *FString::Printf(TEXT(" | parry buffer %.2fs"), State.ParryBufferRemaining) : TEXT("")));

	// 5: her presses, newest first.
	const TArray<FCombatDebugPress>& Presses = Kate.GetCombatInputHistory().GetPresses();
	for (int32 Index = Presses.Num() - 1; Index >= 0; --Index)
	{
		Lines.Add(HawkeyeCombatDebug::FormatPress(Presses[Index], Now));
	}
	return Lines;
}

FString UCombatDebugSubsystem::DescribeToken(const AThugCharacter& Thug, const AHawkeyeCharacter& Kate) const
{
	const UCombatTokenSubsystem* Tokens = UCombatTokenSubsystem::Get(this);
	if (!Tokens)
	{
		return TEXT("no tokens");
	}
	for (const EHawkeyeAttackKind Kind : { EHawkeyeAttackKind::Melee, EHawkeyeAttackKind::Ranged })
	{
		const FHawkeyeTokenBudgetView View = Tokens->GetBudgetView(&Kate, Kind);
		if (View.Holders.Contains(&Thug))
		{
			return TEXT("TOKEN");
		}
		const int32 Place = View.Waiters.IndexOfByKey(&Thug);
		if (Place != INDEX_NONE)
		{
			return FString::Printf(TEXT("waits #%d"), Place + 1);
		}
		if (View.Idle.Contains(&Thug))
		{
			const AThugAIController* Brain = Cast<AThugAIController>(Thug.GetController());
			return FString::Printf(TEXT("cooling %.1fs"), Brain ? Brain->GetMeleeCooldownRemaining() : 0.f);
		}
	}
	return TEXT("no ask");
}

TArray<FString> UCombatDebugSubsystem::BuildThugLines(const AHawkeyeCharacter& Kate) const
{
	using namespace HawkeyeCombatDebugDraw;
	TArray<FString> Lines;
	if (const UCombatTokenSubsystem* Tokens = UCombatTokenSubsystem::Get(this))
	{
		const FHawkeyeTokenBudgetView Melee = Tokens->GetBudgetView(&Kate, EHawkeyeAttackKind::Melee);
		const FHawkeyeTokenBudgetView Ranged = Tokens->GetBudgetView(&Kate, EHawkeyeAttackKind::Ranged);
		Lines.Add(FString::Printf(TEXT("TOKENS on her  melee %d of %d out, %d waiting, %d cooling  |  ranged %d of %d out, %d waiting"),
			Melee.Holders.Num(), Melee.Budget, Melee.Waiters.Num(), Melee.Idle.Num(), Ranged.Holders.Num(), Ranged.Budget,
			Ranged.Waiters.Num()));
	}
	for (const AThugCharacter* Thug : FindThugsNear(Kate))
	{
		const AThugAIController* Brain = Cast<AThugAIController>(Thug->GetController());
		const UMeleeComponent* Melee = Thug->GetMeleeComponent();
		const UHealthComponent* Health = Thug->GetHealthComponent();
		TArray<FString> Path;
		if (Brain)
		{
			for (const FName& Name : Brain->GetActiveStatePath())
			{
				Path.Add(Name.ToString());
			}
		}
		FString Line = FString::Printf(TEXT("%s [%s] %.0f cm  hp %.0f  %s  %s  token: %s"), *Thug->GetName(), WeaponName(Thug->Weapon),
			FVector::Dist2D(Thug->GetActorLocation(), Kate.GetActorLocation()), Health ? Health->GetCurrentHealth() : 0.f,
			AlertName(Thug->GetAlertState()), Path.Num() > 0 ? *FString::Join(Path, TEXT(" > ")) : TEXT("(no tree)"),
			*DescribeToken(*Thug, Kate));
		if (Brain && Brain->GetTarget() && Brain->GetTarget() != &Kate)
		{
			Line += FString::Printf(TEXT("  target: %s"), *Brain->GetTarget()->GetName());
		}
		if (Melee && Melee->IsWindingUp())
		{
			const float Windup = Melee->GetCurrentAttack().WindupSeconds;
			const float Progress = Windup > 0.f ? 1.f - FMath::Clamp(Melee->GetPhaseRemaining() / Windup, 0.f, 1.f) : 1.f;
			Line += FString::Printf(TEXT("  WINDUP %.0f%% (%.2fs to the hit)"), Progress * 100.f, Melee->GetPhaseRemaining());
		}
		if (Thug->IsKnockedDown())
		{
			Line += TEXT("  DOWN");
		}
		else if (Thug->IsGettingUp())
		{
			Line += TEXT("  getting up");
		}
		else if (Thug->IsStaggered())
		{
			Line += FString::Printf(TEXT("  STAGGERED %.2fs"), Thug->GetStaggerRemaining());
		}
		// A flinch can sit on top of a daze: both are said, the daze last.
		if (Thug->IsDazed())
		{
			Line += FString::Printf(TEXT("  DAZED %.2fs"), Thug->GetDazeRemaining());
		}
		else if (Thug->IsInDazeLockout())
		{
			Line += FString::Printf(TEXT("  daze lockout %.2fs"), Thug->GetDazeLockoutRemaining());
		}
		Lines.Add(Line);
	}
	return Lines;
}

void UCombatDebugSubsystem::Draw(UCanvas* Canvas, APlayerController* PlayerController)
{
	const int32 Level = HawkeyeCombatDebug::GetLevel();
	const bool bTokens = UCombatTokenSubsystem::IsDebugEnabled();
	// The service calls every registered world for every viewport: only the one this controller plays in.
	if (!Canvas || !PlayerController || PlayerController->GetWorld() != GetWorld() || (Level <= 0 && !bTokens))
	{
		return;
	}
	const AHawkeyeCharacter* Kate = Cast<AHawkeyeCharacter>(PlayerController->GetPawn());
	if (!Kate)
	{
		return;
	}
	const UFont* Font = GEngine ? GEngine->GetMonospaceFont() : nullptr;
	Font = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
	if (!Font)
	{
		return;
	}

	// The token labels over the thugs' heads, where the lines drawn in Tick start.
	if (bTokens || Level >= 2)
	{
		for (const AThugCharacter* Thug : FindThugsNear(*Kate))
		{
			if (!Thug->IsAlerted())
			{
				continue;
			}
			const FVector Screen = Canvas->Project(Thug->GetActorLocation() + FVector(0.f, 0.f, 140.f), /*bClampToZeroPlane=*/false);
			if (Screen.Z <= 0.f)
			{
				continue;
			}
			const FString Label = DescribeToken(*Thug, *Kate);
			Canvas->SetDrawColor(Label == TEXT("TOKEN") ? FColor::Red : FColor(200, 200, 200));
			Canvas->DrawText(Font, Label, Screen.X, Screen.Y);
		}
	}
	if (Level <= 0)
	{
		return;
	}

	TArray<FString> Lines = BuildPlayerLines(*Kate);
	const int32 PlayerLines = Lines.Num();
	if (Level >= 2)
	{
		Lines.Add(FString());
		Lines.Append(BuildThugLines(*Kate));
	}
	const float LineHeight = Font->GetMaxCharHeight() + 2.f;
	const float Left = 40.f;
	const float Top = Canvas->ClipY * 0.22f;
	float Widest = 0.f;
	for (const FString& Line : Lines)
	{
		float Width = 0.f;
		float Height = 0.f;
		Canvas->TextSize(Font, Line, Width, Height);
		Widest = FMath::Max(Widest, Width);
	}
	// A dark panel behind the text, so it reads over snow and sky.
	FCanvasTileItem Panel(FVector2D(Left - 8.f, Top - 6.f), FVector2D(Widest + 16.f, Lines.Num() * LineHeight + 12.f),
		FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Panel.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Panel);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FString& Line = Lines[Index];
		FColor Colour = Index < PlayerLines ? FColor::White : FColor(200, 220, 255);
		if (Line.Contains(TEXT("refused")))
		{
			Colour = FColor(255, 110, 90);
		}
		else if (Line.Contains(TEXT("buffered")))
		{
			Colour = FColor(255, 220, 90);
		}
		else if (Line.Contains(TEXT("TOKEN")) && Index >= PlayerLines && !Line.StartsWith(TEXT("TOKENS")))
		{
			Colour = FColor(255, 140, 140);
		}
		Canvas->SetDrawColor(Colour);
		Canvas->DrawText(Font, Line, Left, Top + Index * LineHeight);
	}
}

void UCombatDebugSubsystem::DrawTokenLines(const AHawkeyeCharacter& Kate) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector Chest = Kate.GetActorLocation();
	for (const AThugCharacter* Thug : FindThugsNear(Kate))
	{
		if (!Thug->IsAlerted())
		{
			continue;
		}
		const FString Label = DescribeToken(*Thug, Kate);
		const bool bHolds = Label == TEXT("TOKEN");
		// Red for a holder, grey for one in line or cooling, dark for one not asking at all (staggered, backing off).
		const FColor Colour = bHolds ? FColor::Red : (Label == TEXT("no ask") ? FColor(70, 70, 70) : FColor(170, 170, 170));
		DrawDebugLine(World, Thug->GetActorLocation() + FVector(0.f, 0.f, 110.f), Chest, Colour, false, -1.f, 0, bHolds ? 3.f : 1.f);
	}
}

int32 UCombatDebugSubsystem::SpawnDuel(AHawkeyeCharacter& Kate, UClass* ThugClass, FName Weapon, int32 Count)
{
	UWorld* World = GetWorld();
	if (!World || Count <= 0)
	{
		return 0;
	}
	UClass* Class = ThugClass ? ThugClass : AThugCharacter::StaticClass();
	EThugWeapon ThugWeapon = EThugWeapon::Fists;
	if (Weapon == FName(TEXT("bat")))
	{
		ThugWeapon = EThugWeapon::Bat;
	}
	else if (Weapon == FName(TEXT("pistol")))
	{
		ThugWeapon = EThugWeapon::Pistol;
	}
	else if (Weapon == FName(TEXT("heavy")))
	{
		ThugWeapon = EThugWeapon::Shield;
	}
	const FVector Forward = Kate.GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float HalfHeight = Class->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float KateFeet = Kate.GetActorLocation().Z - Kate.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// A row 4 m ahead of her, 1.5 m apart, centred on where she looks.
		const float Side = (Index - 0.5f * (Count - 1)) * 150.f;
		FVector At = Kate.GetActorLocation() + Forward * 400.f + Right * Side;
		At.Z = KateFeet + HalfHeight + 2.f;
		const FTransform Where((-Forward).Rotation(), At);
		AThugCharacter* Thug = World->SpawnActorDeferred<AThugCharacter>(Class, Where, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Thug)
		{
			continue;
		}
		Thug->Weapon = ThugWeapon;
		Thug->bSkipSave = true;
		Thug->FinishSpawning(Where);
		// A bare class comes with the engine's AAIController; every thug needs his own brain.
		AThugAIController* Brain = Cast<AThugAIController>(Thug->GetController());
		if (!Brain)
		{
			if (AController* Other = Thug->GetController())
			{
				Other->UnPossess();
				Other->Destroy();
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Brain = World->SpawnActor<AThugAIController>(AThugAIController::StaticClass(), Where, Params);
			if (Brain)
			{
				Brain->Possess(Thug);
			}
		}
		if (Brain)
		{
			Brain->SetTarget(&Kate);
		}
		Thug->SetAlertState(EThugAlertState::Alerted);
		++Spawned;
	}
	return Spawned;
}

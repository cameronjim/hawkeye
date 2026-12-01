#include "Combat/CombatDebug.h"
#include "Combat/CombatDebugSubsystem.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeleeComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Player/HawkeyeCharacter.h"
#include "Tests/HawkeyeTestUtils.h"
#include "World/ThugCharacter.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The combat overlay (hawkeye.DebugCombat): the input history, the timeline's text, the reasons the character gives for
 * a refused press, and the lines the subsystem builds. Nothing here draws.
 */
namespace HawkeyeCombatDebugTest
{
	static constexpr EAutomationTestFlags Flags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static AHawkeyeAimTestCharacter* SpawnKate(const FHawkeyeTestWorld& TestWorld)
	{
		return Cast<AHawkeyeAimTestCharacter>(
			TestWorld.SpawnActor(AHawkeyeAimTestCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatDebugHistory, "Hawkeye.CombatDebug.HistoryKeepsTheLastEight",
	HawkeyeCombatDebugTest::Flags)

bool FHawkeyeCombatDebugHistory::RunTest(const FString& Parameters)
{
	FCombatInputHistory History;
	TestNull(TEXT("Empty: no last press"), History.GetLast());
	for (int32 Index = 0; Index < 11; ++Index)
	{
		History.Note(Index, HawkeyeCombatPress::Light, ECombatPressOutcome::Started, FName(*FString::FromInt(Index)));
	}
	TestEqual(TEXT("Eight are kept"), History.GetPresses().Num(), FCombatInputHistory::Capacity);
	TestEqual(TEXT("All eleven are counted"), History.GetTotal(), 11);
	TestEqual(TEXT("The oldest kept is the fourth"), History.GetPresses()[0].Reason, FName(TEXT("3")));
	TestEqual(TEXT("The newest is last"), History.GetLast()->Reason, FName(TEXT("10")));

	FCombatDebugPress Press;
	Press.Seconds = 1.0;
	Press.Action = HawkeyeCombatPress::Dodge;
	Press.Outcome = ECombatPressOutcome::Refused;
	Press.Reason = FName(TEXT("dodge cooldown"));
	const FString Line = HawkeyeCombatDebug::FormatPress(Press, 1.5);
	TestTrue(TEXT("The line says how long ago"), Line.Contains(TEXT("0.50s ago")));
	TestTrue(TEXT("And why it was refused"), Line.Contains(TEXT("refused: dodge cooldown")));

	History.Reset();
	TestEqual(TEXT("Reset empties it"), History.GetPresses().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatDebugTimeline, "Hawkeye.CombatDebug.TimelineMarksWindowsAndPlayhead",
	HawkeyeCombatDebugTest::Flags)

bool FHawkeyeCombatDebugTimeline::RunTest(const FString& Parameters)
{
	// A 1 s montage over 20 cells (0.05 s each): the hit window 0.25 to 0.45 s is cells 5 to 8, the combo 0.45 to 0.80 s cells 9 to 15.
	TArray<FCombatDebugWindow> Windows;
	Windows.Add({ 0.45f, 0.80f, TEXT('C') });
	Windows.Add({ 0.25f, 0.45f, TEXT('H') });
	const FString Bar = HawkeyeCombatDebug::FormatTimeline(0.1f, 1.f, Windows, 20);
	TestEqual(TEXT("Twenty cells"), Bar.Len(), 20);
	TestTrue(TEXT("The playhead at 0.1 s is cell 2"), Bar[2] == TEXT('|'));
	TestTrue(TEXT("Plain time before the hit window"), Bar[4] == TEXT('-'));
	TestTrue(TEXT("The hit window opens in cell 5"), Bar[5] == TEXT('H'));
	TestTrue(TEXT("And closes in cell 8"), Bar[8] == TEXT('H'));
	TestTrue(TEXT("The combo window follows"), Bar[9] == TEXT('C'));
	TestTrue(TEXT("To cell 15"), Bar[15] == TEXT('C'));
	TestTrue(TEXT("Plain time after"), Bar[16] == TEXT('-'));
	TestTrue(TEXT("The playhead shows over a window"), HawkeyeCombatDebug::FormatTimeline(0.3f, 1.f, Windows, 20)[6] == TEXT('|'));
	TestTrue(TEXT("Past the end it stays in the last cell"), HawkeyeCombatDebug::FormatTimeline(5.f, 1.f, Windows, 20)[19] == TEXT('|'));
	TestTrue(TEXT("No length, no bar"), HawkeyeCombatDebug::FormatTimeline(0.f, 0.f, Windows, 20).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatDebugRefusals, "Hawkeye.CombatDebug.RefusedPressesSayWhy",
	HawkeyeCombatDebugTest::Flags)

bool FHawkeyeCombatDebugRefusals::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AHawkeyeAimTestCharacter* Kate = HawkeyeCombatDebugTest::SpawnKate(TestWorld);
	if (!Kate || !Kate->GetMeleeComponent())
	{
		AddError(TEXT("Failed to spawn Kate."));
		return false;
	}
	const FCombatInputHistory& History = Kate->GetCombatInputHistory();
	TestEqual(TEXT("Nothing pressed yet"), History.GetTotal(), 0);
	TestTrue(TEXT("Nothing would refuse a light"), Kate->FindCombatRefusal(HawkeyeCombatPress::Light).IsNone());

	// A light starts and is noted; a second in its wind-up is refused for that reason, as it was dropped before.
	TestTrue(TEXT("The first light starts"), Kate->StartLightAttack());
	TestEqual(TEXT("It is noted as started"), History.GetLast()->Outcome, ECombatPressOutcome::Started);
	TestEqual(TEXT("As a light"), History.GetLast()->Action, HawkeyeCombatPress::Light);
	TestTrue(TEXT("She is winding up"), Kate->GetMeleeComponent()->IsWindingUp());
	TestFalse(TEXT("A light in her own wind-up does nothing"), Kate->StartLightAttack());
	TestEqual(TEXT("And is noted as refused"), History.GetLast()->Outcome, ECombatPressOutcome::Refused);
	TestEqual(TEXT("For her own wind-up"), History.GetLast()->Reason, FName(TEXT("own windup")));
	Kate->GetMeleeComponent()->CancelAttack();

	// The dodge: no direction, then a real one, then the cooldown.
	TestFalse(TEXT("No direction, no dodge"), Kate->TryDodge(FVector::ZeroVector));
	TestEqual(TEXT("Refused for no direction"), History.GetLast()->Reason, FName(TEXT("no direction")));
	TestTrue(TEXT("A dodge sideways starts"), Kate->TryDodge(FVector(0.f, 1.f, 0.f)));
	TestEqual(TEXT("Noted as a dodge"), History.GetLast()->Action, HawkeyeCombatPress::Dodge);
	TestEqual(TEXT("That started"), History.GetLast()->Outcome, ECombatPressOutcome::Started);
	TestFalse(TEXT("A strike in the dodge is refused"), Kate->StartLightAttack());
	TestEqual(TEXT("For the dodge"), History.GetLast()->Reason, FName(TEXT("dodging")));
	TestFalse(TEXT("A second dodge is refused"), Kate->TryDodge(FVector(1.f, 0.f, 0.f)));
	TestEqual(TEXT("For the one running"), History.GetLast()->Reason, FName(TEXT("already dodging")));
	Kate->TestTickDodge(0.5f);
	TestFalse(TEXT("The dash is over"), Kate->IsDodging());
	TestFalse(TEXT("Another inside the cooldown is refused"), Kate->TryDodge(FVector(1.f, 0.f, 0.f)));
	TestEqual(TEXT("For the cooldown"), History.GetLast()->Reason, FName(TEXT("dodge cooldown")));

	// A scripted lock stops everything, and says so.
	Kate->SetScriptedLock(true);
	TestFalse(TEXT("No strike under a scripted lock"), Kate->StartLightAttack());
	TestEqual(TEXT("The reason is the lock"), History.GetLast()->Reason, FName(TEXT("scripted lock")));
	TestFalse(TEXT("No finisher either"), Kate->TryFinisher());
	TestEqual(TEXT("For the same reason"), History.GetLast()->Reason, FName(TEXT("scripted lock")));
	TestEqual(TEXT("A finisher press"), History.GetLast()->Action, HawkeyeCombatPress::Finisher);
	Kate->SetScriptedLock(false);
	TestFalse(TEXT("With nobody open the finisher is refused"), Kate->TryFinisher());
	TestEqual(TEXT("For having no target"), History.GetLast()->Reason, FName(TEXT("no open target")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatDebugLines, "Hawkeye.CombatDebug.OverlayLines", HawkeyeCombatDebugTest::Flags)

bool FHawkeyeCombatDebugLines::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AHawkeyeAimTestCharacter* Kate = HawkeyeCombatDebugTest::SpawnKate(TestWorld);
	UWorld* World = Kate ? Kate->GetWorld() : nullptr;
	// The subsystem is made for game worlds only; a test world gets one by hand.
	UCombatDebugSubsystem* Debug = World ? NewObject<UCombatDebugSubsystem>(World) : nullptr;
	if (!Kate || !Debug)
	{
		AddError(TEXT("Failed to spawn Kate or make the debug subsystem."));
		return false;
	}

	TArray<FString> Lines = Debug->BuildPlayerLines(*Kate);
	TestTrue(TEXT("Four lines with nothing pressed"), Lines.Num() == 4);
	TestTrue(TEXT("The first says she is idle"), Lines[0].StartsWith(TEXT("KATE  melee idle")));
	TestTrue(TEXT("Nobody in reach"), Lines[2].Contains(TEXT("none in reach")));

	TestTrue(TEXT("A light starts"), Kate->StartLightAttack());
	Lines = Debug->BuildPlayerLines(*Kate);
	TestTrue(TEXT("The first line shows the wind-up"), Lines[0].Contains(TEXT("WINDUP")));
	TestEqual(TEXT("And the press is listed"), Lines.Num(), 5);
	TestTrue(TEXT("As started"), Lines[4].Contains(TEXT("started")));

	// Two thugs spawned in front of her are listed nearest first, with their weapon.
	TestEqual(TEXT("The duel spawns two"), Debug->SpawnDuel(*Kate, nullptr, FName(TEXT("bat")), 2), 2);
	const TArray<FString> Thugs = Debug->BuildThugLines(*Kate);
	TestTrue(TEXT("A token line and two thugs"), Thugs.Num() == 3);
	TestTrue(TEXT("The header is the budgets"), Thugs[0].StartsWith(TEXT("TOKENS")));
	TestTrue(TEXT("Each thug names his weapon"), Thugs[1].Contains(TEXT("[bat]")) && Thugs[2].Contains(TEXT("[bat]")));
	TestTrue(TEXT("And that he is alerted"), Thugs[1].Contains(TEXT("Alerted")));
	TestTrue(TEXT("Not having asked, he holds nothing"), Thugs[1].Contains(TEXT("token: no ask")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHawkeyeCombatDebugDazedThug, "Hawkeye.CombatDebug.DazedThug", HawkeyeCombatDebugTest::Flags)

bool FHawkeyeCombatDebugDazedThug::RunTest(const FString& Parameters)
{
	FHawkeyeTestWorld TestWorld;
	AHawkeyeAimTestCharacter* Kate = HawkeyeCombatDebugTest::SpawnKate(TestWorld);
	UWorld* World = Kate ? Kate->GetWorld() : nullptr;
	UCombatDebugSubsystem* Debug = World ? NewObject<UCombatDebugSubsystem>(World) : nullptr;
	APlayerController* PC = Cast<APlayerController>(
		TestWorld.SpawnActor(APlayerController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator));
	if (!Kate || !Debug || !PC)
	{
		AddError(TEXT("Failed to spawn Kate, a player controller or the debug subsystem."));
		return false;
	}
	if (!PC->PlayerState)
	{
		PC->InitPlayerState();
	}
	PC->Possess(Kate);
	TestEqual(TEXT("The duel spawns one"), Debug->SpawnDuel(*Kate, nullptr, FName(TEXT("fists")), 1), 1);
	AThugCharacter* Thug = nullptr;
	for (TActorIterator<AThugCharacter> It(World); It && !Thug; ++It)
	{
		Thug = *It;
	}
	if (!TestNotNull(TEXT("The thug"), Thug))
	{
		return false;
	}
	TestFalse(TEXT("Nothing about a daze before a hit"),
		Debug->BuildThugLines(*Kate).Last().Contains(TEXT("DAZED")) || Debug->BuildThugLines(*Kate).Last().Contains(TEXT("daze lockout")));

	Thug->GetHealthComponent()->ApplyMeleeDamage(15.f, Kate, true);
	TestTrue(TEXT("A flinch first"), Debug->BuildThugLines(*Kate).Last().Contains(TEXT("STAGGERED")));
	Thug->UpdateStaggerForTest(0.4f);
	TestTrue(TEXT("Dazed"), Thug->IsDazed());
	const FString Dazed = Debug->BuildThugLines(*Kate).Last();
	TestTrue(TEXT("The line says DAZED with the seconds left"), Dazed.Contains(TEXT("DAZED 1.00s")));
	Thug->UpdateStaggerForTest(1.f);
	const FString Breath = Debug->BuildThugLines(*Kate).Last();
	TestTrue(TEXT("In the breath, it says so"), Breath.Contains(TEXT("daze lockout 0.40s")));
	TestFalse(TEXT("And no longer DAZED"), Breath.Contains(TEXT("DAZED")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

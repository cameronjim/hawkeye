#include "Combat/CombatDebug.h"

#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarHawkeyeDebugCombat(TEXT("hawkeye.DebugCombat"), 0,
	TEXT("The combat overlay. 1: what Kate is doing, her last presses and why any was refused, her montage's windows, ")
	TEXT("her target. 2: also every thug near her: state, alert, token, wind-up."),
	ECVF_Default);

namespace HawkeyeCombatPress
{
	const FName Light(TEXT("light"));
	const FName Heavy(TEXT("heavy"));
	const FName Parry(TEXT("parry"));
	const FName Dodge(TEXT("dodge"));
	const FName Finisher(TEXT("finisher"));
	const FName Draw(TEXT("draw"));
}

void FCombatInputHistory::Note(double Seconds, FName Action, ECombatPressOutcome Outcome, FName Reason)
{
	if (Presses.Num() >= Capacity)
	{
		Presses.RemoveAt(0, Presses.Num() - Capacity + 1, EAllowShrinking::No);
	}
	FCombatDebugPress& Press = Presses.AddDefaulted_GetRef();
	Press.Seconds = Seconds;
	Press.Action = Action;
	Press.Outcome = Outcome;
	Press.Reason = Reason;
	++Total;
}

void FCombatInputHistory::Reset()
{
	Presses.Reset();
	Total = 0;
}

namespace HawkeyeCombatDebug
{
	int32 GetLevel()
	{
		return FMath::Clamp(CVarHawkeyeDebugCombat.GetValueOnAnyThread(), 0, 2);
	}

	const TCHAR* ToText(ECombatPressOutcome Outcome)
	{
		switch (Outcome)
		{
		case ECombatPressOutcome::Started:
			return TEXT("started");
		case ECombatPressOutcome::Buffered:
			return TEXT("buffered");
		default:
			return TEXT("refused");
		}
	}

	FString FormatPress(const FCombatDebugPress& Press, double NowSeconds)
	{
		FString Line = FString::Printf(TEXT("%5.2fs ago  %-8s %s"), FMath::Max(NowSeconds - Press.Seconds, 0.0),
			*Press.Action.ToString(), ToText(Press.Outcome));
		if (!Press.Reason.IsNone())
		{
			Line += FString::Printf(TEXT(": %s"), *Press.Reason.ToString());
		}
		return Line;
	}

	FString FormatTimeline(float PositionSeconds, float LengthSeconds, TConstArrayView<FCombatDebugWindow> Windows, int32 Width)
	{
		if (LengthSeconds <= 0.f || Width <= 0)
		{
			return FString();
		}
		TArray<TCHAR> Cells;
		Cells.Init(TEXT('-'), Width);
		// A cell is the stretch of the montage it covers; a window marks every cell it overlaps.
		const float CellSeconds = LengthSeconds / Width;
		for (const FCombatDebugWindow& Window : Windows)
		{
			if (Window.EndSeconds <= Window.StartSeconds)
			{
				continue;
			}
			const int32 First = FMath::Clamp(FMath::FloorToInt(Window.StartSeconds / CellSeconds), 0, Width - 1);
			const int32 Last = FMath::Clamp(FMath::CeilToInt(Window.EndSeconds / CellSeconds) - 1, First, Width - 1);
			for (int32 Index = First; Index <= Last; ++Index)
			{
				Cells[Index] = Window.Glyph;
			}
		}
		const int32 Playhead = FMath::Clamp(FMath::FloorToInt(FMath::Max(PositionSeconds, 0.f) / CellSeconds), 0, Width - 1);
		Cells[Playhead] = TEXT('|');
		return FString::ConstructFromPtrSize(Cells.GetData(), Cells.Num());
	}
}

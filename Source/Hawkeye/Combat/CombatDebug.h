#pragma once

#include "CoreMinimal.h"

/** The actions the overlay's input history names. */
namespace HawkeyeCombatPress
{
	HAWKEYE_API extern const FName Light;
	HAWKEYE_API extern const FName Heavy;
	HAWKEYE_API extern const FName Parry;
	HAWKEYE_API extern const FName Dodge;
	HAWKEYE_API extern const FName Finisher;
	HAWKEYE_API extern const FName Draw;
}

/** What came of a press. */
enum class ECombatPressOutcome : uint8
{
	/** The action began on this press. */
	Started,
	/** Kept, to go when it becomes legal. */
	Buffered,
	/** Dropped: Reason says which rule. */
	Refused
};

/** One press and what came of it: a line of the combat overlay's input history (hawkeye.DebugCombat). */
struct HAWKEYE_API FCombatDebugPress
{
	/** World seconds at the press. */
	double Seconds = 0.0;

	/** light, heavy, parry, dodge, finisher, draw. */
	FName Action;

	ECombatPressOutcome Outcome = ECombatPressOutcome::Started;

	/** Why it was refused (or what it started as); none when there is nothing to add. */
	FName Reason;
};

/** The last few presses, oldest first. Holds no world: the character notes into it and the overlay reads it. */
struct HAWKEYE_API FCombatInputHistory
{
	/** How many presses are kept. */
	static constexpr int32 Capacity = 8;

	void Note(double Seconds, FName Action, ECombatPressOutcome Outcome, FName Reason = NAME_None);

	const TArray<FCombatDebugPress>& GetPresses() const { return Presses; }

	/** The newest press, or null when there is none. */
	const FCombatDebugPress* GetLast() const { return Presses.Num() > 0 ? &Presses.Last() : nullptr; }

	/** Every press ever noted, not only the ones kept. */
	int32 GetTotal() const { return Total; }

	void Reset();

private:
	TArray<FCombatDebugPress> Presses;
	int32 Total = 0;
};

/** Kate's own timers and flags, as the overlay's first line shows them. Filled by AHawkeyeCharacter::GetCombatDebugState. */
struct HAWKEYE_API FHawkeyeCombatDebugState
{
	float DodgeRemaining = 0.f;
	float DodgeInvulnerableRemaining = 0.f;
	float DodgeCooldownRemaining = 0.f;
	float StaggerRemaining = 0.f;
	float ParryBufferRemaining = 0.f;
	bool bLightBuffered = false;
	bool bChainOpen = false;
	bool bDowned = false;
	bool bScriptedLock = false;

	/** The chain step the next light would be (0, 1, 2). */
	int32 NextChainStep = 0;
	int32 ComboCount = 0;
};

/** A stretch of a montage the overlay's timeline marks: the hit window, the combo window. */
struct HAWKEYE_API FCombatDebugWindow
{
	float StartSeconds = 0.f;
	float EndSeconds = 0.f;

	/** The character its cells are drawn with. */
	TCHAR Glyph = TEXT('#');
};

/**
 * The combat overlay's text, with no world and no canvas (the subsystem draws what these return; the tests read them).
 * hawkeye.DebugCombat: 0 off, 1 Kate, 2 Kate and the thugs round her.
 */
namespace HawkeyeCombatDebug
{
	/** The cvar's value, clamped to 0..2. */
	HAWKEYE_API int32 GetLevel();

	HAWKEYE_API const TCHAR* ToText(ECombatPressOutcome Outcome);

	/** "0.42s ago  light    refused: own windup". */
	HAWKEYE_API FString FormatPress(const FCombatDebugPress& Press, double NowSeconds);

	/**
	 * A montage as Width cells: '-' for plain time, a window's glyph inside it (a later window wins where two meet), '|'
	 * at the playhead. Zero length gives an empty string.
	 */
	HAWKEYE_API FString FormatTimeline(float PositionSeconds, float LengthSeconds, TConstArrayView<FCombatDebugWindow> Windows,
		int32 Width = 40);
}

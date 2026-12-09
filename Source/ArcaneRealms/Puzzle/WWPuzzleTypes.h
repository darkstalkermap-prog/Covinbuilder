// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "WWPuzzleTypes.generated.h"

/** The kinds of mystery the world can hold. New kinds are added here and in AWWPuzzle. */
enum class EWWPuzzleKind : uint8 { RuneDoor, Elemental, Telekinesis, Riddle, LightBeam, Count };

enum class EWWElement : uint8 { Fire, Water, Earth, Air, Lightning, Count };

enum class EWWPuzzleDifficulty : uint8 { Beginner, Intermediate, Advanced, Legendary, Count };

/** When a puzzle shows its clue. */
enum class EWWPuzzleCondition : uint8 { Always, NightOnly, Count };

namespace WWPuzzleNames
{
	ARCANEREALMS_API const TCHAR* Kind(EWWPuzzleKind Kind);
	ARCANEREALMS_API const TCHAR* Element(EWWElement Element);
	ARCANEREALMS_API FLinearColor ElementColor(EWWElement Element);
	ARCANEREALMS_API const TCHAR* Difficulty(EWWPuzzleDifficulty Difficulty);
}

/** A puzzle as stored in a save game: what it is, where it is, and how far the wizard has got. */
USTRUCT()
struct FWWPuzzleSave
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Difficulty = 0;
	UPROPERTY() uint8 Condition = 0;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() bool bSolved = false;
	UPROPERTY() bool bDiscovered = false;
	/** Kind-specific progress (dial values, mirror orientations, steps completed). */
	UPROPERTY() TArray<int32> State;
	/** Where the wizard left any movable parts. */
	UPROPERTY() TArray<FTransform> Movables;
};

/** One riddle a speaking stone can ask. Answers[0] is the right one; they are shuffled when shown. */
struct FWWRiddle
{
	EWWPuzzleDifficulty Difficulty;
	const TCHAR* Question;
	const TCHAR* Answers[4];
};

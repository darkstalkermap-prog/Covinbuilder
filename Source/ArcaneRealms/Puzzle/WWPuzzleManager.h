// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Puzzle/WWPuzzleTypes.h"
#include "WWPuzzleManager.generated.h"

class AWWPuzzle;
class AWWTerrain;
class AWWVegetationManager;
class UWWKnowledgeComponent;
struct FWWSiteSearch;

/**
 * Places the world's mysteries, restores them from saves, hands out what they
 * guard, and runs the riddle conversation and the hint journal. Every mystery
 * is optional: nothing else in the game waits on one being solved.
 */
UCLASS()
class ARCANEREALMS_API AWWPuzzleManager : public AActor
{
	GENERATED_BODY()

public:
	AWWPuzzleManager();

	void Initialize(AWWTerrain* InTerrain, AWWVegetationManager* InVegetation);

	/** Scatters mysteries for a new world: one gentle example of each kind near the start, harder ones further out. */
	void GenerateInitial(int32 Seed);
	void ClearAll();
	void Capture(TArray<FWWPuzzleSave>& Out) const;
	void Restore(const TArray<FWWPuzzleSave>& In);

	void NotifySolved(AWWPuzzle* Puzzle);

	// Riddles
	void OpenRiddle(AWWPuzzle* Puzzle);
	void CloseRiddle();
	AWWPuzzle* GetOpenRiddle() const;
	void AnswerRiddle(int32 Choice);

	// Hints
	bool AreHintsEnabled() const { return bHintsEnabled; }
	void SetHintsEnabled(bool bEnabled) { bHintsEnabled = bEnabled; }
	void ToggleHints();
	/** The enchanted journal offers a nudge about the nearest unsolved mystery; each request is a little plainer. */
	void GiveHint(const FVector& From, const FVector& Facing);

	/** True for objects that belong to a mystery and must not be dismissed or saved as ordinary building pieces. */
	static bool IsPuzzlePiece(const AActor* Actor);

private:
	AWWPuzzle* SpawnPuzzle(const FWWPuzzleSave& Data);
	bool FindSite(FWWSiteSearch& Search, float MinRadius, float MaxRadius, FVector& OutLocation) const;
	UWWKnowledgeComponent* GetKnowledge() const;

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<AWWVegetationManager> Vegetation;
	UPROPERTY() TArray<TObjectPtr<AWWPuzzle>> Puzzles;

	TWeakObjectPtr<AWWPuzzle> Riddle;
	TWeakObjectPtr<AWWPuzzle> HintTarget;
	int32 HintLevel = 0;
	bool bHintsEnabled = true;
};

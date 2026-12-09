// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/WWPuzzleLogic.h"
#include "Puzzle/WWPuzzleTypes.h"
#include "WWPuzzle.generated.h"

class AWWBuildPiece;
class AWWPuzzleManager;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * One mystery in the world. A puzzle is a set of parts (dials, pedestals,
 * sockets, mirrors, a speaking stone) built from its kind, seed and difficulty,
 * so the same three values always rebuild the same puzzle. The wizard acts on
 * parts by interacting with them, by casting elements at them, or by carrying
 * things to them; the puzzle decides when its condition is met and tells the
 * manager, which gives the reward.
 */
UCLASS()
class ARCANEREALMS_API AWWPuzzle : public AActor
{
	GENERATED_BODY()

public:
	AWWPuzzle();

	/** Builds the puzzle and restores its progress. */
	void Setup(AWWPuzzleManager* InManager, const FWWPuzzleSave& In);
	void Capture(FWWPuzzleSave& Out) const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	FName GetPuzzleId() const { return Data.Id; }
	EWWPuzzleKind GetKind() const { return static_cast<EWWPuzzleKind>(Data.Kind); }
	EWWPuzzleDifficulty GetDifficulty() const { return static_cast<EWWPuzzleDifficulty>(Data.Difficulty); }
	int32 GetSeed() const { return Data.Seed; }
	bool IsSolved() const { return Data.bSolved; }
	bool IsDiscovered() const { return Data.bDiscovered; }
	void MarkDiscovered() { Data.bDiscovered = true; }

	/** What the interact key would do to the part being looked at; empty if nothing. */
	FString GetPrompt(const UPrimitiveComponent* Part) const;

	/** The wizard used the interact key on a part. */
	void Interact(UPrimitiveComponent* Part);

	/** The wizard cast an element at a part. Returns true if the puzzle reacted. */
	bool ApplyElement(UPrimitiveComponent* Part, EWWElement Element);

	/** Hints from vague (0) to explicit (2). */
	FString GetHint(int32 Level) const;

	// Riddles
	const FWWRiddle* GetRiddle() const;
	/** The four answers in the order this stone offers them. */
	void GetRiddleOptions(TArray<FString>& Out) const;
	void AnswerRiddle(int32 Choice);

private:
	enum class EPart : uint8 { Scenery, Dial, Pedestal, Socket, Mirror, Speaker };

	struct FPart
	{
		EPart Type = EPart::Scenery;
		int32 Index = 0;
		UStaticMeshComponent* Body = nullptr;
		UStaticMeshComponent* Accent = nullptr;
		FVector Local = FVector::ZeroVector;
	};

	UStaticMeshComponent* AddShape(UStaticMesh* Shape, const FVector& Local, const FRotator& Rotation, const FVector& SizeCm, UMaterialInterface* Material, bool bCollide = true);
	FPart& AddPart(EPart Type, int32 Index, UStaticMeshComponent* Body, UStaticMeshComponent* Accent, const FVector& Local);
	const FPart* FindPart(const UPrimitiveComponent* Component) const;
	/** Height of the terrain under a local XY, relative to the actor. */
	float GroundAt(float LocalX, float LocalY) const;
	UMaterialInstanceDynamic* Stone();
	UMaterialInstanceDynamic* Glow(const FLinearColor& Color, float Strength);

	void BuildRuneDoor();
	void BuildElemental();
	void BuildTelekinesis(const TArray<FTransform>& SavedMovables);
	void BuildRiddle();
	void BuildLightBeam();

	/** Redraws every carved number and light for the current state. */
	void Refresh();
	void AddNumber(int32 Value, int32 Digits, const FVector& Center, const FVector& Facing, float DigitSize);
	void AddDigit(int32 Digit, const FVector& Center, const FVector& Right, const FVector& Facing, float Size);
	void RefreshBeam();
	bool ClueVisible() const;
	void Solve(bool bAnnounce);
	void Say(const FString& Text, float Duration = 5.f) const;
	void PlaySound(const TCHAR* Event, const FVector& Local) const;

	UPROPERTY() TObjectPtr<AWWPuzzleManager> Manager;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BeamShapes;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Dots;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Bars;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Door;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Receiver;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StoneMaterial;
	UPROPERTY() TArray<TWeakObjectPtr<AWWBuildPiece>> Movables;

	FWWPuzzleSave Data;
	TArray<FPart> Parts;

	// Kind-specific working state, rebuilt from the seed.
	TArray<int32> Numbers;      // rune sequence terms, or the number on each pedestal
	TArray<int32> Wanted;       // pedestal order, or element per pedestal follows in Elements
	TArray<int32> Elements;
	int32 Answer = 0;
	int32 RiddleIndex = 0;
	int32 RiddleOrder[4] = { 0, 1, 2, 3 };
	double RiddleLockedUntil = 0.0;
	WWPuzzle::FLightGrid Grid;
	int32 RuneRule = 0;
	int32 SocketMask = 0;
	float BeamZ = 150.f;
	FVector DoorHome = FVector::ZeroVector;
	bool bRiddleWasLocked = false;
	float DoorDrop = 0.f;
	float CheckTimer = 0.f;
	bool bClueWasVisible = true;
};

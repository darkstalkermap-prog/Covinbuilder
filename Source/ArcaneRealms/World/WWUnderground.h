// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWUnderground.generated.h"

class AWWTerrain;
class AWWVegetationManager;
class UProceduralMeshComponent;
class UPointLightComponent;

/** One underground room. Also the save-game representation. */
USTRUCT()
struct FWWChamber
{
	GENERATED_BODY()

	/** The entrance: the back edge of the top step, in the middle. */
	UPROPERTY() FVector2D At = FVector2D::ZeroVector;
	/** The way the stair runs down, degrees (0 = world +X); always a quarter turn. */
	UPROPERTY() float Yaw = 0.f;
	/** Height of the entrance (the levelled ground round it) and of the chamber's floor. */
	UPROPERTY() float Top = 0.f;
	UPROPERTY() float Floor = 0.f;
	/** 0 small (6 m across), 1 middling (9 m), 2 large (12 m, with four pillars). */
	UPROPERTY() int32 Size = 1;
};

/** Why a room cannot be delved where it was asked for. */
enum class EWWDelveResult : uint8
{
	Ok,
	Flooded,
	TooDeep,
	Overlap,
	OffTheLand
};

/** A delved room as built: the opening's paving, the stair and its stairwell, the chamber, the torches. */
UCLASS()
class ARCANEREALMS_API AWWChamberActor : public AActor
{
	GENERATED_BODY()

public:
	AWWChamberActor();

	/** Builds the room. Cell, Half and Cells describe the ground's grid (for the paving round the opening). */
	void Build(const FWWChamber& InRoom, float Cell, float Half, int32 Cells);

	const FWWChamber& GetRoom() const { return Room; }
	const TArray<TObjectPtr<UPointLightComponent>>& GetTorches() const { return Torches; }

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Torches;
	TArray<float> TorchBase;
	TArray<float> TorchPhase;
	FWWChamber Room;
};

/**
 * Underground rooms (docs/ROADMAP.md, phase 4). A room is delved with Shape the Land's Delve mode: a straight
 * stair runs down from an opening in the ground to a rock-walled chamber lit by torches. The ground round the
 * opening is levelled and paved, its grid cells cut out of the land (no grass, no collision; see
 * AWWTerrain::SetHoles), and the chamber lies deep enough to keep a roof of earth over it everywhere. The
 * rules (depth, steps, the opening's cells, overlaps) are Core/WWDelve.h, unit tested. Rooms are kept in the
 * save as a list; their holes are cut again on load.
 */
UCLASS()
class ARCANEREALMS_API AWWUnderground : public AActor
{
	GENERATED_BODY()

public:
	AWWUnderground();

	void Initialize(AWWTerrain* InTerrain, AWWVegetationManager* InVegetation);

	/**
	 * Works out a room whose entrance is at At (put on the ground's grid), its stair running down along the
	 * quarter turn nearest FacingYaw (degrees). Changes nothing.
	 */
	EWWDelveResult Plan(const FVector& At, float FacingYaw, int32 Size, FWWChamber& Out) const;

	/** Plans and digs the room. OutMessage says what was made, or why not. Returns its index, or INDEX_NONE. */
	int32 Delve(const FVector& At, float FacingYaw, int32 Size, FString& OutMessage);

	/** The room whose space holds P, or else the one whose opening is nearest P within Reach; or INDEX_NONE. */
	int32 FindNear(const FVector& P, float Reach) const;
	/** Fills in a room: its stair, chamber and opening go, the ground closes over it. */
	bool FillIn(int32 Index, FString& OutMessage);

	void SetChambers(const TArray<FWWChamber>& In);
	const TArray<FWWChamber>& GetChambers() const { return Chambers; }
	void ClearAll();

	/** A room whose ground footprint a land brush of Radius at Centre would reach, or INDEX_NONE. */
	int32 FindUnderBrush(const FVector& Centre, float Radius) const;
	/** The room whose dug-out space holds P (with Margin cm to spare), or INDEX_NONE. */
	int32 FindAt(const FVector& P, float Margin = 0.f) const;
	AWWChamberActor* GetBuilt(int32 Index) const;

	/** Corners of a room's outline on the ground (stairwell then chamber, four each), for the aim marks. */
	static void Outline(const FWWChamber& Room, TArray<FVector2D>& Out);
	static FString Explain(EWWDelveResult Result);
	static AWWUnderground* Get(const UObject* WorldContext);

private:
	void RebuildHoles();
	void Spawn(int32 Index);

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<AWWVegetationManager> Vegetation;
	UPROPERTY() TArray<TObjectPtr<AWWChamberActor>> Built;
	TArray<FWWChamber> Chambers;
};

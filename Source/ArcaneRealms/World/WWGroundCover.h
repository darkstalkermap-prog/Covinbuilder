// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWGroundCover.generated.h"

class AWWTerrain;
class UInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * Dense grass around the camera. The ground is split into square tiles; the tiles near the camera
 * are filled with grass clumps where the ground's own meadow layer says grass grows (see
 * WWCore::GroundLayers), and emptied again as the camera moves on. Tiles are filled the same way
 * every time (seeded by their position), so nothing needs saving.
 *
 * Follows the world as it changes: tiles are refilled where the terrain is sculpted, ground cleared
 * by magic or a new building stays bare, and the growth spell brings the grass back.
 */
UCLASS()
class ARCANEREALMS_API AWWGroundCover : public AActor
{
	GENERATED_BODY()

public:
	AWWGroundCover();

	void Initialize(AWWTerrain* InTerrain, int32 InSeed);
	virtual void Tick(float DeltaSeconds) override;

	/** No grass inside this circle from now on (cleared ground, building plots). */
	void ClearCircle(const FVector2D& Center, float Radius);
	/** Grass may grow again inside this circle (the growth spell). */
	void RenewCircle(const FVector2D& Center, float Radius);
	/** Refill every tile touching this circle (terrain sculpted). */
	void Refresh(const FVector2D& Center, float Radius);
	/** Forget cleared ground and refill every tile (a world was loaded or generated). */
	void ResetAll();
	/** Cleared and renewed circles, for saving; setting them refills every tile. */
	const TArray<FVector4f>& GetCleared() const { return Cleared; }
	void SetCleared(const TArray<FVector4f>& In);

	int32 GetInstanceCount() const;
	int32 GetMeshCount() const { return Meshes.Num(); }

private:
	struct FTile
	{
		TArray<UInstancedStaticMeshComponent*> Parts;   // one per mesh
	};

	void LoadMeshes();
	void UpdateTiles(const FVector& Camera);
	void FillTile(const FIntPoint& Key, FTile& Tile);
	TArray<UInstancedStaticMeshComponent*> TakeParts();
	void ReleaseParts(TArray<UInstancedStaticMeshComponent*>& Parts);
	bool IsCleared(float X, float Y) const;
	void CollectBuildings(const FBox2D& Area, TArray<FBox2D>& Out) const;
	int32 CountBuildings() const;

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> AllParts;   // keeps the pool alive

	TArray<FVector> MeshBase;   // bottom-centre of each mesh's bounds
	TArray<float> MeshFit;      // size correction into the clump height range
	TMap<FIntPoint, FTile> Active;
	TArray<FIntPoint> Dirty;
	TArray<TArray<UInstancedStaticMeshComponent*>> FreeParts;
	TArray<FVector4f> Cleared;  // x, y, radius, 1 = cleared / 0 = renewed (later entries win)
	FIntPoint CameraTile = FIntPoint(MAX_int32, MAX_int32);
	int32 Seed = 0;
	int32 KnownBuildings = -1;
	float BuildingCheck = 0.f;
	FDelegateHandle GraphicsHandle;

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

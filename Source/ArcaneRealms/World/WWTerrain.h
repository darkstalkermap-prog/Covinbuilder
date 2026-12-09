// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/WWHeightField.h"
#include "Game/WWTypes.h"
#include "WWTerrain.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;
class UMaterialInterface;

/** Broadcast after a sculpt edit: world-space centre and radius of the change. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FWWOnTerrainEdited, const FVector2D& /*Center*/, float /*Radius*/);

/**
 * Procedurally generated, runtime-editable terrain.
 * Height data lives in an engine-independent WWCore::FHeightField; this actor
 * renders it as chunked procedural meshes (one collision body per chunk, so a
 * sculpt edit only rebuilds the chunks it touches) plus a water surface at the
 * water level. Digging below the water level therefore creates lakes and rivers.
 */
UCLASS()
class ARCANEREALMS_API AWWTerrain : public AActor
{
	GENERATED_BODY()

public:
	AWWTerrain();

	/** Generates a fresh world from a seed and rebuilds every chunk. */
	void GenerateFromSeed(int32 InSeed);

	/** Restores saved height data. Returns false if the data does not fit. */
	bool LoadHeights(int32 InSeed, int32 InResolution, float InCellSize, const TArray<float>& InHeights);
	void GetHeights(TArray<float>& OutHeights) const;

	int32 GetSeed() const { return Seed; }
	int32 GetResolution() const { return Field.GetResolution(); }
	float GetCellSize() const { return Field.GetCellSize(); }
	float GetHalfExtent() const { return Field.GetHalfExtent(); }
	float GetWaterLevel() const { return Field.GetWaterLevel(); }

	float GetHeightAt(float X, float Y) const { return Field.Sample(X, Y); }
	FVector GetNormalAt(float X, float Y) const;
	bool IsUnderWater(float X, float Y) const { return GetHeightAt(X, Y) < GetWaterLevel(); }
	bool IsInside(float X, float Y, float Margin = 0.f) const;

	/** The kind of ground at a position (matches the terrain's visible colouring). */
	EWWSurface GetSurfaceAt(float X, float Y) const;

	/**
	 * Sculpts the terrain. Raise/Lower: Strength is cm at the brush centre.
	 * Flatten/Smooth: Strength is a 0..1 blend. Rebuilds only the affected chunks.
	 */
	void ApplyBrush(EWWTerrainBrush Brush, const FVector& Center, float Radius, float Strength, float TargetHeight = 0.f);

	FWWOnTerrainEdited OnTerrainEdited;

private:
	void EnsureChunks();
	void RebuildAllChunks();
	void BuildChunk(int32 ChunkX, int32 ChunkY);
	void UpdateWater();
	FLinearColor SurfaceColor(float X, float Y, float Height, float NormalZ) const;

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Chunks;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Water;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> TerrainMaterial;

	WWCore::FHeightField Field;
	int32 Seed = 1337;
	int32 ChunksPerSide = 0;

	/** True when the scanned multi-layer material is in use; vertex colours then carry layer weights. */
	bool bLayerWeights = false;
};

// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/WWHeightField.h"
#include "Game/WWTypes.h"
#include "WWTerrain.generated.h"

class UProceduralMeshComponent;
class UTexture2D;
class UMaterialInstanceDynamic;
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

	/**
	 * Cuts these grid cells out of the ground (underground rooms' openings): there the land is neither drawn
	 * nor solid. Replaces every earlier hole; only chunks whose holes changed are rebuilt. Cell (I, J) spans
	 * x from I * CellSize - HalfExtent, y likewise.
	 */
	void SetHoles(const TArray<FIntPoint>& Cells);
	bool IsHoleAt(float X, float Y) const { return Field.IsHoleAt(X, Y); }
	int32 GetHoleCount() const { return Field.HoleCount(); }
	int32 GetCellsPerSide() const { return Field.Cells(); }

	/** Wetness 0..1 from water flow (streams, hollows and valley floors are wet). Bilinear, clamped. */
	float GetWetnessAt(float X, float Y) const;

	/** What a spot of ground offers plants: height above water, slope, wetness, sun. */
	void GetSite(float X, float Y, float& OutAboveWaterM, float& OutSlope, float& OutWetness, float& OutSun) const;

	virtual void Tick(float DeltaSeconds) override;

private:
	void RecomputeWetness();
	void BuildHorizon();
	void EnsureChunks();
	void RebuildAllChunks();
	void BuildChunk(int32 ChunkX, int32 ChunkY);
	void UpdateWater();
	/** Writes how deep the water stands over every grid point into WaterDepthTexture (shore foam). */
	void UpdateWaterDepth();
	FLinearColor SurfaceColor(float X, float Y, float Height, float NormalZ) const;
	/** Layer weights for the scanned ground material: colour RGBA, UV1, UV2, UV3 (see M_WW_TerrainPBR). */
	void LayerWeights(float X, float Y, float Height, const FVector& Normal, float Wet, FLinearColor& OutColor, FVector2D& OutUV1, FVector2D& OutUV2, FVector2D& OutUV3) const;

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Chunks;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Water;

	/** Water depth over the land, 0..1 = 0..GWaterDepthRange cm, one texel per grid point. */
	UPROPERTY()
	TObjectPtr<UTexture2D> WaterDepthTexture;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WaterMaterial;

	TArray<uint8> WaterDepthBytes;

	/** Distant mountains beyond the editable land, so the world has no visible edge. Not editable. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Horizon;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> TerrainMaterial;

	WWCore::FHeightField Field;
	int32 Seed = 1337;
	int32 ChunksPerSide = 0;

	/** True when the scanned multi-layer material is in use; vertex colours then carry layer weights. */
	bool bLayerWeights = false;

	std::vector<float> Wetness;
	/** Sculpting changes where water runs: wetness is recomputed once the land has been still a moment. */
	float WetnessDelay = -1.f;
	TSet<int32> ChunksAwaitingWetness;
};

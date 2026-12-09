// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWVegetationManager.generated.h"

class AWWTerrain;
class UInstancedStaticMeshComponent;

/** One living plant. Also the save-game representation. */
USTRUCT()
struct FWWPlant
{
	GENERATED_BODY()

	UPROPERTY() uint8 Species = 0;
	UPROPERTY() FVector2D Position = FVector2D::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float MaxScale = 1.f;
	/** 0 = seedling, 1 = fully grown. */
	UPROPERTY() float Growth = 1.f;
};

enum class EWWSpecies : uint8 { Pine, Oak, Bush, Wildflower, Count };

/** Static description of a species. Placeholder shapes until real foliage assets are added. */
struct FWWSpeciesDef
{
	const TCHAR* Name;
	bool bTrunkCollision;
	float TrunkHeight;     // cm at scale 1
	float TrunkDiameter;
	bool bConeCanopy;      // cone (conifer) or sphere (broadleaf)
	FVector CanopySize;    // cm at scale 1
	float CanopyCenterZ;
	FLinearColor TrunkColor;
	FLinearColor CanopyColor;
	float GrowSeconds;     // seedling to mature without magic
	float Spacing;         // minimum distance to neighbours (cm)
};

/**
 * Owns every tree, bush and flower in the world as instanced meshes and
 * simulates their growth. Plants follow the terrain when it is sculpted.
 */
UCLASS()
class ARCANEREALMS_API AWWVegetationManager : public AActor
{
	GENERATED_BODY()

public:
	AWWVegetationManager();

	static const FWWSpeciesDef& GetSpeciesDef(int32 Species);
	static int32 NumSpecies() { return static_cast<int32>(EWWSpecies::Count); }

	void Initialize(AWWTerrain* InTerrain);
	virtual void Tick(float DeltaSeconds) override;

	/** Scatters the starting forest and meadow for a new world. */
	void GenerateInitial(int32 Seed);

	/** Plants up to Count seedlings in a circle. Species < 0 picks what suits the spot. Returns how many took root. */
	int32 SeedPlants(const FVector& Center, float Radius, int32 Count, int32 Species, FRandomStream& Rng);

	/** Advances growth of every plant in a circle by Amount (0..1). */
	void AccelerateGrowth(const FVector& Center, float Radius, float Amount);

	/** Removes plants in a circle. Returns how many were removed. */
	int32 RemovePlants(const FVector& Center, float Radius);

	void ClearAll();
	void GetAllPlants(TArray<FWWPlant>& Out) const;
	void SetAllPlants(const TArray<FWWPlant>& In);
	int32 GetPlantCount() const;

private:
	bool IsPlantable(float X, float Y) const;
	bool HasNeighbourWithin(float X, float Y, float Distance) const;
	void MakeTransforms(const FWWPlant& Plant, FTransform& OutTrunk, FTransform& OutCanopy) const;
	void RebuildSpecies(int32 Species);
	void UpdateInstance(int32 Species, int32 Index);
	void HandleTerrainEdited(const FVector2D& Center, float Radius);

	UPROPERTY()
	TObjectPtr<AWWTerrain> Terrain;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> TrunkMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> CanopyMeshes;

	/** Plants per species; array index == instance index in that species' meshes. */
	TArray<TArray<FWWPlant>> Plants;

	float GrowthAccumulator = 0.f;
};

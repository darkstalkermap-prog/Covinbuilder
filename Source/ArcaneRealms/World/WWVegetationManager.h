// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWVegetationManager.generated.h"

class AWWGroundCover;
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
	/** World hours (the textile clock) when it was last gathered from; below 0 = never. */
	UPROPERTY() float HarvestedAt = -1000.f;

	// Runtime only (not saved): which imported mesh shows this plant, and its instance there.
	int32 Variant = 0;
	int32 VisualIndex = INDEX_NONE;
};

// New species go at the end: saves store the number.
enum class EWWSpecies : uint8 { Pine, Oak, Bush, Wildflower, Boulder, Grass, Fern, Deadwood, Litter, Count };

/**
 * Static description of a species. Each species is drawn with the meshes imported
 * under /Game/ArcaneRealms/Nature/<Name>/ when there are any; otherwise with a
 * stand-in built from basic shapes. The shapes always provide the collision.
 */
struct FWWSpeciesDef
{
	const TCHAR* Name;
	bool bTrunkCollision;
	bool bCanopyCollision;
	bool bGrows;           // false: appears fully formed (rocks)
	float MeshScale;       // size multiplier applied to imported meshes
	float TrunkHeight;     // cm at scale 1
	float TrunkDiameter;
	bool bConeCanopy;      // cone (conifer) or sphere (broadleaf)
	FVector CanopySize;    // cm at scale 1
	float CanopyCenterZ;
	FLinearColor TrunkColor;
	FLinearColor CanopyColor;
	float GrowSeconds;     // seedling to mature without magic
	float Spacing;         // minimum distance to neighbours (cm)
	float CullDistance;    // imported meshes fade out beyond this (cm); 0 = never
	bool bCastShadow;      // small ground cover skips shadow maps (contact shadows still ground it)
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
	/** Meadow grass cleared by the growth spell (circles), kept in saves. */
	void GetGroundCleared(TArray<FVector4f>& Out) const;
	void SetGroundCleared(const TArray<FVector4f>& In);
	int32 GetPlantCount() const;

	/** The nearest plant that can be gathered from (not grass or litter) within reach of a point. */
	bool FindGatherablePlant(const FVector2D& At, int32& OutSpecies, int32& OutIndex) const;
	const FWWPlant* GetPlant(int32 Species, int32 Index) const;
	void SetHarvested(int32 Species, int32 Index, float WorldHours);

	/** How many species are drawn with imported meshes rather than stand-in shapes. */
	int32 GetRealisticSpeciesCount() const;

private:
	bool IsPlantable(float X, float Y) const;
	bool HasNeighbourWithin(float X, float Y, float Distance) const;
	void MakeTransforms(const FWWPlant& Plant, FTransform& OutTrunk, FTransform& OutCanopy, FTransform& OutVisual) const;
	int32 NumVariants(int32 Species) const;
	int32 PickVariant(const FWWPlant& Plant) const;
	bool IsPlantableFor(int32 Species, float X, float Y) const;
	void AddPlantInstance(FWWPlant& Plant);
	void RebuildSpecies(int32 Species);
	void UpdateInstance(int32 Species, int32 Index);
	void HandleTerrainEdited(const FVector2D& Center, float Radius);

	UPROPERTY()
	TObjectPtr<AWWTerrain> Terrain;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> TrunkMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> CanopyMeshes;

	/** Imported meshes, flattened; VariantStart[s] .. VariantStart[s+1] belong to species s. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> VariantMeshes;

	TArray<int32> VariantStart;
	/** Per variant: bottom-centre of the mesh bounds and its height, in mesh space. */
	TArray<FVector> VariantBase;
	/** Dense grass around the camera (not saved; follows clearing and regrowth). */
	UPROPERTY() TObjectPtr<AWWGroundCover> GroundCover;
	TArray<float> VariantHeight;
	/** Size correction per imported mesh, so a pack's tiny or huge pieces land in the species' height range. */
	TArray<float> VariantFit;

	/** Plants per species; array index == instance index in that species' meshes. */
	TArray<TArray<FWWPlant>> Plants;

	float GrowthAccumulator = 0.f;
};

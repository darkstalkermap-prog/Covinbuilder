// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWGlowGrove.generated.h"

class AWWTerrain;
class AWWVegetationManager;
class AWWEnvironment;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class ULocalFogVolumeComponent;

/**
 * The glowing undergrowth of the forests (docs/STYLE_BRIEF.md): clusters of small
 * blue-green mushrooms and glow-bulb flowers at the feet of trees, ferns and fallen
 * wood. They are faint by day and light the forest floor at night, when a low mist
 * also gathers between the trees where they grow thickest. Placed from the
 * world seed and the plants, so they need no save data; they follow the ground when
 * it is sculpted.
 */
UCLASS()
class ARCANEREALMS_API AWWGlowGrove : public AActor
{
	GENERATED_BODY()

public:
	AWWGlowGrove();

	void Initialize(AWWTerrain* InTerrain, AWWVegetationManager* InVegetation, AWWEnvironment* InEnvironment, int32 InSeed);
	virtual void Tick(float DeltaSeconds) override;

	int32 GetClusterCount() const { return Clusters.Num(); }
	/** The middle of the thickest gathering of clusters (for pictures). */
	FVector2D GetDensestSpot() const;

private:
	struct FGlowItem { FVector2D At; float Yaw; float Scale; int32 Kind; float Sink; };
	struct FCluster { FVector2D At; };

	void Place();
	void Draw();
	void PlaceMist();
	void OnTerrainEdited(const FVector2D& Center, float Radius);
	UInstancedStaticMeshComponent* MakeLayer(const TCHAR* Name, const TCHAR* MeshPath, UMaterialInstanceDynamic* Material);

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<AWWVegetationManager> Vegetation;
	UPROPERTY() TObjectPtr<AWWEnvironment> Environment;

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Stems;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Caps;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Bulbs;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CapGlow;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BulbGlow;
	UPROPERTY() TArray<TObjectPtr<ULocalFogVolumeComponent>> Mist;

	TArray<FGlowItem> Items;
	TArray<FCluster> Clusters;
	int32 Seed = 0;
	float AppliedNight = -1.f;
	float RedrawDelay = -1.f;
};

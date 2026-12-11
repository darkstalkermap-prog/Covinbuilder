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
class UPointLightComponent;

/**
 * The glowing undergrowth of the forests (docs/STYLE_BRIEF.md): clusters of small
 * blue-green mushrooms and glow-bulb flowers at the feet of trees, ferns and fallen
 * wood. They are faint by day and light the forest floor at night, when a low mist
 * also gathers between the trees where they grow thickest. Glowing moss lies in
 * patches round them, a few soft blue lights stand in the thickest groves, and
 * fireflies drift there after dark. Placed from the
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
	void PlaceFireflies();
	void MoveFireflies(float Night);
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
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Moss;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Flies;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MossGlow;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FlyGlow;
	UPROPERTY() TArray<TObjectPtr<ULocalFogVolumeComponent>> Mist;
	/** Distance fade each mist bank was last given (see Tick). */
	TArray<float> MistFade;
	float MistDark = 0.f;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;

	/** Where the thickest groves are (mist, lights and fireflies gather there). */
	TArray<FVector2D> Groves;
	struct FFly { FVector Home; float Phase; float Speed; float Reach; };
	TArray<FFly> Fireflies;
	float FlyClock = 0.f;

	TArray<FGlowItem> Items;
	TArray<FCluster> Clusters;
	int32 Seed = 0;
	float AppliedNight = -1.f;
	float RedrawDelay = -1.f;
};

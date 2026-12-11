// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWKarst.generated.h"

class AWWTerrain;
class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class ULocalFogVolumeComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** One limestone pillar. Also the save-game representation. */
USTRUCT()
struct FWWKarstPillar
{
	GENERATED_BODY()

	UPROPERTY() FVector2D At = FVector2D::ZeroVector;
	UPROPERTY() float Radius = 400.f;
	UPROPERTY() float Height = 2500.f;
	/** Seeds the pillar's own fluting and bulges. */
	UPROPERTY() int32 Shape = 0;
};

/**
 * Karst pillars (docs/STYLE_BRIEF.md): a cluster of tall, fluted limestone spires
 * standing out of a lake or low wet ground, with trees and bushes on their tops. The
 * mist already gathers over such ground. Water spills from the tops of the tallest
 * and falls down their sides in white sheets into a spray; rings of ripples spread
 * from where each lands, and it is heard (see the audio director). The pillars are kept in
 * the save, so a world keeps its own.
 */
UCLASS()
class ARCANEREALMS_API AWWKarst : public AActor
{
	GENERATED_BODY()

public:
	AWWKarst();

	void Initialize(AWWTerrain* InTerrain);

	/** Chooses a cluster from the seed: the wettest low ground clear of the given places (centre, radius). */
	void Generate(int32 Seed, const TArray<FVector4>& KeepClear);

	void SetPillars(const TArray<FWWKarstPillar>& In);
	const TArray<FWWKarstPillar>& GetPillars() const { return Pillars; }

	/** The middle of the cluster (zero when there is none). */
	FVector2D GetCentre() const;

	/** Where each waterfall strikes the water or ground. */
	const TArray<FVector>& GetFallSpots() const { return FallSpots; }

	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();
	/** A waterfall from the top of pillar P (its foot and height as built), facing angle Facing (radians). */
	void AddFall(const FWWKarstPillar& P, float Foot, float Height, float Facing);

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Rock;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Greenery;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Falls;
	UPROPERTY() TArray<TObjectPtr<ULocalFogVolumeComponent>> Spray;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> FallMaterials;
	int32 FallSections = 0;
	TArray<FVector> FallSpots;

	/** Ripple rings: RipplesPerFall per fall, each a ring mesh that grows and fades in turn. */
	static constexpr int32 RipplesPerFall = 3;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Ripples;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> RippleMaterials;
	float RippleClock = 0.f;

	TArray<FWWKarstPillar> Pillars;
};

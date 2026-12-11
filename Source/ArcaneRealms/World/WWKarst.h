// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWKarst.generated.h"

class AWWTerrain;
class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;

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
 * mist already gathers over such ground. The pillars are kept in the save, so a world
 * keeps its own.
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

private:
	void Build();

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Rock;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Greenery;

	TArray<FWWKarstPillar> Pillars;
};

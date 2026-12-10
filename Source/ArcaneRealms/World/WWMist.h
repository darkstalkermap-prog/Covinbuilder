// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWMist.generated.h"

class AWWEnvironment;
class AWWTerrain;
class ULocalFogVolumeComponent;

/**
 * Valley mist: low, soft banks of fog over water and wet valley floor, thick around dawn, thin by
 * day, light at night (AWWEnvironment::GetMist). Each bank is a local fog volume, so it is lit by the
 * sun and moon through volumetric fog. The banks are placed again where the terrain is reshaped:
 * a new lake gathers mist of its own.
 */
UCLASS()
class ARCANEREALMS_API AWWMist : public AActor
{
	GENERATED_BODY()

public:
	AWWMist();

	void Initialize(AWWTerrain* InTerrain, AWWEnvironment* InEnvironment);
	virtual void Tick(float DeltaSeconds) override;

	int32 GetBankCount() const { return Banks.Num(); }

private:
	void Place();
	void OnTerrainEdited(const FVector2D& Center, float Radius);

	UPROPERTY() TObjectPtr<AWWTerrain> Terrain;
	UPROPERTY() TObjectPtr<AWWEnvironment> Environment;
	UPROPERTY() TArray<TObjectPtr<ULocalFogVolumeComponent>> Banks;

	float Applied = -1.f;
	float PlaceDelay = -1.f;
};

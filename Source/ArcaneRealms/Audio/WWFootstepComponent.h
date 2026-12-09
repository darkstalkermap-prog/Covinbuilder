// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Game/WWTypes.h"
#include "WWFootstepComponent.generated.h"

/**
 * Footsteps, jumps and landings for a character. The sound depends on what is
 * actually underfoot: terrain type (grass, mud, gravel, rock, snow, shallow
 * water) or the material of a built floor (wood, stone).
 * Steps are paced by distance travelled until animation notifies exist.
 */
UCLASS()
class ARCANEREALMS_API UWWFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWWFootstepComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The surface under the owner right now. */
	EWWSurface GetCurrentSurface() const { return Surface; }

private:
	EWWSurface DetectSurface(FVector& OutGroundPoint) const;

	EWWSurface Surface = EWWSurface::Grass;
	float DistanceSinceStep = 0.f;
	float LastFallSpeed = 0.f;
	bool bWasOnGround = true;
};

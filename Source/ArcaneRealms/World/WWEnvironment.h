// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UVolumetricCloudComponent;

/**
 * Sky, sun, moon, fog and clouds with a running day/night cycle.
 * Everything is dynamic (Lumen + real-time sky capture), nothing is baked.
 */
UCLASS()
class ARCANEREALMS_API AWWEnvironment : public AActor
{
	GENERATED_BODY()

public:
	AWWEnvironment();

	virtual void Tick(float DeltaSeconds) override;

	/** Hours, 0..24. */
	float GetTimeOfDay() const { return TimeOfDay; }
	void SetTimeOfDay(float Hours);
	void AdvanceTime(float Hours) { SetTimeOfDay(TimeOfDay + Hours); }
	FString GetClockText() const;

	/** Real seconds for one full day at TimeScale 1. */
	UPROPERTY(EditAnywhere, Category = "Time")
	float DayLengthSeconds = 1440.f;

	/** Multiplier on the passage of time (0 pauses the sun). */
	UPROPERTY(EditAnywhere, Category = "Time")
	float TimeScale = 1.f;

private:
	void ApplySun();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;

	float TimeOfDay = 9.5f;
};

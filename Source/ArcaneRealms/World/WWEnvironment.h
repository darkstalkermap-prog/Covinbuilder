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
class UPostProcessComponent;
class UMaterialParameterCollection;
class UStaticMeshComponent;

/**
 * Sky, sun, moon, fog, clouds, exposure and colour grading with a running day/night cycle.
 * Everything is dynamic (Lumen GI and reflections, virtual shadow maps, real-time sky capture),
 * nothing is baked, so sculpted land and player-built houses are lit correctly at once.
 *
 * Time of day drives, smoothly: the sun's and moon's paths and strength, which of them casts
 * shadows, the exposure range the eye adapts within, the haze, the low valley mist of the early
 * morning and evening, and a slight warm or cool grade.
 */
UCLASS()
class ARCANEREALMS_API AWWEnvironment : public AActor
{
	GENERATED_BODY()

public:
	AWWEnvironment();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** How thick valley mist lies, 0..1 (thickest around dawn). */
	float GetMist() const { return MistLevel; }

	/** Hours, 0..24. */
	float GetTimeOfDay() const { return TimeOfDay; }
	void SetTimeOfDay(float Hours);
	void AdvanceTime(float Hours) { SetTimeOfDay(TimeOfDay + Hours); }
	FString GetClockText() const;

	/** 0 at night .. 1 in full day (sun above the horizon). */
	float GetDaylight() const { return Daylight; }
	/** A lighting value, or its debug override set with the console command ww.Tune. */
	static float Tuned(const TCHAR* Name, float Default);

	/** Fixes the exposure (EV100) for calibration pictures; NaN returns to eye adaptation. */
	void SetExposureOverride(float EV100);

	/** Real seconds for one full day at TimeScale 1. */
	UPROPERTY(EditAnywhere, Category = "Time")
	float DayLengthSeconds = 1440.f;

	/** Multiplier on the passage of time (0 pauses the sun). */
	UPROPERTY(EditAnywhere, Category = "Time")
	float TimeScale = 1.f;

private:
	/** Wind for plants and water: gusts that rise and fade, a direction that wanders slowly. */
	void UpdateWind(float DeltaSeconds);
	void ApplySun();
	void ApplyAtmosphere(float SunHeight);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> Grade;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> WorldParameters;
	/** Dome drawn with M_WW_Sky (atmosphere, sun and moon discs, stars). None if the material is missing. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SkyDome;
	float StarLevel = 0.f;
	float MistLevel = 0.f;
	float WindClock = 0.f;

	float TimeOfDay = 9.5f;
	float Daylight = 1.f;
	float ExposureOverride = NAN;
};

// Arcane Realms: The Worldweaver
#include "World/WWEnvironment.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"

AWWEnvironment::AWWEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->Intensity = 10.f;
	Sun->LightColor = FColor(255, 244, 228);
	Sun->bAtmosphereSunLight = true;
	Sun->AtmosphereSunLightIndex = 0;

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->Intensity = 0.f;
	Moon->LightColor = FColor(150, 175, 255);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	Moon->CastShadows = false;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->FogDensity = 0.012f;
	Fog->FogHeightFalloff = 0.12f;
	Fog->bEnableVolumetricFog = true;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);
}

void AWWEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (DayLengthSeconds > 0.f && TimeScale != 0.f)
	{
		SetTimeOfDay(TimeOfDay + DeltaSeconds * TimeScale * 24.f / DayLengthSeconds);
	}
}

void AWWEnvironment::SetTimeOfDay(float Hours)
{
	TimeOfDay = FMath::Fmod(Hours, 24.f);
	if (TimeOfDay < 0.f)
	{
		TimeOfDay += 24.f;
	}
	ApplySun();
}

FString AWWEnvironment::GetClockText() const
{
	const int32 TotalMinutes = FMath::FloorToInt(TimeOfDay * 60.f);
	return FString::Printf(TEXT("%02d:%02d"), (TotalMinutes / 60) % 24, TotalMinutes % 60);
}

void AWWEnvironment::ApplySun()
{
	// Sunrise at 06:00, noon overhead-ish, sunset at 18:00.
	const float Angle = FMath::DegreesToRadians((TimeOfDay - 6.f) / 24.f * 360.f);
	const float Azimuth = FMath::DegreesToRadians(35.f);
	const float Elevation = FMath::Sin(Angle);
	const float Horizontal = FMath::Cos(Angle);

	// Direction from the ground towards the sun, tilted so it never passes straight overhead.
	FVector ToSun(Horizontal * FMath::Cos(Azimuth), Horizontal * FMath::Sin(Azimuth) - 0.35f * FMath::Abs(Elevation), Elevation);
	ToSun.Normalize();

	Sun->SetWorldRotation((-ToSun).Rotation());
	Moon->SetWorldRotation(ToSun.Rotation());

	const float SunHeight = static_cast<float>(ToSun.Z);
	Sun->SetIntensity(10.f * FMath::SmoothStep(-0.06f, 0.10f, SunHeight));
	Moon->SetIntensity(0.25f * FMath::SmoothStep(-0.06f, 0.10f, -SunHeight));
}

// Arcane Realms: The Worldweaver
#include "World/WWEnvironment.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Materials/MaterialParameterCollection.h"

namespace
{
	// Light levels (relative units; the eye adaptation below is calibrated to them).
	const float GSunNoon = 10.f;
	const float GMoonFull = 0.6f;

	// Exposure the eye adapts within (EV100), by daylight 0 (night) .. 1 (day).
	// Measured with -WWCaptureSet=ev: a sunny meadow reads right at about EV 0.5 with these light levels,
	// the moonlit meadow at about -2.5.
	const float GDayEVMin = -0.3f, GDayEVMax = 1.6f;
	// Night is held about a stop and a half darker than a full adaptation would make it, so moonlight
	// reads as night (EV -2 makes the moonlit meadow look like an overcast day).
	const float GNightEVMin = -1.6f, GNightEVMax = -0.6f;

	/** Debug overrides of the night lighting, set with the console command ww.Tune (see below). */
	TMap<FName, float>& Tunes() { static TMap<FName, float> Map; return Map; }
	float Tune(const TCHAR* Name, float Default) { const float* Value = Tunes().Find(FName(Name)); return Value ? *Value : Default; }

	FAutoConsoleCommandWithWorldAndArgs GTuneCommand(TEXT("ww.Tune"),
		TEXT("ww.Tune <name> <value>: try a lighting value without rebuilding (SkyNight, MoonFull, NightEVMin, NightEVMax, ")
		TEXT("TwilightEV, WandGlow). ww.Tune clear forgets them."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() == 1 && Args[0] == TEXT("clear")) { Tunes().Reset(); }
			else if (Args.Num() >= 2) { Tunes().Add(FName(*Args[0]), FCString::Atof(*Args[1])); }
			for (TActorIterator<AWWEnvironment> It(World); It; ++It) { It->SetTimeOfDay(It->GetTimeOfDay()); }
		}));

	/** Blends two values by daylight with a soft dusk. */
	float ByDay(float Night, float Day, float Daylight) { return FMath::Lerp(Night, Day, Daylight); }
}

float AWWEnvironment::Tuned(const TCHAR* Name, float Default)
{
	return Tune(Name, Default);
}

AWWEnvironment::AWWEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->Intensity = GSunNoon;
	Sun->LightColor = FColor(255, 250, 242);
	Sun->bAtmosphereSunLight = true;
	Sun->AtmosphereSunLightIndex = 0;
	Sun->LightSourceAngle = 0.53f;          // the real sun's disc: soft, believable shadow edges
	Sun->LightSourceSoftAngle = 0.f;
	Sun->bUseTemperature = false;
	Sun->ContactShadowLength = 0.03f;       // grounds grass, stones and feet
	Sun->bCastShadowsOnClouds = true;
	Sun->bCastCloudShadows = true;
	Sun->CloudShadowStrength = 0.6f;
	Sun->VolumetricScatteringIntensity = 1.2f;   // shafts through the trees in volumetric fog
	Sun->bEnableLightShaftBloom = false;    // screen-space shafts look fake; volumetric fog does it properly
	Sun->ForwardShadingPriority = 1;

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->Intensity = 0.f;
	Moon->LightColor = FColor(170, 190, 255);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	Moon->LightSourceAngle = 0.5f;
	Moon->CastShadows = false;
	Moon->ContactShadowLength = 0.03f;
	Moon->VolumetricScatteringIntensity = 1.5f;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);
	// The land is only a few kilometres across: thicken the air's depth so far ridges fade blue.
	Atmosphere->AerialPespectiveViewDistanceScale = 4.f;
	Atmosphere->MultiScatteringFactor = 1.f;
	Atmosphere->HeightFogContribution = 0.6f;

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->bLowerHemisphereIsBlack = false;
	SkyLight->LowerHemisphereColor = FLinearColor(0.03f, 0.032f, 0.025f);   // light bounced up off dark ground
	SkyLight->Intensity = 1.f;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->FogDensity = 0.004f;
	Fog->FogHeightFalloff = 0.18f;
	Fog->FogMaxOpacity = 0.85f;
	Fog->StartDistance = 1500.f;
	Fog->bEnableVolumetricFog = true;
	Fog->VolumetricFogScatteringDistribution = 0.75f;   // light scatters forward: bright shafts towards the sun
	Fog->VolumetricFogAlbedo = FColor(240, 240, 235);
	Fog->VolumetricFogExtinctionScale = 1.f;
	Fog->VolumetricFogDistance = 12000.f;
	// Second fog layer: the low mist that lies in the valley and over the water at dawn and dusk.
	Fog->SecondFogData.FogDensity = 0.f;
	Fog->SecondFogData.FogHeightFalloff = 2.f;
	Fog->SecondFogData.FogHeightOffset = -300.f;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);
	Clouds->SetLayerBottomAltitude(2.5f);
	Clouds->SetLayerHeight(6.f);

	// Exposure and colour grading for the whole world (unbound).
	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
	Grade->SetupAttachment(Root);
	Grade->bUnbound = true;
	Grade->Priority = 0.f;
	FPostProcessSettings& P = Grade->Settings;

	P.bOverride_AutoExposureMethod = true;            P.AutoExposureMethod = AEM_Histogram;
	P.bOverride_AutoExposureMinBrightness = true;     P.AutoExposureMinBrightness = GDayEVMin;
	P.bOverride_AutoExposureMaxBrightness = true;     P.AutoExposureMaxBrightness = GDayEVMax;
	P.bOverride_AutoExposureBias = true;              P.AutoExposureBias = 0.f;
	P.bOverride_AutoExposureSpeedUp = true;           P.AutoExposureSpeedUp = 2.5f;
	P.bOverride_AutoExposureSpeedDown = true;         P.AutoExposureSpeedDown = 1.2f;
	// Local exposure keeps detail in bright skies and in the shade under trees without flattening the image.
	P.bOverride_LocalExposureHighlightContrastScale = true; P.LocalExposureHighlightContrastScale = 0.8f;
	P.bOverride_LocalExposureShadowContrastScale = true;    P.LocalExposureShadowContrastScale = 0.85f;

	// Filmic, slightly contrasty, a touch less saturated than the raw render (no neon greens).
	P.bOverride_ColorSaturation = true;   P.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.94f);
	P.bOverride_ColorContrast = true;     P.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.06f);
	P.bOverride_ColorGainShadows = true;  P.ColorGainShadows = FVector4(0.97f, 0.99f, 1.03f, 1.f);   // cool shade
	P.bOverride_ColorGainHighlights = true; P.ColorGainHighlights = FVector4(1.03f, 1.01f, 0.97f, 1.f); // warm light
	P.bOverride_FilmToe = true;           P.FilmToe = 0.58f;   // deeper, natural blacks

	P.bOverride_BloomIntensity = true;    P.BloomIntensity = 0.35f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.25f;
	P.bOverride_LensFlareIntensity = true; P.LensFlareIntensity = 0.f;
	P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = 0.f;
	P.bOverride_MotionBlurAmount = true;  P.MotionBlurAmount = 0.f;
	P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = 0.f;

	// Lumen: global illumination and reflections.
	P.bOverride_DynamicGlobalIlluminationMethod = true; P.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
	P.bOverride_ReflectionMethod = true;  P.ReflectionMethod = EReflectionMethod::Lumen;
	P.bOverride_LumenSceneViewDistance = true; P.LumenSceneViewDistance = 30000.f;
	P.bOverride_LumenMaxTraceDistance = true;  P.LumenMaxTraceDistance = 30000.f;
	// A little sky light reaches fully enclosed rooms, so interiors are dim, never pitch black.
	P.bOverride_LumenSkylightLeaking = true;   P.LumenSkylightLeaking = 0.04f;
}

void AWWEnvironment::BeginPlay()
{
	Super::BeginPlay();

	// Sky dome with the project's sky material (built by ww_import_assets.build_sky_material).
	// Without it the sky atmosphere draws the sky on its own, without stars.
	if (FPackageName::DoesPackageExist(TEXT("/Game/ArcaneRealms/Materials/M_WW_Sky")))
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"));
		UMaterialInterface* SkyMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArcaneRealms/Materials/M_WW_Sky.M_WW_Sky"));
		if (Sphere && SkyMaterial)
		{
			SkyDome = NewObject<UStaticMeshComponent>(this, TEXT("SkyDome"));
			SkyDome->SetupAttachment(GetRootComponent());
			SkyDome->SetStaticMesh(Sphere);
			SkyDome->SetMaterial(0, SkyMaterial);
			SkyDome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SkyDome->SetCastShadow(false);
			SkyDome->bAffectDistanceFieldLighting = false;
			SkyDome->bAffectDynamicIndirectLighting = false;
			SkyDome->SetCanEverAffectNavigation(false);
			// Well beyond the far mountains (4.2 km) so nothing pokes through it.
			const float Radius = FMath::Max(1.f, Sphere->GetBounds().SphereRadius);
			SkyDome->SetWorldScale3D(FVector(2000000.f / Radius));
			SkyDome->RegisterComponent();
		}
	}
	ApplySun();
}

void AWWEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (DayLengthSeconds > 0.f && TimeScale != 0.f)
	{
		SetTimeOfDay(TimeOfDay + DeltaSeconds * TimeScale * 24.f / DayLengthSeconds);
	}
	UpdateWind(DeltaSeconds);
}

void AWWEnvironment::UpdateWind(float DeltaSeconds)
{
	if (!WorldParameters)
	{
		WorldParameters = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/ArcaneRealms/Materials/MPC_WW_World.MPC_WW_World"));
		if (!WorldParameters)
		{
			return;
		}
	}
	WindClock += DeltaSeconds;
	const float T = WindClock;
	// A steady breeze (0.5) with long swells and short gusts that never quite repeat.
	const float Swell = 0.5f + 0.5f * FMath::Sin(T * 0.071f) * FMath::Sin(T * 0.029f + 1.3f);
	const float Gust = FMath::Max(0.f, FMath::Sin(T * 0.53f) * FMath::Sin(T * 0.211f + 0.7f));
	const float Strength = 0.32f + 0.25f * Swell + 0.35f * Gust * Gust;
	const float Angle = 0.64f + 0.35f * FMath::Sin(T * 0.013f) + 0.08f * FMath::Sin(T * 0.11f);
	UKismetMaterialLibrary::SetScalarParameterValue(this, WorldParameters, TEXT("WindStrength"), Strength);
	UKismetMaterialLibrary::SetScalarParameterValue(this, WorldParameters, TEXT("StarBrightness"), StarLevel);
	UKismetMaterialLibrary::SetScalarParameterValue(this, WorldParameters, TEXT("WindDirX"), FMath::Cos(Angle));
	UKismetMaterialLibrary::SetScalarParameterValue(this, WorldParameters, TEXT("WindDirY"), FMath::Sin(Angle));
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

void AWWEnvironment::SetExposureOverride(float EV100)
{
	ExposureOverride = EV100;
	ApplySun();
}

FString AWWEnvironment::GetClockText() const
{
	const int32 TotalMinutes = FMath::FloorToInt(TimeOfDay * 60.f);
	return FString::Printf(TEXT("%02d:%02d"), (TotalMinutes / 60) % 24, TotalMinutes % 60);
}

void AWWEnvironment::ApplySun()
{
	// Sunrise at 06:00, highest at 12:00 (about 62 degrees: a mid-latitude summer), sunset at 18:00.
	const float Angle = FMath::DegreesToRadians((TimeOfDay - 6.f) / 24.f * 360.f);
	const float Azimuth = FMath::DegreesToRadians(35.f);
	const float Elevation = FMath::Sin(Angle);
	const float Horizontal = FMath::Cos(Angle);

	// Direction from the ground towards the sun, tilted so it never passes straight overhead.
	FVector ToSun(Horizontal * FMath::Cos(Azimuth), Horizontal * FMath::Sin(Azimuth) - 0.55f * FMath::Abs(Elevation), Elevation);
	ToSun.Normalize();

	// The moon rides roughly opposite the sun, a little off so it is not a mirror image.
	FVector ToMoon(-ToSun.X * 0.9f, -ToSun.Y * 0.9f + 0.25f, -ToSun.Z);
	ToMoon.Normalize();

	Sun->SetWorldRotation((-ToSun).Rotation());
	Moon->SetWorldRotation((-ToMoon).Rotation());

	const float SunHeight = static_cast<float>(ToSun.Z);
	const float MoonHeight = static_cast<float>(ToMoon.Z);
	// Light fades over the last few degrees as the disc sinks; the atmosphere reddens it by itself.
	const float SunUp = FMath::SmoothStep(-0.05f, 0.12f, SunHeight);
	const float MoonUp = FMath::SmoothStep(-0.02f, 0.15f, MoonHeight);
	Sun->SetIntensity(GSunNoon * SunUp);
	Moon->SetIntensity(Tune(TEXT("MoonFull"), GMoonFull) * MoonUp * (1.f - SunUp));

	// One shadow-casting directional light at a time: the sun by day, the moon by night.
	const bool bSunShadows = SunHeight > -0.04f;
	if (Sun->CastShadows != bSunShadows)
	{
		Sun->SetCastShadows(bSunShadows);
		Moon->SetCastShadows(!bSunShadows);
	}

	Daylight = FMath::SmoothStep(-0.12f, 0.10f, SunHeight);
	ApplyAtmosphere(SunHeight);
}

void AWWEnvironment::ApplyAtmosphere(float SunHeight)
{
	// How close it is to sunrise or sunset (strongest with the sun low), and early-morning-ness.
	const float Golden = FMath::Clamp(1.f - FMath::Abs(SunHeight) / 0.35f, 0.f, 1.f);
	const float Morning = TimeOfDay < 12.f ? 1.f : 0.f;
	// Stars come out once the sun is well below the horizon (luminance of the brightest points).
	StarLevel = 1.5f * (1.f - FMath::SmoothStep(-0.20f, -0.04f, SunHeight));

	// Haze: a clear midday, heavier air in the low sun.
	Fog->SetFogDensity(FMath::Lerp(0.0035f, 0.006f, Golden) * ByDay(1.4f, 1.f, Daylight));
	// Valley mist: lies low over the water and the valley floor around dawn (and lightly at dusk and night).
	const float Mist = FMath::Max(Golden * FMath::Lerp(0.35f, 1.f, Morning), (1.f - Daylight) * 0.45f);
	MistLevel = Mist;
	// Falloff 2 is the steepest the engine offers: the layer thins out within a couple of hundred metres.
	Fog->SetSecondFogDensity(0.05f * Mist);
	Fog->SetSecondFogHeightFalloff(2.f);
	Fog->SetSecondFogHeightOffset(-300.f);
	Fog->SetVolumetricFogExtinctionScale(FMath::Lerp(1.f, 2.2f, Mist));

	// The sky light keeps a faint moonlit ambient at night instead of falling to black.
	SkyLight->SetIntensity(ByDay(Tune(TEXT("SkyNight"), 1.6f), 1.f, Daylight));

	FPostProcessSettings& P = Grade->Settings;
	P.AutoExposureMethod = AEM_Histogram;
	if (FMath::IsNaN(ExposureOverride))
	{
		// Twilight opens the eye further (2.2 stops at most, was 0.6): after sunset, before the moon is up, the
		// land went near black under a still-bright sky. Moonlit night (Golden 0) keeps its darker look.
		P.AutoExposureMinBrightness = ByDay(Tune(TEXT("NightEVMin"), GNightEVMin), GDayEVMin, Daylight) - Golden * Tune(TEXT("TwilightEV"), 2.2f);
		// Twilight: a bright sky over ground in shade. The meter follows the sky and left the land near
		// black at dawn; the eye (and a photographer) opens up for the land instead.
		P.AutoExposureMaxBrightness = ByDay(Tune(TEXT("NightEVMax"), GNightEVMax), GDayEVMax, Daylight) - Golden * 1.2f;
		P.AutoExposureBias = 0.5f * Golden;
	}
	else
	{
		// Calibration: the eye may not adapt at all.
		P.AutoExposureMinBrightness = ExposureOverride;
		P.AutoExposureMaxBrightness = ExposureOverride;
		P.AutoExposureBias = 0.f;
	}
	// A warm grade around sunrise and sunset, a cool, desaturated one by moonlight
	// (white balance: a higher white temperature warms the picture).
	P.bOverride_WhiteTemp = true;
	P.WhiteTemp = 6500.f + 500.f * Golden * Daylight - 1300.f * (1.f - Daylight);
	P.ColorSaturation = FVector4(1.f, 1.f, 1.f, FMath::Lerp(0.72f, 0.94f + 0.05f * Golden, Daylight));
}

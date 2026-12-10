// Arcane Realms: The Worldweaver
#include "World/WWMist.h"

#include "Components/LocalFogVolumeComponent.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"

namespace
{
	const int32 GMaxBanks = 24;
	const float GGridStep = 3200.f;      // candidate spacing (cm)
	const float GSearchHalf = 48000.f;   // over the editable land
	const float GMinSpacing = 7000.f;
	const float GBankRadius = 5200.f;    // across
	const float GBankDepth = 600.f;      // up and down
}

AWWMist::AWWMist()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AWWMist::Initialize(AWWTerrain* InTerrain, AWWEnvironment* InEnvironment)
{
	Terrain = InTerrain;
	Environment = InEnvironment;
	if (Terrain && !Terrain->OnTerrainEdited.IsBoundToObject(this))
	{
		Terrain->OnTerrainEdited.AddUObject(this, &AWWMist::OnTerrainEdited);
	}
	Place();
}

void AWWMist::OnTerrainEdited(const FVector2D& Center, float Radius)
{
	// Re-place once the sculpting pauses.
	PlaceDelay = 2.f;
}

void AWWMist::Place()
{
	for (ULocalFogVolumeComponent* Bank : Banks)
	{
		if (Bank)
		{
			Bank->DestroyComponent();
		}
	}
	Banks.Reset();
	Applied = -1.f;
	if (!Terrain)
	{
		return;
	}

	// Score every candidate: open water and wet, low ground near it gather mist.
	struct FSpot { FVector2D P; float Score; float Z; };
	TArray<FSpot> Spots;
	const float Water = Terrain->GetWaterLevel();
	for (float Y = -GSearchHalf; Y <= GSearchHalf; Y += GGridStep)
	{
		for (float X = -GSearchHalf; X <= GSearchHalf; X += GGridStep)
		{
			if (!Terrain->IsInside(X, Y, 2000.f))
			{
				continue;
			}
			const float Ground = Terrain->GetHeightAt(X, Y);
			const float Above = (Ground - Water) * 0.01f;   // metres
			const float Low = 1.f - FMath::SmoothStep(0.f, 9.f, Above);
			const float Wet = Above < 0.f ? 1.f : Terrain->GetWetnessAt(X, Y);
			const float Score = Low * (0.4f + 0.6f * Wet);
			if (Score > 0.25f)
			{
				Spots.Add({ FVector2D(X, Y), Score, FMath::Max(Ground, Water) });
			}
		}
	}
	Spots.Sort([](const FSpot& A, const FSpot& B) { return A.Score > B.Score; });

	const float Base = ULocalFogVolumeComponent::GetBaseVolumeSize();
	TArray<FVector2D> Taken;
	for (const FSpot& Spot : Spots)
	{
		if (Taken.Num() >= GMaxBanks)
		{
			break;
		}
		bool bTooClose = false;
		for (const FVector2D& T : Taken)
		{
			if (FVector2D::DistSquared(T, Spot.P) < FMath::Square(GMinSpacing))
			{
				bTooClose = true;
				break;
			}
		}
		if (bTooClose)
		{
			continue;
		}
		Taken.Add(Spot.P);
		ULocalFogVolumeComponent* Bank = NewObject<ULocalFogVolumeComponent>(this);
		Bank->SetupAttachment(GetRootComponent());
		const float Stretch = 0.8f + 0.5f * FMath::Frac(FMath::Sin(Spot.P.X * 0.013f + Spot.P.Y * 0.007f) * 43758.5f);
		Bank->SetWorldLocationAndRotation(FVector(Spot.P.X, Spot.P.Y, Spot.Z + 150.f),
			FRotator(0.f, FMath::Fmod(Spot.P.X * 0.37f + Spot.P.Y * 0.11f, 360.f), 0.f));
		Bank->SetWorldScale3D(FVector(GBankRadius * Stretch / Base, GBankRadius / Base, GBankDepth / Base));
		Bank->FogAlbedo = FLinearColor(0.95f, 0.96f, 0.97f);
		Bank->FogPhaseG = 0.3f;      // a soft glow toward the low sun
		Bank->HeightFogFalloff = 2.5f;
		Bank->HeightFogOffset = -0.4f;
		Bank->RadialFogExtinction = 0.f;
		Bank->HeightFogExtinction = 0.f;
		Bank->RegisterComponent();
		Banks.Add(Bank);
	}
	UE_LOG(LogTemp, Display, TEXT("Mist: %d banks"), Banks.Num());
}

void AWWMist::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PlaceDelay > 0.f)
	{
		PlaceDelay -= DeltaSeconds;
		if (PlaceDelay <= 0.f)
		{
			Place();
		}
	}
	if (!Environment)
	{
		return;
	}
	const float Level = Environment->GetMist();
	if (FMath::Abs(Level - Applied) < 0.01f)
	{
		return;
	}
	Applied = Level;
	for (ULocalFogVolumeComponent* Bank : Banks)
	{
		Bank->SetRadialFogExtinction(0.10f * Level);   // per metre at the middle, fading to nothing at the rim
		Bank->SetHeightFogExtinction(0.f);   // uniform layers showed a hard rim
	}
}

// Arcane Realms: The Worldweaver
#include "World/WWGlowGrove.h"

#include "ArcaneRealms.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	// Kinds of glowing thing.
	enum : int32 { Mushroom = 0, Bulb = 1 };

	const FLinearColor CapColor(0.04f, 0.50f, 1.f);
	const FLinearColor BulbColor(0.10f, 1.f, 0.65f);
	const float DayGlow = 0.15f;
	const float NightGlow = 9.f;
	const int32 MaxClusters = 1400;
}

AWWGlowGrove::AWWGlowGrove()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UInstancedStaticMeshComponent* AWWGlowGrove::MakeLayer(const TCHAR* Name, const TCHAR* MeshPath, UMaterialInstanceDynamic* Material)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
	if (!Mesh)
	{
		UE_LOG(LogArcane, Warning, TEXT("Glow grove: no mesh %s."), MeshPath);
		return nullptr;
	}
	UInstancedStaticMeshComponent* Layer = NewObject<UInstancedStaticMeshComponent>(this, Name);
	Layer->SetupAttachment(GetRootComponent());
	Layer->SetStaticMesh(Mesh);
	Layer->SetMaterial(0, Material);
	Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Layer->SetCastShadow(false);
	Layer->SetMobility(EComponentMobility::Movable);
	Layer->SetCullDistances(0, 9000);
	Layer->RegisterComponent();
	return Layer;
}

void AWWGlowGrove::Initialize(AWWTerrain* InTerrain, AWWVegetationManager* InVegetation, AWWEnvironment* InEnvironment, int32 InSeed)
{
	Terrain = InTerrain;
	Vegetation = InVegetation;
	Environment = InEnvironment;
	Seed = InSeed;
	if (!Stems)
	{
		CapGlow = WWAssets::MakeTint(this, CapColor, 0.4f, DayGlow);
		BulbGlow = WWAssets::MakeTint(this, BulbColor, 0.4f, DayGlow);
		Stems = MakeLayer(TEXT("GlowStems"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), WWAssets::MakeTint(this, FLinearColor(0.55f, 0.6f, 0.55f), 0.8f, 0.f));
		Caps = MakeLayer(TEXT("GlowCaps"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), CapGlow);
		Bulbs = MakeLayer(TEXT("GlowBulbs"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), BulbGlow);
	}
	if (Terrain && !Terrain->OnTerrainEdited.IsBoundToObject(this))
	{
		Terrain->OnTerrainEdited.AddUObject(this, &AWWGlowGrove::OnTerrainEdited);
	}
	AppliedNight = -1.f;
	Place();
	Draw();
	PlaceMist();
}

void AWWGlowGrove::PlaceMist()
{
	for (ULocalFogVolumeComponent* Bank : Mist)
	{
		if (Bank) { Bank->DestroyComponent(); }
	}
	Mist.Reset();
	if (!Terrain)
	{
		return;
	}
	// The thickest gatherings of glowing clusters, each at least 30 m from the last.
	struct FSpot { FVector2D At; int32 Count; };
	TArray<FSpot> Spots;
	for (const FCluster& A : Clusters)
	{
		int32 Count = 0;
		for (const FCluster& B : Clusters)
		{
			Count += FVector2D::DistSquared(A.At, B.At) < FMath::Square(1200.f) ? 1 : 0;
		}
		Spots.Add({ A.At, Count });
	}
	Spots.Sort([](const FSpot& A, const FSpot& B) { return A.Count > B.Count; });
	const float Base = ULocalFogVolumeComponent::GetBaseVolumeSize();
	TArray<FVector2D> Taken;
	for (const FSpot& Spot : Spots)
	{
		if (Mist.Num() >= 10 || Spot.Count < 6)
		{
			break;
		}
		bool bNear = false;
		for (const FVector2D& T : Taken) { bNear |= FVector2D::DistSquared(T, Spot.At) < FMath::Square(3000.f); }
		if (bNear)
		{
			continue;
		}
		Taken.Add(Spot.At);
		ULocalFogVolumeComponent* Bank = NewObject<ULocalFogVolumeComponent>(this);
		Bank->SetupAttachment(GetRootComponent());
		Bank->SetWorldLocation(FVector(Spot.At.X, Spot.At.Y, Terrain->GetHeightAt(Spot.At.X, Spot.At.Y) + 60.f));
		Bank->SetWorldScale3D(FVector(1800.f / Base, 1800.f / Base, 260.f / Base));
		Bank->FogAlbedo = FLinearColor(0.70f, 0.85f, 0.95f);   // takes the blue of the glow and the moon
		Bank->FogPhaseG = 0.2f;
		Bank->HeightFogFalloff = 3.f;
		Bank->HeightFogOffset = -0.5f;
		Bank->RadialFogExtinction = 0.f;
		Bank->HeightFogExtinction = 0.f;
		Bank->RegisterComponent();
		Mist.Add(Bank);
	}
	UE_LOG(LogArcane, Log, TEXT("Glow grove: %d night mist banks."), Mist.Num());
}

void AWWGlowGrove::Place()
{
	Items.Reset();
	Clusters.Reset();
	if (!Terrain || !Vegetation)
	{
		return;
	}
	TArray<FWWPlant> Plants;
	Vegetation->GetAllPlants(Plants);
	// Plants come in species order; shuffle the pick by the seed so every forest gets some.
	FRandomStream Rng(Seed * 7919 + 17);
	const float Water = Terrain->GetWaterLevel();
	TMap<FIntPoint, int32> Trees;
	for (const FWWPlant& Plant : Plants)
	{
		const EWWSpecies Kind = static_cast<EWWSpecies>(Plant.Species);
		if (Kind == EWWSpecies::Oak || Kind == EWWSpecies::Pine)
		{
			++Trees.FindOrAdd(FIntPoint(FMath::FloorToInt(Plant.Position.X / 1000.f), FMath::FloorToInt(Plant.Position.Y / 1000.f)));
		}
	}
	for (const FWWPlant& Plant : Plants)
	{
		const EWWSpecies Kind = static_cast<EWWSpecies>(Plant.Species);
		float Chance = 0.f;
		switch (Kind)
		{
		case EWWSpecies::Oak:      Chance = 0.30f; break;
		case EWWSpecies::Pine:     Chance = 0.22f; break;
		case EWWSpecies::Fern:     Chance = 0.35f; break;
		case EWWSpecies::Deadwood: Chance = 0.6f;  break;
		case EWWSpecies::Litter:   Chance = 0.25f; break;
		default: break;
		}
		if (Chance <= 0.f || Rng.FRand() > Chance || Clusters.Num() >= MaxClusters)
		{
			continue;
		}
		// Only where it is forest: at least a few trees in the cells round about.
		const FIntPoint Cell(FMath::FloorToInt(Plant.Position.X / 1000.f), FMath::FloorToInt(Plant.Position.Y / 1000.f));
		int32 Near = 0;
		for (int32 Dy = -1; Dy <= 1; ++Dy)
		{
			for (int32 Dx = -1; Dx <= 1; ++Dx)
			{
				if (const int32* N = Trees.Find(Cell + FIntPoint(Dx, Dy))) { Near += *N; }
			}
		}
		if (Near < 5)
		{
			continue;
		}
		const FVector2D Centre = Plant.Position + FVector2D(Rng.FRandRange(-160.f, 160.f), Rng.FRandRange(-160.f, 160.f));
		if (Terrain->GetHeightAt(Centre.X, Centre.Y) < Water + 20.f)
		{
			continue;
		}
		Clusters.Add({ Centre });
		const int32 Count = Rng.RandRange(5, 12);
		for (int32 I = 0; I < Count; ++I)
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float R = Rng.FRandRange(10.f, 150.f);
			FGlowItem Item;
			Item.At = Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
			Item.Yaw = Rng.FRandRange(0.f, 360.f);
			Item.Kind = Rng.FRand() < 0.7f ? Mushroom : Bulb;
			Item.Scale = Rng.FRandRange(1.f, 2.4f);
			Item.Sink = Rng.FRandRange(0.f, 3.f);
			Items.Add(Item);
		}
	}
	UE_LOG(LogArcane, Log, TEXT("Glow grove: %d clusters, %d glowing things."), Clusters.Num(), Items.Num());
}

void AWWGlowGrove::Draw()
{
	if (!Stems || !Caps || !Bulbs || !Terrain)
	{
		return;
	}
	Stems->ClearInstances();
	Caps->ClearInstances();
	Bulbs->ClearInstances();
	TArray<FTransform> StemT, CapT, BulbT;
	for (const FGlowItem& Item : Items)
	{
		const float Ground = Terrain->GetHeightAt(Item.At.X, Item.At.Y) - Item.Sink;
		const FRotator Yaw(0.f, Item.Yaw, 0.f);
		const float S = Item.Scale;
		if (Item.Kind == Mushroom)
		{
			// Basic shapes are 1 m across with their pivot in the middle.
			const float StemH = 9.f * S;
			StemT.Add(FTransform(Yaw, FVector(Item.At.X, Item.At.Y, Ground + StemH * 0.5f), FVector(0.022f * S, 0.022f * S, StemH / 100.f)));
			CapT.Add(FTransform(Yaw, FVector(Item.At.X, Item.At.Y, Ground + StemH), FVector(0.09f * S, 0.09f * S, 0.045f * S)));
		}
		else
		{
			const float StemH = 26.f * S;
			StemT.Add(FTransform(Yaw + FRotator(6.f, 0.f, 0.f), FVector(Item.At.X, Item.At.Y, Ground + StemH * 0.5f), FVector(0.008f, 0.008f, StemH / 100.f)));
			BulbT.Add(FTransform(Yaw, FVector(Item.At.X, Item.At.Y, Ground + StemH + 2.f), FVector(0.05f * S, 0.05f * S, 0.065f * S)));
		}
	}
	Stems->AddInstances(StemT, false, true);
	Caps->AddInstances(CapT, false, true);
	Bulbs->AddInstances(BulbT, false, true);
}

void AWWGlowGrove::OnTerrainEdited(const FVector2D& Center, float Radius)
{
	// Redraw a moment after sculpting stops, so a long cast does not rebuild every frame.
	RedrawDelay = 0.6f;
}

void AWWGlowGrove::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (RedrawDelay >= 0.f)
	{
		RedrawDelay -= DeltaSeconds;
		if (RedrawDelay < 0.f)
		{
			Draw();
			PlaceMist();
			AppliedNight = -1.f;
		}
	}
	const float Night = Environment ? 1.f - FMath::Clamp(Environment->GetDaylight(), 0.f, 1.f) : 0.f;
	if (FMath::Abs(Night - AppliedNight) > 0.01f)
	{
		AppliedNight = Night;
		const float Glow = FMath::Lerp(DayGlow, NightGlow, FMath::SmoothStep(0.25f, 0.9f, Night));
		if (CapGlow) { CapGlow->SetScalarParameterValue(TEXT("Emissive"), Glow); }
		if (BulbGlow) { BulbGlow->SetScalarParameterValue(TEXT("Emissive"), Glow * 0.8f); }
		const float Thick = 0.12f * FMath::SmoothStep(0.3f, 0.95f, Night);
		for (ULocalFogVolumeComponent* Bank : Mist)
		{
			if (Bank)
			{
				Bank->SetRadialFogExtinction(Thick);
				// The mist holds a faint blue-green light from the glowing floor.
				Bank->SetFogEmissive(FLinearColor(0.010f, 0.035f, 0.045f) * FMath::SmoothStep(0.3f, 0.95f, Night));
			}
		}
	}
}

FVector2D AWWGlowGrove::GetDensestSpot() const
{
	int32 Best = -1;
	FVector2D Spot = FVector2D::ZeroVector;
	for (const FCluster& A : Clusters)
	{
		int32 Count = 0;
		for (const FCluster& B : Clusters)
		{
			Count += FVector2D::DistSquared(A.At, B.At) < FMath::Square(900.f) ? 1 : 0;
		}
		if (Count > Best)
		{
			Best = Count;
			Spot = A.At;
		}
	}
	return Spot;
}

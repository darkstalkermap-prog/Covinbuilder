// Arcane Realms: The Worldweaver
#include "World/WWGlowGrove.h"

#include "ArcaneRealms.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/WWEnvironment.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	// Kinds of glowing thing.
	enum : int32 { Mushroom = 0, Bulb = 1, MossPatch = 2 };

	const FLinearColor CapColor(0.04f, 0.50f, 1.f);
	const FLinearColor BulbColor(0.10f, 1.f, 0.65f);
	const float DayGlow = 0.15f;
	const float NightGlow = 9.f;
	const int32 MaxClusters = 1400;
	const FLinearColor MossColor(0.01f, 0.16f, 0.15f);
	const FLinearColor FlyColor(0.75f, 1.f, 0.35f);
	const int32 FliesPerGrove = 70;
}

AWWGlowGrove::AWWGlowGrove()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;   // fireflies move every frame at night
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
		MossGlow = WWAssets::MakeTint(this, MossColor, 0.9f, DayGlow * 0.3f);
		Moss = MakeLayer(TEXT("GlowMoss"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), MossGlow);
		FlyGlow = WWAssets::MakeTint(this, FlyColor, 0.5f, 0.f);
		Flies = MakeLayer(TEXT("Fireflies"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FlyGlow);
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
	for (UPointLightComponent* Light : Lights)
	{
		if (Light) { Light->DestroyComponent(); }
	}
	Lights.Reset();
	Groves.Reset();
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
		Groves.Add(Spot.At);
		// A soft blue light low among the glowing things, so the floor and trunks round them catch it.
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(GetRootComponent());
		Light->SetWorldLocation(FVector(Spot.At.X, Spot.At.Y, Terrain->GetHeightAt(Spot.At.X, Spot.At.Y) + 160.f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.f);
		Light->SetLightColor(FLinearColor(0.35f, 0.85f, 1.f));
		Light->SetAttenuationRadius(900.f);
		Light->SetSourceRadius(60.f);
		Light->SetCastShadows(false);
		Light->SetVolumetricScatteringIntensity(1.5f);
		Light->RegisterComponent();
		Lights.Add(Light);
		ULocalFogVolumeComponent* Bank = NewObject<ULocalFogVolumeComponent>(this);
		Bank->SetupAttachment(GetRootComponent());
		// A low, wide bank lying among the trunks: thick near the ground, thinning upward.
		Bank->SetWorldLocation(FVector(Spot.At.X, Spot.At.Y, Terrain->GetHeightAt(Spot.At.X, Spot.At.Y) + 120.f));
		Bank->SetWorldScale3D(FVector(2600.f / Base, 2600.f / Base, 520.f / Base));
		Bank->FogAlbedo = FLinearColor(0.70f, 0.85f, 0.95f);   // takes the blue of the glow and the moon
		Bank->FogPhaseG = 0.2f;
		Bank->HeightFogFalloff = 4.f;
		Bank->HeightFogOffset = -0.35f;
		Bank->RadialFogExtinction = 0.f;
		Bank->HeightFogExtinction = 0.f;
		Bank->RegisterComponent();
		Mist.Add(Bank);
	}
	UE_LOG(LogArcane, Log, TEXT("Glow grove: %d night mist banks."), Mist.Num());
	PlaceFireflies();
}

void AWWGlowGrove::PlaceFireflies()
{
	Fireflies.Reset();
	if (!Terrain)
	{
		return;
	}
	FRandomStream Rng(Seed * 31 + 5);
	for (const FVector2D& Grove : Groves)
	{
		for (int32 I = 0; I < FliesPerGrove; ++I)
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float D = 1100.f * FMath::Sqrt(Rng.FRand());
			const FVector2D At = Grove + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D;
			FFly Fly;
			Fly.Home = FVector(At.X, At.Y, Terrain->GetHeightAt(At.X, At.Y) + Rng.FRandRange(50.f, 260.f));
			Fly.Phase = Rng.FRandRange(0.f, 100.f);
			Fly.Speed = Rng.FRandRange(0.25f, 0.6f);
			Fly.Reach = Rng.FRandRange(40.f, 140.f);
			Fireflies.Add(Fly);
		}
	}
	if (Flies)
	{
		Flies->ClearInstances();
		TArray<FTransform> T;
		T.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.f)), Fireflies.Num());
		Flies->AddInstances(T, false, true);
	}
}

void AWWGlowGrove::MoveFireflies(float Night)
{
	if (!Flies || Fireflies.Num() == 0)
	{
		return;
	}
	const float Show = FMath::SmoothStep(0.35f, 0.8f, Night);
	TArray<FTransform> T;
	T.Reserve(Fireflies.Num());
	for (const FFly& Fly : Fireflies)
	{
		const float Time = FlyClock * Fly.Speed + Fly.Phase;
		const FVector Off(FMath::Sin(Time * 1.3f) + 0.5f * FMath::Sin(Time * 2.9f), FMath::Cos(Time * 1.1f) + 0.4f * FMath::Sin(Time * 3.3f), 0.4f * FMath::Sin(Time * 0.9f));
		// Each blinks on and off in its own slow rhythm.
		const float Blink = FMath::Clamp(FMath::Sin(Time * 2.2f) * 2.f + 0.6f, 0.f, 1.f) * Show;
		T.Add(FTransform(FQuat::Identity, Fly.Home + Off * Fly.Reach, FVector(0.09f * Blink)));
	}
	Flies->BatchUpdateInstancesTransforms(0, T, true, true, true);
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
		// A patch or two of glowing moss under each cluster.
		for (int32 M = Rng.RandRange(1, 2); M > 0; --M)
		{
			FGlowItem Patch;
			Patch.At = Centre + FVector2D(Rng.FRandRange(-60.f, 60.f), Rng.FRandRange(-60.f, 60.f));
			Patch.Yaw = Rng.FRandRange(0.f, 360.f);
			Patch.Kind = MossPatch;
			Patch.Scale = Rng.FRandRange(0.45f, 1.0f);
			Patch.Sink = 1.5f;
			Items.Add(Patch);
		}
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
	if (Moss) { Moss->ClearInstances(); }
	TArray<FTransform> StemT, CapT, BulbT, MossT;
	for (const FGlowItem& Item : Items)
	{
		const float Ground = Terrain->GetHeightAt(Item.At.X, Item.At.Y) - Item.Sink;
		const FRotator Yaw(0.f, Item.Yaw, 0.f);
		const float S = Item.Scale;
		if (Item.Kind == MossPatch)
		{
			// A low, flat cushion following the ground.
			// Tilted to the slope so it lies on the ground instead of cutting into it.
			const float Dx = Terrain->GetHeightAt(Item.At.X + 50.f, Item.At.Y) - Terrain->GetHeightAt(Item.At.X - 50.f, Item.At.Y);
			const float Dy = Terrain->GetHeightAt(Item.At.X, Item.At.Y + 50.f) - Terrain->GetHeightAt(Item.At.X, Item.At.Y - 50.f);
			const FVector Up = FVector(-Dx / 100.f, -Dy / 100.f, 1.f).GetSafeNormal();
			const FQuat Lie = FQuat::FindBetweenNormals(FVector::UpVector, Up) * Yaw.Quaternion();
			MossT.Add(FTransform(Lie, FVector(Item.At.X, Item.At.Y, Ground), FVector(1.1f * S, 0.8f * S, 0.03f)));
		}
		else if (Item.Kind == Mushroom)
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
	if (Moss) { Moss->AddInstances(MossT, false, true); }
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
	FlyClock += DeltaSeconds;
	if (Night > 0.3f)
	{
		MoveFireflies(Night);
	}
	if (FMath::Abs(Night - AppliedNight) > 0.01f)
	{
		AppliedNight = Night;
		const float Glow = FMath::Lerp(DayGlow, NightGlow, FMath::SmoothStep(0.25f, 0.9f, Night));
		if (CapGlow) { CapGlow->SetScalarParameterValue(TEXT("Emissive"), Glow); }
		if (BulbGlow) { BulbGlow->SetScalarParameterValue(TEXT("Emissive"), Glow * 0.8f); }
		if (MossGlow) { MossGlow->SetScalarParameterValue(TEXT("Emissive"), Glow * 0.12f); }
		if (FlyGlow) { FlyGlow->SetScalarParameterValue(TEXT("Emissive"), 120.f); }
		const float Dark = FMath::SmoothStep(0.3f, 0.95f, Night);
		for (UPointLightComponent* Light : Lights)
		{
			if (Light) { Light->SetIntensity(2.5f * Dark); Light->SetVisibility(Dark > 0.01f); }
		}
		if (Night <= 0.3f && Flies && Fireflies.Num() > 0) { MoveFireflies(0.f); }
		MistDark = Dark;
		MistFade.Init(-1.f, Mist.Num());   // every bank is set again below
	}

	// The mist is for walking through a grove at night. Seen from far off, a 26 m bank of glowing fog
	// read as a pale blue cloud hanging in the trees, so each bank fades out with distance from the eye.
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	if (MistFade.Num() != Mist.Num())
	{
		MistFade.Init(-1.f, Mist.Num());
	}
	for (int32 I = 0; I < Mist.Num(); ++I)
	{
		ULocalFogVolumeComponent* Bank = Mist[I];
		if (!Bank)
		{
			continue;
		}
		const float Near = 1.f - FMath::SmoothStep(6000.f, 16000.f, static_cast<float>(FVector::Dist2D(Eye, Bank->GetComponentLocation())));
		const float Strength = MistDark * Near;
		if (FMath::Abs(Strength - MistFade[I]) < 0.01f && (Strength > 0.f || MistFade[I] == 0.f))
		{
			continue;
		}
		MistFade[I] = Strength;
		Bank->SetVisibility(Strength > 0.f);
		Bank->SetRadialFogExtinction(0.6f * Strength);
		Bank->SetHeightFogExtinction(1.1f * Strength);
		// The mist holds a faint blue-green light from the glowing floor.
		Bank->SetFogEmissive(FLinearColor(0.016f, 0.055f, 0.07f) * Strength);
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

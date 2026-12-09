// Arcane Realms: The Worldweaver
#include "World/WWVegetationManager.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/WWHeightField.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/WWTerrain.h"

namespace
{
	const FWWSpeciesDef GSpecies[] =
	{
		{ TEXT("Pine"),       true,  520.f, 42.f, true,  FVector(430.f, 430.f, 950.f), 690.f, FLinearColor(0.085f, 0.055f, 0.035f), FLinearColor(0.020f, 0.070f, 0.030f), 240.f, 330.f },
		{ TEXT("Oak"),        true,  360.f, 60.f, false, FVector(680.f, 680.f, 540.f), 560.f, FLinearColor(0.090f, 0.065f, 0.045f), FLinearColor(0.055f, 0.130f, 0.030f), 300.f, 420.f },
		{ TEXT("Bush"),       false, 30.f,  10.f, false, FVector(170.f, 170.f, 115.f), 50.f,  FLinearColor(0.080f, 0.060f, 0.040f), FLinearColor(0.045f, 0.110f, 0.035f), 90.f,  150.f },
		{ TEXT("Wildflower"), false, 26.f,  2.f,  false, FVector(13.f, 13.f, 10.f),    29.f,  FLinearColor(0.090f, 0.200f, 0.050f), FLinearColor(0.750f, 0.520f, 0.080f), 45.f,  45.f },
	};

	const float GSeedlingScale = 0.06f;
}

AWWVegetationManager::AWWVegetationManager()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Plants.SetNum(NumSpecies());
}

const FWWSpeciesDef& AWWVegetationManager::GetSpeciesDef(int32 Species)
{
	return GSpecies[FMath::Clamp(Species, 0, NumSpecies() - 1)];
}

void AWWVegetationManager::Initialize(AWWTerrain* InTerrain)
{
	Terrain = InTerrain;
	if (Terrain)
	{
		Terrain->OnTerrainEdited.AddUObject(this, &AWWVegetationManager::HandleTerrainEdited);
	}

	if (TrunkMeshes.Num() > 0)
	{
		return;
	}

	for (int32 S = 0; S < NumSpecies(); ++S)
	{
		const FWWSpeciesDef& Def = GSpecies[S];

		UInstancedStaticMeshComponent* Trunk = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Trunk_%s"), Def.Name));
		Trunk->SetupAttachment(GetRootComponent());
		Trunk->SetStaticMesh(WWAssets::Cylinder());
		Trunk->SetMaterial(0, WWAssets::MakeTint(this, Def.TrunkColor, 0.9f));
		Trunk->SetCollisionProfileName(Def.bTrunkCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
		Trunk->RegisterComponent();
		TrunkMeshes.Add(Trunk);

		UInstancedStaticMeshComponent* Canopy = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Canopy_%s"), Def.Name));
		Canopy->SetupAttachment(GetRootComponent());
		Canopy->SetStaticMesh(Def.bConeCanopy ? WWAssets::Cone() : WWAssets::Sphere());
		Canopy->SetMaterial(0, WWAssets::MakeTint(this, Def.CanopyColor, 0.8f));
		Canopy->SetCollisionProfileName(TEXT("NoCollision"));
		Canopy->RegisterComponent();
		CanopyMeshes.Add(Canopy);
	}
}

void AWWVegetationManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Natural growth, updated a few times a second.
	GrowthAccumulator += DeltaSeconds;
	if (GrowthAccumulator < 0.2f)
	{
		return;
	}
	const float Step = GrowthAccumulator;
	GrowthAccumulator = 0.f;

	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		const float Rate = Step / GSpecies[S].GrowSeconds;
		TArray<FWWPlant>& List = Plants[S];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (List[I].Growth < 1.f)
			{
				List[I].Growth = FMath::Min(1.f, List[I].Growth + Rate);
				UpdateInstance(S, I);
			}
		}
	}
}

void AWWVegetationManager::GenerateInitial(int32 Seed)
{
	if (!Terrain)
	{
		return;
	}
	for (TArray<FWWPlant>& List : Plants)
	{
		List.Reset();
	}

	FRandomStream Rng(Seed * 7919 + 13);
	const float Half = Terrain->GetHalfExtent() - 400.f;
	const uint32 NoiseSeed = static_cast<uint32>(Seed) + 55u;

	auto AddPlant = [this, &Rng](EWWSpecies Species, float X, float Y, float MinScale, float MaxScale)
	{
		FWWPlant Plant;
		Plant.Species = static_cast<uint8>(Species);
		Plant.Position = FVector2D(X, Y);
		Plant.Yaw = Rng.FRandRange(0.f, 360.f);
		Plant.MaxScale = Rng.FRandRange(MinScale, MaxScale);
		Plant.Growth = 1.f;
		Plants[Plant.Species].Add(Plant);
	};

	// Forest pass: jittered grid, density driven by noise, thinning into the meadow.
	const float TreeStep = 620.f;
	for (float Y = -Half; Y < Half; Y += TreeStep)
	{
		for (float X = -Half; X < Half; X += TreeStep)
		{
			const float Px = X + Rng.FRandRange(-0.45f, 0.45f) * TreeStep;
			const float Py = Y + Rng.FRandRange(-0.45f, 0.45f) * TreeStep;
			const float Roll = Rng.FRand();
			const float Kind = Rng.FRand();
			if (!IsPlantable(Px, Py))
			{
				continue;
			}
			const float Meadow = WWCore::MeadowMask(Px * 0.01f, Py * 0.01f);
			const float Forest = WWCore::Fbm(Px / 9000.f, Py / 9000.f, NoiseSeed, 3);
			const float Density = FMath::Clamp((Forest - 0.28f) * 2.6f, 0.08f, 1.f) * (1.f - Meadow);
			if (Roll > Density * 0.9f)
			{
				if (Kind < 0.07f)
				{
					AddPlant(EWWSpecies::Bush, Px, Py, 0.7f, 1.5f);
				}
				continue;
			}
			const bool bHighGround = Terrain->GetHeightAt(Px, Py) > 3200.f;
			const bool bPine = bHighGround || Forest > 0.6f || Kind < 0.3f;
			AddPlant(bPine ? EWWSpecies::Pine : EWWSpecies::Oak, Px, Py, 0.7f, 1.4f);
		}
	}

	// Meadow pass: wildflowers.
	const float FlowerStep = 260.f;
	const float MeadowHalf = FMath::Min(Half, 13000.f);
	for (float Y = -MeadowHalf; Y < MeadowHalf; Y += FlowerStep)
	{
		for (float X = -MeadowHalf; X < MeadowHalf; X += FlowerStep)
		{
			const float Px = X + Rng.FRandRange(-0.5f, 0.5f) * FlowerStep;
			const float Py = Y + Rng.FRandRange(-0.5f, 0.5f) * FlowerStep;
			const float Roll = Rng.FRand();
			const float Meadow = WWCore::MeadowMask(Px * 0.01f, Py * 0.01f);
			if (Roll < Meadow * 0.3f && IsPlantable(Px, Py))
			{
				AddPlant(EWWSpecies::Wildflower, Px, Py, 0.7f, 1.6f);
			}
		}
	}

	for (int32 S = 0; S < NumSpecies(); ++S)
	{
		RebuildSpecies(S);
	}
}

int32 AWWVegetationManager::SeedPlants(const FVector& Center, float Radius, int32 Count, int32 Species, FRandomStream& Rng)
{
	if (!Terrain)
	{
		return 0;
	}

	int32 Planted = 0;
	for (int32 Attempt = 0; Attempt < Count; ++Attempt)
	{
		const float Angle = Rng.FRandRange(0.f, 2.f * PI);
		const float Dist = Radius * FMath::Sqrt(Rng.FRand());
		const float X = Center.X + FMath::Cos(Angle) * Dist;
		const float Y = Center.Y + FMath::Sin(Angle) * Dist;

		int32 Chosen = Species;
		if (Chosen < 0 || Chosen >= NumSpecies())
		{
			const float Roll = Rng.FRand();
			Chosen = Roll < 0.38f ? static_cast<int32>(EWWSpecies::Pine)
				: Roll < 0.72f ? static_cast<int32>(EWWSpecies::Oak)
				: Roll < 0.85f ? static_cast<int32>(EWWSpecies::Bush)
				: static_cast<int32>(EWWSpecies::Wildflower);
		}

		const FWWSpeciesDef& Def = GSpecies[Chosen];
		if (!IsPlantable(X, Y) || HasNeighbourWithin(X, Y, Def.Spacing))
		{
			continue;
		}

		FWWPlant Plant;
		Plant.Species = static_cast<uint8>(Chosen);
		Plant.Position = FVector2D(X, Y);
		Plant.Yaw = Rng.FRandRange(0.f, 360.f);
		Plant.MaxScale = Rng.FRandRange(0.75f, 1.4f);
		Plant.Growth = 0.f;
		Plants[Chosen].Add(Plant);

		FTransform Trunk, Canopy;
		MakeTransforms(Plant, Trunk, Canopy);
		TrunkMeshes[Chosen]->AddInstance(Trunk);
		CanopyMeshes[Chosen]->AddInstance(Canopy);
		++Planted;
	}
	return Planted;
}

void AWWVegetationManager::AccelerateGrowth(const FVector& Center, float Radius, float Amount)
{
	const FVector2D C(Center.X, Center.Y);
	const float R2 = Radius * Radius;
	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		TArray<FWWPlant>& List = Plants[S];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (List[I].Growth < 1.f && FVector2D::DistSquared(List[I].Position, C) <= R2)
			{
				List[I].Growth = FMath::Min(1.f, List[I].Growth + Amount);
				UpdateInstance(S, I);
			}
		}
	}
}

int32 AWWVegetationManager::RemovePlants(const FVector& Center, float Radius)
{
	const FVector2D C(Center.X, Center.Y);
	const float R2 = Radius * Radius;
	int32 Total = 0;
	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		const int32 Removed = Plants[S].RemoveAll([&C, R2](const FWWPlant& Plant)
		{
			return FVector2D::DistSquared(Plant.Position, C) <= R2;
		});
		if (Removed > 0)
		{
			RebuildSpecies(S);
			Total += Removed;
		}
	}
	return Total;
}

void AWWVegetationManager::ClearAll()
{
	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		Plants[S].Reset();
		RebuildSpecies(S);
	}
}

void AWWVegetationManager::GetAllPlants(TArray<FWWPlant>& Out) const
{
	Out.Reset(GetPlantCount());
	for (const TArray<FWWPlant>& List : Plants)
	{
		Out.Append(List);
	}
}

void AWWVegetationManager::SetAllPlants(const TArray<FWWPlant>& In)
{
	for (TArray<FWWPlant>& List : Plants)
	{
		List.Reset();
	}
	for (const FWWPlant& Plant : In)
	{
		if (Plant.Species < NumSpecies())
		{
			Plants[Plant.Species].Add(Plant);
		}
	}
	for (int32 S = 0; S < NumSpecies(); ++S)
	{
		RebuildSpecies(S);
	}
}

int32 AWWVegetationManager::GetPlantCount() const
{
	int32 Total = 0;
	for (const TArray<FWWPlant>& List : Plants)
	{
		Total += List.Num();
	}
	return Total;
}

bool AWWVegetationManager::IsPlantable(float X, float Y) const
{
	if (!Terrain || !Terrain->IsInside(X, Y, 300.f))
	{
		return false;
	}
	const float Height = Terrain->GetHeightAt(X, Y);
	return Height > Terrain->GetWaterLevel() + 40.f && Height < 8000.f && Terrain->GetNormalAt(X, Y).Z > 0.78f;
}

bool AWWVegetationManager::HasNeighbourWithin(float X, float Y, float Distance) const
{
	const FVector2D P(X, Y);
	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		// A plant needs room from its own kind and from anything bigger than it.
		const float Needed = FMath::Min(Distance, GSpecies[S].Spacing);
		const float Needed2 = Needed * Needed;
		for (const FWWPlant& Other : Plants[S])
		{
			if (FVector2D::DistSquared(Other.Position, P) < Needed2)
			{
				return true;
			}
		}
	}
	return false;
}

void AWWVegetationManager::MakeTransforms(const FWWPlant& Plant, FTransform& OutTrunk, FTransform& OutCanopy) const
{
	const FWWSpeciesDef& Def = GSpecies[FMath::Min<int32>(Plant.Species, NumSpecies() - 1)];
	const float Scale = Plant.MaxScale * FMath::Lerp(GSeedlingScale, 1.f, FMath::Clamp(Plant.Growth, 0.f, 1.f));
	const float Ground = Terrain ? Terrain->GetHeightAt(Plant.Position.X, Plant.Position.Y) : 0.f;
	const FQuat Rotation = FRotator(0.f, Plant.Yaw, 0.f).Quaternion();

	// Engine cylinder/cone/sphere are 100 units across and centred on their origin.
	// Trunks are sunk slightly so they stay rooted on slopes.
	const float TrunkHeight = Def.TrunkHeight * Scale + 40.f * Scale;
	OutTrunk = FTransform(Rotation,
		FVector(Plant.Position.X, Plant.Position.Y, Ground - 40.f * Scale + TrunkHeight * 0.5f),
		FVector(Def.TrunkDiameter * Scale / 100.f, Def.TrunkDiameter * Scale / 100.f, TrunkHeight / 100.f));
	OutCanopy = FTransform(Rotation,
		FVector(Plant.Position.X, Plant.Position.Y, Ground + Def.CanopyCenterZ * Scale),
		Def.CanopySize * Scale / 100.f);
}

void AWWVegetationManager::RebuildSpecies(int32 Species)
{
	if (!TrunkMeshes.IsValidIndex(Species) || !CanopyMeshes.IsValidIndex(Species))
	{
		return;
	}
	const TArray<FWWPlant>& List = Plants[Species];
	TArray<FTransform> Trunks, Canopies;
	Trunks.Reserve(List.Num());
	Canopies.Reserve(List.Num());
	for (const FWWPlant& Plant : List)
	{
		FTransform Trunk, Canopy;
		MakeTransforms(Plant, Trunk, Canopy);
		Trunks.Add(Trunk);
		Canopies.Add(Canopy);
	}
	TrunkMeshes[Species]->ClearInstances();
	CanopyMeshes[Species]->ClearInstances();
	if (List.Num() > 0)
	{
		TrunkMeshes[Species]->AddInstances(Trunks, false);
		CanopyMeshes[Species]->AddInstances(Canopies, false);
	}
}

void AWWVegetationManager::UpdateInstance(int32 Species, int32 Index)
{
	if (!TrunkMeshes.IsValidIndex(Species) || !Plants[Species].IsValidIndex(Index))
	{
		return;
	}
	FTransform Trunk, Canopy;
	MakeTransforms(Plants[Species][Index], Trunk, Canopy);
	TrunkMeshes[Species]->UpdateInstanceTransform(Index, Trunk, false, true, true);
	CanopyMeshes[Species]->UpdateInstanceTransform(Index, Canopy, false, true, true);
}

void AWWVegetationManager::HandleTerrainEdited(const FVector2D& Center, float Radius)
{
	// Keep plants rooted on sculpted ground.
	const float R2 = FMath::Square(Radius + 100.f);
	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		const TArray<FWWPlant>& List = Plants[S];
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (FVector2D::DistSquared(List[I].Position, Center) <= R2)
			{
				UpdateInstance(S, I);
			}
		}
	}
}

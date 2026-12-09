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
	// Name, TrunkCollision, CanopyCollision, Grows, MeshScale, TrunkHeight, TrunkDiameter, ConeCanopy, CanopySize, CanopyCenterZ, TrunkColor, CanopyColor, GrowSeconds, Spacing
	const FWWSpeciesDef GSpecies[] =
	{
		{ TEXT("Pine"),       true,  false, true,  1.0f, 520.f, 42.f, true,  FVector(430.f, 430.f, 950.f), 690.f, FLinearColor(0.085f, 0.055f, 0.035f), FLinearColor(0.020f, 0.070f, 0.030f), 240.f, 330.f },
		{ TEXT("Oak"),        true,  false, true,  1.8f, 360.f, 60.f, false, FVector(680.f, 680.f, 540.f), 560.f, FLinearColor(0.090f, 0.065f, 0.045f), FLinearColor(0.055f, 0.130f, 0.030f), 300.f, 420.f },
		{ TEXT("Bush"),       false, false, true,  1.0f, 30.f,  10.f, false, FVector(170.f, 170.f, 115.f), 50.f,  FLinearColor(0.080f, 0.060f, 0.040f), FLinearColor(0.045f, 0.110f, 0.035f), 90.f,  150.f },
		{ TEXT("Wildflower"), false, false, true,  1.6f, 26.f,  2.f,  false, FVector(13.f, 13.f, 10.f),    29.f,  FLinearColor(0.090f, 0.200f, 0.050f), FLinearColor(0.750f, 0.520f, 0.080f), 45.f,  45.f },
		{ TEXT("Boulder"),    false, true,  false, 1.4f, 4.f,   4.f,  false, FVector(230.f, 200.f, 150.f), 45.f,  FLinearColor(0.160f, 0.155f, 0.145f), FLinearColor(0.160f, 0.155f, 0.145f), 1.f,   380.f },
	};

	const float GSeedlingScale = 0.06f;

	/** Height of the stand-in shape, used to size collision to an imported mesh. */
	float StandInHeight(const FWWSpeciesDef& Def)
	{
		return Def.CanopyCenterZ + Def.CanopySize.Z * 0.5f;
	}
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

	VariantStart.Reset();
	for (int32 S = 0; S < NumSpecies(); ++S)
	{
		const FWWSpeciesDef& Def = GSpecies[S];

		// Imported meshes for this species, if any have been installed.
		VariantStart.Add(VariantMeshes.Num());
		TArray<UStaticMesh*> Imported;
		WWAssets::FindNatureMeshes(Def.Name, Imported);
		for (UStaticMesh* Mesh : Imported)
		{
			const FBoxSphereBounds Bounds = Mesh->GetBounds();
			if (Bounds.BoxExtent.Z < 0.5f)
			{
				continue;
			}
			UInstancedStaticMeshComponent* Visual = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Mesh_%s_%d"), Def.Name, VariantMeshes.Num()));
			Visual->SetupAttachment(GetRootComponent());
			Visual->SetStaticMesh(Mesh);
			Visual->SetCollisionProfileName(TEXT("NoCollision"));
			Visual->RegisterComponent();
			VariantMeshes.Add(Visual);
			VariantBase.Add(FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z));
			VariantHeight.Add(Bounds.BoxExtent.Z * 2.f);
		}
		const bool bRealistic = VariantMeshes.Num() > VariantStart[S];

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
		Canopy->SetCollisionProfileName(Def.bCanopyCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
		Canopy->RegisterComponent();
		CanopyMeshes.Add(Canopy);

		// With real meshes the shapes stay as invisible collision only.
		Trunk->SetVisibility(!bRealistic);
		Canopy->SetVisibility(!bRealistic);
	}
	VariantStart.Add(VariantMeshes.Num());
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

	// Boulders: on broken ground, thinning out into the meadow.
	const float RockStep = 1500.f;
	for (float Y = -Half; Y < Half; Y += RockStep)
	{
		for (float X = -Half; X < Half; X += RockStep)
		{
			const float Px = X + Rng.FRandRange(-0.5f, 0.5f) * RockStep;
			const float Py = Y + Rng.FRandRange(-0.5f, 0.5f) * RockStep;
			const float Roll = Rng.FRand();
			if (!IsPlantableFor(static_cast<int32>(EWWSpecies::Boulder), Px, Py))
			{
				continue;
			}
			const float Meadow = WWCore::MeadowMask(Px * 0.01f, Py * 0.01f);
			const float Rough = 1.f - Terrain->GetNormalAt(Px, Py).Z;
			if (Roll < (0.12f + Rough * 2.5f) * (1.f - Meadow * 0.85f))
			{
				AddPlant(EWWSpecies::Boulder, Px, Py, 0.6f, 1.8f);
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
		if (!IsPlantableFor(Chosen, X, Y) || HasNeighbourWithin(X, Y, Def.Spacing))
		{
			continue;
		}

		FWWPlant Plant;
		Plant.Species = static_cast<uint8>(Chosen);
		Plant.Position = FVector2D(X, Y);
		Plant.Yaw = Rng.FRandRange(0.f, 360.f);
		Plant.MaxScale = Rng.FRandRange(0.75f, 1.4f);
		Plant.Growth = Def.bGrows ? 0.f : 1.f;
		AddPlantInstance(Plant);
		Plants[Chosen].Add(Plant);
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

bool AWWVegetationManager::IsPlantableFor(int32 Species, float X, float Y) const
{
	if (Species != static_cast<int32>(EWWSpecies::Boulder))
	{
		return IsPlantable(X, Y);
	}
	// Rocks sit anywhere dry that is not a sheer face.
	return Terrain && Terrain->IsInside(X, Y, 300.f)
		&& Terrain->GetHeightAt(X, Y) > Terrain->GetWaterLevel() - 30.f
		&& Terrain->GetNormalAt(X, Y).Z > 0.55f;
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

int32 AWWVegetationManager::NumVariants(int32 Species) const
{
	return VariantStart.IsValidIndex(Species + 1) ? VariantStart[Species + 1] - VariantStart[Species] : 0;
}

int32 AWWVegetationManager::GetRealisticSpeciesCount() const
{
	int32 Count = 0;
	for (int32 S = 0; S < NumSpecies(); ++S)
	{
		Count += NumVariants(S) > 0 ? 1 : 0;
	}
	return Count;
}

int32 AWWVegetationManager::PickVariant(const FWWPlant& Plant) const
{
	// Chosen from the position so a plant keeps its look across saves.
	const int32 Count = NumVariants(Plant.Species);
	if (Count <= 0)
	{
		return 0;
	}
	const uint32 Hash = WWCore::Hash2(FMath::RoundToInt32(Plant.Position.X), FMath::RoundToInt32(Plant.Position.Y), 7717u);
	return static_cast<int32>(Hash % static_cast<uint32>(Count));
}

void AWWVegetationManager::MakeTransforms(const FWWPlant& Plant, FTransform& OutTrunk, FTransform& OutCanopy, FTransform& OutVisual) const
{
	const int32 Species = FMath::Min<int32>(Plant.Species, NumSpecies() - 1);
	const FWWSpeciesDef& Def = GSpecies[Species];
	const float Grown = Def.bGrows ? FMath::Lerp(GSeedlingScale, 1.f, FMath::Clamp(Plant.Growth, 0.f, 1.f)) : 1.f;
	float Scale = Plant.MaxScale * Grown;
	const float Ground = Terrain ? Terrain->GetHeightAt(Plant.Position.X, Plant.Position.Y) : 0.f;
	const FQuat Rotation = FRotator(0.f, Plant.Yaw, 0.f).Quaternion();
	const FVector Root(Plant.Position.X, Plant.Position.Y, Ground);

	OutVisual = FTransform::Identity;
	const int32 VariantIndex = VariantStart.IsValidIndex(Species) ? VariantStart[Species] + Plant.Variant : INDEX_NONE;
	if (NumVariants(Species) > 0 && VariantBase.IsValidIndex(VariantIndex))
	{
		// Place the imported mesh by the bottom-centre of its bounds, sunk a little so it roots on slopes,
		// and size the invisible collision shapes to match it.
		const float VisualScale = Scale * Def.MeshScale;
		const FVector Sink(0.f, 0.f, VariantHeight[VariantIndex] * VisualScale * 0.03f);
		OutVisual = FTransform(Rotation, Root - Sink - Rotation.RotateVector(VariantBase[VariantIndex] * VisualScale), FVector(VisualScale));
		Scale = VisualScale * VariantHeight[VariantIndex] / StandInHeight(Def);
	}

	// Engine cylinder/cone/sphere are 100 units across and centred on their origin.
	// Trunks are sunk slightly so they stay rooted on slopes.
	const float TrunkHeight = Def.TrunkHeight * Scale + 40.f * Scale;
	OutTrunk = FTransform(Rotation,
		Root + FVector(0.f, 0.f, -40.f * Scale + TrunkHeight * 0.5f),
		FVector(Def.TrunkDiameter * Scale / 100.f, Def.TrunkDiameter * Scale / 100.f, TrunkHeight / 100.f));
	OutCanopy = FTransform(Rotation, Root + FVector(0.f, 0.f, Def.CanopyCenterZ * Scale), Def.CanopySize * Scale / 100.f);
}

void AWWVegetationManager::AddPlantInstance(FWWPlant& Plant)
{
	const int32 Species = Plant.Species;
	if (!TrunkMeshes.IsValidIndex(Species))
	{
		return;
	}
	Plant.Variant = PickVariant(Plant);
	FTransform Trunk, Canopy, Visual;
	MakeTransforms(Plant, Trunk, Canopy, Visual);
	TrunkMeshes[Species]->AddInstance(Trunk);
	CanopyMeshes[Species]->AddInstance(Canopy);
	Plant.VisualIndex = INDEX_NONE;
	if (NumVariants(Species) > 0)
	{
		Plant.VisualIndex = VariantMeshes[VariantStart[Species] + Plant.Variant]->AddInstance(Visual);
	}
}

void AWWVegetationManager::RebuildSpecies(int32 Species)
{
	if (!TrunkMeshes.IsValidIndex(Species) || !CanopyMeshes.IsValidIndex(Species))
	{
		return;
	}
	TArray<FWWPlant>& List = Plants[Species];
	const int32 Variants = NumVariants(Species);

	TArray<FTransform> Trunks, Canopies;
	TArray<TArray<FTransform>> Visuals;
	Trunks.Reserve(List.Num());
	Canopies.Reserve(List.Num());
	Visuals.SetNum(Variants);
	for (FWWPlant& Plant : List)
	{
		Plant.Variant = PickVariant(Plant);
		FTransform Trunk, Canopy, Visual;
		MakeTransforms(Plant, Trunk, Canopy, Visual);
		Trunks.Add(Trunk);
		Canopies.Add(Canopy);
		Plant.VisualIndex = Variants > 0 ? Visuals[Plant.Variant].Add(Visual) : INDEX_NONE;
	}

	TrunkMeshes[Species]->ClearInstances();
	CanopyMeshes[Species]->ClearInstances();
	if (List.Num() > 0)
	{
		TrunkMeshes[Species]->AddInstances(Trunks, false);
		CanopyMeshes[Species]->AddInstances(Canopies, false);
	}
	for (int32 V = 0; V < Variants; ++V)
	{
		UInstancedStaticMeshComponent* Mesh = VariantMeshes[VariantStart[Species] + V];
		Mesh->ClearInstances();
		if (Visuals[V].Num() > 0)
		{
			Mesh->AddInstances(Visuals[V], false);
		}
	}
}

void AWWVegetationManager::UpdateInstance(int32 Species, int32 Index)
{
	if (!TrunkMeshes.IsValidIndex(Species) || !Plants[Species].IsValidIndex(Index))
	{
		return;
	}
	const FWWPlant& Plant = Plants[Species][Index];
	FTransform Trunk, Canopy, Visual;
	MakeTransforms(Plant, Trunk, Canopy, Visual);
	TrunkMeshes[Species]->UpdateInstanceTransform(Index, Trunk, false, true, true);
	CanopyMeshes[Species]->UpdateInstanceTransform(Index, Canopy, false, true, true);
	if (Plant.VisualIndex != INDEX_NONE && NumVariants(Species) > 0)
	{
		VariantMeshes[VariantStart[Species] + Plant.Variant]->UpdateInstanceTransform(Plant.VisualIndex, Visual, false, true, true);
	}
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

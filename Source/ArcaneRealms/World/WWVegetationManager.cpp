// Arcane Realms: The Worldweaver
#include "World/WWVegetationManager.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/WWEcology.h"
#include "Core/WWHeightField.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/WWGroundCover.h"
#include "World/WWTerrain.h"

namespace
{
	// Name, TrunkCollision, CanopyCollision, Grows, MeshScale, TrunkHeight, TrunkDiameter, ConeCanopy, CanopySize, CanopyCenterZ, TrunkColor, CanopyColor, GrowSeconds, Spacing, CullDistance, CastShadow
	const FWWSpeciesDef GSpecies[] =
	{
		{ TEXT("Pine"),       true,  false, true,  1.0f, 520.f, 42.f, true,  FVector(430.f, 430.f, 950.f), 690.f, FLinearColor(0.085f, 0.055f, 0.035f), FLinearColor(0.020f, 0.070f, 0.030f), 240.f, 330.f, 0.f,     true  },
		{ TEXT("Oak"),        true,  false, true,  1.8f, 360.f, 60.f, false, FVector(680.f, 680.f, 540.f), 560.f, FLinearColor(0.090f, 0.065f, 0.045f), FLinearColor(0.055f, 0.130f, 0.030f), 300.f, 420.f, 0.f,     true  },
		{ TEXT("Bush"),       false, false, true,  1.0f, 30.f,  10.f, false, FVector(170.f, 170.f, 115.f), 50.f,  FLinearColor(0.080f, 0.060f, 0.040f), FLinearColor(0.045f, 0.110f, 0.035f), 90.f,  150.f, 22000.f, true  },
		{ TEXT("Wildflower"), false, false, true,  1.6f, 26.f,  2.f,  false, FVector(13.f, 13.f, 10.f),    29.f,  FLinearColor(0.090f, 0.200f, 0.050f), FLinearColor(0.750f, 0.520f, 0.080f), 45.f,  45.f,  7000.f,  false },
		{ TEXT("Boulder"),    false, true,  false, 1.4f, 4.f,   4.f,  false, FVector(230.f, 200.f, 150.f), 45.f,  FLinearColor(0.160f, 0.155f, 0.145f), FLinearColor(0.160f, 0.155f, 0.145f), 1.f,   380.f, 0.f,     true  },
		{ TEXT("Grass"),      false, false, true,  1.0f, 10.f,  2.f,  false, FVector(80.f, 80.f, 45.f),    22.f,  FLinearColor(0.090f, 0.200f, 0.050f), FLinearColor(0.120f, 0.200f, 0.060f), 30.f,  60.f,  9000.f,  false },
		{ TEXT("Fern"),       false, false, true,  1.0f, 10.f,  4.f,  false, FVector(110.f, 110.f, 70.f),  35.f,  FLinearColor(0.060f, 0.120f, 0.040f), FLinearColor(0.050f, 0.150f, 0.040f), 60.f,  90.f,  9000.f,  false },
		{ TEXT("Deadwood"),   false, false, false, 1.0f, 30.f,  40.f, false, FVector(60.f, 60.f, 40.f),    20.f,  FLinearColor(0.110f, 0.090f, 0.070f), FLinearColor(0.110f, 0.090f, 0.070f), 1.f,   300.f, 18000.f, true  },
		{ TEXT("Litter"),     false, false, false, 1.0f, 4.f,   4.f,  false, FVector(90.f, 90.f, 10.f),    3.f,   FLinearColor(0.080f, 0.100f, 0.040f), FLinearColor(0.080f, 0.100f, 0.040f), 1.f,   120.f, 7000.f,  false },
	};
	static_assert(UE_ARRAY_COUNT(GSpecies) == static_cast<int32>(EWWSpecies::Count), "one definition per species");

	// Natural height range per species (cm, before the per-plant size). Imported pieces outside it are
	// scaled into it; pieces that would need more than five times their size (single blades of grass,
	// thumb-sized moss) are left out. 0 = take the meshes as they are.
	const FVector2f GHeightRange[] =
	{
		{ 0.f, 0.f },     // Pine
		{ 0.f, 0.f },     // Oak
		{ 90.f, 220.f },  // Bush
		{ 15.f, 45.f },   // Wildflower
		{ 0.f, 0.f },     // Boulder
		{ 28.f, 60.f },   // Grass
		{ 35.f, 95.f },   // Fern
		{ 0.f, 0.f },     // Deadwood
		{ 0.f, 0.f },     // Litter
	};
	static_assert(UE_ARRAY_COUNT(GHeightRange) == static_cast<int32>(EWWSpecies::Count), "one range per species");
	const float GMaxFit = 5.f;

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

	if (!GroundCover && GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GroundCover = GetWorld()->SpawnActor<AWWGroundCover>(AWWGroundCover::StaticClass(), FTransform::Identity, Params);
	}
	if (GroundCover)
	{
		GroundCover->Initialize(Terrain, 0);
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
			const float Height = Bounds.BoxExtent.Z * 2.f;
			const FVector2f Range = GHeightRange[S];
			float Fit = 1.f;
			if (Range.Y > 0.f)
			{
				Fit = FMath::Clamp(Height, Range.X, Range.Y) / Height;
				if (Fit > GMaxFit || FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 2.f < 3.f)
				{
					continue;
				}
			}
			UInstancedStaticMeshComponent* Visual = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Mesh_%s_%d"), Def.Name, VariantMeshes.Num()));
			Visual->SetupAttachment(GetRootComponent());
			Visual->SetStaticMesh(Mesh);
			Visual->SetCollisionProfileName(TEXT("NoCollision"));
			if (Def.CullDistance > 0.f)
			{
				// Ground cover fades out over the last quarter of its range; the ground texture carries on.
				Visual->SetCullDistances(static_cast<int32>(Def.CullDistance * 0.75f), static_cast<int32>(Def.CullDistance));
			}
			Visual->SetCastShadow(Def.bCastShadow);
			// Wind sway (World Position Offset, see MF_WW_Wind) only on living plants and only near the
			// camera: further away the motion is too small to see and only costs time.
			const EWWSpecies Kind = static_cast<EWWSpecies>(S);
			const bool bSways = Kind == EWWSpecies::Pine || Kind == EWWSpecies::Oak || Kind == EWWSpecies::Bush
				|| Kind == EWWSpecies::Wildflower || Kind == EWWSpecies::Grass || Kind == EWWSpecies::Fern;
			Visual->bEvaluateWorldPositionOffset = bSways;
			Visual->WorldPositionOffsetDisableDistance = (Kind == EWWSpecies::Pine || Kind == EWWSpecies::Oak) ? 7000 : 4000;
			// The sway is a few centimetres: cached shadows that ignore it look the same and spare the
			// virtual shadow maps a full redraw of every tree each frame.
			Visual->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid;
			Visual->RegisterComponent();
			VariantMeshes.Add(Visual);
			VariantBase.Add(FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z));
			VariantHeight.Add(Bounds.BoxExtent.Z * 2.f);
			VariantFit.Add(Fit);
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

	if (GroundCover)
	{
		GroundCover->Initialize(Terrain, Seed);
	}
	FRandomStream Rng(Seed * 7919 + 13);
	const float Half = Terrain->GetHalfExtent() - 400.f;
	const uint32 EcoSeed = static_cast<uint32>(Seed);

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

	// Scatter over a square: one candidate per cell, anywhere in its cell, kept by a chance read from
	// the ground there (the same ecology paints the ground layers, see WWEcology.h). Cells are small
	// against the patterns that decide density, so no grid shows.
	auto Scatter = [&](float Extent, float Step, TFunctionRef<void(float, float, const WWCore::FSite&, float)> Visit)
	{
		for (float Y = -Extent; Y < Extent; Y += Step)
		{
			for (float X = -Extent; X < Extent; X += Step)
			{
				const float Px = X + Rng.FRand() * Step;
				const float Py = Y + Rng.FRand() * Step;
				const float Roll = Rng.FRand();
				if (!Terrain->IsInside(Px, Py, 300.f))
				{
					continue;
				}
				WWCore::FSite Site;
				Site.Xm = Px * 0.01f;
				Site.Ym = Py * 0.01f;
				Terrain->GetSite(Px, Py, Site.AboveWater, Site.Slope, Site.Wetness, Site.Sun);
				Visit(Px, Py, Site, Roll);
			}
		}
	};

	// Trees: woods with clearings; conifers high, dry and shaded, broadleaf in the warm, damp valley.
	// Young trees crowd the woodland edge.
	Scatter(Half, 560.f, [&](float X, float Y, const WWCore::FSite& S, float Roll)
	{
		const float Forest = WWCore::ForestDensity(S, EcoSeed);
		if (Roll > Forest * 0.88f || !IsPlantable(X, Y))
		{
			return;
		}
		const bool bPine = Rng.FRand() < WWCore::ConiferShare(S, EcoSeed);
		const float Edge = 1.f - FMath::SmoothStep(0.25f, 0.7f, Forest);
		const float Big = FMath::Lerp(1.45f, 0.85f, Edge);
		AddPlant(bPine ? EWWSpecies::Pine : EWWSpecies::Oak, X, Y, Big * 0.55f, Big);
	});

	// Shrubs along the woodland edge and in the open wood; ferns and nettles on damp, shaded ground.
	Scatter(Half, 330.f, [&](float X, float Y, const WWCore::FSite& S, float Roll)
	{
		if (!IsPlantable(X, Y))
		{
			return;
		}
		const float Forest = WWCore::ForestDensity(S, EcoSeed);
		const float Edge = Forest * (1.f - Forest) * 4.f;
		const float Damp = FMath::Clamp(S.Wetness * 0.8f + (1.f - S.Sun) * 0.6f, 0.f, 1.f);
		const float ShrubChance = 0.22f * Edge + 0.05f * Forest;
		const float FernChance = (0.12f + 0.4f * Damp) * FMath::SmoothStep(0.2f, 0.6f, Forest);
		if (Roll < ShrubChance)
		{
			AddPlant(EWWSpecies::Bush, X, Y, 0.7f, 1.5f);
		}
		else if (Roll < ShrubChance + FernChance)
		{
			AddPlant(EWWSpecies::Fern, X, Y, 0.7f, 1.4f);
		}
	});

	// Fallen trunks, stumps and branches in the wood; moss cushions and roots on its floor.
	Scatter(Half, 900.f, [&](float X, float Y, const WWCore::FSite& S, float Roll)
	{
		if (Roll < 0.28f * WWCore::ForestDensity(S, EcoSeed) && IsPlantable(X, Y))
		{
			AddPlant(EWWSpecies::Deadwood, X, Y, 0.8f, 1.3f);
		}
	});
	Scatter(Half, 520.f, [&](float X, float Y, const WWCore::FSite& S, float Roll)
	{
		if (Roll < 0.35f * WWCore::ForestDensity(S, EcoSeed) * (0.6f + 0.6f * S.Wetness) && IsPlantable(X, Y))
		{
			AddPlant(EWWSpecies::Litter, X, Y, 0.8f, 1.5f);
		}
	});

	// Grass is not scattered here: AWWGroundCover grows it densely around the camera from the same
	// ground layers, and keeps the save small. Wildflowers stay real plants.
	const float GrassHalf = FMath::Min(Half, 32000.f);

	// Wildflowers in sunny patches of the meadow.
	Scatter(GrassHalf, 300.f, [&](float X, float Y, const WWCore::FSite& S, float Roll)
	{
		const WWCore::FGroundLayers L = WWCore::GroundLayers(S, EcoSeed);
		const float Patch = FMath::SmoothStep(0.15f, 0.55f, WWCore::GradientFbm(S.Xm / 30.f, S.Ym / 30.f, EcoSeed + 611u, 3));
		if (Roll < L.Meadow * Patch * S.Sun * 0.5f && IsPlantable(X, Y))
		{
			AddPlant(EWWSpecies::Wildflower, X, Y, 0.7f, 1.6f);
		}
	});

	// Boulders: where loose stone gathers below crags and in the wood, rarely in the open meadow.
	// Not up on the high faces, where they would only read as dark specks.
	Scatter(Half, 1300.f, [&](float X, float Y, const WWCore::FSite& S, float Roll)
	{
		if (!IsPlantableFor(static_cast<int32>(EWWSpecies::Boulder), X, Y) || S.AboveWater > 130.f)
		{
			return;
		}
		const WWCore::FGroundLayers L = WWCore::GroundLayers(S, EcoSeed);
		const float Chance = 0.03f + 0.45f * L.Scree + 0.12f * WWCore::ForestDensity(S, EcoSeed) - 0.03f * L.Meadow;
		if (Roll < Chance)
		{
			AddPlant(EWWSpecies::Boulder, X, Y, 0.5f, 1.7f);
		}
	});

	UE_LOG(LogTemp, Display, TEXT("Vegetation: %d plants (pine %d, oak %d, bush %d, fern %d, grass %d, flower %d, deadwood %d, litter %d, boulder %d)"),
		GetPlantCount(), Plants[0].Num(), Plants[1].Num(), Plants[2].Num(), Plants[6].Num(), Plants[5].Num(), Plants[3].Num(),
		Plants[7].Num(), Plants[8].Num(), Plants[4].Num());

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
			// Mixed growth: what suits the spot (conifers up high and in the shade, ferns where it is damp).
			WWCore::FSite Site;
			Site.Xm = X * 0.01f;
			Site.Ym = Y * 0.01f;
			Terrain->GetSite(X, Y, Site.AboveWater, Site.Slope, Site.Wetness, Site.Sun);
			const float Roll = Rng.FRand();
			const bool bPine = Rng.FRand() < WWCore::ConiferShare(Site, 0u);
			const float Damp = FMath::Clamp(Site.Wetness + (1.f - Site.Sun) * 0.5f, 0.f, 1.f);
			Chosen = Roll < 0.50f ? static_cast<int32>(bPine ? EWWSpecies::Pine : EWWSpecies::Oak)
				: Roll < 0.62f ? static_cast<int32>(EWWSpecies::Bush)
				: Roll < 0.66f + 0.12f * Damp ? static_cast<int32>(EWWSpecies::Fern)
				: Roll < 0.90f ? static_cast<int32>(EWWSpecies::Grass)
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
	if (GroundCover)
	{
		GroundCover->RenewCircle(C, Radius);
	}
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
	if (GroundCover)
	{
		GroundCover->ClearCircle(C, Radius);
	}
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

void AWWVegetationManager::GetGroundCleared(TArray<FVector4f>& Out) const
{
	Out = GroundCover ? GroundCover->GetCleared() : TArray<FVector4f>();
}

void AWWVegetationManager::SetGroundCleared(const TArray<FVector4f>& In)
{
	if (GroundCover)
	{
		GroundCover->SetCleared(In);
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
	// The ground under the grass may have changed with the loaded world: grow it afresh.
	if (GroundCover)
	{
		GroundCover->ResetAll();
	}
}

bool AWWVegetationManager::FindGatherablePlant(const FVector2D& At, int32& OutSpecies, int32& OutIndex) const
{
	// Trees are reached at their trunk, a little way from their centre; small plants are looked for round the
	// point on the ground the wizard is looking at.
	OutSpecies = INDEX_NONE;
	OutIndex = INDEX_NONE;
	float Best = TNumericLimits<float>::Max();
	for (int32 S = 0; S < Plants.Num(); ++S)
	{
		if (S == static_cast<int32>(EWWSpecies::Grass) || S == static_cast<int32>(EWWSpecies::Litter))
		{
			continue;
		}
		const bool bTree = S == static_cast<int32>(EWWSpecies::Pine) || S == static_cast<int32>(EWWSpecies::Oak);
		const bool bBig = bTree || S == static_cast<int32>(EWWSpecies::Boulder) || S == static_cast<int32>(EWWSpecies::Deadwood);
		const float Reach = bBig ? 260.f : 130.f;
		for (int32 I = 0; I < Plants[S].Num(); ++I)
		{
			const FWWPlant& Plant = Plants[S][I];
			const float D = FVector2D::Distance(Plant.Position, At);
			const float Within = Reach * (bBig ? FMath::Max(0.5f, Plant.MaxScale * Plant.Growth) : 1.f);
			if (D < Within && D / Within < Best)
			{
				Best = D / Within;
				OutSpecies = S;
				OutIndex = I;
			}
		}
	}
	return OutSpecies != INDEX_NONE;
}

const FWWPlant* AWWVegetationManager::GetPlant(int32 Species, int32 Index) const
{
	return Plants.IsValidIndex(Species) && Plants[Species].IsValidIndex(Index) ? &Plants[Species][Index] : nullptr;
}

void AWWVegetationManager::SetHarvested(int32 Species, int32 Index, float WorldHours)
{
	if (Plants.IsValidIndex(Species) && Plants[Species].IsValidIndex(Index))
	{
		Plants[Species][Index].HarvestedAt = WorldHours;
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
	if (!Terrain || !Terrain->IsInside(X, Y, 300.f) || Terrain->IsHoleAt(X, Y))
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
	return Terrain && Terrain->IsInside(X, Y, 300.f) && !Terrain->IsHoleAt(X, Y)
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
		const float VisualScale = Scale * Def.MeshScale * VariantFit[VariantIndex];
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

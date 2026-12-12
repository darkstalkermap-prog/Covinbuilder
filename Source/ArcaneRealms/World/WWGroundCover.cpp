// Arcane Realms: The Worldweaver
#include "World/WWGroundCover.h"

#include "Building/WWBuildPiece.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/WWEcology.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/WWAssets.h"
#include "Game/WWGraphics.h"
#include "Kismet/GameplayStatics.h"
#include "World/WWTerrain.h"

namespace
{
	const float GTileCm = 1600.f;      // tile edge
	const int32 GTileReach = 3;        // tiles kept on each side of the camera's tile (7 x 7)
	// Candidate spacing and fade-out distance come from the graphics preset (WWGraphics); Epic is
	// one candidate every 24 cm, fading out between 36 and 48 m where the ground's texture carries on.
	const int32 GMaxMeshes = 6;        // the fullest clumps of the pack
	const int32 GTilesPerTick = 3;     // spread refilling over frames
	const float GClumpMin = 30.f, GClumpMax = 58.f;   // natural clump height range (cm)
	const int32 GLayerSamples = 9;     // ground layers read on a 9 x 9 grid per tile (2 m apart)
}

AWWGroundCover::AWWGroundCover()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AWWGroundCover::Initialize(AWWTerrain* InTerrain, int32 InSeed)
{
	Terrain = InTerrain;
	Seed = InSeed;
	ResetAll();
	if (Meshes.Num() == 0)
	{
		LoadMeshes();
	}
	if (Terrain && !Terrain->OnTerrainEdited.IsBoundToObject(this))
	{
		Terrain->OnTerrainEdited.AddUObject(this, &AWWGroundCover::Refresh);
	}
	if (!GraphicsHandle.IsValid())
	{
		// A new preset changes density and reach: refill every tile with the new settings.
		GraphicsHandle = WWGraphics::OnChanged().AddWeakLambda(this, [this]()
		{
			for (auto& Pair : Active)
			{
				for (UInstancedStaticMeshComponent* Part : Pair.Value.Parts)
				{
					const float Reach = WWGraphics::GroundCoverReach();
					Part->SetCullDistances(static_cast<int32>(Reach * 0.75f), static_cast<int32>(Reach));
				}
				Dirty.AddUnique(Pair.Key);
			}
		});
	}
	// A new world: every tile is filled afresh.
	TArray<FIntPoint> Keys;
	Active.GetKeys(Keys);
	Dirty = Keys;
	Cleared.Reset();
}

void AWWGroundCover::LoadMeshes()
{
	TArray<UStaticMesh*> Found;
	WWAssets::FindNatureMeshes(TEXT("Grass"), Found);

	// The fullest clumps (largest footprint) carry a meadow; single blades and flattened tufts do not.
	struct FCandidate { UStaticMesh* Mesh; float Area; FBoxSphereBounds Bounds; };
	TArray<FCandidate> Candidates;
	for (UStaticMesh* Mesh : Found)
	{
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		const float Height = Bounds.BoxExtent.Z * 2.f;
		const float Area = Bounds.BoxExtent.X * Bounds.BoxExtent.Y * 4.f;
		if (Height < 6.f || FMath::Min(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 2.f < 4.f)
		{
			continue;
		}
		Candidates.Add({ Mesh, Area / FMath::Square(FMath::Clamp(Height, GClumpMin, GClumpMax) / Height), Bounds });
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Area > B.Area; });
	for (int32 I = 0; I < FMath::Min(GMaxMeshes, Candidates.Num()); ++I)
	{
		const FBoxSphereBounds& Bounds = Candidates[I].Bounds;
		const float Height = Bounds.BoxExtent.Z * 2.f;
		Meshes.Add(Candidates[I].Mesh);
		MeshBase.Add(FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - Bounds.BoxExtent.Z));
		MeshFit.Add(FMath::Clamp(Height, GClumpMin, GClumpMax) / Height);
	}
	for (UStaticMesh* Mesh : Meshes)
	{
		UE_LOG(LogTemp, Display, TEXT("Ground cover mesh: %s"), *Mesh->GetName());
	}
}

void AWWGroundCover::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Terrain || Meshes.Num() == 0)
	{
		return;
	}
	APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!CameraManager)
	{
		return;
	}

	// New buildings (placed or loaded) keep their ground bare: refill everything when they change.
	BuildingCheck += DeltaSeconds;
	if (BuildingCheck > 1.f || KnownBuildings < 0)
	{
		BuildingCheck = 0.f;
		const int32 Count = CountBuildings();
		if (Count != KnownBuildings)
		{
			KnownBuildings = Count;
			TArray<FIntPoint> Keys;
			Active.GetKeys(Keys);
			for (const FIntPoint& Key : Keys)
			{
				Dirty.AddUnique(Key);
			}
		}
	}
	UpdateTiles(CameraManager->GetCameraLocation());
}

void AWWGroundCover::UpdateTiles(const FVector& Camera)
{
	const FIntPoint Here(FMath::FloorToInt32(Camera.X / GTileCm), FMath::FloorToInt32(Camera.Y / GTileCm));
	if (Here != CameraTile)
	{
		CameraTile = Here;
		// Release tiles that fell out of reach.
		for (auto It = Active.CreateIterator(); It; ++It)
		{
			const FIntPoint D = It.Key() - Here;
			if (FMath::Abs(D.X) > GTileReach || FMath::Abs(D.Y) > GTileReach)
			{
				ReleaseParts(It.Value().Parts);
				Dirty.Remove(It.Key());
				It.RemoveCurrent();
			}
		}
		// Queue new ones, nearest first.
		for (int32 Ring = 0; Ring <= GTileReach; ++Ring)
		{
			for (int32 Y = -Ring; Y <= Ring; ++Y)
			{
				for (int32 X = -Ring; X <= Ring; ++X)
				{
					if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) != Ring)
					{
						continue;
					}
					const FIntPoint Key = Here + FIntPoint(X, Y);
					if (!Active.Contains(Key))
					{
						Active.Add(Key);
						Dirty.AddUnique(Key);
					}
				}
			}
		}
	}

	// Fill a few queued tiles each frame (nearest to the camera first).
	Dirty.Sort([Here](const FIntPoint& A, const FIntPoint& B)
	{
		return (A - Here).SizeSquared() < (B - Here).SizeSquared();
	});
	const int32 Count = FMath::Min(GTilesPerTick, Dirty.Num());
	for (int32 I = 0; I < Count; ++I)
	{
		if (FTile* Tile = Active.Find(Dirty[I]))
		{
			FillTile(Dirty[I], *Tile);
		}
	}
	Dirty.RemoveAt(0, Count);
}

void AWWGroundCover::FillTile(const FIntPoint& Key, FTile& Tile)
{
	if (Tile.Parts.Num() == 0)
	{
		Tile.Parts = TakeParts();
	}
	TArray<TArray<FTransform>> Placed;
	Placed.SetNum(Meshes.Num());

	const float X0 = Key.X * GTileCm, Y0 = Key.Y * GTileCm;
	const uint32 EcoSeed = static_cast<uint32>(Seed);
	if (Terrain->IsInside(X0 + GTileCm * 0.5f, Y0 + GTileCm * 0.5f, -GTileCm))
	{
		// How much grass the ground carries, read on a coarse grid and blended between: the ecology
		// is too costly to read for every clump.
		float Chance[GLayerSamples][GLayerSamples];
		const float SampleStep = GTileCm / (GLayerSamples - 1);
		for (int32 J = 0; J < GLayerSamples; ++J)
		{
			for (int32 I = 0; I < GLayerSamples; ++I)
			{
				const float X = X0 + I * SampleStep, Y = Y0 + J * SampleStep;
				Chance[J][I] = 0.f;
				if (!Terrain->IsInside(X, Y, 100.f))
				{
					continue;
				}
				WWCore::FSite Site;
				Site.Xm = X * 0.01f;
				Site.Ym = Y * 0.01f;
				Terrain->GetSite(X, Y, Site.AboveWater, Site.Slope, Site.Wetness, Site.Sun);
				const WWCore::FGroundLayers L = WWCore::GroundLayers(Site, EcoSeed);
				// Drifts: thick swathes and thinner patches over tens of metres.
				const float Drift = 0.5f + 0.5f * WWCore::GradientFbm(Site.Xm / 16.f, Site.Ym / 16.f, EcoSeed + 701u, 2);
				const float Open = L.Meadow * (1.f - L.Rock) * (1.f - L.Sediment) * (1.f - L.Snow) * (1.f - 0.7f * L.Mud);
				Chance[J][I] = FMath::Clamp(Open * FMath::Lerp(0.35f, 1.05f, Drift), 0.f, 1.f);
			}
		}

		TArray<FBox2D> Buildings;
		CollectBuildings(FBox2D(FVector2D(X0, Y0), FVector2D(X0 + GTileCm, Y0 + GTileCm)), Buildings);

		FRandomStream Rng(HashCombine(GetTypeHash(Key), static_cast<uint32>(Seed) * 2654435761u));
		const int32 Cells = FMath::RoundToInt32(GTileCm / WWGraphics::GroundCoverCell());
		const float WaterLevel = Terrain->GetWaterLevel();
		for (int32 CY = 0; CY < Cells; ++CY)
		{
			for (int32 CX = 0; CX < Cells; ++CX)
			{
				const float U = (CX + Rng.FRand()) / Cells, V = (CY + Rng.FRand()) / Cells;
				const float Roll = Rng.FRand();
				const float Yaw = Rng.FRandRange(0.f, 360.f);
				const float Size = Rng.FRandRange(0.65f, 1.35f);
				// The pack's fullest clumps (first in the list) make up most of the sward.
				const int32 MeshIndex = FMath::Min(Meshes.Num() - 1, FMath::FloorToInt32(FMath::Square(Rng.FRand()) * Meshes.Num()));

				const float GX = U * (GLayerSamples - 1), GY = V * (GLayerSamples - 1);
				const int32 IX = FMath::Min(FMath::FloorToInt32(GX), GLayerSamples - 2), IY = FMath::Min(FMath::FloorToInt32(GY), GLayerSamples - 2);
				const float FX = GX - IX, FY = GY - IY;
				const float C = FMath::Lerp(FMath::Lerp(Chance[IY][IX], Chance[IY][IX + 1], FX), FMath::Lerp(Chance[IY + 1][IX], Chance[IY + 1][IX + 1], FX), FY);
				if (Roll >= C)
				{
					continue;
				}
				const float X = X0 + U * GTileCm, Y = Y0 + V * GTileCm;
				const float Ground = Terrain->GetHeightAt(X, Y);
				if (Ground < WaterLevel + 25.f || IsCleared(X, Y) || Terrain->IsHoleAt(X, Y))
				{
					continue;
				}
				bool bUnderBuilding = false;
				for (const FBox2D& Box : Buildings)
				{
					if (Box.IsInside(FVector2D(X, Y)))
					{
						bUnderBuilding = true;
						break;
					}
				}
				if (bUnderBuilding)
				{
					continue;
				}
				// Clumps lean a little with the slope and sink a couple of centimetres so they root.
				const float Scale = Size * MeshFit[MeshIndex];
				const FQuat Rotation = FRotator(0.f, Yaw, 0.f).Quaternion();
				const FVector Root(X, Y, Ground - 2.f);
				Placed[MeshIndex].Add(FTransform(Rotation, Root - Rotation.RotateVector(MeshBase[MeshIndex] * Scale), FVector(Scale)));
			}
		}
	}

	for (int32 M = 0; M < Meshes.Num(); ++M)
	{
		UInstancedStaticMeshComponent* Part = Tile.Parts[M];
		Part->ClearInstances();
		if (Placed[M].Num() > 0)
		{
			Part->AddInstances(Placed[M], false, false, false);
		}
	}
}

TArray<UInstancedStaticMeshComponent*> AWWGroundCover::TakeParts()
{
	if (FreeParts.Num() > 0)
	{
		return FreeParts.Pop(EAllowShrinking::No);
	}
	TArray<UInstancedStaticMeshComponent*> Parts;
	for (int32 M = 0; M < Meshes.Num(); ++M)
	{
		UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(GetRootComponent());
		Part->SetStaticMesh(Meshes[M]);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);   // contact shadows ground the clumps; shadow maps would cost a lot
		Part->SetCullDistances(static_cast<int32>(WWGraphics::GroundCoverReach() * 0.75f), static_cast<int32>(WWGraphics::GroundCoverReach()));
		Part->SetCanEverAffectNavigation(false);
		Part->WorldPositionOffsetDisableDistance = static_cast<int32>(WWGraphics::GroundCoverReach() * 0.75f);
		Part->RegisterComponent();
		Parts.Add(Part);
		AllParts.Add(Part);
	}
	return Parts;
}

void AWWGroundCover::ReleaseParts(TArray<UInstancedStaticMeshComponent*>& Parts)
{
	for (UInstancedStaticMeshComponent* Part : Parts)
	{
		Part->ClearInstances();
	}
	if (Parts.Num() > 0)
	{
		FreeParts.Add(Parts);
	}
	Parts.Reset();
}

bool AWWGroundCover::IsCleared(float X, float Y) const
{
	bool bCleared = false;
	for (const FVector4f& C : Cleared)
	{
		if (FMath::Square(X - C.X) + FMath::Square(Y - C.Y) <= FMath::Square(C.Z))
		{
			bCleared = C.W > 0.5f;
		}
	}
	return bCleared;
}

void AWWGroundCover::ClearCircle(const FVector2D& Center, float Radius)
{
	Cleared.Add(FVector4f(Center.X, Center.Y, Radius, 1.f));
	Refresh(Center, Radius);
}

void AWWGroundCover::RenewCircle(const FVector2D& Center, float Radius)
{
	// Drop clearings the circle swallows whole; otherwise record the renewal on top.
	const int32 Before = Cleared.Num();
	Cleared.RemoveAll([&](const FVector4f& C)
	{
		return FVector2D::Distance(FVector2D(C.X, C.Y), Center) + C.Z <= Radius;
	});
	if (Cleared.Num() > 0)
	{
		Cleared.Add(FVector4f(Center.X, Center.Y, Radius, 0.f));
	}
	if (Cleared.Num() != Before)
	{
		Refresh(Center, Radius);
	}
}

void AWWGroundCover::Refresh(const FVector2D& Center, float Radius)
{
	const int32 MinX = FMath::FloorToInt32((Center.X - Radius) / GTileCm), MaxX = FMath::FloorToInt32((Center.X + Radius) / GTileCm);
	const int32 MinY = FMath::FloorToInt32((Center.Y - Radius) / GTileCm), MaxY = FMath::FloorToInt32((Center.Y + Radius) / GTileCm);
	for (int32 Y = MinY; Y <= MaxY; ++Y)
	{
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			if (Active.Contains(FIntPoint(X, Y)))
			{
				Dirty.AddUnique(FIntPoint(X, Y));
			}
		}
	}
}

void AWWGroundCover::CollectBuildings(const FBox2D& Area, TArray<FBox2D>& Out) const
{
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		const FBox Bounds = It->GetComponentsBoundingBox(false);
		const FBox2D Box(FVector2D(Bounds.Min.X - 15.f, Bounds.Min.Y - 15.f), FVector2D(Bounds.Max.X + 15.f, Bounds.Max.Y + 15.f));
		if (Box.Intersect(Area))
		{
			Out.Add(Box);
		}
	}
}

int32 AWWGroundCover::CountBuildings() const
{
	int32 Count = 0;
	for (TActorIterator<AWWBuildPiece> It(GetWorld()); It; ++It)
	{
		++Count;
	}
	return Count;
}

int32 AWWGroundCover::GetInstanceCount() const
{
	int32 Total = 0;
	for (const auto& Pair : Active)
	{
		for (const UInstancedStaticMeshComponent* Part : Pair.Value.Parts)
		{
			Total += Part->GetInstanceCount();
		}
	}
	return Total;
}

void AWWGroundCover::EndPlay(const EEndPlayReason::Type Reason)
{
	WWGraphics::OnChanged().Remove(GraphicsHandle);
	GraphicsHandle.Reset();
	Super::EndPlay(Reason);
}

void AWWGroundCover::SetCleared(const TArray<FVector4f>& In)
{
	ResetAll();
	Cleared = In;
}

void AWWGroundCover::ResetAll()
{
	Cleared.Reset();
	KnownBuildings = -1;
	for (auto& Pair : Active)
	{
		Dirty.AddUnique(Pair.Key);
	}
}

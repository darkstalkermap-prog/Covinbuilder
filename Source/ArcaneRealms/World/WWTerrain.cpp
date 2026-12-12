// Arcane Realms: The Worldweaver
#include "World/WWTerrain.h"

#include "ArcaneRealms.h"
#include "Components/StaticMeshComponent.h"
#include "Core/WWEcology.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const int32 GChunkCells = 32;
	// Horizon ring: out to this distance from the centre (cm), in cells of this size.
	const float GHorizonReach = 420000.f;
	const float GHorizonCell = 2560.f;
	// Seconds of stillness after a sculpt edit before water flow (wetness) is recomputed.
	const float GWetnessDelay = 0.8f;
}

AWWTerrain::AWWTerrain()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Water = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(Root);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);

	Horizon = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Horizon"));
	Horizon->SetupAttachment(Root);
	Horizon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Horizon->bUseAsyncCooking = true;
}

void AWWTerrain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (WetnessDelay < 0.f)
	{
		return;
	}
	WetnessDelay -= DeltaSeconds;
	if (WetnessDelay <= 0.f)
	{
		WetnessDelay = -1.f;
		RecomputeWetness();
		for (const int32 Chunk : ChunksAwaitingWetness)
		{
			BuildChunk(Chunk % ChunksPerSide, Chunk / ChunksPerSide);
		}
		ChunksAwaitingWetness.Reset();
	}
}

void AWWTerrain::RecomputeWetness()
{
	WWCore::ComputeWetness(Field.Data(), Field.GetResolution(), Field.GetWaterLevel(), Wetness);
}

float AWWTerrain::GetWetnessAt(float X, float Y) const
{
	const int32 Res = Field.GetResolution();
	if (Wetness.size() != static_cast<size_t>(Res) * Res || Res < 2)
	{
		return 0.f;
	}
	const float Max = static_cast<float>(Res - 1);
	const float Gx = FMath::Clamp(Field.WorldToGrid(X), 0.f, Max), Gy = FMath::Clamp(Field.WorldToGrid(Y), 0.f, Max);
	const int32 Ix = FMath::Min(static_cast<int32>(Gx), Res - 2), Iy = FMath::Min(static_cast<int32>(Gy), Res - 2);
	const float Tx = Gx - Ix, Ty = Gy - Iy;
	auto W = [this, Res](int32 Cx, int32 Cy) { return Wetness[static_cast<size_t>(Cy) * Res + Cx]; };
	return FMath::Lerp(FMath::Lerp(W(Ix, Iy), W(Ix + 1, Iy), Tx), FMath::Lerp(W(Ix, Iy + 1), W(Ix + 1, Iy + 1), Tx), Ty);
}

void AWWTerrain::GetSite(float X, float Y, float& OutAboveWaterM, float& OutSlope, float& OutWetness, float& OutSun) const
{
	const FVector N = GetNormalAt(X, Y);
	OutAboveWaterM = (GetHeightAt(X, Y) - GetWaterLevel()) * 0.01f;
	OutSlope = 1.f - static_cast<float>(N.Z);
	OutWetness = GetWetnessAt(X, Y);
	OutSun = WWCore::SunExposure(static_cast<float>(N.X), static_cast<float>(N.Y), static_cast<float>(N.Z));
}

void AWWTerrain::GenerateFromSeed(int32 InSeed)
{
	Seed = InSeed;
	WWCore::FWorldGenParams Params;
	Params.Seed = static_cast<uint32>(InSeed);
	Field.Generate(Params);
	RebuildAllChunks();
}

bool AWWTerrain::LoadHeights(int32 InSeed, int32 InResolution, float InCellSize, const TArray<float>& InHeights)
{
	if (InResolution < 2 || InCellSize <= 0.f || InHeights.Num() != InResolution * InResolution || (InResolution - 1) % GChunkCells != 0)
	{
		UE_LOG(LogArcane, Warning, TEXT("Terrain save data rejected (resolution %d, %d samples)."), InResolution, InHeights.Num());
		return false;
	}
	Seed = InSeed;
	Field.Init(InResolution, InCellSize, 0.f);
	FMemory::Memcpy(Field.Data().data(), InHeights.GetData(), sizeof(float) * InHeights.Num());
	RebuildAllChunks();
	return true;
}

void AWWTerrain::GetHeights(TArray<float>& OutHeights) const
{
	const std::vector<float>& Data = Field.Data();
	OutHeights.SetNumUninitialized(static_cast<int32>(Data.size()));
	if (!Data.empty())
	{
		FMemory::Memcpy(OutHeights.GetData(), Data.data(), sizeof(float) * Data.size());
	}
}

FVector AWWTerrain::GetNormalAt(float X, float Y) const
{
	float Nx, Ny, Nz;
	Field.NormalAt(X, Y, Nx, Ny, Nz);
	return FVector(Nx, Ny, Nz);
}

bool AWWTerrain::IsInside(float X, float Y, float Margin) const
{
	const float Limit = GetHalfExtent() - Margin;
	return FMath::Abs(X) <= Limit && FMath::Abs(Y) <= Limit;
}

EWWSurface AWWTerrain::GetSurfaceAt(float X, float Y) const
{
	const float Height = GetHeightAt(X, Y);
	if (Height - GetWaterLevel() < -12.f)
	{
		return EWWSurface::Water;
	}
	// The same layers the ground is painted with, so footsteps match what is underfoot.
	FLinearColor C;
	FVector2D UV1, UV2, UV3;
	LayerWeights(X, Y, Height, GetNormalAt(X, Y), GetWetnessAt(X, Y), C, UV1, UV2, UV3);
	if (C.A > 0.5f) { return EWWSurface::Snow; }
	if (C.G > 0.5f) { return EWWSurface::Rock; }
	if (UV2.Y > 0.5f || C.B > 0.5f) { return EWWSurface::Gravel; }
	if (UV1.Y > 0.5f) { return EWWSurface::Mud; }
	return EWWSurface::Grass;
}

void AWWTerrain::ApplyBrush(EWWTerrainBrush Brush, const FVector& Center, float Radius, float Strength, float TargetHeight)
{
	WWCore::EBrush CoreBrush = WWCore::EBrush::Raise;
	switch (Brush)
	{
	case EWWTerrainBrush::Raise:   CoreBrush = WWCore::EBrush::Raise; break;
	case EWWTerrainBrush::Lower:   CoreBrush = WWCore::EBrush::Lower; break;
	case EWWTerrainBrush::Flatten: CoreBrush = WWCore::EBrush::Flatten; break;
	case EWWTerrainBrush::Smooth:  CoreBrush = WWCore::EBrush::Smooth; break;
	}

	const WWCore::FDirtyRect Rect = Field.ApplyBrush(CoreBrush, Center.X, Center.Y, Radius, Strength, TargetHeight);
	if (!Rect.IsValid() || ChunksPerSide <= 0)
	{
		return;
	}

	// Normals read neighbouring vertices and chunk borders share vertices, so widen by one vertex.
	const int32 C0X = FMath::Clamp((Rect.MinX - 2) / GChunkCells, 0, ChunksPerSide - 1);
	const int32 C1X = FMath::Clamp((Rect.MaxX + 1) / GChunkCells, 0, ChunksPerSide - 1);
	const int32 C0Y = FMath::Clamp((Rect.MinY - 2) / GChunkCells, 0, ChunksPerSide - 1);
	const int32 C1Y = FMath::Clamp((Rect.MaxY + 1) / GChunkCells, 0, ChunksPerSide - 1);
	for (int32 CY = C0Y; CY <= C1Y; ++CY)
	{
		for (int32 CX = C0X; CX <= C1X; ++CX)
		{
			BuildChunk(CX, CY);
			// Water now runs differently here and downhill of here: repaint once the edit settles.
			for (int32 Dy = -1; Dy <= 1; ++Dy)
			{
				for (int32 Dx = -1; Dx <= 1; ++Dx)
				{
					const int32 Nx = CX + Dx, Ny = CY + Dy;
					if (Nx >= 0 && Ny >= 0 && Nx < ChunksPerSide && Ny < ChunksPerSide)
					{
						ChunksAwaitingWetness.Add(Ny * ChunksPerSide + Nx);
					}
				}
			}
		}
	}
	WetnessDelay = GWetnessDelay;
	UpdateWaterDepth();

	OnTerrainEdited.Broadcast(FVector2D(Center.X, Center.Y), Radius);
}

void AWWTerrain::SetHoles(const TArray<FIntPoint>& Cells)
{
	const int32 Count = Field.Cells();
	if (Count <= 0)
	{
		return;
	}
	// The chunks whose holes change: every old hole that goes and every new one that comes.
	TSet<int32> Touched;
	auto Mark = [&](int32 I, int32 J)
	{
		if (ChunksPerSide > 0)
		{
			Touched.Add(FMath::Clamp(J / GChunkCells, 0, ChunksPerSide - 1) * ChunksPerSide + FMath::Clamp(I / GChunkCells, 0, ChunksPerSide - 1));
		}
	};
	TSet<FIntPoint> Wanted;
	for (const FIntPoint& C : Cells)
	{
		if (C.X >= 0 && C.Y >= 0 && C.X < Count && C.Y < Count)
		{
			Wanted.Add(C);
		}
	}
	FBox2D Area(ForceInit);
	const float Cell = Field.GetCellSize(), Half = Field.GetHalfExtent();
	auto Grow = [&](int32 I, int32 J)
	{
		Area += FVector2D(I * Cell - Half, J * Cell - Half);
		Area += FVector2D((I + 1) * Cell - Half, (J + 1) * Cell - Half);
	};
	if (Field.HoleCount() > 0)
	{
		for (int32 J = 0; J < Count; ++J)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				if (Field.IsHole(I, J) && !Wanted.Contains(FIntPoint(I, J)))
				{
					Field.SetHole(I, J, false);
					Mark(I, J);
					Grow(I, J);
				}
			}
		}
	}
	for (const FIntPoint& C : Wanted)
	{
		if (!Field.IsHole(C.X, C.Y))
		{
			Field.SetHole(C.X, C.Y, true);
			Mark(C.X, C.Y);
			Grow(C.X, C.Y);
		}
	}
	for (const int32 Index : Touched)
	{
		BuildChunk(Index % ChunksPerSide, Index / ChunksPerSide);
	}
	if (Area.bIsValid)
	{
		// Grass and flowers over an opening go; whatever listens for edits sees the change.
		OnTerrainEdited.Broadcast(Area.GetCenter(), 0.5f * Area.GetSize().Size() + Cell);
	}
}

void AWWTerrain::EnsureChunks()
{
	const int32 Wanted = (Field.GetResolution() - 1) / GChunkCells;
	if (Wanted == ChunksPerSide && Chunks.Num() == Wanted * Wanted)
	{
		return;
	}

	for (UProceduralMeshComponent* Old : Chunks)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Chunks.Reset();
	ChunksPerSide = Wanted;

	if (!TerrainMaterial)
	{
		if (UMaterialInterface* Scanned = WWAssets::TerrainPBRMaterial())
		{
			TerrainMaterial = Scanned;
			bLayerWeights = true;
		}
		else if (WWAssets::HasProjectMaterials())
		{
			TerrainMaterial = WWAssets::TerrainMaterial();
		}
		else
		{
			TerrainMaterial = WWAssets::MakeTint(this, FLinearColor(0.10f, 0.22f, 0.06f), 0.95f);
			UE_LOG(LogArcane, Warning, TEXT("Project materials not found - terrain uses a flat fallback colour. Run Content/Python/init_unreal.py (see README)."));
		}
	}

	for (int32 CY = 0; CY < ChunksPerSide; ++CY)
	{
		for (int32 CX = 0; CX < ChunksPerSide; ++CX)
		{
			UProceduralMeshComponent* Chunk = NewObject<UProceduralMeshComponent>(this, *FString::Printf(TEXT("Chunk_%d_%d"), CX, CY));
			Chunk->SetupAttachment(Root);
			Chunk->bUseAsyncCooking = false;
			Chunk->SetCollisionProfileName(TEXT("BlockAll"));
			Chunk->RegisterComponent();
			Chunk->SetMaterial(0, TerrainMaterial);
			Chunks.Add(Chunk);
		}
	}
}

void AWWTerrain::RebuildAllChunks()
{
	EnsureChunks();
	RecomputeWetness();
	ChunksAwaitingWetness.Reset();
	WetnessDelay = -1.f;

	// First build cooks collision synchronously so the wizard never spawns over
	// a hole; later sculpt edits cook asynchronously to keep the frame rate up.
	for (UProceduralMeshComponent* Chunk : Chunks)
	{
		Chunk->bUseAsyncCooking = false;
	}
	for (int32 CY = 0; CY < ChunksPerSide; ++CY)
	{
		for (int32 CX = 0; CX < ChunksPerSide; ++CX)
		{
			BuildChunk(CX, CY);
		}
	}
	for (UProceduralMeshComponent* Chunk : Chunks)
	{
		Chunk->bUseAsyncCooking = true;
	}

	UpdateWater();
	BuildHorizon();
}

void AWWTerrain::BuildChunk(int32 ChunkX, int32 ChunkY)
{
	const int32 ChunkIndex = ChunkY * ChunksPerSide + ChunkX;
	if (!Chunks.IsValidIndex(ChunkIndex) || !Chunks[ChunkIndex])
	{
		return;
	}

	const int32 N = GChunkCells;
	const int32 Stride = N + 1;
	const int32 BaseX = ChunkX * N, BaseY = ChunkY * N;

	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FVector2D> UV1s, UV2s, UV3s;
	TArray<int32> Triangles;
	TArray<FProcMeshTangent> Tangents;
	Tangents.Reserve(Stride * Stride);
	Vertices.Reserve(Stride * Stride);
	Normals.Reserve(Stride * Stride);
	UVs.Reserve(Stride * Stride);
	Colors.Reserve(Stride * Stride);
	Triangles.Reserve(N * N * 6);

	for (int32 Y = 0; Y <= N; ++Y)
	{
		for (int32 X = 0; X <= N; ++X)
		{
			const int32 Ix = BaseX + X, Iy = BaseY + Y;
			const float Wx = Field.GridToWorld(Ix), Wy = Field.GridToWorld(Iy);
			const float H = Field.At(Ix, Iy);
			float Nx, Ny, Nz;
			Field.NormalAtGrid(Ix, Iy, Nx, Ny, Nz);

			Vertices.Add(FVector(Wx, Wy, H));
			Normals.Add(FVector(Nx, Ny, Nz));
			// Tangent along world +X, kept perpendicular to the normal (needed by normal maps).
			Tangents.Add(FProcMeshTangent(FVector(Nz, 0.f, -Nx).GetSafeNormal(), false));
			UVs.Add(FVector2D(Wx / 400.f, Wy / 400.f));
			if (bLayerWeights)
			{
				FLinearColor Weights;
				FVector2D UV1, UV2, UV3;
				const int32 Res = Field.GetResolution();
				const float Wet = Wetness.size() == static_cast<size_t>(Res) * Res ? Wetness[static_cast<size_t>(Iy) * Res + Ix] : 0.f;
				LayerWeights(Wx, Wy, H, FVector(Nx, Ny, Nz), Wet, Weights, UV1, UV2, UV3);
				Colors.Add(Weights);
				UV1s.Add(UV1); UV2s.Add(UV2); UV3s.Add(UV3);
			}
			else
			{
				Colors.Add(SurfaceColor(Wx, Wy, H, Nz));
			}
		}
	}

	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const int32 I0 = Y * Stride + X;   // (x,   y)
			const int32 I1 = I0 + 1;           // (x+1, y)
			const int32 I2 = I0 + Stride;      // (x,   y+1)
			const int32 I3 = I2 + 1;           // (x+1, y+1)
			if (Field.IsHole(BaseX + X, BaseY + Y))
			{
				// An underground room's opening: no ground here, and nothing to stand on.
				continue;
			}
			Triangles.Add(I0); Triangles.Add(I2); Triangles.Add(I1);
			Triangles.Add(I1); Triangles.Add(I2); Triangles.Add(I3);
		}
	}

	Chunks[ChunkIndex]->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, UV1s, UV2s, UV3s, Colors, Tangents, true, !bLayerWeights);
}

void AWWTerrain::UpdateWater()
{
	if (!Water->GetStaticMesh())
	{
		Water->SetStaticMesh(WWAssets::Plane());
		if (WWAssets::HasProjectMaterials())
		{
			WaterMaterial = UMaterialInstanceDynamic::Create(WWAssets::WaterMaterial(), this);
			Water->SetMaterial(0, WaterMaterial);
		}
		else
		{
			Water->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.02f, 0.09f, 0.13f), 0.05f));
		}
	}
	// The engine plane is 100x100 units; cover the land and the horizon ring around it.
	const float Scale = GHorizonReach * 2.f / 100.f;
	Water->SetWorldScale3D(FVector(Scale, Scale, 1.f));
	Water->SetWorldLocation(FVector(0.f, 0.f, GetWaterLevel()));
	UpdateWaterDepth();
}

void AWWTerrain::UpdateWaterDepth()
{
	const int32 Res = Field.GetResolution();
	if (Res <= 1 || !WaterMaterial)
	{
		return;
	}
	const float Range = 400.f;   // cm of depth across the texture's 0..255
	const std::vector<float>& Heights = Field.Data();
	WaterDepthBytes.SetNumUninitialized(Res * Res);
	const float Level = GetWaterLevel();
	for (int32 I = 0; I < Res * Res; ++I)
	{
		WaterDepthBytes[I] = static_cast<uint8>(FMath::Clamp((Level - Heights[I]) / Range, 0.f, 1.f) * 255.f + 0.5f);
	}

	if (!WaterDepthTexture || WaterDepthTexture->GetSizeX() != Res)
	{
		WaterDepthTexture = UTexture2D::CreateTransient(Res, Res, PF_G8, TEXT("WaterDepth"));
		WaterDepthTexture->SRGB = false;
		WaterDepthTexture->Filter = TF_Bilinear;
		WaterDepthTexture->AddressX = TA_Clamp;
		WaterDepthTexture->AddressY = TA_Clamp;
		WaterDepthTexture->NeverStream = true;
		FTexture2DMipMap& Mip = WaterDepthTexture->GetPlatformData()->Mips[0];
		void* Dest = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Dest, WaterDepthBytes.GetData(), WaterDepthBytes.Num());
		Mip.BulkData.Unlock();
		WaterDepthTexture->UpdateResource();

		const float Cell = Field.GetCellSize();
		WaterMaterial->SetTextureParameterValue(TEXT("WaterDepth"), WaterDepthTexture);
		WaterMaterial->SetScalarParameterValue(TEXT("DepthOriginX"), -Field.GetHalfExtent() - 0.5f * Cell);
		WaterMaterial->SetScalarParameterValue(TEXT("DepthOriginY"), -Field.GetHalfExtent() - 0.5f * Cell);
		WaterMaterial->SetScalarParameterValue(TEXT("DepthSize"), Res * Cell);
		WaterMaterial->SetScalarParameterValue(TEXT("DepthRange"), Range);
		return;
	}
	// The renderer copies from the buffer later; it stays alive as a member until the next update,
	// and the next update waits for nothing because the data is only ever replaced whole.
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Res, Res);
	WaterDepthTexture->UpdateTextureRegions(0, 1, Region, Res, 1, WaterDepthBytes.GetData(),
		[](uint8*, const FUpdateTextureRegion2D* Regions) { delete Regions; });
}

void AWWTerrain::LayerWeights(float X, float Y, float Height, const FVector& Normal, float Wet, FLinearColor& OutColor, FVector2D& OutUV1, FVector2D& OutUV2, FVector2D& OutUV3) const
{
	WWCore::FSite Site;
	Site.Xm = X * 0.01f;
	Site.Ym = Y * 0.01f;
	Site.AboveWater = (Height - GetWaterLevel()) * 0.01f;
	Site.Slope = 1.f - static_cast<float>(Normal.Z);
	Site.Wetness = Wet;
	Site.Sun = WWCore::SunExposure(static_cast<float>(Normal.X), static_cast<float>(Normal.Y), static_cast<float>(Normal.Z));
	const WWCore::FGroundLayers L = WWCore::GroundLayers(Site, static_cast<uint32>(Seed));
	// Read by M_WW_TerrainPBR: colour = meadow, rock, sediment, snow; UV1 = moss, mud; UV2 = needles, scree; UV3.x = wetness.
	OutColor = FLinearColor(L.Meadow, L.Rock, L.Sediment, L.Snow);
	OutUV1 = FVector2D(L.Moss, L.Mud);
	OutUV2 = FVector2D(L.Needles, L.Scree);
	OutUV3 = FVector2D(Wet, 0.f);
}

void AWWTerrain::BuildHorizon()
{
	if (!Horizon)
	{
		return;
	}
	Horizon->ClearAllMeshSections();
	if (!TerrainMaterial)
	{
		return;
	}

	// A square grid out to the horizon with the editable land cut out of its middle. The inner
	// ring of vertices takes the land's own edge heights, so the two meet without a seam; beyond,
	// the same recipe continues (without erosion) as distant ranges.
	const float Inner = GetHalfExtent();
	const int32 Steps = FMath::CeilToInt32(GHorizonReach / GHorizonCell);
	const int32 Side = Steps * 2 + 1;
	const float HalfM = Inner * 0.01f;
	const uint32 USeed = static_cast<uint32>(Seed);

	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0, UV1, UV2, UV3;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Triangles;
	TArray<float> Heights;
	Heights.SetNumUninitialized(Side * Side);
	for (int32 J = 0; J < Side; ++J)
	{
		for (int32 I = 0; I < Side; ++I)
		{
			const float X = (I - Steps) * GHorizonCell, Y = (J - Steps) * GHorizonCell;
			float H;
			if (FMath::Abs(X) <= Inner + 1.f && FMath::Abs(Y) <= Inner + 1.f)
			{
				H = GetHeightAt(X, Y);
			}
			else
			{
				H = WWCore::CarveWater(X * 0.01f, Y * 0.01f, WWCore::BaseHeightM(X * 0.01f, Y * 0.01f, USeed, HalfM), USeed) * 100.f;
				// Far ranges: rounded off with distance (fine ridges would only shimmer at this spacing),
				// and lifted gently so they stand behind the near ones.
				const float Out = FMath::Max(FMath::Abs(X), FMath::Abs(Y)) - Inner;
				const float Far = FMath::SmoothStep(0.f, GHorizonReach, Out);
				H = FMath::Lerp(H, 12000.f + 0.35f * H, Far * 0.5f) + Far * 9000.f;
			}
			Heights[J * Side + I] = H;
		}
	}
	auto HAt = [&Heights, Side](int32 I, int32 J) { return Heights[FMath::Clamp(J, 0, Side - 1) * Side + FMath::Clamp(I, 0, Side - 1)]; };
	for (int32 J = 0; J < Side; ++J)
	{
		for (int32 I = 0; I < Side; ++I)
		{
			const float X = (I - Steps) * GHorizonCell, Y = (J - Steps) * GHorizonCell;
			const float H = HAt(I, J);
			const FVector N = FVector(-(HAt(I + 1, J) - HAt(I - 1, J)) / (2.f * GHorizonCell), -(HAt(I, J + 1) - HAt(I, J - 1)) / (2.f * GHorizonCell), 1.f).GetSafeNormal();
			Vertices.Add(FVector(X, Y, H));
			Normals.Add(N);
			Tangents.Add(FProcMeshTangent(FVector(N.Z, 0.f, -N.X).GetSafeNormal(), false));
			UV0.Add(FVector2D(X / 400.f, Y / 400.f));
			FLinearColor Weights;
			FVector2D A, B, C;
			LayerWeights(X, Y, H, N, 0.2f, Weights, A, B, C);
			Colors.Add(Weights);
			UV1.Add(A); UV2.Add(B); UV3.Add(C);
		}
	}
	for (int32 J = 0; J < Side - 1; ++J)
	{
		for (int32 I = 0; I < Side - 1; ++I)
		{
			const float X0 = (I - Steps) * GHorizonCell, Y0 = (J - Steps) * GHorizonCell;
			if (X0 >= -Inner - 1.f && X0 + GHorizonCell <= Inner + 1.f && Y0 >= -Inner - 1.f && Y0 + GHorizonCell <= Inner + 1.f)
			{
				continue;   // the editable land is here
			}
			const int32 I0 = J * Side + I, I1 = I0 + 1, I2 = I0 + Side, I3 = I2 + 1;
			Triangles.Append({ I0, I2, I1, I1, I2, I3 });
		}
	}
	Horizon->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UV0, UV1, UV2, UV3, Colors, Tangents, false, false);
	Horizon->SetMaterial(0, TerrainMaterial);
	// Sunk a little under the land's edge so the cut line never shows as a crack.
	Horizon->SetRelativeLocation(FVector(0.f, 0.f, -60.f));
}

FLinearColor AWWTerrain::SurfaceColor(float X, float Y, float Height, float NormalZ) const
{
	if (bLayerWeights)
	{
		// Layer weights for M_WW_TerrainPBR: R meadow grass, G rock, B shore, A snow; the rest is forest floor.
		const float LayerSlope = 1.f - NormalZ;
		const float LayerAboveWater = Height - GetWaterLevel();
		const float Breakup = WWCore::ValueNoise(X / 700.f, Y / 700.f, static_cast<uint32>(Seed) + 31u);
		FLinearColor Weights;
		Weights.R = FMath::Clamp(WWCore::MeadowMask(X * 0.01f, Y * 0.01f) * 1.25f + (Breakup - 0.5f) * 0.5f, 0.f, 1.f);
		Weights.G = FMath::SmoothStep(0.14f, 0.34f, LayerSlope + (Breakup - 0.5f) * 0.08f);
		Weights.B = 1.f - FMath::SmoothStep(15.f, 140.f, LayerAboveWater + (Breakup - 0.5f) * 60.f);
		Weights.A = FMath::SmoothStep(8500.f, 10500.f, Height + Breakup * 900.f) * (1.f - FMath::SmoothStep(0.2f, 0.45f, LayerSlope));
		return Weights;
	}

	const uint32 NoiseSeed = static_cast<uint32>(Seed) + 977u;
	const float Patch = WWCore::Fbm(X / 2600.f, Y / 2600.f, NoiseSeed, 3);
	const float Detail = WWCore::ValueNoise(X / 310.f, Y / 310.f, NoiseSeed + 5u);
	const float Meadow = WWCore::MeadowMask(X * 0.01f, Y * 0.01f);

	const FLinearColor ForestFloor(0.050f, 0.095f, 0.030f);
	const FLinearColor MeadowGrass(0.130f, 0.240f, 0.055f);
	const FLinearColor DryGrass(0.210f, 0.230f, 0.085f);
	const FLinearColor Rock(0.180f, 0.170f, 0.155f);
	const FLinearColor Sand(0.420f, 0.360f, 0.250f);
	const FLinearColor Mud(0.085f, 0.075f, 0.055f);
	const FLinearColor Snow(0.850f, 0.870f, 0.900f);

	FLinearColor Color = FMath::Lerp(ForestFloor, MeadowGrass, Meadow);
	Color = FMath::Lerp(Color, DryGrass, FMath::Clamp((Patch - 0.5f) * 1.6f, 0.f, 0.6f));
	Color *= FMath::Lerp(0.82f, 1.12f, Detail);

	const float Slope = 1.f - NormalZ;
	Color = FMath::Lerp(Color, Rock * FMath::Lerp(0.8f, 1.15f, Detail), FMath::SmoothStep(0.16f, 0.36f, Slope));

	const float AboveWater = Height - GetWaterLevel();
	Color = FMath::Lerp(Sand, Color, FMath::SmoothStep(20.f, 130.f, AboveWater));
	Color = FMath::Lerp(Mud, Color, FMath::SmoothStep(-160.f, 10.f, AboveWater));

	Color = FMath::Lerp(Color, Snow, FMath::SmoothStep(8500.f, 10500.f, Height + Detail * 900.f) * (1.f - FMath::SmoothStep(0.2f, 0.45f, Slope)));
	Color.A = 1.f;
	return Color;
}

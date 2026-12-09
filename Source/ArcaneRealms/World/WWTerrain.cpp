// Arcane Realms: The Worldweaver
#include "World/WWTerrain.h"

#include "ArcaneRealms.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const int32 GChunkCells = 32;
}

AWWTerrain::AWWTerrain()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Water = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(Root);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);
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
	const float AboveWater = Height - GetWaterLevel();
	const float Slope = 1.f - GetNormalAt(X, Y).Z;
	if (AboveWater < -12.f) { return EWWSurface::Water; }
	if (AboveWater < 12.f)  { return EWWSurface::Mud; }
	if (AboveWater < 80.f)  { return EWWSurface::Gravel; }
	if (Height > 9500.f && Slope < 0.3f) { return EWWSurface::Snow; }
	if (Slope > 0.26f) { return EWWSurface::Rock; }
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
		}
	}

	OnTerrainEdited.Broadcast(FVector2D(Center.X, Center.Y), Radius);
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
			Colors.Add(SurfaceColor(Wx, Wy, H, Nz));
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
			Triangles.Add(I0); Triangles.Add(I2); Triangles.Add(I1);
			Triangles.Add(I1); Triangles.Add(I2); Triangles.Add(I3);
		}
	}

	Chunks[ChunkIndex]->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, Colors, Tangents, true, !bLayerWeights);
}

void AWWTerrain::UpdateWater()
{
	if (!Water->GetStaticMesh())
	{
		Water->SetStaticMesh(WWAssets::Plane());
		if (WWAssets::HasProjectMaterials())
		{
			Water->SetMaterial(0, WWAssets::WaterMaterial());
		}
		else
		{
			Water->SetMaterial(0, WWAssets::MakeTint(this, FLinearColor(0.02f, 0.09f, 0.13f), 0.05f));
		}
	}
	// The engine plane is 100x100 units; cover the terrain and beyond the rim.
	const float Scale = GetHalfExtent() * 2.f * 3.f / 100.f;
	Water->SetWorldScale3D(FVector(Scale, Scale, 1.f));
	Water->SetWorldLocation(FVector(0.f, 0.f, GetWaterLevel()));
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

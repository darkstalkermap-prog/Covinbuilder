// Arcane Realms: The Worldweaver
#include "World/WWSculpture.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/WWAssets.h"
#include "ProceduralMeshComponent.h"

AWWSculpture::AWWSculpture()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->bUseComplexAsSimpleCollision = true;
	// Carved while the wizard aims at it: the next stroke must meet the stone as it now is.
	Mesh->bUseAsyncCooking = false;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AWWSculpture::InitBlock()
{
	Block.Size = WWSculpt::DefaultSize;
	Block.InitBlock(75.f, 75.f, 180.f);
	// Rough-hewn: a few shallow knocks off its faces, the same for the same place.
	const FVector Here = GetActorLocation();
	FRandomStream Rng(static_cast<int32>(FMath::Abs(Here.X) * 7.f + FMath::Abs(Here.Y) * 13.f) + 1);
	for (int32 I = 0; I < 7; ++I)
	{
		const int32 Face = Rng.RandRange(0, 3);
		const float Along = Rng.FRandRange(-60.f, 60.f), Up = Rng.FRandRange(20.f, 170.f);
		const float X = Face == 0 ? 78.f : (Face == 1 ? -78.f : Along);
		const float Y = Face == 2 ? 78.f : (Face == 3 ? -78.f : Along);
		Block.Apply(WWSculpt::EBrush::Carve, X, Y, Up, Rng.FRandRange(10.f, 16.f), 1.f);
	}
	Rebuild();
}

bool AWWSculpture::Restore(const FWWSculptSave& In)
{
	if (In.Density.Num() != WWSculpt::Res * WWSculpt::Res * WWSculpt::Res || In.Size < 50.f)
	{
		return false;
	}
	Block.Size = In.Size;
	Block.D.assign(In.Density.GetData(), In.Density.GetData() + In.Density.Num());
	SetActorLocationAndRotation(In.At, FRotator(0.f, In.Yaw, 0.f));
	Rebuild();
	return true;
}

FWWSculptSave AWWSculpture::ToSave() const
{
	FWWSculptSave Out;
	Out.At = GetActorLocation();
	Out.Yaw = GetActorRotation().Yaw;
	Out.Size = Block.Size;
	Out.Density.Append(Block.D.data(), static_cast<int32>(Block.D.size()));
	return Out;
}

int32 AWWSculpture::Stroke(WWSculpt::EBrush Brush, const FVector& WorldPoint, float Radius, float Strength)
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
	const int32 Changed = Block.Apply(Brush, static_cast<float>(Local.X), static_cast<float>(Local.Y), static_cast<float>(Local.Z), Radius, Strength);
	if (Changed > 0)
	{
		Rebuild();
	}
	return Changed;
}

float AWWSculpture::StoneAt(const FVector& WorldPoint) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
	return Block.Sample(static_cast<float>(Local.X), static_cast<float>(Local.Y), static_cast<float>(Local.Z));
}

void AWWSculpture::Rebuild()
{
	std::vector<float> P, N;
	std::vector<int32_t> T;
	Block.Mesh(P, N, T);
	const int32 Count = static_cast<int32>(P.size() / 3);
	TArray<FVector> Vertices, Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	Vertices.Reserve(Count);
	Normals.Reserve(Count);
	UVs.Reserve(Count);
	Tangents.Reserve(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector V(P[3 * I], P[3 * I + 1], P[3 * I + 2]);
		const FVector Nm(N[3 * I], N[3 * I + 1], N[3 * I + 2]);
		Vertices.Add(V);
		Normals.Add(Nm);
		// Laid on from the side the surface faces most (one texture repeat every 80 cm).
		const FVector A = Nm.GetAbs();
		if (A.Z >= A.X && A.Z >= A.Y)
		{
			UVs.Add(FVector2D(V.X, V.Y) / 80.f);
			Tangents.Add(FProcMeshTangent(FVector(1.f, 0.f, 0.f), false));
		}
		else if (A.X >= A.Y)
		{
			UVs.Add(FVector2D(V.Y, -V.Z) / 80.f);
			Tangents.Add(FProcMeshTangent(FVector(0.f, 1.f, 0.f), false));
		}
		else
		{
			UVs.Add(FVector2D(V.X, -V.Z) / 80.f);
			Tangents.Add(FProcMeshTangent(FVector(1.f, 0.f, 0.f), false));
		}
	}
	// The core winds counter-clockwise seen from outside; Unreal's front faces go the other way.
	TArray<int32> Tris;
	Tris.Reserve(static_cast<int32>(T.size()));
	for (size_t I = 0; I + 2 < T.size(); I += 3)
	{
		Tris.Add(T[I]);
		Tris.Add(T[I + 2]);
		Tris.Add(T[I + 1]);
	}
	Triangles = Tris.Num() / 3;
	Mesh->ClearAllMeshSections();
	if (Triangles == 0)
	{
		return;
	}
	Mesh->CreateMeshSection(0, Vertices, Tris, Normals, UVs, TArray<FColor>(), Tangents, true);
	if (!Mesh->GetMaterial(0))
	{
		UMaterialInterface* Stone = WWAssets::MakeSurface(this, TEXT("Cliff"), FLinearColor(0.86f, 0.84f, 0.8f, 1.f));
		Mesh->SetMaterial(0, Stone ? Stone : static_cast<UMaterialInterface*>(WWAssets::MakeTint(this, FLinearColor(0.55f, 0.53f, 0.5f))));
	}
}

AWWSculpture* AWWSculpture::Raise(UWorld* World, const FVector& Foot, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AWWSculpture* Block = World->SpawnActor<AWWSculpture>(AWWSculpture::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), Foot), Params);
	if (Block)
	{
		Block->InitBlock();
	}
	return Block;
}

void AWWSculpture::SaveAll(UWorld* World, TArray<FWWSculptSave>& Out)
{
	Out.Reset();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AWWSculpture> It(World); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && !It->IsEmpty())
		{
			Out.Add(It->ToSave());
		}
	}
}

void AWWSculpture::RestoreAll(UWorld* World, const TArray<FWWSculptSave>& In)
{
	DestroyAll(World);
	if (!World)
	{
		return;
	}
	for (const FWWSculptSave& Saved : In)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AWWSculpture* Block = World->SpawnActor<AWWSculpture>(AWWSculpture::StaticClass(), FTransform(FRotator(0.f, Saved.Yaw, 0.f), Saved.At), Params);
		if (Block && !Block->Restore(Saved))
		{
			Block->Destroy();
		}
	}
}

void AWWSculpture::DestroyAll(UWorld* World)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<AWWSculpture> It(World); It; ++It)
	{
		It->Destroy();
	}
}

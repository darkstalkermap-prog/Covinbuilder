// Arcane Realms: The Worldweaver
#include "Building/WWBuildPiece.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	struct FMeshBuffers
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
	};

	/** Adds a flat-shaded convex polygon, wound so it faces away from Inside. */
	void AddFace(FMeshBuffers& B, const TArray<FVector>& Poly, const FVector& Inside)
	{
		if (Poly.Num() < 3)
		{
			return;
		}
		// Unreal front faces: normal = (V2 - V0) x (V1 - V0).
		FVector Normal = FVector::CrossProduct(Poly[2] - Poly[0], Poly[1] - Poly[0]).GetSafeNormal();
		const bool bFlip = FVector::DotProduct(Normal, Poly[0] - Inside) < 0.f;
		if (bFlip)
		{
			Normal = -Normal;
		}

		const int32 Base = B.Vertices.Num();
		for (const FVector& V : Poly)
		{
			B.Vertices.Add(V);
			B.Normals.Add(Normal);
			B.UVs.Add(FVector2D(V.X + V.Y, V.Z) / 100.f);
		}
		for (int32 I = 1; I + 1 < Poly.Num(); ++I)
		{
			B.Triangles.Add(Base);
			B.Triangles.Add(Base + (bFlip ? I + 1 : I));
			B.Triangles.Add(Base + (bFlip ? I : I + 1));
		}
	}

	void AddPart(FMeshBuffers& B, const FWWPartDef& Part)
	{
		const int32 N = Part.Profile.Num();
		if (N < 3)
		{
			return;
		}
		TArray<FVector> Corners;
		Part.GetCorners(Corners);

		FVector Centroid = FVector::ZeroVector;
		for (const FVector& C : Corners)
		{
			Centroid += C;
		}
		Centroid /= Corners.Num();

		TArray<FVector> Poly;
		// End caps.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			Poly.Reset();
			for (int32 I = 0; I < N; ++I)
			{
				Poly.Add(Corners[Side * N + I]);
			}
			AddFace(B, Poly, Centroid);
		}
		// Sides.
		for (int32 I = 0; I < N; ++I)
		{
			const int32 J = (I + 1) % N;
			Poly.Reset();
			Poly.Add(Corners[I]);
			Poly.Add(Corners[J]);
			Poly.Add(Corners[N + J]);
			Poly.Add(Corners[N + I]);
			AddFace(B, Poly, Centroid);
		}
	}
}

AWWBuildPiece::AWWBuildPiece()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->bUseComplexAsSimpleCollision = false;
	Mesh->bUseAsyncCooking = false;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AWWBuildPiece::InitPiece(FName InDefId, bool bInGhost)
{
	const FWWPieceDef* Def = FWWBuildCatalog::Find(InDefId);
	if (!Def)
	{
		UE_LOG(LogArcane, Warning, TEXT("Unknown build piece '%s'."), *InDefId.ToString());
		return;
	}

	DefId = InDefId;
	bGhost = bInGhost;
	Colors.Reset();
	for (int32 Slot = 0; Slot < WWBuildSlot::Count; ++Slot)
	{
		Colors.Add(Def->Colors[Slot]);
	}

	Mesh->ClearAllMeshSections();
	for (int32 Slot = 0; Slot < WWBuildSlot::Count; ++Slot)
	{
		FMeshBuffers Buffers;
		for (const FWWPartDef& Part : Def->Parts)
		{
			if (Part.Slot == Slot)
			{
				AddPart(Buffers, Part);
			}
		}
		if (Buffers.Vertices.Num() > 0)
		{
			Mesh->CreateMeshSection_LinearColor(Slot, Buffers.Vertices, Buffers.Triangles, Buffers.Normals, Buffers.UVs,
				TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		}
	}

	if (bGhost)
	{
		Mesh->ClearCollisionConvexMeshes();
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
	}
	else
	{
		TArray<TArray<FVector>> Hulls;
		Hulls.Reserve(Def->Parts.Num());
		for (const FWWPartDef& Part : Def->Parts)
		{
			if (Part.Profile.Num() >= 3)
			{
				Part.GetCorners(Hulls.AddDefaulted_GetRef());
			}
		}
		Mesh->SetCollisionConvexMeshes(Hulls);
	}

	ApplyMaterials();
}

FString AWWBuildPiece::GetDisplayName() const
{
	const FWWPieceDef* Def = FWWBuildCatalog::Find(DefId);
	return Def ? Def->DisplayName : TEXT("Unknown");
}

void AWWBuildPiece::SetColors(const TArray<FLinearColor>& InColors)
{
	for (int32 Slot = 0; Slot < WWBuildSlot::Count && Slot < InColors.Num(); ++Slot)
	{
		if (Colors.IsValidIndex(Slot))
		{
			Colors[Slot] = InColors[Slot];
		}
	}
	ApplyMaterials();
}

void AWWBuildPiece::CyclePrimaryColor()
{
	const TArray<FLinearColor>& Palette = FWWBuildCatalog::Palette();
	if (Palette.Num() == 0 || Colors.Num() == 0)
	{
		return;
	}
	PaletteIndex = (PaletteIndex + 1) % Palette.Num();
	Colors[WWBuildSlot::Primary] = Palette[PaletteIndex];
	ApplyMaterials();
}

void AWWBuildPiece::SetGhostValid(bool bValid)
{
	if (bGhost && bValid != bGhostValid)
	{
		bGhostValid = bValid;
		ApplyMaterials();
	}
}

void AWWBuildPiece::ApplyMaterials()
{
	const FWWPieceDef* Def = FWWBuildCatalog::Find(DefId);
	if (!Def)
	{
		return;
	}
	for (int32 Slot = 0; Slot < WWBuildSlot::Count; ++Slot)
	{
		if (Slot >= Mesh->GetNumSections())
		{
			break;
		}
		if (bGhost)
		{
			const FLinearColor Tint = bGhostValid ? FLinearColor(0.35f, 0.75f, 1.f) : FLinearColor(1.f, 0.2f, 0.15f);
			Mesh->SetMaterial(Slot, WWAssets::MakeGlow(this, Tint, 0.4f, 1.5f));
		}
		else if (Colors.IsValidIndex(Slot))
		{
			Mesh->SetMaterial(Slot, WWAssets::MakeTint(this, Colors[Slot], Def->Roughness[Slot], Def->Emissive[Slot]));
		}
	}
}

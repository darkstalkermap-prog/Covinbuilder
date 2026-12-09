// Arcane Realms: The Worldweaver
#include "Building/WWBuildPiece.h"

#include "ArcaneRealms.h"
#include "Building/WWBuildCatalog.h"
#include "Components/PointLightComponent.h"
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
		TArray<FProcMeshTangent> Tangents;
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

		// One texture repeat per metre, laid along the face: horizontally across
		// walls with V running down, and by plan position on floors and tops.
		const bool bFlat = FMath::Abs(Normal.Z) > 0.7f;
		const FVector TangentU = bFlat ? FVector(1.f, 0.f, 0.f) : FVector(-Normal.Y, Normal.X, 0.f).GetSafeNormal();

		const int32 Base = B.Vertices.Num();
		for (const FVector& V : Poly)
		{
			B.Vertices.Add(V);
			B.Normals.Add(Normal);
			B.UVs.Add(bFlat ? FVector2D(V.X, V.Y) / 100.f : FVector2D(FVector::DotProduct(V, TangentU), -V.Z) / 100.f);
			B.Tangents.Add(FProcMeshTangent(TangentU, false));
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
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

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
				TArray<FLinearColor>(), Buffers.Tangents, false);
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

		// Anything that burns lights its surroundings.
		const float Flame = Def->Emissive[WWBuildSlot::Accent];
		if (Flame >= 10.f && !Glow)
		{
			FVector Sum = FVector::ZeroVector;
			int32 Count = 0;
			for (const FWWPartDef& Part : Def->Parts)
			{
				if (Part.Slot == WWBuildSlot::Accent)
				{
					Sum += Part.Center;
					++Count;
				}
			}
			Glow = NewObject<UPointLightComponent>(this, TEXT("Glow"));
			Glow->SetupAttachment(Mesh);
			Glow->SetRelativeLocation(Count > 0 ? Sum / Count + FVector(0.f, 0.f, 15.f) : FVector(0.f, 0.f, 100.f));
			Glow->SetIntensityUnits(ELightUnits::Candelas);
			GlowBase = Flame * 1.6f;
			Glow->SetIntensity(GlowBase);
			Glow->SetLightColor(Def->Colors[WWBuildSlot::Accent]);
			Glow->SetAttenuationRadius(1400.f);
			Glow->SetSourceRadius(12.f);
			Glow->SetCastShadows(true);
			Glow->RegisterComponent();
			GlowPhase = FMath::FRandRange(0.f, 100.f);
			SetActorTickEnabled(true);
		}
	}

	ApplyMaterials();
}

void AWWBuildPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Glow)
	{
		// Layered sines give an irregular, flame-like waver.
		GlowPhase += DeltaSeconds;
		const float Waver = 0.82f + 0.10f * FMath::Sin(GlowPhase * 11.3f) + 0.06f * FMath::Sin(GlowPhase * 23.7f + 1.3f) + 0.04f * FMath::Sin(GlowPhase * 4.1f);
		Glow->SetIntensity(GlowBase * Waver);
	}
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
			// Stock colours stand for real materials: use the scanned surface when it is installed.
			// A recoloured piece keeps its surface and is painted over it.
			UMaterialInstanceDynamic* Surface = nullptr;
			if (Def->Emissive[Slot] <= 0.f)
			{
				if (const TCHAR* Stock = FWWBuildCatalog::SurfaceNameOf(Colors[Slot]))
				{
					Surface = WWAssets::MakeSurface(this, Stock, FLinearColor::White);
				}
				else if (const TCHAR* Original = FWWBuildCatalog::SurfaceNameOf(Def->Colors[Slot]))
				{
					const FLinearColor Paint = (Colors[Slot] * 2.2f).GetClamped(0.f, 1.f);
					Surface = WWAssets::MakeSurface(this, Original, FLinearColor(Paint.R, Paint.G, Paint.B, 1.f));
				}
			}
			if (Surface)
			{
				Mesh->SetMaterial(Slot, Surface);
			}
			else
			{
				Mesh->SetMaterial(Slot, WWAssets::MakeTint(this, Colors[Slot], Def->Roughness[Slot], Def->Emissive[Slot]));
			}
		}
	}
}

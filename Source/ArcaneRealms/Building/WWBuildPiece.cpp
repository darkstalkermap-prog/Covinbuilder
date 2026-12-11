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
	void AddFace(FMeshBuffers& B, const TArray<FVector>& Poly, const FVector& Inside, const FWWPartDef* Smooth = nullptr)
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
			FVector VertexNormal = Normal;
			if (Smooth)
			{
				// The ellipsoid's normal at this point; keep the face's own if it would face inward.
				const FVector R = Smooth->SmoothRadii;
				const FVector D = V - Smooth->SmoothCenter;
				const FVector Round = FVector(D.X / (R.X * R.X), D.Y / (R.Y * R.Y), D.Z / (R.Z * R.Z)).GetSafeNormal();
				if (FVector::DotProduct(Round, Normal) > 0.2f)
				{
					VertexNormal = Round;
				}
			}
			B.Normals.Add(VertexNormal);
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
			AddFace(B, Poly, Centroid, Part.SmoothRadii.X > 0.f ? &Part : nullptr);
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

		// Anything that burns lights its surroundings with a shadow-casting firelight.
		const float Flame = Def->Emissive[WWBuildSlot::Accent];
		const FLinearColor Accent = Def->Colors[WWBuildSlot::Accent];
		const bool bFire = Accent.R > 0.9f && Accent.G < 0.7f && Accent.B < 0.3f;
		// Small magical glows (cauldron, runes, alchemy bench) light a room through Lumen from their own
		// glowing surfaces; a point light on top washed the cottage mint-white. Only the portal arch,
		// the strongest, gets a light of its own.
		if (Flame >= (bFire ? 10.f : 6.f) && !Glow)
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
			GlowHome = Count > 0 ? Sum / Count + FVector(0.f, 0.f, 15.f) : FVector(0.f, 0.f, 100.f);
			Glow->SetRelativeLocation(GlowHome);
			Glow->SetIntensityUnits(ELightUnits::Candelas);
			bGlowIsFire = bFire;
			if (bFire)
			{
				// A wood fire burns at about 1900 K: warm orange, not the accent's saturated paint colour.
				GlowBase = Flame * 1.6f;
				Glow->SetUseTemperature(true);
				Glow->SetTemperature(1900.f);
				Glow->SetLightColor(FLinearColor(1.f, 0.93f, 0.85f));
				Glow->SetAttenuationRadius(1400.f);
				Glow->SetSourceRadius(12.f);
				Glow->SetCastShadows(true);
				Glow->SetVolumetricScatteringIntensity(1.f);
			}
			else
			{
				// Magic glows softly in its own colour, eased toward white so it lights rather than tints.
				GlowBase = Flame * 0.3f;
				Glow->SetLightColor(FMath::Lerp(Accent, FLinearColor::White, 0.3f));
				Glow->SetAttenuationRadius(650.f);
				Glow->SetSourceRadius(25.f);
				Glow->SetCastShadows(false);
				Glow->SetVolumetricScatteringIntensity(0.6f);
			}
			Glow->SetIntensity(GlowBase);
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
		GlowPhase += DeltaSeconds;
		if (bGlowIsFire)
		{
			// Smooth noise at a few speeds: a slow breathing of the fire, quicker licks of flame, and
			// the flame itself swaying a few centimetres so shadows in the room move with it.
			const float T = GlowPhase;
			const float Waver = 0.86f + 0.08f * FMath::PerlinNoise1D(T * 1.7f) + 0.06f * FMath::PerlinNoise1D(T * 7.3f + 11.f)
				+ 0.03f * FMath::PerlinNoise1D(T * 17.f + 37.f);
			Glow->SetIntensity(GlowBase * Waver);
			const FVector Sway(3.f * FMath::PerlinNoise1D(T * 2.3f + 5.f), 3.f * FMath::PerlinNoise1D(T * 2.1f + 71.f), 2.f * FMath::PerlinNoise1D(T * 3.1f + 19.f));
			Glow->SetRelativeLocation(GlowHome + Sway);
		}
		else
		{
			// Magic breathes slowly instead of flickering.
			Glow->SetIntensity(GlowBase * (0.88f + 0.12f * FMath::Sin(GlowPhase * 1.3f) * FMath::Sin(GlowPhase * 0.37f + 1.f)));
		}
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
				// A glowing surface that already has a light of its own (Glow) is kept dim: Lumen bounces
				// bright emissive surfaces around a room and washed the cottage in the cauldron's green.
				float Emissive = Def->Emissive[Slot];
				if (Glow && !bGlowIsFire && Slot == WWBuildSlot::Accent)
				{
					Emissive *= 0.3f;
				}
				Mesh->SetMaterial(Slot, WWAssets::MakeTint(this, Colors[Slot], Def->Roughness[Slot], Emissive));
			}
		}
	}
}

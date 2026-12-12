// Arcane Realms: The Worldweaver
#include "World/WWUnderground.h"

#include "Components/PointLightComponent.h"
#include "Core/WWDelve.h"
#include "Engine/World.h"
#include "Game/WWAssets.h"
#include "Game/WWGameMode.h"
#include "ProceduralMeshComponent.h"
#include "World/WWTerrain.h"
#include "World/WWVegetationManager.h"

namespace
{
	/** The levelling brush round an opening, and how far out the ground is then sure to be level. */
	const float GPadRadius = 1000.f;
	const float GPadLevel = 550.f;

	WWDelve::FRoom ToRoom(const FWWChamber& C)
	{
		WWDelve::FRoom R;
		R.X = static_cast<float>(C.At.X);
		R.Y = static_cast<float>(C.At.Y);
		R.Yaw = C.Yaw;
		R.Top = C.Top;
		R.Floor = C.Floor;
		R.Size = C.Size;
		return R;
	}

	FVector2D StairDirection(float Yaw)
	{
		const float A = FMath::DegreesToRadians(Yaw);
		return FVector2D(FMath::RoundToFloat(FMath::Cos(A)), FMath::RoundToFloat(FMath::Sin(A)));
	}

	// ------------------------------------------------------------------ mesh building (in the room's own frame)

	enum ESection : int32 { Masonry, Rock, Paving, Ironwork, Wood, Flame, SectionCount };

	struct FBuffers
	{
		TArray<FVector> V;
		TArray<int32> T;
		TArray<FVector> N;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tan;
	};

	/** A flat quad facing Normal; texture laid by position, one repeat every UVScale cm. */
	void AddQuad(FBuffers& B, const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FVector& Normal, float UVScale)
	{
		const bool bFlat = FMath::Abs(Normal.Z) > 0.7f;
		const FVector TangentU = bFlat ? FVector(1.f, 0.f, 0.f) : FVector(-Normal.Y, Normal.X, 0.f).GetSafeNormal();
		const int32 Base = B.V.Num();
		for (const FVector& P : { P0, P1, P2, P3 })
		{
			B.V.Add(P);
			B.N.Add(Normal);
			B.UV.Add(bFlat ? FVector2D(P.X, P.Y) / UVScale : FVector2D(FVector::DotProduct(P, TangentU), -P.Z) / UVScale);
			B.Tan.Add(FProcMeshTangent(TangentU, false));
		}
		// Unreal front faces: normal = (V2 - V0) x (V1 - V0).
		if (FVector::DotProduct(FVector::CrossProduct(P2 - P0, P1 - P0), Normal) > 0.f)
		{
			B.T.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
		}
		else
		{
			B.T.Append({ Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 });
		}
	}

	void AddBox(FBuffers& B, const FVector& Lo, const FVector& Hi, float UVScale = 100.f)
	{
		if (Hi.X - Lo.X < 0.5f || Hi.Y - Lo.Y < 0.5f || Hi.Z - Lo.Z < 0.5f)
		{
			return;
		}
		const FVector C[8] = {
			FVector(Lo.X, Lo.Y, Lo.Z), FVector(Hi.X, Lo.Y, Lo.Z), FVector(Hi.X, Hi.Y, Lo.Z), FVector(Lo.X, Hi.Y, Lo.Z),
			FVector(Lo.X, Lo.Y, Hi.Z), FVector(Hi.X, Lo.Y, Hi.Z), FVector(Hi.X, Hi.Y, Hi.Z), FVector(Lo.X, Hi.Y, Hi.Z) };
		AddQuad(B, C[4], C[5], C[6], C[7], FVector(0.f, 0.f, 1.f), UVScale);
		AddQuad(B, C[0], C[3], C[2], C[1], FVector(0.f, 0.f, -1.f), UVScale);
		AddQuad(B, C[0], C[1], C[5], C[4], FVector(0.f, -1.f, 0.f), UVScale);
		AddQuad(B, C[2], C[3], C[7], C[6], FVector(0.f, 1.f, 0.f), UVScale);
		AddQuad(B, C[1], C[2], C[6], C[5], FVector(1.f, 0.f, 0.f), UVScale);
		AddQuad(B, C[3], C[0], C[4], C[7], FVector(-1.f, 0.f, 0.f), UVScale);
	}

	/**
	 * A rough rock face over the rectangle Origin + U * [0, ULen] + V * [0, VLen] (U, V unit axes), seen from the
	 * side Inward points to. It is pushed back into the rock by up to 28 cm, by noise; not at all at its edges (so
	 * faces meet without gaps) nor round the Calm points (where a torch is fixed).
	 */
	void AddRockFace(FBuffers& B, const FVector& Origin, const FVector& U, const FVector& V, float ULen, float VLen, const FVector& Inward,
		const FVector2D& Seed, const TArray<FVector>& Calm)
	{
		const int32 NU = FMath::Max(2, FMath::CeilToInt32(ULen / 40.f));
		const int32 NV = FMath::Max(2, FMath::CeilToInt32(VLen / 40.f));
		const int32 Stride = NU + 1;
		TArray<FVector> P;
		P.SetNumUninitialized(Stride * (NV + 1));
		for (int32 J = 0; J <= NV; ++J)
		{
			for (int32 I = 0; I <= NU; ++I)
			{
				const float Su = ULen * I / NU, Sv = VLen * J / NV;
				const FVector Flat = Origin + U * Su + V * Sv;
				float Edge = FMath::Min(FMath::Min(Su, ULen - Su), FMath::Min(Sv, VLen - Sv));
				for (const FVector& C : Calm)
				{
					Edge = FMath::Min(Edge, static_cast<float>(FVector::Dist(Flat, C)) - 30.f);
				}
				const float W = FMath::SmoothStep(0.f, 70.f, Edge);
				const FVector Q(Flat.X + Seed.X, Flat.Y + Seed.Y, Flat.Z);
				const float A = 0.5f + 0.5f * FMath::PerlinNoise3D(Q / 170.f);
				const float C2 = 0.5f + 0.5f * FMath::PerlinNoise3D(Q / 55.f + FVector(31.7f));
				P[J * Stride + I] = Flat - Inward * (W * (3.f + 18.f * A + 7.f * C2));
			}
		}
		const int32 Base = B.V.Num();
		for (int32 J = 0; J <= NV; ++J)
		{
			for (int32 I = 0; I <= NU; ++I)
			{
				const FVector& Here = P[J * Stride + I];
				const FVector Du = P[J * Stride + FMath::Min(I + 1, NU)] - P[J * Stride + FMath::Max(I - 1, 0)];
				const FVector Dv = P[FMath::Min(J + 1, NV) * Stride + I] - P[FMath::Max(J - 1, 0) * Stride + I];
				FVector Normal = FVector::CrossProduct(Du, Dv).GetSafeNormal();
				if (FVector::DotProduct(Normal, Inward) < 0.f)
				{
					Normal = -Normal;
				}
				B.V.Add(Here);
				B.N.Add(Normal);
				B.UV.Add(FVector2D(FVector::DotProduct(Here, U), -FVector::DotProduct(Here, V)) / 250.f);
				B.Tan.Add(FProcMeshTangent(U, false));
			}
		}
		// Wound to face Inward (front faces: normal = (V2 - V0) x (V1 - V0); here roughly V x U).
		const bool bAsIs = FVector::DotProduct(FVector::CrossProduct(V, U), Inward) > 0.f;
		for (int32 J = 0; J < NV; ++J)
		{
			for (int32 I = 0; I < NU; ++I)
			{
				const int32 A0 = Base + J * Stride + I, A1 = A0 + 1, A2 = A0 + Stride + 1, A3 = A0 + Stride;
				if (bAsIs)
				{
					B.T.Append({ A0, A1, A2, A0, A2, A3 });
				}
				else
				{
					B.T.Append({ A0, A2, A1, A0, A3, A2 });
				}
			}
		}
	}

	UMaterialInterface* SurfaceOr(UObject* Outer, const TCHAR* Slot, const FLinearColor& Tint, const FLinearColor& Plain)
	{
		if (UMaterialInterface* Surface = WWAssets::MakeSurface(Outer, Slot, Tint))
		{
			return Surface;
		}
		return WWAssets::MakeTint(Outer, Plain);
	}
}

// --------------------------------------------------------------------------------------------- the built room

AWWChamberActor::AWWChamberActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->bUseComplexAsSimpleCollision = true;
	// Built while the wizard may be standing at the opening: its collision must be there at once.
	Mesh->bUseAsyncCooking = false;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AWWChamberActor::Build(const FWWChamber& InRoom, float Cell, float Half, int32 Cells)
{
	Room = InRoom;
	const WWDelve::FRoom R = ToRoom(Room);
	const int32 N = WWDelve::Steps(R);
	const float Rise = WWDelve::StepRise, Tread = WWDelve::StepRun;
	const float Run = WWDelve::Run(R), Open = WWDelve::OpenLength(R);
	const float W = 0.5f * WWDelve::StairWidth, WT = WWDelve::WallThick, Ceil = WWDelve::CeilingThick;
	const float S = WWDelve::Side(Room.Size), H = 0.5f * S;
	const float Top = Room.Top, Floor = Room.Floor, RH = WWDelve::RoomHeight, TH = WWDelve::TunnelHeight;
	const float C0 = Run, C1 = Run + S;

	FBuffers B[SectionCount];

	// The stair: a block a step, the stairwell's walls beside it (a kerb above the ground where it is open to
	// the sky), and past the opening the tunnel's ceiling, stepping down with the stair.
	for (int32 I = 1; I <= N; ++I)
	{
		const float X0 = (I - 1) * Tread, X1 = I * Tread;
		const float Z = Top - I * Rise;
		AddBox(B[Masonry], FVector(X0, -W, Z - 40.f), FVector(X1, W, Z));
		const bool bOpen = X0 < Open - 1.f;
		const float WallTop = bOpen ? Top + 30.f : Z + TH + Ceil;
		AddBox(B[Masonry], FVector(X0, W, Z - 40.f), FVector(X1, W + WT, WallTop));
		AddBox(B[Masonry], FVector(X0, -W - WT, Z - 40.f), FVector(X1, -W, WallTop));
		if (!bOpen)
		{
			AddBox(B[Masonry], FVector(X0, -W - WT, Z + TH), FVector(X1, W + WT, Z + TH + Ceil));
		}
	}

	// Paving over the cells cut out of the ground round the opening (they reach past it to whole cells).
	std::vector<std::pair<int32_t, int32_t>> Holes;
	WWDelve::HoleCells(R, Cell, Half, Cells, Holes);
	FBox2D Area(ForceInit);
	for (const std::pair<int32_t, int32_t>& Hole : Holes)
	{
		for (int32 K = 0; K < 4; ++K)
		{
			const float Wx = (Hole.first + (K & 1)) * Cell - Half, Wy = (Hole.second + (K >> 1)) * Cell - Half;
			float Lx, Ly;
			WWDelve::ToLocal(R, Wx, Wy, Lx, Ly);
			Area += FVector2D(Lx, Ly);
		}
	}
	if (Area.bIsValid)
	{
		const float Lo = Top - 18.f, Hi = Top + 3.f;
		const FVector2D A0 = Area.Min - FVector2D(30.f, 30.f), A1 = Area.Max + FVector2D(30.f, 30.f);
		AddBox(B[Paving], FVector(A0.X, A0.Y, Lo), FVector(0.f, A1.Y, Hi));
		AddBox(B[Paving], FVector(Open, A0.Y, Lo), FVector(A1.X, A1.Y, Hi));
		AddBox(B[Paving], FVector(0.f, W + WT, Lo), FVector(Open, A1.Y, Hi));
		AddBox(B[Paving], FVector(0.f, A0.Y, Lo), FVector(Open, -W - WT, Hi));
	}

	// Torches: on the chamber's walls (more in a bigger room) and one on the stairwell near its foot.
	struct FTorch { FVector At; FVector Inward; bool bShadow; };
	TArray<FTorch> TorchSpots;
	TorchSpots.Add({ FVector(C1, 0.f, Floor), FVector(-1.f, 0.f, 0.f), true });
	TorchSpots.Add({ FVector(C0 + H, H, Floor), FVector(0.f, -1.f, 0.f), false });
	TorchSpots.Add({ FVector(C0 + H, -H, Floor), FVector(0.f, 1.f, 0.f), false });
	if (Room.Size >= 1)
	{
		TorchSpots.Add({ FVector(C0, -0.5f * (H + W), Floor), FVector(1.f, 0.f, 0.f), false });
	}
	if (Room.Size >= 2)
	{
		TorchSpots.Add({ FVector(C0, 0.5f * (H + W), Floor), FVector(1.f, 0.f, 0.f), false });
	}
	const int32 FootStep = FMath::Max(1, N - 5);
	TorchSpots.Add({ FVector((FootStep - 0.5f) * Tread, -W, Top - FootStep * Rise), FVector(0.f, 1.f, 0.f), false });
	TArray<FVector> Calm;
	for (const FTorch& T : TorchSpots)
	{
		Calm.Add(T.At + FVector(0.f, 0.f, 190.f));
	}

	// The chamber: a paved floor reaching under the walls, rough rock walls and ceiling, and behind them a
	// shell of masonry (never seen from inside; it closes the room if the land over it is dug away).
	AddBox(B[Paving], FVector(C0 - WT, -H - WT, Floor - 40.f), FVector(C1 + WT, H + WT, Floor));
	const FVector2D Seed = Room.At;
	const FVector X(1.f, 0.f, 0.f), Y(0.f, 1.f, 0.f), Z(0.f, 0.f, 1.f);
	AddRockFace(B[Rock], FVector(C1, -H, Floor - 2.f), Y, Z, S, RH + 4.f, -X, Seed, Calm);
	AddRockFace(B[Rock], FVector(C0, H, Floor - 2.f), X, Z, S, RH + 4.f, -Y, Seed, Calm);
	AddRockFace(B[Rock], FVector(C0, -H, Floor - 2.f), X, Z, S, RH + 4.f, Y, Seed, Calm);
	// The near wall in three parts round the doorway from the stair.
	AddRockFace(B[Rock], FVector(C0, -H, Floor - 2.f), Y, Z, H - W, RH + 4.f, X, Seed, Calm);
	AddRockFace(B[Rock], FVector(C0, W, Floor - 2.f), Y, Z, H - W, RH + 4.f, X, Seed, Calm);
	AddRockFace(B[Rock], FVector(C0, -W, Floor + TH), Y, Z, 2.f * W, RH - TH + 2.f, X, Seed, Calm);
	AddRockFace(B[Rock], FVector(C0, -H, Floor + RH), X, Y, S, S, -Z, Seed, Calm);
	AddBox(B[Masonry], FVector(C1 + 32.f, -H - WT, Floor - 40.f), FVector(C1 + WT, H + WT, Floor + RH + 60.f));
	AddBox(B[Masonry], FVector(C0 - WT, H + 32.f, Floor - 40.f), FVector(C1 + WT, H + WT, Floor + RH + 60.f));
	AddBox(B[Masonry], FVector(C0 - WT, -H - WT, Floor - 40.f), FVector(C1 + WT, -H - 32.f, Floor + RH + 60.f));
	AddBox(B[Masonry], FVector(C0 - WT, -H - WT, Floor - 40.f), FVector(C0 - 32.f, -W, Floor + RH + 60.f));
	AddBox(B[Masonry], FVector(C0 - WT, W, Floor - 40.f), FVector(C0 - 32.f, H + WT, Floor + RH + 60.f));
	AddBox(B[Masonry], FVector(C0 - WT, -W, Floor + TH + Rise), FVector(C0 - 32.f, W, Floor + RH + 60.f));
	AddBox(B[Masonry], FVector(C0 - WT, -H - WT, Floor + RH + 32.f), FVector(C1 + WT, H + WT, Floor + RH + 60.f));

	if (Room.Size >= 2)
	{
		// A large room's ceiling stands on four pillars.
		for (const float Px : { C0 + 0.25f * S, C0 + 0.75f * S })
		{
			for (const float Py : { -0.25f * S, 0.25f * S })
			{
				AddBox(B[Masonry], FVector(Px - 35.f, Py - 35.f, Floor), FVector(Px + 35.f, Py + 35.f, Floor + RH + 40.f));
				AddBox(B[Masonry], FVector(Px - 50.f, Py - 50.f, Floor), FVector(Px + 50.f, Py + 50.f, Floor + 24.f));
				AddBox(B[Masonry], FVector(Px - 50.f, Py - 50.f, Floor + RH - 24.f), FVector(Px + 50.f, Py + 50.f, Floor + RH));
			}
		}
	}

	// Each torch: an iron plate and arm, a wooden shaft in a cup, a flame; and its firelight.
	for (UPointLightComponent* Old : Torches)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Torches.Reset();
	TorchBase.Reset();
	TorchPhase.Reset();
	for (const FTorch& T : TorchSpots)
	{
		const FVector Across = FVector::CrossProduct(Z, T.Inward);
		auto Block = [&](FBuffers& Into, const FVector& Centre, float Out, float Side, float Up)
		{
			const FVector E = T.Inward.GetAbs() * Out + Across.GetAbs() * Side + FVector(0.f, 0.f, Up);
			AddBox(Into, Centre - E, Centre + E, 30.f);
		};
		Block(B[Ironwork], T.At + T.Inward * 2.f + Z * 186.f, 2.f, 7.f, 12.f);
		Block(B[Ironwork], T.At + T.Inward * 14.f + Z * 178.f, 12.f, 2.f, 2.f);
		Block(B[Wood], T.At + T.Inward * 26.f + Z * 196.f, 3.5f, 3.5f, 20.f);
		Block(B[Ironwork], T.At + T.Inward * 26.f + Z * 214.f, 5.5f, 5.5f, 3.f);
		Block(B[Flame], T.At + T.Inward * 26.f + Z * 228.f, 4.5f, 4.5f, 11.f);
		Block(B[Flame], T.At + T.Inward * 26.f + Z * 231.f, 2.5f, 6.f, 8.f);

		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(Mesh);
		Light->SetRelativeLocation(T.At + T.Inward * 45.f + Z * 240.f);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetUseTemperature(true);
		// Warm but not orange: at 1900 K every wall read as one flat orange once the eye adapted to the dark.
		Light->SetTemperature(2600.f);
		Light->SetLightColor(FLinearColor(1.f, 0.96f, 0.92f));
		Light->SetAttenuationRadius(Room.Size >= 2 ? 1250.f : 1000.f);
		Light->SetSourceRadius(8.f);
		Light->SetCastShadows(T.bShadow);
		const float Base = 18.f;
		Light->SetIntensity(Base);
		Light->RegisterComponent();
		Torches.Add(Light);
		TorchBase.Add(Base);
		TorchPhase.Add(FMath::FRandRange(0.f, 100.f));
	}

	Mesh->ClearAllMeshSections();
	UMaterialInterface* Materials[SectionCount] = {
		SurfaceOr(this, TEXT("Stone"), FLinearColor(0.82f, 0.82f, 0.84f, 1.f), FLinearColor(0.42f, 0.4f, 0.37f)),
		// Cool grey rock (the cliff texture is sandy): the torches give the warmth.
		SurfaceOr(this, TEXT("Cliff"), FLinearColor(0.46f, 0.47f, 0.5f, 1.f), FLinearColor(0.3f, 0.28f, 0.26f)),
		SurfaceOr(this, TEXT("Cobble"), FLinearColor(0.72f, 0.72f, 0.74f, 1.f), FLinearColor(0.36f, 0.34f, 0.31f)),
		SurfaceOr(this, TEXT("Iron"), FLinearColor::White, FLinearColor(0.08f, 0.08f, 0.09f)),
		SurfaceOr(this, TEXT("Timber"), FLinearColor::White, FLinearColor(0.25f, 0.15f, 0.08f)),
		WWAssets::MakeTint(this, FLinearColor(1.f, 0.48f, 0.12f), 0.9f, 30.f) };
	for (int32 Section = 0; Section < SectionCount; ++Section)
	{
		Mesh->CreateMeshSection(Section, B[Section].V, B[Section].T, B[Section].N, B[Section].UV, TArray<FColor>(), B[Section].Tan, Section != Flame);
		Mesh->SetMaterial(Section, Materials[Section]);
	}
	Mesh->SetCastShadow(true);
}

void AWWChamberActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float T = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.f;
	for (int32 I = 0; I < Torches.Num(); ++I)
	{
		if (Torches[I])
		{
			const float P = TorchPhase[I];
			Torches[I]->SetIntensity(TorchBase[I] * (0.88f + 0.08f * FMath::Sin(T * 7.3f + P) * FMath::Sin(T * 2.1f + 1.7f * P) + 0.04f * FMath::Sin(T * 17.f + P)));
		}
	}
}

// ------------------------------------------------------------------------------------------------ the manager

AWWUnderground::AWWUnderground()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AWWUnderground::Initialize(AWWTerrain* InTerrain, AWWVegetationManager* InVegetation)
{
	Terrain = InTerrain;
	Vegetation = InVegetation;
}

AWWUnderground* AWWUnderground::Get(const UObject* WorldContext)
{
	const AWWGameMode* Mode = AWWGameMode::Get(WorldContext);
	return Mode ? Mode->GetUnderground() : nullptr;
}

EWWDelveResult AWWUnderground::Plan(const FVector& At, float FacingYaw, int32 Size, FWWChamber& Out) const
{
	Out = FWWChamber();
	if (!Terrain)
	{
		return EWWDelveResult::OffTheLand;
	}
	const float Cell = Terrain->GetCellSize(), Half = Terrain->GetHalfExtent();
	const float Yaw = FMath::Fmod(FMath::RoundToFloat(FacingYaw / 90.f) * 90.f + 720.f, 360.f);
	const FVector2D Dir = StairDirection(Yaw);
	// On a corner of the ground's grid, then 10 cm down the stair: the opening's middle runs along a grid line
	// and it starts just inside a cell, so as few cells as can be are cut out.
	const FVector2D Corner(FMath::RoundToFloat((At.X + Half) / Cell) * Cell - Half, FMath::RoundToFloat((At.Y + Half) / Cell) * Cell - Half);
	Out.At = Corner + Dir * 10.f;
	Out.Yaw = Yaw;
	Out.Size = FMath::Clamp(Size, 0, WWDelve::SizeCount - 1);
	Out.Top = Terrain->GetHeightAt(Out.At.X, Out.At.Y);
	if (!Terrain->IsInside(Out.At.X, Out.At.Y, 1000.f))
	{
		return EWWDelveResult::OffTheLand;
	}

	// The ground round the opening will be levelled to the entrance's height before digging.
	WWDelve::FRoom R = ToRoom(Out);
	const FVector2D Pad = Out.At + Dir * (0.5f * WWDelve::OpenLength(R));
	const float Top = Out.Top;
	const AWWTerrain* Land = Terrain;
	const WWDelve::EPlan Verdict = WWDelve::PlanFloor(R, Terrain->GetWaterLevel(), [Land, Pad, Top](float X, float Y)
	{
		return FVector2D::Distance(FVector2D(X, Y), Pad) < GPadLevel ? Top : Land->GetHeightAt(X, Y);
	});
	Out.Floor = R.Floor;
	if (Verdict == WWDelve::EPlan::Flooded)
	{
		return EWWDelveResult::Flooded;
	}
	if (Verdict == WWDelve::EPlan::TooDeep)
	{
		return EWWDelveResult::TooDeep;
	}
	WWDelve::FRect Rects[2];
	WWDelve::Footprint(R, Rects);
	for (const WWDelve::FRect& Rect : Rects)
	{
		for (int32 K = 0; K < 4; ++K)
		{
			const float Sx = (K & 1) ? 1.f : -1.f, Sy = (K & 2) ? 1.f : -1.f;
			const float C = FMath::Cos(Rect.Angle), S = FMath::Sin(Rect.Angle);
			const float Px = Rect.Cx + Sx * Rect.Hx * C - Sy * Rect.Hy * S, Py = Rect.Cy + Sx * Rect.Hx * S + Sy * Rect.Hy * C;
			if (!Terrain->IsInside(Px, Py, 600.f))
			{
				return EWWDelveResult::OffTheLand;
			}
		}
	}
	for (const FWWChamber& Other : Chambers)
	{
		if (WWDelve::Overlaps(R, ToRoom(Other)))
		{
			return EWWDelveResult::Overlap;
		}
	}
	// The levelling round the new opening (Delve) must not reshape the land over another room.
	if (FindUnderBrush(FVector(Pad, 0.f), 0.85f * GPadRadius) != INDEX_NONE)
	{
		return EWWDelveResult::Overlap;
	}
	return EWWDelveResult::Ok;
}

int32 AWWUnderground::Delve(const FVector& At, float FacingYaw, int32 Size, FString& OutMessage)
{
	FWWChamber Room;
	const EWWDelveResult Result = Plan(At, FacingYaw, Size, Room);
	if (Result != EWWDelveResult::Ok)
	{
		OutMessage = Explain(Result);
		return INDEX_NONE;
	}
	const FVector2D Dir = StairDirection(Room.Yaw);
	const FVector2D Pad = Room.At + Dir * (0.5f * WWDelve::OpenLength(ToRoom(Room)));
	// Level the ground round the opening. The brush falls off toward its edge: a wide radius, a few passes.
	for (int32 Pass = 0; Pass < 5; ++Pass)
	{
		Terrain->ApplyBrush(EWWTerrainBrush::Flatten, FVector(Pad.X, Pad.Y, Room.Top), GPadRadius, 1.f, Room.Top);
	}
	// The land as it now is (the levelling may have taken earth off the roof): never shallower than planned.
	WWDelve::FRoom Again = ToRoom(Room);
	const AWWTerrain* Land = Terrain;
	if (WWDelve::PlanFloor(Again, Terrain->GetWaterLevel(), [Land](float X, float Y) { return Land->GetHeightAt(X, Y); }) == WWDelve::EPlan::Ok)
	{
		Room.Floor = FMath::Min(Room.Floor, Again.Floor);
	}
	if (Vegetation)
	{
		Vegetation->RemovePlants(FVector(Pad.X, Pad.Y, Room.Top), 650.f);
	}
	const int32 Index = Chambers.Add(Room);
	Spawn(Index);
	RebuildHoles();
	OutMessage = FString::Printf(TEXT("Delved a %s room, %.0f m across and %.1f m down: %d steps lead to it."),
		ANSI_TO_TCHAR(WWDelve::SizeName(Room.Size)), WWDelve::Side(Room.Size) / 100.f, (Room.Top - Room.Floor) / 100.f, WWDelve::Steps(ToRoom(Room)));
	return Index;
}

int32 AWWUnderground::FindNear(const FVector& P, float Reach) const
{
	const int32 Inside = FindAt(P, 60.f);
	if (Inside != INDEX_NONE)
	{
		return Inside;
	}
	int32 Best = INDEX_NONE;
	float BestDistance = Reach;
	for (int32 I = 0; I < Chambers.Num(); ++I)
	{
		const FWWChamber& C = Chambers[I];
		const FVector2D Mouth = C.At + StairDirection(C.Yaw) * (0.5f * WWDelve::OpenLength(ToRoom(C)));
		const float D = static_cast<float>(FVector2D::Distance(FVector2D(P.X, P.Y), Mouth));
		if (D < BestDistance && FMath::Abs(P.Z - C.Top) < 500.f)
		{
			Best = I;
			BestDistance = D;
		}
	}
	return Best;
}

bool AWWUnderground::FillIn(int32 Index, FString& OutMessage)
{
	if (!Chambers.IsValidIndex(Index))
	{
		OutMessage = TEXT("There is no delved room here to fill in.");
		return false;
	}
	if (Built.IsValidIndex(Index) && Built[Index])
	{
		Built[Index]->Destroy();
	}
	if (Built.IsValidIndex(Index))
	{
		Built.RemoveAt(Index);
	}
	Chambers.RemoveAt(Index);
	RebuildHoles();
	OutMessage = TEXT("The room is filled in: the earth closes over its stair.");
	return true;
}

void AWWUnderground::SetChambers(const TArray<FWWChamber>& In)
{
	ClearAll();
	for (const FWWChamber& C : In)
	{
		const float Depth = C.Top - C.Floor;
		if (C.Size < 0 || C.Size >= WWDelve::SizeCount || Depth < WWDelve::MinDepth - 1.f || Depth > WWDelve::MaxDepth + 1.f)
		{
			continue;
		}
		Spawn(Chambers.Add(C));
	}
	RebuildHoles();
}

void AWWUnderground::ClearAll()
{
	for (AWWChamberActor* Room : Built)
	{
		if (Room)
		{
			Room->Destroy();
		}
	}
	Built.Reset();
	Chambers.Reset();
	if (Terrain)
	{
		Terrain->SetHoles({});
	}
}

int32 AWWUnderground::FindAt(const FVector& P, float Margin) const
{
	for (int32 I = 0; I < Chambers.Num(); ++I)
	{
		if (WWDelve::Contains(ToRoom(Chambers[I]), P.X, P.Y, P.Z, Margin))
		{
			return I;
		}
	}
	return INDEX_NONE;
}

int32 AWWUnderground::FindUnderBrush(const FVector& Centre, float Radius) const
{
	for (int32 I = 0; I < Chambers.Num(); ++I)
	{
		if (WWDelve::CircleMeets(ToRoom(Chambers[I]), Centre.X, Centre.Y, Radius))
		{
			return I;
		}
	}
	return INDEX_NONE;
}

AWWChamberActor* AWWUnderground::GetBuilt(int32 Index) const
{
	return Built.IsValidIndex(Index) ? Built[Index].Get() : nullptr;
}

void AWWUnderground::Outline(const FWWChamber& Room, TArray<FVector2D>& Out)
{
	const WWDelve::FRoom R = ToRoom(Room);
	const float Run = WWDelve::Run(R), W = 0.5f * WWDelve::StairWidth, H = 0.5f * WWDelve::Side(Room.Size);
	const float Local[8][2] = { { 0.f, -W }, { Run, -W }, { Run, W }, { 0.f, W }, { Run, -H }, { Run + 2.f * H, -H }, { Run + 2.f * H, H }, { Run, H } };
	Out.Reset();
	for (const auto& L : Local)
	{
		float Wx, Wy;
		WWDelve::ToWorld(R, L[0], L[1], Wx, Wy);
		Out.Add(FVector2D(Wx, Wy));
	}
}

FString AWWUnderground::Explain(EWWDelveResult Result)
{
	switch (Result)
	{
	case EWWDelveResult::Flooded:    return TEXT("Too near the water table: a room there would flood. Delve into higher ground, or raise the land here first.");
	case EWWDelveResult::TooDeep:    return TEXT("The land falls away there: the room would lie too deep to keep a roof of earth.");
	case EWWDelveResult::Overlap:    return TEXT("Too close to another delved room.");
	case EWWDelveResult::OffTheLand: return TEXT("Too near the edge of the world.");
	default:                         return TEXT("");
	}
}

void AWWUnderground::RebuildHoles()
{
	if (!Terrain)
	{
		return;
	}
	TArray<FIntPoint> Cells;
	std::vector<std::pair<int32_t, int32_t>> Holes;
	for (const FWWChamber& C : Chambers)
	{
		WWDelve::HoleCells(ToRoom(C), Terrain->GetCellSize(), Terrain->GetHalfExtent(), Terrain->GetCellsPerSide(), Holes);
		for (const std::pair<int32_t, int32_t>& Hole : Holes)
		{
			Cells.Add(FIntPoint(Hole.first, Hole.second));
		}
	}
	Terrain->SetHoles(Cells);
}

void AWWUnderground::Spawn(int32 Index)
{
	if (!Chambers.IsValidIndex(Index) || !GetWorld() || !Terrain)
	{
		return;
	}
	const FWWChamber& C = Chambers[Index];
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	AWWChamberActor* Room = GetWorld()->SpawnActor<AWWChamberActor>(AWWChamberActor::StaticClass(),
		FTransform(FRotator(0.f, C.Yaw, 0.f), FVector(C.At.X, C.At.Y, 0.f)), Params);
	if (Room)
	{
		Room->Build(C, Terrain->GetCellSize(), Terrain->GetHalfExtent(), Terrain->GetCellsPerSide());
	}
	if (Built.Num() < Chambers.Num())
	{
		Built.SetNum(Chambers.Num());
	}
	Built[Index] = Room;
}

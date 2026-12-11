// Arcane Realms: The Worldweaver
#include "World/WWKarst.h"

#include "ArcaneRealms.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/WWAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "World/WWTerrain.h"

namespace
{
	const int32 Sides = 28;
	const int32 Rings = 22;

	/** A pillar's radius at height share T and angle A: narrowing upward, bulging, fluted, rounded on top. */
	float PillarRadius(const FWWKarstPillar& P, float T, float A)
	{
		FRandomStream Rng(P.Shape);
		float Shape = 1.f - 0.30f * T;
		Shape += 0.14f * FMath::Sin(PI * (T * Rng.FRandRange(1.1f, 2.2f) + Rng.FRandRange(0.f, 1.f)));
		float Rough = 0.f;
		for (int32 K = 2; K <= 6; ++K)
		{
			const float Amp = Rng.FRandRange(0.02f, 0.09f) / (K * 0.5f);
			Rough += Amp * FMath::Sin(K * A + Rng.FRandRange(0.f, 2.f * PI) + T * Rng.FRandRange(-5.f, 5.f));
		}
		// Rain fluting: fine vertical grooves.
		Rough += 0.045f * FMath::Sin(13.f * A + Rng.FRandRange(0.f, 6.f) + 0.6f * FMath::Sin(T * 9.f));
		// The rim of the flat, overgrown top is worn round.
		const float Top = T > 0.96f ? 1.f - 0.18f * FMath::Square((T - 0.96f) / 0.04f) : 1.f;
		return P.Radius * Shape * (1.f + Rough) * Top;
	}
}

AWWKarst::AWWKarst()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	Rock = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Rock"));
	SetRootComponent(Rock);
	Rock->bUseComplexAsSimpleCollision = true;
	Rock->bUseAsyncCooking = true;
	Rock->SetCollisionProfileName(TEXT("BlockAll"));
	Falls = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Falls"));
	Falls->SetupAttachment(Rock);
	Falls->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Falls->SetCastShadow(false);
}

void AWWKarst::Initialize(AWWTerrain* InTerrain)
{
	Terrain = InTerrain;
}

FVector2D AWWKarst::GetCentre() const
{
	FVector2D Sum = FVector2D::ZeroVector;
	for (const FWWKarstPillar& P : Pillars)
	{
		Sum += P.At;
	}
	return Pillars.Num() > 0 ? Sum / Pillars.Num() : FVector2D::ZeroVector;
}

void AWWKarst::Generate(int32 Seed, const TArray<FVector4>& KeepClear)
{
	Pillars.Reset();
	if (!Terrain)
	{
		Build();
		return;
	}
	const float Water = Terrain->GetWaterLevel();
	const float Half = Terrain->GetHalfExtent() - 4000.f;
	const float ClusterR = 2600.f;
	float Best = -1.f;
	FVector2D Centre = FVector2D::ZeroVector;
	for (float Y = -Half; Y <= Half; Y += 1000.f)
	{
		for (float X = -Half; X <= Half; X += 1000.f)
		{
			const FVector2D At(X, Y);
			bool bClear = true;
			for (const FVector4& K : KeepClear)
			{
				if (FVector2D::Distance(FVector2D(K.X, K.Y), At) < K.Z + ClusterR + 1500.f)
				{
					bClear = false;
					break;
				}
			}
			if (!bClear)
			{
				continue;
			}
			// Wet, low ground scores; open water scores most. Mountains do not.
			float Score = 0.f;
			for (int32 S = 0; S < 25; ++S)
			{
				const FVector2D Q = At + FVector2D((S % 5 - 2) * 0.5f, (S / 5 - 2) * 0.5f) * ClusterR;
				const float Above = (Terrain->GetHeightAt(Q.X, Q.Y) - Water) * 0.01f;
				Score += Above < 0.f ? 1.f : 1.f - FMath::SmoothStep(0.f, 12.f, Above);
			}
			Score += 0.0001f * FMath::Abs(FMath::Sin(X * 0.00013f + Y * 0.00007f + Seed));
			if (Score > Best)
			{
				Best = Score;
				Centre = At;
			}
		}
	}
	if (Best < 0.f)
	{
		UE_LOG(LogArcane, Warning, TEXT("Karst: no room for pillars."));
		Build();
		return;
	}
	FRandomStream Rng(Seed * 4099 + 3);
	for (int32 Try = 0; Try < 200 && Pillars.Num() < 14; ++Try)
	{
		FWWKarstPillar P;
		const float A = Rng.FRandRange(0.f, 2.f * PI);
		const float D = ClusterR * FMath::Sqrt(Rng.FRand());
		P.At = Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D;
		P.Radius = Rng.FRandRange(320.f, 720.f);
		P.Height = P.Radius * Rng.FRandRange(4.5f, 7.f) * (1.15f - 0.35f * D / ClusterR);
		P.Shape = Rng.RandRange(1, 1 << 20);
		bool bRoom = true;
		for (const FWWKarstPillar& O : Pillars)
		{
			if (FVector2D::Distance(O.At, P.At) < O.Radius + P.Radius + 250.f)
			{
				bRoom = false;
				break;
			}
		}
		if (bRoom)
		{
			Pillars.Add(P);
		}
	}
	UE_LOG(LogArcane, Log, TEXT("Karst: %d pillars round %s."), Pillars.Num(), *Centre.ToString());
	Build();
}

void AWWKarst::SetPillars(const TArray<FWWKarstPillar>& In)
{
	Pillars = In;
	Build();
}

void AWWKarst::Build()
{
	Rock->ClearAllMeshSections();
	for (UInstancedStaticMeshComponent* G : Greenery)
	{
		if (G) { G->DestroyComponent(); }
	}
	Greenery.Reset();
	Falls->ClearAllMeshSections();
	FallSections = 0;
	FallSpots.Reset();
	for (UProceduralMeshComponent* Ring : Ripples)
	{
		if (Ring) { Ring->DestroyComponent(); }
	}
	Ripples.Reset();
	RippleMaterials.Reset();
	for (ULocalFogVolumeComponent* Bank : Spray)
	{
		if (Bank) { Bank->DestroyComponent(); }
	}
	Spray.Reset();
	if (Pillars.Num() == 0 || !Terrain)
	{
		return;
	}
	if (FallMaterials.Num() == 0)
	{
		// Core of the fall, its thinner veil, and the foam where it lands.
		// 0 / 3: two kinds of strand (broad slow, fine fast); 1: the thin veil over them; 2: foam swirling on the pool.
		FallMaterials.Add(WWAssets::MakeFalls(this, FLinearColor(0.62f, 0.74f, 0.80f), 0.85f, 1.3f, FVector2D(1.6f, 0.5f), 0.18f));
		FallMaterials.Add(WWAssets::MakeFalls(this, FLinearColor(0.75f, 0.84f, 0.90f), 0.30f, 1.0f, FVector2D(3.0f, 0.35f), 0.12f));
		FallMaterials.Add(WWAssets::MakeFalls(this, FLinearColor(0.80f, 0.86f, 0.90f), 0.45f, 0.12f, FVector2D(1.5f, 2.0f), 0.1f));
		FallMaterials.Add(WWAssets::MakeFalls(this, FLinearColor(0.55f, 0.68f, 0.76f), 0.75f, 1.7f, FVector2D(2.4f, 0.8f), 0.15f));
		FallMaterials.Add(WWAssets::MakeFalls(this, FLinearColor(0.78f, 0.84f, 0.88f), 0.6f, 0.6f, FVector2D(2.f, 1.f), 0.1f));
	}
	// The three tallest pillars carry a waterfall each.
	TArray<int32> ByHeight;
	for (int32 I = 0; I < Pillars.Num(); ++I) { ByHeight.Add(I); }
	ByHeight.Sort([this](int32 A, int32 B) { return Pillars[A].Height > Pillars[B].Height; });
	TSet<int32> WithFall;
	for (int32 I = 0; I < FMath::Min(3, ByHeight.Num()); ++I) { WithFall.Add(ByHeight[I]); }

	UMaterialInterface* Surface = WWAssets::MakeSurface(this, TEXT("Cliff"), FLinearColor(0.72f, 0.76f, 0.72f, 1.f));
	if (!Surface)
	{
		Surface = WWAssets::MakeSurface(this, TEXT("Stone"), FLinearColor::White);
	}

	// Trees and bushes for the tops, from the imported nature meshes.
	TArray<UStaticMesh*> Trees, Bushes;
	WWAssets::FindNatureMeshes(TEXT("Pine"), Trees);
	WWAssets::FindNatureMeshes(TEXT("Bush"), Bushes);
	TMap<UStaticMesh*, TArray<FTransform>> Plantings;

	for (int32 Index = 0; Index < Pillars.Num(); ++Index)
	{
		const FWWKarstPillar& P = Pillars[Index];
		// Sink the foot below the lowest ground round it so no gap shows.
		float Foot = Terrain->GetHeightAt(P.At.X, P.At.Y);
		for (int32 S = 0; S < 12; ++S)
		{
			const float A = 2.f * PI * S / 12.f;
			Foot = FMath::Min(Foot, Terrain->GetHeightAt(P.At.X + P.Radius * 1.2f * FMath::Cos(A), P.At.Y + P.Radius * 1.2f * FMath::Sin(A)));
		}
		Foot = FMath::Min(Foot, Terrain->GetWaterLevel()) - 400.f;
		const float Height = P.Height + 400.f;

		TArray<FVector> V;
		TArray<FVector> N;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tan;
		TArray<int32> Tri;
		for (int32 R = 0; R <= Rings; ++R)
		{
			const float T = static_cast<float>(R) / Rings;
			const float Z = Foot + Height * T;
			for (int32 S = 0; S <= Sides; ++S)
			{
				const float A = 2.f * PI * S / Sides;
				const float Rad = PillarRadius(P, T, A);
				V.Add(FVector(P.At.X + Rad * FMath::Cos(A), P.At.Y + Rad * FMath::Sin(A), Z));
				UV.Add(FVector2D(A * P.Radius / 400.f, -Z / 400.f));
				N.Add(FVector::ZeroVector);
				Tan.Add(FProcMeshTangent(FVector(-FMath::Sin(A), FMath::Cos(A), 0.f), false));
			}
		}
		const int32 Row = Sides + 1;
		for (int32 R = 0; R < Rings; ++R)
		{
			for (int32 S = 0; S < Sides; ++S)
			{
				const int32 A0 = R * Row + S, A1 = A0 + 1, B0 = A0 + Row, B1 = B0 + 1;
				Tri.Append({ A0, B0, A1, A1, B0, B1 });
			}
		}
		// Cap the top.
		const int32 Apex = V.Add(FVector(P.At.X, P.At.Y, Foot + Height + 8.f));
		UV.Add(FVector2D::ZeroVector);
		N.Add(FVector::ZeroVector);
		Tan.Add(FProcMeshTangent(FVector(1.f, 0.f, 0.f), false));
		for (int32 S = 0; S < Sides; ++S)
		{
			const int32 A0 = Rings * Row + S;
			Tri.Append({ A0, Apex, A0 + 1 });
		}
		// Smooth normals from the faces (wound so they face outward in Unreal's convention).
		for (int32 I = 0; I + 2 < Tri.Num(); I += 3)
		{
			const FVector& P0 = V[Tri[I]];
			const FVector Face = FVector::CrossProduct(V[Tri[I + 2]] - P0, V[Tri[I + 1]] - P0);
			N[Tri[I]] += Face;
			N[Tri[I + 1]] += Face;
			N[Tri[I + 2]] += Face;
		}
		for (int32 S = 0; S < Rings + 1; ++S)
		{
			// The seam column shares position with the first: give both the same normal.
			N[S * Row] += N[S * Row + Sides];
			N[S * Row + Sides] = N[S * Row];
		}
		for (FVector& Normal : N)
		{
			Normal = Normal.GetSafeNormal();
		}
		Rock->CreateMeshSection(Index, V, Tri, N, UV, TArray<FColor>(), Tan, true);
		Rock->SetMaterial(Index, Surface);
		if (WithFall.Contains(Index))
		{
			// Face the falls away from the cluster's middle, so they are seen from the shore.
			const FVector2D Out = (P.At - GetCentre()).GetSafeNormal();
			const float Facing = Out.IsNearlyZero() ? 0.f : FMath::Atan2(Out.Y, Out.X);
			AddFall(P, Foot, Height, Facing + FRandomStream(P.Shape).FRandRange(-0.4f, 0.4f));
		}

		// Greenery on the summit.
		FRandomStream Rng(P.Shape + 11);
		const float TopZ = Foot + Height;
		// The flat top is a little narrower than the pillar's foot: stay well inside its worn rim.
		const float TopR = P.Radius * 0.7f * 0.82f;
		const int32 Count = FMath::Clamp(FMath::RoundToInt(P.Radius / 100.f), 2, 7);
		for (int32 I = 0; I < Count; ++I)
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI);
			const float D = Rng.FRandRange(0.f, 0.6f) * TopR;
			const FVector At(P.At.X + D * FMath::Cos(A), P.At.Y + D * FMath::Sin(A), TopZ - 15.f);
			if (Trees.Num() > 0)
			{
				Plantings.FindOrAdd(Trees[Rng.RandRange(0, Trees.Num() - 1)]).Add(FTransform(FRotator(Rng.FRandRange(-6.f, 6.f), Rng.FRandRange(0.f, 360.f), 0.f), At, FVector(Rng.FRandRange(0.8f, 1.5f))));
			}
			if (Bushes.Num() > 0)
			{
				const float BushD = Rng.FRandRange(0.2f, 0.7f) * TopR;
				const FVector BushAt(P.At.X + BushD * FMath::Cos(A + 1.7f), P.At.Y + BushD * FMath::Sin(A + 1.7f), TopZ - 10.f);
				Plantings.FindOrAdd(Bushes[Rng.RandRange(0, Bushes.Num() - 1)]).Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), BushAt, FVector(Rng.FRandRange(1.6f, 2.8f))));
			}
		}
	}
	for (TPair<UStaticMesh*, TArray<FTransform>>& Planting : Plantings)
	{
		UInstancedStaticMeshComponent* Layer = NewObject<UInstancedStaticMeshComponent>(this);
		Layer->SetupAttachment(Rock);
		Layer->SetStaticMesh(Planting.Key);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetMobility(EComponentMobility::Movable);
		Layer->RegisterComponent();
		Layer->AddInstances(Planting.Value, false, true);
		Greenery.Add(Layer);
	}
}

void AWWKarst::AddFall(const FWWKarstPillar& P, float Foot, float Height, float Facing)
{
	const float Water = Terrain->GetWaterLevel();
	const FVector2D Dir(FMath::Cos(Facing), FMath::Sin(Facing));
	const FVector Across(-Dir.Y, Dir.X, 0.f);
	const float TopZ = Foot + Height;
	const float RimR = PillarRadius(P, 1.f, Facing);
	const float BaseX = P.At.X + Dir.X * (P.Radius + 120.f), BaseY = P.At.Y + Dir.Y * (P.Radius + 120.f);
	const float Bottom = FMath::Max(Terrain->GetHeightAt(BaseX, BaseY), Water) - 10.f;
	if (TopZ - Bottom < 400.f)
	{
		return;
	}

	// The path: across the top, over the worn rim, then down the side, leaving the rock a little more as it falls.
	struct FRow { FVector At; float Width; };
	TArray<FRow> Rows;
	const float StartR = RimR * 0.35f;
	for (int32 K = 0; K <= 3; ++K)
	{
		const float R = FMath::Lerp(StartR, RimR + 6.f, K / 3.f);
		Rows.Add({ FVector(P.At.X + Dir.X * R, P.At.Y + Dir.Y * R, TopZ + 4.f - 14.f * (K / 3.f)), 60.f + 10.f * K });
	}
	const int32 Steps = 26;
	for (int32 K = 1; K <= Steps; ++K)
	{
		const float F = static_cast<float>(K) / Steps;
		const float Z = FMath::Lerp(TopZ - 30.f, Bottom, F);
		const float T = FMath::Clamp((Z - Foot) / Height, 0.f, 1.f);
		const float R = PillarRadius(P, T, Facing) + 22.f + 110.f * FMath::Pow(F, 1.6f);
		Rows.Add({ FVector(P.At.X + Dir.X * R, P.At.Y + Dir.Y * R, Z), 95.f + 120.f * F });
	}

	auto Ribbon = [&](float WidthScale, float Lift, int32 Material, float Shift = 0.f)
	{
		TArray<FVector> V, N;
		TArray<FVector2D> UV;
		TArray<int32> Tri;
		float Along = 0.f;
		for (int32 K = 0; K < Rows.Num(); ++K)
		{
			if (K > 0) { Along += FVector::Dist(Rows[K].At, Rows[K - 1].At); }
			const FVector Out = FVector(Dir.X, Dir.Y, 0.f);
			const float W = Rows[K].Width * WidthScale * 0.5f;
			const FVector Mid = Rows[K].At + Out * Lift + Across * Shift * Rows[K].Width;
			V.Add(Mid - Across * W);
			V.Add(Mid + Across * W);
			N.Add(Out);
			N.Add(Out);
			UV.Add(FVector2D(0.f, Along / 300.f));
			UV.Add(FVector2D(1.f, Along / 300.f));
		}
		for (int32 K = 0; K + 1 < Rows.Num(); ++K)
		{
			const int32 A = K * 2;
			// Both sides: the sheet is seen from the rock's side too when the camera is close.
			Tri.Append({ A, A + 1, A + 2, A + 1, A + 3, A + 2 });
			Tri.Append({ A, A + 2, A + 1, A + 1, A + 2, A + 3 });
		}
		Falls->CreateMeshSection(FallSections, V, Tri, N, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		Falls->SetMaterial(FallSections, FallMaterials[Material]);
		++FallSections;
	};
	// Several strands of different width side by side read as falling water; a wide thin veil lies over them.
	FRandomStream Rng(P.Shape + 77);
	for (int32 Strand = 0; Strand < 5; ++Strand)
	{
		Ribbon(Rng.FRandRange(0.22f, 0.45f), 4.f + 5.f * Strand, Strand % 2 == 0 ? 0 : 3, Rng.FRandRange(-0.38f, 0.38f));
	}
	Ribbon(1.6f, 34.f, 1);

	// Foam where it lands: a flat ring of white on the water.
	{
		const FVector Land = Rows.Last().At + FVector(0.f, 0.f, 12.f);
		TArray<FVector> V, N;
		TArray<FVector2D> UV;
		TArray<int32> Tri;
		// A ring of foam round where it strikes: U runs from its inner to its outer edge (both soft), V round it.
		const int32 FoamSides = 28;
		for (int32 I = 0; I <= FoamSides; ++I)
		{
			const float A = 2.f * PI * I / FoamSides;
			const float Wobble = 1.f + 0.07f * FMath::Sin(3.f * A + 1.3f) + 0.05f * FMath::Sin(7.f * A + 0.4f) + 0.03f * FMath::Sin(13.f * A);
			const FVector Out(FMath::Cos(A), FMath::Sin(A) * 0.8f, 0.f);
			V.Add(Land + Out * 20.f);
			V.Add(Land + Out * 300.f * Wobble);
			N.Add(FVector::UpVector);
			N.Add(FVector::UpVector);
			UV.Add(FVector2D(0.02f, 4.f * I / FoamSides));
			UV.Add(FVector2D(0.98f, 4.f * I / FoamSides));
		}
		for (int32 I = 0; I < FoamSides; ++I)
		{
			const int32 B = I * 2;
			Tri.Append({ B, B + 2, B + 1, B + 1, B + 2, B + 3 });
		}
		Falls->CreateMeshSection(FallSections, V, Tri, N, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		Falls->SetMaterial(FallSections, FallMaterials[2]);
		++FallSections;

		// A tight, bright boil of white water right where it strikes: a second, smaller ring, swirling faster.
		{
			TArray<FVector> V2, N2;
			TArray<FVector2D> UV2;
			for (int32 I = 0; I <= FoamSides; ++I)
			{
				const float A = 2.f * PI * I / FoamSides;
				const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.f);
				V2.Add(Land + FVector(0.f, 0.f, 3.f));
				V2.Add(Land + FVector(0.f, 0.f, 3.f) + Out * 170.f * (1.f + 0.05f * FMath::Sin(4.f * A + 2.f) + 0.03f * FMath::Sin(9.f * A)));
				N2.Add(FVector::UpVector);
				N2.Add(FVector::UpVector);
				UV2.Add(FVector2D(0.35f, 6.f * I / FoamSides));
				UV2.Add(FVector2D(0.98f, 6.f * I / FoamSides));
			}
			Falls->CreateMeshSection(FallSections, V2, Tri, N2, UV2, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			Falls->SetMaterial(FallSections, FallMaterials[4]);
			++FallSections;
		}
		FallSpots.Add(Land);

		// Ripple rings: a thin annulus 0.8 .. 1.0 of a metre across; Tick grows and fades each in turn.
		for (int32 R = 0; R < RipplesPerFall; ++R)
		{
			UProceduralMeshComponent* Ring = NewObject<UProceduralMeshComponent>(this);
			Ring->SetupAttachment(Rock);
			Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ring->SetCastShadow(false);
			TArray<FVector> RV, RN;
			TArray<FVector2D> RUV;
			TArray<int32> RT;
			const int32 RingSides = 40;
			for (int32 I = 0; I <= RingSides; ++I)
			{
				const float A = 2.f * PI * I / RingSides;
				const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.f);
				RV.Add(Out * 91.f);
				RV.Add(Out * 100.f);
				RN.Add(FVector::UpVector);
				RN.Add(FVector::UpVector);
				RUV.Add(FVector2D(0.f, 8.f * I / RingSides));
				RUV.Add(FVector2D(1.f, 8.f * I / RingSides));
			}
			for (int32 I = 0; I < RingSides; ++I)
			{
				const int32 B = I * 2;
				RT.Append({ B, B + 2, B + 1, B + 1, B + 2, B + 3 });
			}
			Ring->CreateMeshSection(0, RV, RT, RN, RUV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
			UMaterialInstanceDynamic* Mat = WWAssets::MakeFalls(this, FLinearColor(0.85f, 0.90f, 0.94f), 0.f, 0.05f, FVector2D(1.f, 3.f), 0.1f);
			Ring->SetMaterial(0, Mat);
			Ring->RegisterComponent();
			Ring->SetWorldLocation(FVector(Land.X, Land.Y, Land.Z + 1.f));   // just above the water surface
			Ripples.Add(Ring);
			RippleMaterials.Add(Mat);
		}

		// Spray: a small bright cloud where the water strikes.
		ULocalFogVolumeComponent* Bank = NewObject<ULocalFogVolumeComponent>(this);
		Bank->SetupAttachment(Rock);
		const float Base = ULocalFogVolumeComponent::GetBaseVolumeSize();
		Bank->SetWorldLocation(Land + FVector(0.f, 0.f, 80.f));
		Bank->SetWorldScale3D(FVector(420.f / Base, 420.f / Base, 320.f / Base));
		Bank->FogAlbedo = FLinearColor(0.95f, 0.97f, 1.f);
		Bank->FogPhaseG = 0.4f;
		Bank->RadialFogExtinction = 0.35f;
		Bank->HeightFogExtinction = 0.f;
		Bank->RegisterComponent();
		Spray.Add(Bank);
	}
}

void AWWKarst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Ripples.Num() == 0)
	{
		return;
	}
	RippleClock += DeltaSeconds;
	const float Period = 2.6f;
	for (int32 I = 0; I < Ripples.Num(); ++I)
	{
		UProceduralMeshComponent* Ring = Ripples[I];
		UMaterialInstanceDynamic* Mat = RippleMaterials.IsValidIndex(I) ? RippleMaterials[I].Get() : nullptr;
		if (!Ring || !Mat)
		{
			continue;
		}
		// Each fall's rings start a third of a period apart; a ring spreads from 2 m to nearly 8 m in radius and fades.
		const float T = FMath::Fractional(RippleClock / Period + static_cast<float>(I % RipplesPerFall) / RipplesPerFall + 0.17f * (I / RipplesPerFall));
		const float Scale = 2.2f + 5.5f * FMath::Pow(T, 0.7f);
		Ring->SetRelativeScale3D(FVector(Scale, Scale * 0.85f, 1.f));
		Mat->SetScalarParameterValue(TEXT("Opacity"), 0.28f * FMath::SmoothStep(0.f, 0.12f, T) * FMath::Pow(1.f - T, 1.6f));
	}
}

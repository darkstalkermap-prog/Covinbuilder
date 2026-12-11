// Arcane Realms: The Worldweaver
#include "UI/WWPiecePictures.h"

#include "Building/WWBuildCatalog.h"
#include "Building/WWBuildTypes.h"
#include "Engine/Texture2D.h"

namespace
{
	struct FPicturePoly
	{
		TArray<FVector, TInlineAllocator<16>> Points;
		FLinearColor Color;
	};

	/** Every face of a part, with its colour shaded by a light from the front left above. */
	void AddPartFaces(const FWWPartDef& Part, const FTransform& Place, const FLinearColor& Base, float Glow, TArray<FPicturePoly>& Out)
	{
		const int32 N = Part.Profile.Num();
		if (N < 3)
		{
			return;
		}
		TArray<FVector> Corners;
		Part.GetCorners(Corners);
		for (FVector& C : Corners)
		{
			C = Place.TransformPosition(C);
		}
		FVector Centroid = FVector::ZeroVector;
		for (const FVector& C : Corners) { Centroid += C; }
		Centroid /= Corners.Num();

		static const FVector Light = FVector(-0.45f, -0.75f, 0.9f).GetSafeNormal();
		auto Add = [&](std::initializer_list<int32> Indices)
		{
			FPicturePoly& P = Out.AddDefaulted_GetRef();
			for (const int32 I : Indices) { P.Points.Add(Corners[I]); }
			if (P.Points.Num() < 3) { Out.Pop(); return; }
			FVector Normal = FVector::CrossProduct(P.Points[2] - P.Points[0], P.Points[1] - P.Points[0]).GetSafeNormal();
			if (FVector::DotProduct(Normal, P.Points[0] - Centroid) < 0.f) { Normal = -Normal; }
			const float Lit = 0.42f + 0.58f * FMath::Max(0.f, FVector::DotProduct(Normal, Light)) + 0.08f * Normal.Z;
			P.Color = Base * Lit + Base * Glow;
			P.Color.A = 1.f;
		};
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FPicturePoly& P = Out.AddDefaulted_GetRef();
			for (int32 I = 0; I < N; ++I) { P.Points.Add(Corners[Side * N + I]); }
			FVector Normal = FVector::CrossProduct(P.Points[2] - P.Points[0], P.Points[1] - P.Points[0]).GetSafeNormal();
			if (FVector::DotProduct(Normal, P.Points[0] - Centroid) < 0.f) { Normal = -Normal; }
			const float Lit = 0.42f + 0.58f * FMath::Max(0.f, FVector::DotProduct(Normal, Light)) + 0.08f * Normal.Z;
			P.Color = Base * Lit + Base * Glow;
			P.Color.A = 1.f;
		}
		for (int32 I = 0; I < N; ++I)
		{
			const int32 J = (I + 1) % N;
			Add({ I, J, N + J, N + I });
		}
	}

	void AddPiece(const FWWPieceDef& Def, const FTransform& Place, const FLinearColor* Paint, TArray<FPicturePoly>& Out)
	{
		// A stair that rises is drawn risen; everything else that moves is drawn shut.
		const bool bShowOpen = Def.FirstMoving >= 0 && Def.Shift.Z > 0.f;
		const FTransform Open = FTransform(-Def.Pivot) * FTransform(Def.Turn) * FTransform(Def.Pivot + Def.Shift);
		for (int32 I = 0; I < Def.Parts.Num(); ++I)
		{
			const FWWPartDef& Part = Def.Parts[I];
			const int32 Slot = FMath::Clamp(Part.Slot, 0, WWBuildSlot::Count - 1);
			FLinearColor Base = Def.Colors[Slot];
			if (Paint && Slot == WWBuildSlot::Primary)
			{
				Base = *Paint;
			}
			// Linear colours are dark on a picture; lift them a little toward how they read in the lit world.
			Base = FLinearColor(FMath::Pow(Base.R, 0.8f), FMath::Pow(Base.G, 0.8f), FMath::Pow(Base.B, 0.8f));
			const float Glow = FMath::Clamp(Def.Emissive[Slot] * 0.15f, 0.f, 0.8f);
			const bool bMoving = Def.FirstMoving >= 0 && I >= Def.FirstMoving;
			AddPartFaces(Part, bMoving && bShowOpen ? Open * Place : Place, Base, Glow, Out);
		}
	}

	UTexture2D* Draw(UObject* Outer, const TArray<FPicturePoly>& Polys, int32 Size)
	{
		Size = FMath::Clamp(Size, 16, 512);
		const int32 S = Size * 2;   // drawn twice as large, then averaged down for smooth edges

		// The view: from the front (-Y), a little to the left (-X) and above.
		const FVector Forward = FVector(0.5f, 1.f, -0.72f).GetSafeNormal();
		const FVector Right = FVector(-Forward.Y, Forward.X, 0.f).GetSafeNormal();
		const FVector Up = (FVector::UpVector - Forward * FVector::DotProduct(Forward, FVector::UpVector)).GetSafeNormal();

		FBox2D Bounds(ForceInit);
		for (const FPicturePoly& P : Polys)
		{
			for (const FVector& V : P.Points)
			{
				Bounds += FVector2D(FVector::DotProduct(V, Right), -FVector::DotProduct(V, Up));
			}
		}
		if (!Bounds.bIsValid)
		{
			return nullptr;
		}
		const FVector2D Extent = Bounds.GetSize();
		const double Scale = (S * 0.88) / FMath::Max3<double>(Extent.X, Extent.Y, 1.0);
		const FVector2D Offset = FVector2D(S, S) * 0.5f - Bounds.GetCenter() * Scale;

		TArray<FLinearColor> Color;
		TArray<float> Depth;
		Color.Init(FLinearColor(0.f, 0.f, 0.f, 0.f), S * S);
		Depth.Init(TNumericLimits<float>::Max(), S * S);
		for (const FPicturePoly& P : Polys)
		{
			TArray<FVector, TInlineAllocator<16>> Screen;
			for (const FVector& V : P.Points)
			{
				const FVector2D Flat = FVector2D(FVector::DotProduct(V, Right), -FVector::DotProduct(V, Up)) * Scale + Offset;
				Screen.Add(FVector(Flat.X, Flat.Y, FVector::DotProduct(V, Forward)));
			}
			for (int32 T = 1; T + 1 < Screen.Num(); ++T)
			{
				const FVector A = Screen[0], B = Screen[T], C = Screen[T + 1];
				const float Area = (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
				if (FMath::Abs(Area) < 1e-4f)
				{
					continue;
				}
				const int32 X0 = FMath::Clamp(FMath::FloorToInt(FMath::Min3(A.X, B.X, C.X)), 0, S - 1);
				const int32 X1 = FMath::Clamp(FMath::CeilToInt(FMath::Max3(A.X, B.X, C.X)), 0, S - 1);
				const int32 Y0 = FMath::Clamp(FMath::FloorToInt(FMath::Min3(A.Y, B.Y, C.Y)), 0, S - 1);
				const int32 Y1 = FMath::Clamp(FMath::CeilToInt(FMath::Max3(A.Y, B.Y, C.Y)), 0, S - 1);
				for (int32 Y = Y0; Y <= Y1; ++Y)
				{
					for (int32 X = X0; X <= X1; ++X)
					{
						const float Px = X + 0.5f, Py = Y + 0.5f;
						const float W0 = ((B.X - Px) * (C.Y - Py) - (B.Y - Py) * (C.X - Px)) / Area;
						const float W1 = ((C.X - Px) * (A.Y - Py) - (C.Y - Py) * (A.X - Px)) / Area;
						const float W2 = 1.f - W0 - W1;
						if (W0 < 0.f || W1 < 0.f || W2 < 0.f)
						{
							continue;
						}
						const float Z = W0 * A.Z + W1 * B.Z + W2 * C.Z;
						const int32 I = Y * S + X;
						if (Z < Depth[I])
						{
							Depth[I] = Z;
							Color[I] = P.Color;
						}
					}
				}
			}
		}

		UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
		if (!Texture)
		{
			return nullptr;
		}
		Texture->SRGB = true;
		Texture->Filter = TF_Bilinear;
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		FColor* Out = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				FLinearColor Sum(0.f, 0.f, 0.f, 0.f);
				for (int32 K = 0; K < 4; ++K)
				{
					const FLinearColor& C = Color[(Y * 2 + K / 2) * S + X * 2 + K % 2];
					Sum += FLinearColor(C.R * C.A, C.G * C.A, C.B * C.A, C.A);
				}
				const float A = Sum.A / 4.f;
				const FLinearColor Mean = A > 0.f ? FLinearColor(Sum.R / Sum.A, Sum.G / Sum.A, Sum.B / Sum.A, A) : FLinearColor(0.f, 0.f, 0.f, 0.f);
				FColor Pixel = FLinearColor(FMath::Clamp(Mean.R, 0.f, 1.f), FMath::Clamp(Mean.G, 0.f, 1.f), FMath::Clamp(Mean.B, 0.f, 1.f)).ToFColor(true);
				Pixel.A = static_cast<uint8>(FMath::RoundToInt(A * 255.f));
				Out[Y * Size + X] = Pixel;
			}
		}
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		return Texture;
	}
}

UTexture2D* WWPiecePictures::Piece(UObject* Outer, const FWWPieceDef& Def, int32 Size)
{
	TArray<FPicturePoly> Polys;
	AddPiece(Def, FTransform::Identity, nullptr, Polys);
	return Draw(Outer, Polys, Size);
}

UTexture2D* WWPiecePictures::Structure(UObject* Outer, const FWWStructureDef& Def, int32 Size)
{
	TArray<FPicturePoly> Polys;
	for (const FWWStructureEntry& Entry : Def.Entries)
	{
		if (const FWWPieceDef* Piece = FWWBuildCatalog::Find(Entry.PieceId))
		{
			const FLinearColor Paint = Entry.Paint;
			AddPiece(*Piece, FTransform(FRotator(0.f, Entry.Yaw, 0.f), Entry.Location), Paint.A > 0.f ? &Paint : nullptr, Polys);
		}
	}
	return Draw(Outer, Polys, Size);
}

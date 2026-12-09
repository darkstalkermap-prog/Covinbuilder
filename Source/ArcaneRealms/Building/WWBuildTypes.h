// Arcane Realms: The Worldweaver
// Data model of the building system. A piece is a set of convex prisms; walls,
// roofs, furniture and whole structures are all described with the same data.
#pragma once

#include "CoreMinimal.h"

/** Material slots every piece can use. */
namespace WWBuildSlot
{
	enum Type : int32 { Primary = 0, Secondary = 1, Accent = 2, Count = 3 };
}

/** A convex prism: a convex polygon in the piece's YZ plane, extruded along X. */
struct FWWPartDef
{
	FVector Center = FVector::ZeroVector;
	float LengthX = 100.f;
	TArray<FVector2D> Profile;
	int32 Slot = WWBuildSlot::Primary;

	/** The 2*N corner points in piece space. */
	void GetCorners(TArray<FVector>& Out) const
	{
		Out.Reset(Profile.Num() * 2);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float X = Center.X + (Side == 0 ? -0.5f : 0.5f) * LengthX;
			for (const FVector2D& P : Profile)
			{
				Out.Add(FVector(X, Center.Y + P.X, Center.Z + P.Y));
			}
		}
	}
};

/** A placeable building piece or piece of furniture. The origin is its base centre. */
struct FWWPieceDef
{
	FName Id;
	FString DisplayName;
	FString Category;
	TArray<FWWPartDef> Parts;
	FLinearColor Colors[WWBuildSlot::Count] = { FLinearColor(0.6f, 0.6f, 0.6f), FLinearColor(0.1f, 0.07f, 0.04f), FLinearColor(0.3f, 0.4f, 0.5f) };
	float Emissive[WWBuildSlot::Count] = { 0.f, 0.f, 0.f };
	float Roughness[WWBuildSlot::Count] = { 0.9f, 0.8f, 0.3f };

	FWWPieceDef& Box(const FVector& Center, const FVector& Size, int32 Slot = WWBuildSlot::Primary)
	{
		FWWPartDef Part;
		Part.Center = Center;
		Part.LengthX = Size.X;
		Part.Slot = Slot;
		const float Hy = Size.Y * 0.5f, Hz = Size.Z * 0.5f;
		Part.Profile = { FVector2D(-Hy, -Hz), FVector2D(Hy, -Hz), FVector2D(Hy, Hz), FVector2D(-Hy, Hz) };
		Parts.Add(MoveTemp(Part));
		return *this;
	}

	FWWPieceDef& Prism(const FVector& Center, float LengthX, const TArray<FVector2D>& Profile, int32 Slot = WWBuildSlot::Primary)
	{
		FWWPartDef Part;
		Part.Center = Center;
		Part.LengthX = LengthX;
		Part.Slot = Slot;
		Part.Profile = Profile;
		Parts.Add(MoveTemp(Part));
		return *this;
	}
};

/** One piece of a pre-designed structure, relative to the structure origin. */
struct FWWStructureEntry
{
	FName PieceId;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
};

/** A complete structure that can be summoned in one cast and then edited piece by piece. */
struct FWWStructureDef
{
	FName Id;
	FString DisplayName;
	float FootprintRadius = 500.f;
	TArray<FWWStructureEntry> Entries;

	FWWStructureDef& Add(const TCHAR* PieceId, const FVector& Location, float Yaw = 0.f)
	{
		FWWStructureEntry Entry;
		Entry.PieceId = FName(PieceId);
		Entry.Location = Location;
		Entry.Yaw = Yaw;
		Entries.Add(Entry);
		return *this;
	}
};

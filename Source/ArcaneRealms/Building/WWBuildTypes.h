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

/**
 * A convex prism: a convex polygon in the part's local YZ plane, extruded along local X.
 * The far (+X) end may be scaled (EndScale < 1 makes a frustum or, near 0, a cone), and the
 * whole part may be turned about its centre, so round towers, roofs and leaning walls use the
 * same data.
 */
struct FWWPartDef
{
	FVector Center = FVector::ZeroVector;
	float LengthX = 100.f;
	TArray<FVector2D> Profile;
	int32 Slot = WWBuildSlot::Primary;
	FRotator Rotation = FRotator::ZeroRotator;
	float EndScale = 1.f;
	/** Smooth shading: the sides are shaded as the ellipsoid with these radii round SmoothCenter (piece space),
	 *  so stacked rings read as one round dome. Zero radii: flat faces. */
	FVector SmoothCenter = FVector::ZeroVector;
	FVector SmoothRadii = FVector::ZeroVector;
	/** Drawn but not solid: hanging cloth, a washing line (the wizard brushes through). */
	bool bNoCollide = false;

	/** The 2*N corner points in piece space. */
	void GetCorners(TArray<FVector>& Out) const
	{
		Out.Reset(Profile.Num() * 2);
		const bool bTurned = !Rotation.IsNearlyZero();
		const FQuat Q = Rotation.Quaternion();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float X = (Side == 0 ? -0.5f : 0.5f) * LengthX;
			const float S = Side == 0 ? 1.f : EndScale;
			for (const FVector2D& P : Profile)
			{
				const FVector Local(X, P.X * S, P.Y * S);
				Out.Add(Center + (bTurned ? Q.RotateVector(Local) : Local));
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

	/** Player-made puzzles: what kind of trigger it is (WWMechanisms::ETrigger) or what kind of thing it opens
	 *  (WWMechanisms::EOpens); -1 for neither. */
	int32 Trigger = -1;
	int32 Opens = -1;
	/** Parts from this index on move together when it opens or is set off (a door leaf, a chest lid, a lever's
	 *  handle, a wall that sinks). -1: nothing moves. Fully open, they turn by Turn about Pivot, then shift by Shift. */
	int32 FirstMoving = -1;
	FVector Pivot = FVector::ZeroVector;
	FRotator Turn = FRotator::ZeroRotator;
	FVector Shift = FVector::ZeroVector;
	float OpenSeconds = 0.8f;
	/** Looks solid, but the wizard walks through it (an illusory wall). Spells still see it. */
	bool bWalkThrough = false;
	/** Sits in a doorway: conjured while aiming at a Doorway Wall, it snaps into the opening. */
	bool bFitsDoorway = false;
	/** Where a glowing face for numerals goes (rune dial): centre and the outward direction, piece space. */
	FVector FaceCenter = FVector::ZeroVector;
	FVector FaceOut = FVector::ZeroVector;

	/** Every part added after this call moves (see FirstMoving). */
	FWWPieceDef& Moving(const FVector& InPivot, const FRotator& InTurn, const FVector& InShift, float Seconds)
	{
		FirstMoving = Parts.Num();
		Pivot = InPivot;
		Turn = InTurn;
		Shift = InShift;
		OpenSeconds = Seconds;
		return *this;
	}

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

	/** A box turned about its own centre (yaw, pitch, roll in degrees). */
	FWWPieceDef& TurnedBox(const FVector& Center, const FVector& Size, const FRotator& Rotation, int32 Slot = WWBuildSlot::Primary)
	{
		Box(Center, Size, Slot);
		Parts.Last().Rotation = Rotation;
		return *this;
	}

	/**
	 * An upright round column (Sides-gon) standing on Base, Height tall. TopScale < 1 narrows it to a
	 * frustum; near 0 it is a cone. Tilt leans it from its base (pitch / roll in degrees).
	 */
	FWWPieceDef& Column(const FVector& Base, float Radius, float Height, int32 Sides, int32 Slot = WWBuildSlot::Primary,
		float TopScale = 1.f, float Twist = 0.f, const FRotator& Tilt = FRotator::ZeroRotator)
	{
		FWWPartDef Part;
		const FQuat TiltQ = Tilt.Quaternion();
		Part.Center = Base + TiltQ.RotateVector(FVector(0.f, 0.f, Height * 0.5f));
		Part.LengthX = Height;
		Part.Slot = Slot;
		Part.EndScale = TopScale;
		// Local X runs up; the polygon lies in the horizontal plane.
		Part.Rotation = (TiltQ * FRotator(90.f, 0.f, 0.f).Quaternion()).Rotator();
		for (int32 I = 0; I < Sides; ++I)
		{
			const float A = (2.f * PI * I) / Sides + FMath::DegreesToRadians(Twist);
			Part.Profile.Add(FVector2D(Radius * FMath::Cos(A), Radius * FMath::Sin(A)));
		}
		Parts.Add(MoveTemp(Part));
		return *this;
	}

	/**
	 * A smooth ellipsoid (radii Rxy across, Rz up, round C) from latitude Lat0 to Lat1 (degrees, -90 bottom .. 90 top),
	 * built as Tiers stacked frusta and shaded as one round surface.
	 */
	FWWPieceDef& Ellipsoid(const FVector& C, float Rxy, float Rz, float Lat0, float Lat1, int32 Tiers, int32 Sides,
		int32 Slot = WWBuildSlot::Primary, float Twist = 0.f)
	{
		for (int32 I = 0; I < Tiers; ++I)
		{
			const float A0 = FMath::DegreesToRadians(FMath::Lerp(Lat0, Lat1, static_cast<float>(I) / Tiers));
			const float A1 = FMath::DegreesToRadians(FMath::Lerp(Lat0, Lat1, static_cast<float>(I + 1) / Tiers));
			const float R0 = FMath::Max(Rxy * FMath::Cos(A0), 2.f), R1 = FMath::Max(Rxy * FMath::Cos(A1), 2.f);
			const float Z0 = Rz * FMath::Sin(A0), Z1 = Rz * FMath::Sin(A1);
			Column(C + FVector(0.f, 0.f, Z0), R0, FMath::Max(Z1 - Z0, 0.5f), Sides, Slot, R1 / R0, Twist);
			Parts.Last().SmoothCenter = C;
			Parts.Last().SmoothRadii = FVector(Rxy, Rxy, Rz);
		}
		return *this;
	}

	/** Turns every part made so far (from index First on) about the piece origin: leans walls, twists towers. */
	FWWPieceDef& TurnAll(const FRotator& Rotation, const FVector& About = FVector::ZeroVector, int32 First = 0)
	{
		const FQuat Q = Rotation.Quaternion();
		for (int32 I = First; I < Parts.Num(); ++I)
		{
			FWWPartDef& Part = Parts[I];
			Part.Center = About + Q.RotateVector(Part.Center - About);
			Part.SmoothCenter = About + Q.RotateVector(Part.SmoothCenter - About);
			Part.Rotation = (Q * Part.Rotation.Quaternion()).Rotator();
		}
		return *this;
	}
};

/** One piece of a pre-designed structure, relative to the structure origin. */
struct FWWStructureEntry
{
	FName PieceId;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	/** Paint for the primary slot (plaster in a lane comes in many colours); alpha 0 keeps the piece's own. */
	FLinearColor Paint = FLinearColor(0.f, 0.f, 0.f, 0.f);
};

/**
 * A ready-made puzzle's setting for one mechanism piece of a structure: its threads (to other entries, by index),
 * its circle partner and its settings, as the Enchant spell would set them. Applied when the structure is summoned;
 * afterwards they are the piece's own and saved with it.
 */
struct FWWStructurePuzzle
{
	/** The entry it applies to. */
	int32 Entry = -1;
	/** Entries of the triggers this opening thing listens to, in order. */
	TArray<int32> TiedTo;
	/** A circle: the entry of the circle it is paired with. */
	int32 PairedWith = -1;
	/** A lectern's word, or the item id an offering bowl wants. */
	FString Word;
	/** A dial's right number, a vent's push (1 to 3), a snare's hold in seconds. */
	int32 Number = 0;
	/** The rule (WWMechanisms::FRule): 0 any, 1 all, 2 in order. */
	int32 When = 0;
	bool bStays = false;
	float Seconds = 0.f;
	bool bReversed = false;
	/** A chest's contents. */
	TArray<TPair<FString, int32>> Items;
};

/** A complete structure that can be summoned in one cast and then edited piece by piece. */
struct FWWStructureDef
{
	FName Id;
	FString DisplayName;
	float FootprintRadius = 500.f;
	TArray<FWWStructureEntry> Entries;
	/** Ready-made puzzles: settings for some of its mechanism pieces. */
	TArray<FWWStructurePuzzle> Puzzles;
	/** Said to the wizard when it is summoned (how its puzzle is solved); empty for none. */
	FString Note;

	/** The index of the entry added last. */
	int32 LastEntry() const { return Entries.Num() - 1; }

	/** The puzzle setting of an entry, made on first use. */
	FWWStructurePuzzle& Puzzle(int32 Entry)
	{
		for (FWWStructurePuzzle& P : Puzzles)
		{
			if (P.Entry == Entry) { return P; }
		}
		FWWStructurePuzzle& P = Puzzles.AddDefaulted_GetRef();
		P.Entry = Entry;
		return P;
	}

	FWWStructureDef& Add(const TCHAR* PieceId, const FVector& Location, float Yaw = 0.f)
	{
		FWWStructureEntry Entry;
		Entry.PieceId = FName(PieceId);
		Entry.Location = Location;
		Entry.Yaw = Yaw;
		Entries.Add(Entry);
		return *this;
	}

	FWWStructureDef& AddPainted(const TCHAR* PieceId, const FVector& Location, float Yaw, const FLinearColor& Paint)
	{
		Add(PieceId, Location, Yaw);
		Entries.Last().Paint = FLinearColor(Paint.R, Paint.G, Paint.B, 1.f);
		return *this;
	}
};

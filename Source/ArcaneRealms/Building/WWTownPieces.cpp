// Arcane Realms: The Worldweaver
#include "Building/WWTownPieces.h"

#include "Building/WWBuildColors.h"

namespace
{
	using namespace WWBuildColors;

	const float StoreyH = 280.f;   // wall height of one storey
	const float Thick = 20.f;      // wall thickness
	const float JettyOut = 40.f;   // how far each upper storey oversails the one below
	const float JettyDeck = 14.f;  // floor thickness of an upper storey
	const float GableRise = 260.f; // ridge height above the wall top on a 3 m wide house (60 degree roof)
	const float GableHalf = 150.f;

	// Lamp-lit window panes: warm, faintly glowing (too faint to need a light of their own).
	const FLinearColor LampGlass(1.f, 0.66f, 0.32f);
	const float LampGlow = 0.9f;

	FWWPieceDef Make(const TCHAR* Id, const TCHAR* Name, const TCHAR* Category, const FLinearColor& InPrimary, const FLinearColor& InSecondary, const FLinearColor& InAccent)
	{
		FWWPieceDef Def;
		Def.Id = FName(Id);
		Def.DisplayName = Name;
		Def.Category = Category;
		Def.Colors[WWBuildSlot::Primary] = InPrimary;
		Def.Colors[WWBuildSlot::Secondary] = InSecondary;
		Def.Colors[WWBuildSlot::Accent] = InAccent;
		return Def;
	}

	/** A slab whose outline is a convex polygon in plan (x, y), from height Z up by Height. */
	void Slab(FWWPieceDef& D, float Z, float Height, const TArray<FVector2D>& Plan, int32 Slot)
	{
		TArray<FVector2D> Profile;
		for (const FVector2D& P : Plan)
		{
			Profile.Add(FVector2D(P.Y, -P.X));
		}
		D.Prism(FVector(0.f, 0.f, Z + Height * 0.5f), Height, Profile, Slot);
		D.Parts.Last().Rotation = FRotator(90.f, 0.f, 0.f);
	}

	/** A horizontal round bar along X (ridges, bolts of cloth, logs). */
	void Bar(FWWPieceDef& D, const FVector& Center, float Length, float Radius, int32 Sides, int32 Slot)
	{
		TArray<FVector2D> Ring;
		for (int32 I = 0; I < Sides; ++I)
		{
			const float A = 2.f * PI * I / Sides;
			Ring.Add(FVector2D(Radius * FMath::Cos(A), Radius * FMath::Sin(A)));
		}
		D.Prism(Center, Length, Ring, Slot);
	}

	/** A slender timber from A to B in the wall plane (x, z), standing a little proud of the plaster. */
	void Brace(FWWPieceDef& D, const FVector2D& A, const FVector2D& B, float Width = 14.f)
	{
		const FVector2D Mid = (A + B) * 0.5f;
		const FVector2D Dir = B - A;
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		D.TurnedBox(FVector(Mid.X, 0.f, Mid.Y), FVector(Dir.Size(), Thick + 6.f, Width), FRotator(Pitch, 0.f, 0.f), WWBuildSlot::Secondary);
	}

	/** Posts, sill beam, head beam and a mid rail of a half-timbered wall Length long. */
	void Frame(FWWPieceDef& D, float Length, bool bSill = true)
	{
		const float Hx = Length * 0.5f;
		D.Box(FVector(-Hx + 10.f, 0.f, StoreyH * 0.5f), FVector(20.f, Thick + 6.f, StoreyH), WWBuildSlot::Secondary);
		D.Box(FVector(Hx - 10.f, 0.f, StoreyH * 0.5f), FVector(20.f, Thick + 6.f, StoreyH), WWBuildSlot::Secondary);
		D.Box(FVector(0.f, 0.f, StoreyH - 10.f), FVector(Length - 40.f, Thick + 6.f, 20.f), WWBuildSlot::Secondary);
		if (bSill)
		{
			D.Box(FVector(0.f, 0.f, 10.f), FVector(Length - 40.f, Thick + 6.f, 20.f), WWBuildSlot::Secondary);
		}
	}

	/** A plain braced panel: plaster with crossed braces in each half (the timber-framed look of the lane). */
	FWWPieceDef TimberWall(const TCHAR* Id, const TCHAR* Name, float Length)
	{
		FWWPieceDef D = Make(Id, Name, TEXT("Town"), Plaster, Timber, LampGlass);
		D.Box(FVector(0.f, 0.f, StoreyH * 0.5f), FVector(Length - 2.f, Thick, StoreyH));
		Frame(D, Length);
		const float Hx = Length * 0.5f;
		D.Box(FVector(0.f, 0.f, StoreyH * 0.5f), FVector(16.f, Thick + 6.f, StoreyH - 40.f), WWBuildSlot::Secondary);
		D.Box(FVector(0.f, 0.f, 140.f), FVector(Length - 40.f, Thick + 6.f, 14.f), WWBuildSlot::Secondary);
		Brace(D, FVector2D(-Hx + 20.f, 22.f), FVector2D(-12.f, 132.f));
		Brace(D, FVector2D(12.f, 132.f), FVector2D(Hx - 20.f, 22.f));
		Brace(D, FVector2D(-Hx + 20.f, 260.f), FVector2D(-12.f, 150.f));
		Brace(D, FVector2D(12.f, 150.f), FVector2D(Hx - 20.f, 260.f));
		return D;
	}

	/** A 3 m panel with a lamp-lit window (opening x -55..55, z 105..225) and braces either side. */
	FWWPieceDef TimberWindow(const TCHAR* Id, const TCHAR* Name)
	{
		FWWPieceDef D = Make(Id, Name, TEXT("Town"), Plaster, Timber, LampGlass);
		D.Box(FVector(0.f, 0.f, 52.5f), FVector(298.f, Thick, 105.f));
		D.Box(FVector(0.f, 0.f, 252.5f), FVector(298.f, Thick, 55.f));
		D.Box(FVector(-102.5f, 0.f, 165.f), FVector(95.f, Thick, 120.f));
		D.Box(FVector(102.5f, 0.f, 165.f), FVector(95.f, Thick, 120.f));
		Frame(D, 300.f);
		D.Box(FVector(0.f, 0.f, 165.f), FVector(110.f, 4.f, 120.f), WWBuildSlot::Accent);
		D.Box(FVector(0.f, -2.f, 101.f), FVector(126.f, 34.f, 8.f), WWBuildSlot::Secondary);
		D.Box(FVector(0.f, 0.f, 229.f), FVector(126.f, Thick + 8.f, 10.f), WWBuildSlot::Secondary);
		D.Box(FVector(-59.f, 0.f, 165.f), FVector(10.f, Thick + 8.f, 128.f), WWBuildSlot::Secondary);
		D.Box(FVector(59.f, 0.f, 165.f), FVector(10.f, Thick + 8.f, 128.f), WWBuildSlot::Secondary);
		// Leaded lights: a little grid of glazing bars.
		for (int32 I = -1; I <= 1; ++I)
		{
			D.Box(FVector(27.f * I, -3.f, 165.f), FVector(3.f, 3.f, 118.f), WWBuildSlot::Secondary);
		}
		D.Box(FVector(0.f, -3.f, 165.f), FVector(108.f, 3.f, 3.f), WWBuildSlot::Secondary);
		Brace(D, FVector2D(-130.f, 22.f), FVector2D(-66.f, 100.f));
		Brace(D, FVector2D(130.f, 22.f), FVector2D(66.f, 100.f));
		D.Emissive[WWBuildSlot::Accent] = LampGlow;
		D.Roughness[WWBuildSlot::Accent] = 0.1f;
		return D;
	}

	/** Leans every part outward (toward -Y, the street) by Degrees about the wall's foot. */
	FWWPieceDef Leaning(FWWPieceDef D, const TCHAR* Id, const TCHAR* Name, float Degrees)
	{
		D.Id = FName(Id);
		D.DisplayName = Name;
		D.TurnAll(FRotator(0.f, 0.f, Degrees));
		return D;
	}

	/**
	 * A ring of wall segments round the origin from height Z, Height tall. Segment 0 faces -Y.
	 * Door segments are open below DoorHeight; window segments have a pane (Accent) at 100..210.
	 */
	void RoundWall(FWWPieceDef& D, float Z, float Radius, float Height, float Thickness, int32 Segments,
		const TArray<int32>& Doors, const TArray<int32>& Windows, int32 Slot, float DoorHeight = 215.f)
	{
		const float Step = 2.f * PI / Segments;
		const float Len = 2.f * (Radius + Thickness * 0.5f) * FMath::Tan(Step * 0.5f) + 1.f;
		for (int32 I = 0; I < Segments; ++I)
		{
			const float A = I * Step - PI * 0.5f;
			const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
			const FRotator Yaw(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f);
			auto Piece = [&](float Z0, float Z1, float Depth, int32 PartSlot, float Out = 0.f)
			{
				const FVector2D P = Dir * (Radius + Out);
				D.TurnedBox(FVector(P.X, P.Y, (Z0 + Z1) * 0.5f), FVector(Len, Depth, Z1 - Z0), Yaw, PartSlot);
			};
			if (Doors.Contains(I))
			{
				Piece(Z + DoorHeight, Z + Height, Thickness, Slot);
				Piece(Z + DoorHeight - 6.f, Z + DoorHeight + 6.f, Thickness + 8.f, WWBuildSlot::Secondary);
			}
			else if (Windows.Contains(I))
			{
				Piece(Z, Z + 100.f, Thickness, Slot);
				Piece(Z + 210.f, Z + Height, Thickness, Slot);
				Piece(Z + 100.f, Z + 210.f, 4.f, WWBuildSlot::Accent);
				Piece(Z + 94.f, Z + 102.f, Thickness + 14.f, WWBuildSlot::Secondary, -2.f);
				Piece(Z + 208.f, Z + 216.f, Thickness + 8.f, WWBuildSlot::Secondary);
			}
			else
			{
				Piece(Z, Z + Height, Thickness, Slot);
			}
		}
	}

	/** One side of a steep 3 m-span roof, Length long (local X), sloping down toward +Y from the ridge. */
	FWWPieceDef SteepRoof(const TCHAR* Id, const TCHAR* Name, float Length, const FLinearColor& Covering, float Depth)
	{
		FWWPieceDef D = Make(Id, Name, TEXT("Town"), Covering, Timber, Glass);
		const float Slope = GableRise / GableHalf;
		const float Reach = GableHalf + 38.f;
		D.Prism(FVector::ZeroVector, Length, { FVector2D(0.f, GableRise), FVector2D(Reach, GableRise - Reach * Slope),
			FVector2D(Reach, GableRise - Reach * Slope + Depth), FVector2D(0.f, GableRise + Depth) });
		// Bargeboard along the eave.
		D.Box(FVector(0.f, Reach - 4.f, GableRise - Reach * Slope + 4.f), FVector(Length, 10.f, 18.f), WWBuildSlot::Secondary);
		return D;
	}

	/** Spots on a mushroom cap: discs laid on a frustum tier from radius R0 at Z0 to R1 at Z0 + H. */
	void CapSpots(FWWPieceDef& D, float R0, float R1, float Z0, float H, int32 Count, float Phase, float Size)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			const float A = Phase + 2.f * PI * I / Count;
			const float T = 0.35f + 0.3f * ((I * 37) % 10) / 10.f;
			const float R = FMath::Lerp(R0, R1, T);
			const FVector N = FVector(FMath::Cos(A) * H, FMath::Sin(A) * H, R0 - R1).GetSafeNormal();
			const FVector P(R * FMath::Cos(A), R * FMath::Sin(A), Z0 + H * T);
			const float S = Size * (0.75f + 0.5f * ((I * 53) % 7) / 7.f);
			D.Column(P - N * 3.f, S, 7.f, 10, WWBuildSlot::Accent, 0.85f, 0.f, FRotationMatrix::MakeFromZ(N).Rotator());
		}
	}

	/** A pile of leaves: rounded blobs, wider at the bottom. */
	void LeafBlob(FWWPieceDef& D, const FVector& At, float Radius, float Height, float Twist)
	{
		// A soft round clump of leaves, a little flattened underneath.
		D.Ellipsoid(At, Radius, Height * 0.5f, -55.f, 88.f, 7, 22, WWBuildSlot::Primary, Twist);
		// Tufts of lighter, sunlit leaves bulging from its upper half, so it reads as foliage, not a cushion.
		const int32 Tufts = 9;
		for (int32 I = 0; I < Tufts; ++I)
		{
			const float Lon = FMath::DegreesToRadians(Twist * 2.3f + 360.f * I / Tufts + 17.f * (I % 3));
			const float Lat = FMath::DegreesToRadians(I % 3 == 0 ? 62.f : (I % 3 == 1 ? 30.f : 8.f));
			const FVector Dir(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
			const FVector Surface = At + FVector(Radius * Dir.X, Radius * Dir.Y, Height * 0.5f * Dir.Z);
			const float R = Radius * (0.26f + 0.05f * (I % 4));
			// Sunk 45 % into the clump; a lit clump on top, a clump in the clump's own colour lower down.
			D.Ellipsoid(Surface - Dir * R * 0.45f, R, R * 0.7f, -40.f, 82.f, 3, 10,
				Lat > 0.4f ? WWBuildSlot::Accent : WWBuildSlot::Primary, Twist + 11.f * I);
		}
	}
}

namespace WWTown
{
	void AddPieces(TArray<FWWPieceDef>& Out)
	{
		const FLinearColor Madder(0.55f, 0.08f, 0.06f);
		const FLinearColor Woad(0.07f, 0.13f, 0.38f);
		const FLinearColor Weld(0.62f, 0.48f, 0.10f);
		const FLinearColor Leaf(0.045f, 0.10f, 0.03f);
		const FLinearColor CapRed(0.50f, 0.06f, 0.04f);
		const FLinearColor Gills(0.78f, 0.70f, 0.55f);
		const FLinearColor SpotWhite(0.90f, 0.88f, 0.82f);
		const FLinearColor StarBlue(0.35f, 0.70f, 1.f);

		// ------------------------------------------------------------ timber-framed walls
		const FWWPieceDef Panel = TimberWall(TEXT("LaneWall"), TEXT("Braced Timber Wall"), 300.f);
		Out.Add(Panel);
		Out.Add(Leaning(Panel, TEXT("LaneWallLean"), TEXT("Leaning Timber Wall"), 2.5f));
		Out.Add(TimberWall(TEXT("SideWall320"), TEXT("Timber Wall 3.2 m"), 320.f));
		Out.Add(TimberWall(TEXT("SideWall340"), TEXT("Timber Wall 3.4 m"), 340.f));
		const FWWPieceDef Window = TimberWindow(TEXT("LaneWindow"), TEXT("Leaded Window Wall"));
		Out.Add(Window);
		Out.Add(Leaning(Window, TEXT("LaneWindowLean"), TEXT("Leaning Window Wall"), 2.5f));
		{
			// Doorway (opening x -50..50, z 0..215) with a heavy frame and a lamp-lit fanlight.
			FWWPieceDef D = Make(TEXT("LaneDoor"), TEXT("Timber Doorway"), TEXT("Town"), Plaster, Timber, LampGlass);
			D.Box(FVector(-100.f, 0.f, StoreyH * 0.5f), FVector(98.f, Thick, StoreyH));
			D.Box(FVector(100.f, 0.f, StoreyH * 0.5f), FVector(98.f, Thick, StoreyH));
			D.Box(FVector(0.f, 0.f, 257.5f), FVector(104.f, Thick, 45.f));
			Frame(D, 300.f, false);
			D.Box(FVector(-55.f, 0.f, 112.f), FVector(12.f, 32.f, 224.f), WWBuildSlot::Secondary);
			D.Box(FVector(55.f, 0.f, 112.f), FVector(12.f, 32.f, 224.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 228.f), FVector(134.f, 34.f, 14.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 248.f), FVector(70.f, 4.f, 22.f), WWBuildSlot::Accent);
			Brace(D, FVector2D(-130.f, 22.f), FVector2D(-70.f, 140.f));
			Brace(D, FVector2D(130.f, 22.f), FVector2D(70.f, 140.f));
			// The door itself stands open against the inside of the wall.
			D.TurnedBox(FVector(-52.f, 45.f, 106.f), FVector(94.f, 6.f, 208.f), FRotator(0.f, 80.f, 0.f), WWBuildSlot::Secondary);
			D.Emissive[WWBuildSlot::Accent] = LampGlow;
			Out.Add(D);
		}
		{
			// A shop front: a wide opening over a let-down counter board, the upper shutter propped as an awning.
			FWWPieceDef D = Make(TEXT("LaneShopFront"), TEXT("Shop Front"), TEXT("Town"), Plaster, Timber, Madder);
			D.Box(FVector(-130.f, 0.f, StoreyH * 0.5f), FVector(38.f, Thick, StoreyH));
			D.Box(FVector(130.f, 0.f, StoreyH * 0.5f), FVector(38.f, Thick, StoreyH));
			D.Box(FVector(0.f, 0.f, 37.5f), FVector(224.f, Thick, 75.f));
			D.Box(FVector(0.f, 0.f, 245.f), FVector(224.f, Thick, 70.f));
			Frame(D, 300.f);
			D.Box(FVector(0.f, -28.f, 78.f), FVector(236.f, 60.f, 7.f), WWBuildSlot::Secondary);
			D.Box(FVector(-100.f, -50.f, 55.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.Box(FVector(100.f, -50.f, 55.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(0.f, -36.f, 222.f), FVector(236.f, 76.f, 5.f), FRotator(0.f, 0.f, 16.f), WWBuildSlot::Accent);
			// Goods on the counter: folded cloth and a few bolts.
			D.Box(FVector(-70.f, -28.f, 87.f), FVector(40.f, 30.f, 12.f), WWBuildSlot::Accent);
			D.Box(FVector(-20.f, -28.f, 85.f), FVector(36.f, 28.f, 8.f), WWBuildSlot::Primary);
			Bar(D, FVector(50.f, -26.f, 92.f), 70.f, 10.f, 8, WWBuildSlot::Accent);
			Bar(D, FVector(55.f, -40.f, 92.f), 70.f, 10.f, 8, WWBuildSlot::Primary);
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			// Bow window: a glazed bay oversailing the wall by half a metre (opening x -90..90, z 90..230).
			FWWPieceDef D = Make(TEXT("BowWindow"), TEXT("Bow Window Wall"), TEXT("Town"), Plaster, Timber, LampGlass);
			D.Box(FVector(0.f, 0.f, 45.f), FVector(298.f, Thick, 90.f));
			D.Box(FVector(0.f, 0.f, 255.f), FVector(298.f, Thick, 50.f));
			D.Box(FVector(-120.f, 0.f, 160.f), FVector(60.f, Thick, 140.f));
			D.Box(FVector(120.f, 0.f, 160.f), FVector(60.f, Thick, 140.f));
			Frame(D, 300.f);
			const TArray<FVector2D> Bay = { FVector2D(-98.f, -2.f), FVector2D(98.f, -2.f), FVector2D(66.f, -60.f), FVector2D(-66.f, -60.f) };
			Slab(D, 78.f, 12.f, Bay, WWBuildSlot::Secondary);
			Slab(D, 60.f, 18.f, { FVector2D(-80.f, -2.f), FVector2D(80.f, -2.f), FVector2D(56.f, -44.f), FVector2D(-56.f, -44.f) }, WWBuildSlot::Secondary);
			Slab(D, 230.f, 10.f, Bay, WWBuildSlot::Secondary);
			Slab(D, 240.f, 8.f, { FVector2D(-104.f, 2.f), FVector2D(104.f, 2.f), FVector2D(70.f, -68.f), FVector2D(-70.f, -68.f) }, WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -56.f, 160.f), FVector(126.f, 3.f, 140.f), WWBuildSlot::Accent);
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const FVector2D A(90.f * Side, -6.f), B(64.f * Side, -56.f);
				const FVector2D M = (A + B) * 0.5f;
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X));
				D.TurnedBox(FVector(M.X, M.Y, 160.f), FVector((B - A).Size(), 3.f, 140.f), FRotator(0.f, Yaw, 0.f), WWBuildSlot::Accent);
				D.Box(FVector(B.X, B.Y, 160.f), FVector(8.f, 8.f, 142.f), WWBuildSlot::Secondary);
				D.Box(FVector(A.X, A.Y, 160.f), FVector(8.f, 8.f, 142.f), WWBuildSlot::Secondary);
			}
			for (int32 I = -1; I <= 1; ++I)
			{
				D.Box(FVector(30.f * I, -58.f, 160.f), FVector(3.f, 3.f, 138.f), WWBuildSlot::Secondary);
			}
			D.Box(FVector(0.f, -58.f, 160.f), FVector(124.f, 3.f, 3.f), WWBuildSlot::Secondary);
			D.Emissive[WWBuildSlot::Accent] = LampGlow;
			D.Roughness[WWBuildSlot::Accent] = 0.1f;
			Out.Add(D);
			Out.Add(Leaning(D, TEXT("BowWindowLean"), TEXT("Leaning Bow Window"), 2.f));
		}
		{
			// Jetty: the floor of an upper storey, oversailing the wall below on joists and carved brackets.
			// Origin on the centre line of the wall below, at its top; the deck runs back 5.8 m.
			FWWPieceDef D = Make(TEXT("Jetty"), TEXT("Jettied Floor"), TEXT("Town"), Oak, Timber, Glass);
			D.Box(FVector(0.f, 265.f, JettyDeck * 0.5f), FVector(300.f, 630.f, JettyDeck));
			D.Box(FVector(0.f, -JettyOut - 6.f, -6.f), FVector(318.f, 22.f, 26.f), WWBuildSlot::Secondary);
			for (int32 I = 0; I < 6; ++I)
			{
				D.Box(FVector(-125.f + 50.f * I, -22.f, -8.f), FVector(12.f, 44.f, 14.f), WWBuildSlot::Secondary);
			}
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				D.Prism(FVector(136.f * Side, 0.f, 0.f), 14.f, { FVector2D(-10.f, -90.f), FVector2D(-10.f, -18.f), FVector2D(-48.f, -18.f), FVector2D(-30.f, -48.f) }, WWBuildSlot::Secondary);
			}
			Out.Add(D);
		}
		{
			// Gable end of a 3 m wide house, turned to the street (place with yaw 90 on the front or back wall line).
			FWWPieceDef D = Make(TEXT("SteepGable"), TEXT("Steep Gable"), TEXT("Town"), Plaster, Timber, LampGlass);
			D.Prism(FVector::ZeroVector, Thick, { FVector2D(-GableHalf, 0.f), FVector2D(GableHalf, 0.f), FVector2D(0.f, GableRise) });
			D.Box(FVector(0.f, 0.f, GableRise * 0.5f), FVector(Thick + 6.f, 14.f, GableRise - 20.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 95.f), FVector(Thick + 6.f, 170.f, 12.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 8.f), FVector(Thick + 6.f, 290.f, 16.f), WWBuildSlot::Secondary);
			// A small attic light.
			D.Box(FVector(0.f, -40.f, 150.f), FVector(4.f, 36.f, 44.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, -40.f, 150.f), FVector(Thick + 8.f, 44.f, 6.f), WWBuildSlot::Secondary);
			D.Emissive[WWBuildSlot::Accent] = LampGlow;
			Out.Add(D);
		}
		for (const float Length : { 670.f, 710.f, 750.f })
		{
			const FString Slate_ = FString::Printf(TEXT("SteepRoof%d"), FMath::RoundToInt(Length));
			const FString Straw = FString::Printf(TEXT("SteepThatch%d"), FMath::RoundToInt(Length));
			Out.Add(SteepRoof(*Slate_, TEXT("Steep Slate Roof"), Length, Slate, 26.f));
			Out.Add(SteepRoof(*Straw, TEXT("Steep Thatch Roof"), Length, Thatch, 52.f));
		}
		{
			FWWPieceDef D = Make(TEXT("Chimney9"), TEXT("Tall Chimney"), TEXT("Town"), Stone, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 470.f), FVector(70.f, 70.f, 960.f));
			D.Box(FVector(0.f, 0.f, 950.f), FVector(84.f, 84.f, 12.f));
			D.Column(FVector(-14.f, 0.f, 956.f), 11.f, 40.f, 8, WWBuildSlot::Primary, 0.9f);
			D.Column(FVector(16.f, 4.f, 956.f), 11.f, 30.f, 8, WWBuildSlot::Primary, 0.9f);
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Chimney12"), TEXT("Very Tall Chimney"), TEXT("Town"), Stone, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 620.f), FVector(70.f, 70.f, 1260.f));
			D.Box(FVector(0.f, 0.f, 1250.f), FVector(84.f, 84.f, 12.f));
			D.Column(FVector(0.f, 0.f, 1256.f), 12.f, 45.f, 8, WWBuildSlot::Primary, 0.9f);
			Out.Add(D);
		}
		{
			// A crooked chimney pot: three stacked drums, each leaning a little further.
			FWWPieceDef D = Make(TEXT("CrookedChimney"), TEXT("Crooked Chimney"), TEXT("Town"), Stone, Iron, Glass);
			FVector Base = FVector::ZeroVector;
			FRotator Tilt = FRotator::ZeroRotator;
			const float Heights[] = { 140.f, 120.f, 100.f };
			for (int32 I = 0; I < 3; ++I)
			{
				D.Column(Base, 30.f - 3.f * I, Heights[I], 9, WWBuildSlot::Primary, 0.92f, 12.f * I, Tilt);
				Base += Tilt.RotateVector(FVector(0.f, 0.f, Heights[I]));
				Tilt += FRotator(4.f, 0.f, 7.f);
			}
			D.Column(Base, 26.f, 12.f, 9, WWBuildSlot::Secondary, 1.f, 0.f, Tilt);
			Out.Add(D);
		}
		{
			// An iron lamp on a bracket, fixed to a wall face (the wall at y = 0, the lamp out toward -Y).
			FWWPieceDef D = Make(TEXT("WallLantern"), TEXT("Wall Lantern"), TEXT("Town"), Iron, Iron, FLinearColor(1.f, 0.62f, 0.22f));
			D.Box(FVector(0.f, -30.f, 0.f), FVector(5.f, 60.f, 5.f));
			D.TurnedBox(FVector(0.f, -18.f, -18.f), FVector(5.f, 44.f, 5.f), FRotator(0.f, 0.f, -45.f));
			D.Box(FVector(0.f, -58.f, -8.f), FVector(4.f, 4.f, 16.f));
			D.Box(FVector(0.f, -58.f, -32.f), FVector(18.f, 18.f, 30.f), WWBuildSlot::Accent);
			D.Column(FVector(0.f, -58.f, -18.f), 15.f, 12.f, 4, WWBuildSlot::Secondary, 0.2f, 45.f);
			D.Box(FVector(0.f, -58.f, -48.f), FVector(22.f, 22.f, 3.f), WWBuildSlot::Secondary);
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}

		// ------------------------------------------------------------ treetop decks and rope bridges
		const FLinearColor Rope(0.36f, 0.29f, 0.18f);
		{
			// A ring deck round a tree trunk (origin: the deck's middle at floor level), railed except for a gap at +X
			// where a rope bridge comes in, with braces down to the trunk and a lantern on one post.
			FWWPieceDef D = Make(TEXT("TreePlatform"), TEXT("Treetop Deck"), TEXT("Town"), Oak, Rope, LampGlass);
			const float Ri = 250.f, Ro = 430.f;
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = 2.f * PI * I / 12.f;
				D.TurnedBox(FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (Ri + Ro) * 0.5f + FVector(0.f, 0.f, -4.f),
					FVector(Ro - Ri, 2.f * Ro * FMath::Sin(PI / 12.f) + 6.f, 8.f), FRotator(0.f, FMath::RadiansToDegrees(A), 0.f));
			}
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = PI / 12.f + 2.f * PI * I / 12.f;   // posts sit between the planks' middles
				const FVector Post = FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (Ro - 12.f);
				D.Box(Post + FVector(0.f, 0.f, 50.f), FVector(10.f, 10.f, 100.f));
				if (I != 11)   // the rail between the last post and the first is left open for the bridge
				{
					const float M = A + PI / 12.f;
					const float Len = 2.f * (Ro - 12.f) * FMath::Sin(PI / 12.f);
					D.TurnedBox(FVector(FMath::Cos(M), FMath::Sin(M), 0.f) * (Ro - 12.f) * FMath::Cos(PI / 12.f) + FVector(0.f, 0.f, 95.f),
						FVector(Len, 4.f, 4.f), FRotator(0.f, FMath::RadiansToDegrees(M) + 90.f, 0.f), WWBuildSlot::Secondary);
					D.TurnedBox(FVector(FMath::Cos(M), FMath::Sin(M), 0.f) * (Ro - 12.f) * FMath::Cos(PI / 12.f) + FVector(0.f, 0.f, 50.f),
						FVector(Len, 3.f, 3.f), FRotator(0.f, FMath::RadiansToDegrees(M) + 90.f, 0.f), WWBuildSlot::Secondary);
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				const float A = PI / 4.f + PI / 2.f * I;
				D.TurnedBox(FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 300.f + FVector(0.f, 0.f, -105.f), FVector(220.f, 12.f, 12.f),
					FRotator(60.f, FMath::RadiansToDegrees(A), 0.f));
			}
			// The lantern hangs from the post beside the bridge gap.
			const float L = PI / 12.f;
			const FVector Lamp = FVector(FMath::Cos(L), FMath::Sin(L), 0.f) * (Ro - 12.f);
			D.Box(Lamp + FVector(0.f, 0.f, 130.f), FVector(8.f, 8.f, 60.f));
			D.Box(Lamp + FVector(0.f, 0.f, 150.f), FVector(16.f, 16.f, 22.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}
		{
			// A rope bridge 11.6 m long along X, sagging 70 cm at its middle: planks on two foot ropes, two hand ropes.
			FWWPieceDef D = Make(TEXT("RopeBridge"), TEXT("Rope Bridge"), TEXT("Town"), Oak, Rope, Glass);
			const float Len = 1160.f, Sag = 70.f;
			auto DeckZ = [&](float X) { return -Sag * (1.f - FMath::Square(2.f * X / Len)); };
			auto Slope = [&](float X) { return FMath::RadiansToDegrees(FMath::Atan(Sag * 8.f * X / (Len * Len))); };
			const int32 Planks = 26;
			for (int32 I = 0; I < Planks; ++I)
			{
				const float X = -Len * 0.5f + (I + 0.5f) * Len / Planks;
				D.TurnedBox(FVector(X, 0.f, DeckZ(X) - 3.f), FVector(32.f, 112.f - 8.f * (I % 3 == 1), 5.f), FRotator(Slope(X), 0.f, (I % 2 ? 1.5f : -1.f)));
			}
			const int32 Segs = 20;
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				for (int32 I = 0; I < Segs; ++I)
				{
					const float X0 = -Len * 0.5f + I * Len / Segs, X1 = X0 + Len / Segs;
					const float Xm = (X0 + X1) * 0.5f;
					const float Seg = Len / Segs + 2.f;
					// Foot rope under the plank ends, hand rope above sagging a little less.
					D.TurnedBox(FVector(Xm, 52.f * Side, DeckZ(Xm) - 8.f), FVector(Seg, 4.f, 4.f), FRotator(Slope(Xm), 0.f, 0.f), WWBuildSlot::Secondary);
					const float HandZ = 100.f + 0.55f * DeckZ(Xm);
					const float HandSlope = FMath::RadiansToDegrees(FMath::Atan(0.55f * Sag * 8.f * Xm / (Len * Len)));
					D.TurnedBox(FVector(Xm, 60.f * Side, HandZ), FVector(Seg, 4.f, 4.f), FRotator(HandSlope, 0.f, 0.f), WWBuildSlot::Secondary);
					if (I % 2 == 0)
					{
						// A hanger from hand rope to foot rope.
						const float Top = HandZ, Low = DeckZ(Xm) - 8.f;
						D.Box(FVector(Xm, 56.f * Side, (Top + Low) * 0.5f), FVector(2.5f, 2.5f, Top - Low), WWBuildSlot::Secondary);
					}
				}
			}
			Out.Add(D);
		}

		// ------------------------------------------------------------ the water village: huts on stilts and boardwalks
		const FLinearColor Weathered(0.20f, 0.16f, 0.12f);
		{
			// A plank hut on a deck standing on stilts (origin: deck top). The door faces -Y onto a porch;
			// a window each side; a steep thatched pyramid roof. The stilts run 7 m down into the lake bed.
			FWWPieceDef D = Make(TEXT("StiltHut"), TEXT("Stilt Hut"), TEXT("Town"), Weathered, Thatch, LampGlass);
			// Deck planks across the whole platform (porch in front).
			for (int32 I = 0; I < 14; ++I)
			{
				const float Y = -380.f + (I + 0.5f) * 680.f / 14.f;
				D.Box(FVector(0.f, Y, -7.f), FVector(600.f - 14.f * (I % 3), 46.f, 14.f), WWBuildSlot::Primary);
			}
			D.Box(FVector(-280.f, -40.f, -24.f), FVector(20.f, 680.f, 20.f));
			D.Box(FVector(280.f, -40.f, -24.f), FVector(20.f, 680.f, 20.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Iy = 0; Iy < 3; ++Iy)
				{
					const float Y = -360.f + 320.f * Iy;
					D.TurnedBox(FVector(275.f * Sx, Y, -360.f), FVector(22.f, 22.f, 700.f), FRotator(0.f, 0.f, 2.5f * Sx * (Iy - 1)));
				}
				// Cross braces between the stilts.
				D.TurnedBox(FVector(275.f * Sx, -200.f, -260.f), FVector(10.f, 380.f, 10.f), FRotator(0.f, 0.f, 38.f), WWBuildSlot::Primary);
				D.TurnedBox(FVector(275.f * Sx, 120.f, -260.f), FVector(10.f, 380.f, 10.f), FRotator(0.f, 0.f, -38.f), WWBuildSlot::Primary);
			}
			// Walls: 480 x 480, 250 tall, planks 12 thick.
			const float H = 250.f, Half = 240.f, T = 12.f;
			const float Y0 = 60.f;   // the hut stands back on the deck, leaving a porch in front
			// Back wall.
			D.Box(FVector(0.f, Y0 + Half, H * 0.5f), FVector(2.f * Half, T, H));
			// Front wall with a door 110 wide, 200 tall.
			D.Box(FVector(-(Half + 55.f) * 0.5f, Y0 - Half, H * 0.5f), FVector(Half - 55.f, T, H));
			D.Box(FVector((Half + 55.f) * 0.5f, Y0 - Half, H * 0.5f), FVector(Half - 55.f, T, H));
			D.Box(FVector(0.f, Y0 - Half, 225.f), FVector(110.f, T, 50.f));
			// Side walls each with a window 90 wide from 100 to 180, lit from inside.
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				const float X = Half * Sx;
				D.Box(FVector(X, Y0 - (Half + 45.f) * 0.5f, H * 0.5f), FVector(T, Half - 45.f, H));
				D.Box(FVector(X, Y0 + (Half + 45.f) * 0.5f, H * 0.5f), FVector(T, Half - 45.f, H));
				D.Box(FVector(X, Y0, 50.f), FVector(T, 90.f, 100.f));
				D.Box(FVector(X, Y0, 215.f), FVector(T, 90.f, 70.f));
				D.Box(FVector(X, Y0, 140.f), FVector(4.f, 90.f, 80.f), WWBuildSlot::Accent);
				// Shutters hung open beside it.
				D.TurnedBox(FVector(X + 10.f * Sx, Y0 - 82.f, 140.f), FVector(4.f, 70.f, 84.f), FRotator(0.f, 25.f * Sx, 0.f), WWBuildSlot::Primary);
			}
			// Corner posts.
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(Half * Sx, Y0 + Half * Sy, H * 0.5f), FVector(22.f, 22.f, H + 4.f));
				}
			}
			// Upright boards on the outside of each wall, so the walls read as planking (gaps left at door and windows).
			for (int32 Wall = 0; Wall < 4; ++Wall)
			{
				for (float P = -216.f; P <= 216.f; P += 36.f)
				{
					TArray<FVector2D> Spans = { FVector2D(0.f, H) };
					if (Wall == 0 && FMath::Abs(P) < 66.f)
					{
						Spans = { FVector2D(200.f, H) };   // above the door
					}
					else if (Wall >= 2 && FMath::Abs(P) < 56.f)
					{
						Spans = { FVector2D(0.f, 100.f), FVector2D(180.f, H) };   // below and above a window
					}
					for (const FVector2D& Z : Spans)
					{
						const float Out = Half + T * 0.5f + 1.5f;
						const FVector At = Wall == 0 ? FVector(P, Y0 - Out, 0.f) : Wall == 1 ? FVector(P, Y0 + Out, 0.f)
							: FVector((Wall == 2 ? -1.f : 1.f) * Out, Y0 + P, 0.f);
						const FVector Size = Wall < 2 ? FVector(30.f, 3.f, Z.Y - Z.X) : FVector(3.f, 30.f, Z.Y - Z.X);
						D.Box(At + FVector(0.f, 0.f, (Z.X + Z.Y) * 0.5f), Size);
					}
				}
			}
			// Steep thatched roof, overhanging well past the walls, with a ridge cap.
			D.Column(FVector(0.f, Y0, H - 10.f), 420.f, 300.f, 4, WWBuildSlot::Secondary, 0.06f, 45.f);
			D.Column(FVector(0.f, Y0, H - 18.f), 430.f, 12.f, 4, WWBuildSlot::Secondary, 0.96f, 45.f);
			// A lantern by the door, and a low rail round the porch's sides.
			D.Box(FVector(80.f, Y0 - Half - 22.f, 200.f), FVector(6.f, 30.f, 6.f));
			D.Box(FVector(80.f, Y0 - Half - 38.f, 178.f), FVector(18.f, 18.f, 26.f), WWBuildSlot::Accent);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(285.f * Sx, -260.f, 45.f), FVector(10.f, 10.f, 90.f));
				D.Box(FVector(285.f * Sx, -260.f, 88.f), FVector(6.f, 240.f, 6.f));
			}
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}
		{
			// A boardwalk 600 long along X, 150 wide, on stilts (origin: walking surface).
			FWWPieceDef D = Make(TEXT("Boardwalk"), TEXT("Boardwalk"), TEXT("Town"), Weathered, Weathered, Glass);
			for (int32 I = 0; I < 20; ++I)
			{
				const float X = -300.f + (I + 0.5f) * 30.f;
				D.TurnedBox(FVector(X, 0.f, -6.f - 1.5f * (I % 2)), FVector(27.f, 150.f - 10.f * (I % 3 == 2), 12.f), FRotator(0.f, (I % 4) - 1.5f, 0.f));
			}
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				D.Box(FVector(0.f, 62.f * Sy, -20.f), FVector(600.f, 14.f, 16.f), WWBuildSlot::Secondary);
				for (int32 Ix = 0; Ix < 2; ++Ix)
				{
					const float X = -150.f + 300.f * Ix;
					D.TurnedBox(FVector(X, 75.f * Sy, -330.f), FVector(18.f, 18.f, 700.f), FRotator(1.5f * Sy, 0.f, 0.f), WWBuildSlot::Secondary);
				}
			}
			Out.Add(D);
		}

		// ------------------------------------------------------------ street furniture
		{
			FWWPieceDef D = Make(TEXT("CobbleLane"), TEXT("Cobbled Paving"), TEXT("Town"), Cobble, Timber, Glass);
			D.Box(FVector(0.f, 0.f, -10.f), FVector(300.f, 300.f, 40.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Barrel"), TEXT("Barrel"), TEXT("Town"), Oak, Iron, Glass);
			D.Column(FVector::ZeroVector, 28.f, 42.f, 12, WWBuildSlot::Primary, 1.14f);
			D.Column(FVector(0.f, 0.f, 42.f), 32.f, 42.f, 12, WWBuildSlot::Primary, 0.875f);
			D.Column(FVector(0.f, 0.f, 10.f), 30.5f, 6.f, 12, WWBuildSlot::Secondary, 1.02f);
			D.Column(FVector(0.f, 0.f, 70.f), 30.5f, 6.f, 12, WWBuildSlot::Secondary, 0.98f);
			Out.Add(D);
		}
		{
			// Market stall with a striped awning and bolts of cloth on the board.
			FWWPieceDef D = Make(TEXT("MarketStall"), TEXT("Market Stall"), TEXT("Town"), Linen, Timber, Madder);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(110.f * Sx, -60.f, 115.f), FVector(10.f, 10.f, 230.f), WWBuildSlot::Secondary);
				D.Box(FVector(110.f * Sx, 60.f, 135.f), FVector(10.f, 10.f, 270.f), WWBuildSlot::Secondary);
			}
			D.Box(FVector(0.f, 0.f, 85.f), FVector(240.f, 120.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 45.f), FVector(230.f, 4.f, 80.f), WWBuildSlot::Accent);
			for (int32 I = 0; I < 6; ++I)
			{
				D.TurnedBox(FVector(-105.f + 42.f * I, -2.f, 252.f), FVector(42.f, 160.f, 4.f), FRotator(0.f, 0.f, 15.f), I % 2 == 0 ? WWBuildSlot::Primary : WWBuildSlot::Accent);
			}
			for (int32 I = 0; I < 5; ++I)
			{
				Bar(D, FVector(-80.f + 40.f * I, -20.f + 14.f * (I % 2), 99.f), 90.f, 11.f, 8, I % 2 == 0 ? WWBuildSlot::Accent : WWBuildSlot::Primary);
				D.Parts.Last().Rotation = FRotator(0.f, 90.f, 0.f);
			}
			D.Roughness[WWBuildSlot::Primary] = 0.95f;
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			// A line strung between two posts with dyed lengths of cloth drying on it.
			FWWPieceDef D = Make(TEXT("DryingLine"), TEXT("Drying Line"), TEXT("Town"), Woad, Timber, Weld);
			D.Box(FVector(-200.f, 0.f, 130.f), FVector(10.f, 10.f, 260.f), WWBuildSlot::Secondary);
			D.Box(FVector(200.f, 0.f, 130.f), FVector(10.f, 10.f, 260.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 245.f), FVector(400.f, 2.f, 2.f), WWBuildSlot::Secondary);
			for (int32 I = 0; I < 6; ++I)
			{
				const float H = 90.f + 25.f * (I % 3);
				D.TurnedBox(FVector(-150.f + 60.f * I, 0.f, 245.f - H * 0.5f), FVector(44.f, 2.f, H), FRotator(0.f, 0.f, (I % 2 ? 4.f : -5.f)), I % 2 == 0 ? WWBuildSlot::Primary : WWBuildSlot::Accent);
			}
			D.Roughness[WWBuildSlot::Primary] = 0.95f;
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}

		// ------------------------------------------------------------ thatched cottage
		{
			// Thick thatch for a 6 m deep building (same placing as Roof: origin on the ridge, slopes toward +Y).
			const float Rise = 252.f;
			const float Slope = (Rise + 40.f) / 345.f;
			FWWPieceDef D = Make(TEXT("ThatchRoof"), TEXT("Thatch Slope"), TEXT("Town"), Thatch, Timber, Glass);
			D.Prism(FVector::ZeroVector, 340.f, { FVector2D(0.f, Rise - 2.f), FVector2D(385.f, Rise - 2.f - 385.f * Slope),
				FVector2D(385.f, Rise - 2.f - 385.f * Slope + 40.f), FVector2D(0.f, Rise + 58.f) });
			// The eave is cut round, not square: a rolled lip along the bottom.
			Bar(D, FVector(0.f, 372.f, Rise - 2.f - 372.f * Slope + 18.f), 340.f, 24.f, 10, WWBuildSlot::Primary);
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("ThatchRidge"), TEXT("Thatch Ridge"), TEXT("Town"), Thatch, Timber, Glass);
			Bar(D, FVector(0.f, 0.f, 290.f), 700.f, 42.f, 12, WWBuildSlot::Primary);
			for (int32 I = 0; I < 7; ++I)
			{
				// Hazel spars pegging the ridge down, in a criss-cross.
				D.TurnedBox(FVector(-300.f + 100.f * I, 0.f, 318.f), FVector(4.f, 90.f, 4.f), FRotator(0.f, 28.f, 0.f), WWBuildSlot::Secondary);
			}
			Out.Add(D);
		}

		// ------------------------------------------------------------ the wizard tower
		{
			// The ground storey: a plinth, the door facing -Y and two windows (radius 2.5 m, 3.2 m tall).
			FWWPieceDef D = Make(TEXT("TowerBase"), TEXT("Tower Ground Storey"), TEXT("Tower"), MossyStone, Timber, Glass);
			D.Column(FVector(0.f, 0.f, -60.f), 300.f, 80.f, 20, WWBuildSlot::Primary, 0.95f, 9.f);
			D.Column(FVector(0.f, 0.f, 0.f), 252.f, 20.f, 20, WWBuildSlot::Secondary);
			RoundWall(D, 20.f, 250.f, 320.f, 40.f, 20, { 0 }, { 7, 13 }, WWBuildSlot::Primary, 225.f);
			D.Roughness[WWBuildSlot::Accent] = 0.08f;
			Out.Add(D);
		}
		for (int32 Lit = 0; Lit < 2; ++Lit)
		{
			FWWPieceDef D = Make(Lit ? TEXT("TowerStoreyLit") : TEXT("TowerStorey"), Lit ? TEXT("Tower Storey, Lamp-lit") : TEXT("Tower Storey"), TEXT("Tower"),
				MossyStone, Timber, Lit ? LampGlass : Glass);
			D.Column(FVector(0.f, 0.f, -9.f), 276.f, 18.f, 20, WWBuildSlot::Primary, 1.f, 9.f);
			D.Column(FVector(0.f, 0.f, 9.f), 232.f, 14.f, 20, WWBuildSlot::Secondary);
			RoundWall(D, 0.f, 250.f, 320.f, 40.f, 20, {}, Lit ? TArray<int32>{ 0, 5, 10, 15 } : TArray<int32>{ 3, 12 }, WWBuildSlot::Primary);
			D.Emissive[WWBuildSlot::Accent] = Lit ? 3.f : 0.f;
			D.Roughness[WWBuildSlot::Accent] = 0.08f;
			Out.Add(D);
		}
		{
			// The tower's hat: a tall slate cone in five tiers, each leaning and turning a little more than the last.
			FWWPieceDef D = Make(TEXT("TowerRoof"), TEXT("Crooked Tower Roof"), TEXT("Tower"), Slate, Timber, StarBlue);
			D.Column(FVector::ZeroVector, 292.f, 26.f, 20, WWBuildSlot::Secondary);
			const float Radii[] = { 345.f, 262.f, 186.f, 118.f, 58.f, 8.f };
			const float Heights[] = { 130.f, 180.f, 190.f, 180.f, 160.f };
			FVector Base(0.f, 0.f, 18.f);
			FRotator Tilt = FRotator::ZeroRotator;
			for (int32 I = 0; I < 5; ++I)
			{
				D.Column(Base, Radii[I], Heights[I], 20, WWBuildSlot::Primary, Radii[I + 1] / Radii[I], 7.f * I, Tilt);
				Base += Tilt.RotateVector(FVector(0.f, 0.f, Heights[I]));
				Tilt += FRotator(I < 2 ? 2.f : 6.f, 0.f, I < 2 ? -1.f : 5.f);
			}
			// A little glowing star on the tip.
			D.Column(Base - FVector(0.f, 0.f, 6.f), 3.f, 40.f, 6, WWBuildSlot::Secondary, 1.f, 0.f, Tilt);
			const FVector Star = Base + Tilt.RotateVector(FVector(0.f, 0.f, 44.f));
			for (int32 I = 0; I < 3; ++I)
			{
				D.TurnedBox(Star, FVector(36.f, 6.f, 6.f), FRotator(60.f * I, 90.f, 0.f), WWBuildSlot::Accent);
			}
			D.Emissive[WWBuildSlot::Accent] = 4.f;
			Out.Add(D);
		}

		// ------------------------------------------------------------ the mushroom cottage
		{
			FWWPieceDef D = Make(TEXT("MushroomStem"), TEXT("Mushroom Stem House"), TEXT("Town"), Plaster, Timber, LampGlass);
			D.Column(FVector(0.f, 0.f, -30.f), 268.f, 50.f, 18, WWBuildSlot::Primary, 0.9f);
			D.Column(FVector(0.f, 0.f, 0.f), 232.f, 20.f, 18, WWBuildSlot::Secondary);
			RoundWall(D, 20.f, 230.f, 300.f, 32.f, 18, { 0 }, { 3, 15, 9 }, WWBuildSlot::Primary, 205.f);
			// A round-headed door frame: the lintel arched with three short timbers.
			const float Front = -246.f;
			D.TurnedBox(FVector(-30.f, Front, 228.f), FVector(40.f, 14.f, 10.f), FRotator(28.f, 0.f, 0.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(30.f, Front, 228.f), FVector(40.f, 14.f, 10.f), FRotator(-28.f, 0.f, 0.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, Front, 238.f), FVector(26.f, 14.f, 10.f), WWBuildSlot::Secondary);
			D.Emissive[WWBuildSlot::Accent] = LampGlow;
			Out.Add(D);
		}
		{
			// The cap: a red dome with pale gills below and white spots, placed on the stem's top.
			FWWPieceDef D = Make(TEXT("MushroomCap"), TEXT("Mushroom Cap Roof"), TEXT("Town"), CapRed, Gills, SpotWhite);
			// The cap's underside: a cream skin just under the dome's flat base, and gill blades hanging from it
			// in a fan from the stem to the rim (every other one stopping short of the stem, as in the real thing).
			D.Column(FVector(0.f, 0.f, -40.f), 410.f, 4.f, 36, WWBuildSlot::Secondary);
			const int32 GillCount = 72;
			for (int32 I = 0; I < GillCount; ++I)
			{
				const float A = 360.f * I / GillCount;
				const float Rad = FMath::DegreesToRadians(A);
				const float Inner = I % 2 ? 330.f : 270.f, Outer = 402.f;
				const float Mid = (Inner + Outer) * 0.5f;
				D.TurnedBox(FVector(Mid * FMath::Cos(Rad), Mid * FMath::Sin(Rad), -47.f), FVector(Outer - Inner, 3.f, 14.f),
					FRotator(0.f, A, 0.f), WWBuildSlot::Secondary);
			}
			// A smooth dome, its rim turned down a little (the lowest ring), then spots on its rings.
			D.Ellipsoid(FVector(0.f, 0.f, 0.f), 418.f, 340.f, -6.f, 88.f, 12, 36, WWBuildSlot::Primary);
			// White spots lying on the dome: each a thin round plate set on the surface and turned to its slope.
			for (int32 Ring = 0; Ring < 3; ++Ring)
			{
				const int32 Count = 10 - 3 * Ring;
				for (int32 I = 0; I < Count; ++I)
				{
					const float Lat = FMath::DegreesToRadians(14.f + 22.f * Ring + 6.f * (((I * 37) % 10) / 10.f - 0.5f));
					const float Lon = 0.6f * Ring + 2.f * PI * I / Count;
					const FVector Dir(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
					const FVector P(418.f * Dir.X, 418.f * Dir.Y, 340.f * Dir.Z);
					const FVector N = FVector(Dir.X / 418.f, Dir.Y / 418.f, Dir.Z / 340.f).GetSafeNormal();
					const float Size = (40.f - 8.f * Ring) * (0.75f + 0.5f * ((I * 53) % 7) / 7.f);
					D.Column(P - N * 2.f, Size, 5.f, 12, WWBuildSlot::Accent, 0.8f, 0.f, FRotationMatrix::MakeFromZ(N).Rotator());
				}
			}
			D.Roughness[WWBuildSlot::Primary] = 0.5f;
			D.Roughness[WWBuildSlot::Accent] = 0.8f;
			Out.Add(D);
		}

		// ------------------------------------------------------------ the hollow-tree house
		{
			FWWPieceDef D = Make(TEXT("TreeHouse"), TEXT("Hollow Tree House"), TEXT("Town"), Bark, Timber, LampGlass);
			for (int32 I = 0; I < 7; ++I)
			{
				const float A = 2.f * PI * (I + 0.5f) / 7.f + 0.3f;
				const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
				const float Len = 220.f + 40.f * (I % 3);
				D.TurnedBox(FVector(Dir.X * (260.f + Len * 0.35f), Dir.Y * (260.f + Len * 0.35f), 25.f), FVector(Len, 70.f - 6.f * (I % 3), 60.f),
					FRotator(-20.f, FMath::RadiansToDegrees(A), 0.f));
			}
			D.Column(FVector(0.f, 0.f, -20.f), 300.f, 40.f, 14, WWBuildSlot::Primary, 0.88f);
			D.Column(FVector(0.f, 0.f, 0.f), 245.f, 20.f, 14, WWBuildSlot::Secondary);
			RoundWall(D, 20.f, 240.f, 300.f, 56.f, 16, { 0 }, { 5, 11 }, WWBuildSlot::Primary, 205.f);
			FVector Base(0.f, 0.f, 320.f);
			FRotator Tilt(0.f, 0.f, 5.f);
			const float TrunkR[] = { 272.f, 210.f, 150.f };
			const float TrunkH[] = { 230.f, 250.f, 160.f };
			for (int32 I = 0; I < 3; ++I)
			{
				D.Column(Base, TrunkR[I], TrunkH[I], 14, WWBuildSlot::Primary, (I < 2 ? TrunkR[I + 1] : 110.f) / TrunkR[I], 14.f * I, Tilt);
				Base += Tilt.RotateVector(FVector(0.f, 0.f, TrunkH[I]));
				Tilt += FRotator(5.f, 0.f, -4.f);
			}
			// Boughs reaching out and up from the crown of the trunk.
			for (int32 I = 0; I < 5; ++I)
			{
				const float A = 2.f * PI * I / 5.f + 0.4f;
				const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
				D.TurnedBox(Base - FVector(0.f, 0.f, 60.f) + Dir * 150.f, FVector(330.f, 56.f, 56.f), FRotator(28.f + 8.f * (I % 2), FMath::RadiansToDegrees(A), 0.f));
			}
			// A tiny upper window high in the trunk.
			D.TurnedBox(FVector(0.f, -255.f, 470.f), FVector(46.f, 10.f, 60.f), FRotator(0.f, 0.f, 6.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 1.5f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("LeafCanopy"), TEXT("Leaf Canopy"), TEXT("Town"), Leaf, Bark, FLinearColor(0.075f, 0.15f, 0.035f));
			const FVector Blobs[] = { FVector(0.f, 0.f, 120.f), FVector(260.f, 60.f, 40.f), FVector(-220.f, 150.f, 20.f), FVector(-90.f, -260.f, 60.f),
				FVector(180.f, -200.f, 0.f), FVector(40.f, 280.f, 60.f), FVector(-280.f, -120.f, -20.f), FVector(120.f, 40.f, 260.f) };
			for (int32 I = 0; I < 8; ++I)
			{
				LeafBlob(D, Blobs[I], 260.f - 18.f * (I % 4), 300.f - 30.f * (I % 3), 17.f * I);
			}
			D.Roughness[WWBuildSlot::Primary] = 1.f;
			D.Roughness[WWBuildSlot::Accent] = 1.f;
			Out.Add(D);
		}
	}

	namespace
	{
		/** Paints for lane plaster, chosen so the scanned plaster is tinted, not flattened (see AWWBuildPiece). */
		const FLinearColor Cream(0.455f, 0.423f, 0.355f);
		const FLinearColor Ochre(0.455f, 0.34f, 0.19f);
		const FLinearColor Rose(0.455f, 0.33f, 0.30f);
		const FLinearColor Sage(0.355f, 0.40f, 0.30f);
		const FLinearColor Sky(0.33f, 0.38f, 0.43f);
		const FLinearColor Chalk(0.455f, 0.455f, 0.44f);

		struct FHouse
		{
			float X = 0.f;
			bool bNorth = true;      // north row faces -Y, south row (yaw 180) faces +Y
			int32 Jetties = 1;       // upper storeys
			FLinearColor Paint = Cream;
			bool bShop = false;      // shop front (else a door)
			int32 BowAt = -1;        // which storey has the bow window
			bool bThatch = false;
			int32 Chimney = 0;       // 0 none, 1 left, 2 right
			bool bSign = false;
			float Yaw = 0.f;         // a little out of true
			float Step = 0.f;        // set back or forward from the building line
		};

		/** Adds one narrow house of the crooked lane. Its local front faces -Y; Origin is its plan centre. */
		void AddHouse(FWWStructureDef& S, const FHouse& H, const FVector& Origin, float Yaw)
		{
			const FRotator R(0.f, Yaw, 0.f);
			auto Put = [&](const TCHAR* Id, const FVector& Local, float LocalYaw, bool bPaint)
			{
				const FVector W = Origin + R.RotateVector(Local);
				if (bPaint)
				{
					S.AddPainted(Id, W, Yaw + LocalYaw, H.Paint);
				}
				else
				{
					S.Add(Id, W, Yaw + LocalYaw);
				}
			};
			Put(TEXT("Foundation"), FVector(0.f, -150.f, 0.f), 0.f, false);
			Put(TEXT("Foundation"), FVector(0.f, 150.f, 0.f), 0.f, false);
			Put(H.bShop ? TEXT("LaneShopFront") : TEXT("LaneDoor"), FVector(0.f, -290.f, 20.f), 0.f, true);
			Put(TEXT("LaneWindow"), FVector(0.f, 290.f, 20.f), 180.f, true);
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				Put(TEXT("LaneWall"), FVector(140.f * Side, -150.f, 20.f), 90.f, true);
				Put(TEXT("LaneWall"), FVector(140.f * Side, 150.f, 20.f), 90.f, true);
			}
			float Front = -290.f;
			float Top = 300.f;
			for (int32 Storey = 1; Storey <= H.Jetties; ++Storey)
			{
				Put(TEXT("Jetty"), FVector(0.f, Front, Top), 0.f, false);
				Front -= JettyOut;
				const float Floor = Top + JettyDeck;
				const TCHAR* FrontId = H.BowAt == Storey ? TEXT("BowWindowLean") : (Storey % 2 == 1 ? TEXT("LaneWindowLean") : TEXT("LaneWallLean"));
				Put(FrontId, FVector(0.f, Front, Floor), 0.f, true);
				Put(TEXT("LaneWindow"), FVector(0.f, 290.f, Floor), 180.f, true);
				const float Len = Storey == 1 ? 320.f : 340.f;
				const TCHAR* SideId = Storey == 1 ? TEXT("SideWall320") : TEXT("SideWall340");
				for (int32 Side = -1; Side <= 1; Side += 2)
				{
					Put(SideId, FVector(140.f * Side, Front - 10.f + Len * 0.5f, Floor), 90.f, true);
					Put(SideId, FVector(140.f * Side, Front - 10.f + Len * 1.5f, Floor), 90.f, true);
				}
				Top = Floor + StoreyH;
			}
			const int32 RoofLen = H.Jetties == 0 ? 670 : (H.Jetties == 1 ? 710 : 750);
			const FString RoofId = FString::Printf(TEXT("%s%d"), H.bThatch ? TEXT("SteepThatch") : TEXT("SteepRoof"), RoofLen);
			const float RoofY = (Front + 290.f) * 0.5f;
			Put(*RoofId, FVector(0.f, RoofY, Top), 90.f, false);
			Put(*RoofId, FVector(0.f, RoofY, Top), -90.f, false);
			Put(TEXT("SteepGable"), FVector(0.f, Front, Top), 90.f, true);
			Put(TEXT("SteepGable"), FVector(0.f, 290.f, Top), 90.f, true);
			if (H.Chimney > 0)
			{
				const TCHAR* ChimneyId = H.Jetties >= 2 ? TEXT("Chimney12") : TEXT("Chimney9");
				Put(ChimneyId, FVector(H.Chimney == 1 ? -105.f : 105.f, 210.f, 0.f), 0.f, false);
			}
			if (H.bSign)
			{
				Put(TEXT("ShopSign"), FVector(105.f, -302.f, 300.f), 0.f, false);
			}
			Put(TEXT("WallLantern"), FVector(H.bShop ? -150.f : -95.f, -302.f, 235.f), 0.f, false);
		}
	}

	void AddStructures(TArray<FWWStructureDef>& Out)
	{
		// ------------------------------------------------------------ the crooked lane
		{
			FWWStructureDef S;
			S.Id = TEXT("CrookedLane");
			S.DisplayName = TEXT("Crooked Lane");
			S.FootprintRadius = 1300.f;
			for (int32 Ix = 0; Ix < 6; ++Ix)
			{
				for (int32 Iy = 0; Iy < 2; ++Iy)
				{
					S.Add(TEXT("CobbleLane"), FVector(-750.f + 300.f * Ix, -150.f + 300.f * Iy, 0.f));
				}
			}
			const FHouse Row[] = {
				// X      north  jet paint  shop   bow  thatch chim sign   yaw    step
				{ -660.f, true,  2, Ochre,  false, 1,  false, 1,  false,  1.5f,  10.f },
				{ -330.f, true,  1, Chalk,  true,  -1, true,  0,  true,  -1.0f,  -8.f },
				{    0.f, true,  2, Rose,   true,  2,  false, 2,  true,   2.0f,   0.f },
				{  330.f, true,  1, Sage,   false, 1,  false, 0,  false, -2.5f,  12.f },
				{  660.f, true,  2, Cream,  false, -1, true,  1,  false,  1.0f,  -5.f },
				{ -660.f, false, 1, Sky,    true,  1,  true,  2,  true,  -1.5f,   6.f },
				{ -330.f, false, 2, Cream,  false, 2,  false, 0,  false,  2.0f, -10.f },
				{    0.f, false, 1, Ochre,  true,  -1, false, 1,  true,  -2.0f,   8.f },
				{  330.f, false, 2, Chalk,  false, 1,  true,  0,  false,  1.5f,   0.f },
				{  660.f, false, 1, Rose,   true,  1,  false, 2,  true,  -1.0f, -12.f },
			};
			for (const FHouse& H : Row)
			{
				const float Y = (H.bNorth ? 1.f : -1.f) * (540.f + H.Step);
				AddHouse(S, H, FVector(H.X, Y, 0.f), (H.bNorth ? 0.f : 180.f) + H.Yaw);
			}
			S.Add(TEXT("Lantern"), FVector(-480.f, 205.f, 0.f));
			S.Add(TEXT("Lantern"), FVector(480.f, -205.f, 0.f));
			S.Add(TEXT("MarketStall"), FVector(-1060.f, -420.f, 0.f), 70.f);
			S.Add(TEXT("MarketStall"), FVector(1060.f, 430.f, 0.f), -110.f);
			S.Add(TEXT("Barrel"), FVector(-160.f, 205.f, 10.f));
			S.Add(TEXT("Barrel"), FVector(-110.f, 212.f, 10.f));
			S.Add(TEXT("Barrel"), FVector(250.f, -208.f, 10.f));
			S.Add(TEXT("Crate"), FVector(560.f, 200.f, 10.f), 17.f);
			S.Add(TEXT("Crate"), FVector(-560.f, -200.f, 10.f), -9.f);
			S.Add(TEXT("DryingLine"), FVector(-1080.f, 420.f, 0.f), 75.f);
			Out.Add(S);
		}
		// ------------------------------------------------------------ the wizard tower
		{
			FWWStructureDef S;
			S.Id = TEXT("WizardTower");
			S.DisplayName = TEXT("Crooked Wizard Tower");
			S.FootprintRadius = 520.f;
			S.Add(TEXT("TowerBase"), FVector::ZeroVector, 0.f);
			const FVector Drift[] = { FVector(8.f, -5.f, 0.f), FVector(18.f, -14.f, 0.f), FVector(12.f, -26.f, 0.f), FVector(-2.f, -34.f, 0.f) };
			for (int32 I = 0; I < 4; ++I)
			{
				S.Add(I == 3 ? TEXT("TowerStoreyLit") : TEXT("TowerStorey"), Drift[I] + FVector(0.f, 0.f, 340.f + 320.f * I), 9.f * (I + 1));
			}
			S.Add(TEXT("TowerRoof"), Drift[3] + FVector(0.f, 0.f, 340.f + 320.f * 4), 45.f);
			S.Add(TEXT("Lantern"), FVector(-150.f, -360.f, 0.f));
			S.Add(TEXT("RuneBlock"), FVector(150.f, -380.f, 0.f), 20.f);
			Out.Add(S);
		}
		// ------------------------------------------------------------ the mushroom cottage
		{
			FWWStructureDef S;
			S.Id = TEXT("MushroomCottage");
			S.DisplayName = TEXT("Mushroom Cottage");
			S.FootprintRadius = 650.f;
			S.AddPainted(TEXT("MushroomStem"), FVector::ZeroVector, 0.f, Cream);
			S.Add(TEXT("MushroomCap"), FVector(0.f, 0.f, 320.f), 10.f);
			S.Add(TEXT("CrookedChimney"), FVector(160.f, 150.f, 470.f), 0.f);
			S.Add(TEXT("Lantern"), FVector(-120.f, -380.f, 0.f));
			S.Add(TEXT("Planter"), FVector(150.f, -330.f, 0.f), 20.f);
			S.Add(TEXT("Barrel"), FVector(-260.f, -120.f, 0.f));
			Out.Add(S);
		}
		// ------------------------------------------------------------ the hollow-tree house
		{
			FWWStructureDef S;
			S.Id = TEXT("TreeHouse");
			S.DisplayName = TEXT("Witch's Hollow Tree");
			S.FootprintRadius = 650.f;
			S.Add(TEXT("TreeHouse"), FVector::ZeroVector, 0.f);
			S.Add(TEXT("LeafCanopy"), FVector(40.f, -60.f, 880.f), 0.f);
			S.Add(TEXT("CrookedChimney"), FVector(-180.f, 170.f, 300.f), 120.f);
			S.Add(TEXT("Cauldron"), FVector(220.f, -380.f, 0.f));
			S.Add(TEXT("Lantern"), FVector(-160.f, -400.f, 0.f));
			Out.Add(S);
		}
		// ------------------------------------------------------------ a treetop hamlet: two hollow trees, decks, a rope bridge
		{
			FWWStructureDef S;
			S.Id = TEXT("TreetopHamlet");
			S.DisplayName = TEXT("Treetop Hamlet");
			S.FootprintRadius = 1350.f;
			const float Deck = 560.f, Apart = 1010.f;
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const FVector Tree(Apart * Side, 0.f, 0.f);
				S.Add(TEXT("TreeHouse"), Tree, Side < 0 ? 0.f : 180.f);
				S.Add(TEXT("LeafCanopy"), Tree + FVector(40.f * Side, 60.f * Side, 880.f), 30.f * Side);
				// Each deck's open side faces the other tree.
				S.Add(TEXT("TreePlatform"), Tree + FVector(0.f, 0.f, Deck), Side < 0 ? 0.f : 180.f);
				S.Add(TEXT("Lantern"), Tree + FVector(-150.f * Side, -420.f, 0.f));
			}
			S.Add(TEXT("RopeBridge"), FVector(0.f, 0.f, Deck), 0.f);
			S.Add(TEXT("Barrel"), FVector(-700.f, 360.f, 0.f));
			S.Add(TEXT("Barrel"), FVector(-640.f, 420.f, 0.f), 40.f);
			Out.Add(S);
		}
		// ------------------------------------------------------------ a water village on stilts (origin: deck level)
		{
			FWWStructureDef S;
			S.Id = TEXT("StiltVillage");
			S.DisplayName = TEXT("Stilt Village");
			S.FootprintRadius = 1600.f;
			// Three huts in a row, their porches onto a long walk; a pier runs from the walk toward the shore (-Y).
			for (int32 I = -1; I <= 1; ++I)
			{
				// The hut's deck runs from y - 380 (porch edge) to y + 300; one walk 600 long joins it to the long walk.
				const float X = 1050.f * I, Y = -45.f;
				S.Add(TEXT("StiltHut"), FVector(X, Y, 0.f), 0.f);
				S.Add(TEXT("Boardwalk"), FVector(X, Y - 680.f, 0.f), 90.f);
			}
			for (int32 I = 0; I < 5; ++I)
			{
				S.Add(TEXT("Boardwalk"), FVector(-1200.f + 600.f * I, -1100.f, 0.f), 0.f);
			}
			for (int32 I = 0; I < 3; ++I)
			{
				S.Add(TEXT("Boardwalk"), FVector(0.f, -1475.f - 600.f * I, 0.f), 90.f);
			}
			S.Add(TEXT("Lantern"), FVector(-60.f, -1220.f, 0.f));
			S.Add(TEXT("Lantern"), FVector(60.f, -2950.f, 0.f));
			S.Add(TEXT("Barrel"), FVector(-1050.f, -300.f, 0.f), 20.f);
			S.Add(TEXT("Barrel"), FVector(980.f, -180.f, 0.f));
			Out.Add(S);
		}
		// ------------------------------------------------------------ a thatched cottage
		{
			FWWStructureDef S;
			S.Id = TEXT("ThatchedCottage");
			S.DisplayName = TEXT("Thatched Cottage");
			S.FootprintRadius = 560.f;
			const float Floor = 20.f, Top = 300.f, Edge = 290.f;
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					S.Add(TEXT("Foundation"), FVector(150.f * Sx, 150.f * Sy, 0.f));
				}
			}
			S.AddPainted(TEXT("LaneDoor"), FVector(-150.f, -Edge, Floor), 0.f, Chalk);
			S.AddPainted(TEXT("LaneWindow"), FVector(150.f, -Edge, Floor), 0.f, Chalk);
			S.AddPainted(TEXT("LaneWall"), FVector(-150.f, Edge, Floor), 0.f, Chalk);
			S.AddPainted(TEXT("LaneWindow"), FVector(150.f, Edge, Floor), 180.f, Chalk);
			S.AddPainted(TEXT("LaneWall"), FVector(Edge, -150.f, Floor), 90.f, Chalk);
			S.AddPainted(TEXT("LaneWindow"), FVector(Edge, 150.f, Floor), 90.f, Chalk);
			S.AddPainted(TEXT("LaneWall"), FVector(-Edge, -150.f, Floor), 90.f, Chalk);
			S.AddPainted(TEXT("LaneWall"), FVector(-Edge, 150.f, Floor), 90.f, Chalk);
			S.AddPainted(TEXT("Gable"), FVector(Edge, 0.f, Top), 0.f, Chalk);
			S.AddPainted(TEXT("Gable"), FVector(-Edge, 0.f, Top), 0.f, Chalk);
			for (int32 Ix = -1; Ix <= 1; Ix += 2)
			{
				S.Add(TEXT("ThatchRoof"), FVector(170.f * Ix, 0.f, Top), 0.f);
				S.Add(TEXT("ThatchRoof"), FVector(170.f * Ix, 0.f, Top), 180.f);
			}
			S.Add(TEXT("ThatchRidge"), FVector(0.f, 0.f, Top), 0.f);
			S.Add(TEXT("Chimney"), FVector(-340.f, 150.f, 0.f));
			S.Add(TEXT("Planter"), FVector(180.f, -420.f, 0.f));
			S.Add(TEXT("Planter"), FVector(-200.f, -430.f, 0.f), 8.f);
			S.Add(TEXT("WallLantern"), FVector(-60.f, -302.f, 235.f), 0.f);
			Out.Add(S);
		}
	}

	const TArray<FName>& VillageStructures()
	{
		static const TArray<FName> Ids = { TEXT("CrookedLane"), TEXT("WizardTower"), TEXT("MushroomCottage"), TEXT("TreeHouse"), TEXT("ThatchedCottage"), TEXT("TreetopHamlet") };
		return Ids;
	}
}

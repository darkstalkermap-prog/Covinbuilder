// Arcane Realms: The Worldweaver
#include "Building/WWTownPieces.h"

#include "Building/WWBuildColors.h"
#include "Algo/Reverse.h"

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

	/** Clear width of a round wall's doorway at its inside face: the wizard is 68 cm wide and must not need to aim. */
	const float RoundDoorWidth = 130.f;

	/**
	 * A ring of wall segments round the origin from height Z, Height tall. Segment 0 faces -Y.
	 * Door segments are open below DoorHeight; window segments have a pane (Accent) at 100..210.
	 * One missing segment leaves only about 60 cm at the inside face of a thick ring, so the segments either side of a
	 * door are cut back below DoorHeight until the opening is RoundDoorWidth wide there, with a post at each cut.
	 */
	void RoundWall(FWWPieceDef& D, float Z, float Radius, float Height, float Thickness, int32 Segments,
		const TArray<int32>& Doors, const TArray<int32>& Windows, int32 Slot, float DoorHeight = 215.f)
	{
		const float Step = 2.f * PI / Segments;
		const float Len = 2.f * (Radius + Thickness * 0.5f) * FMath::Tan(Step * 0.5f) + 1.f;
		// How far a door's neighbour is cut back (along its own length, from its door-side end): its inside corner then
		// stands RoundDoorWidth / 2 from the door's middle line.
		const float Inner = Radius - Thickness * 0.5f;
		const float KeepFrom = FMath::Clamp((RoundDoorWidth * 0.5f - Inner * FMath::Sin(Step)) / FMath::Cos(Step), -Len * 0.5f, Len * 0.5f - 20.f);
		for (int32 I = 0; I < Segments; ++I)
		{
			const float A = I * Step - PI * 0.5f;
			const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
			const FVector2D Along(-Dir.Y, Dir.X);
			const FRotator Yaw(0.f, FMath::RadiansToDegrees(A) + 90.f, 0.f);
			// T0..T1: the part of the segment's length to build (0 is its middle; +T is the next segment's way).
			auto Piece = [&](float Z0, float Z1, float Depth, int32 PartSlot, float Out = 0.f, float T0 = -1e9f, float T1 = 1e9f)
			{
				T0 = FMath::Max(T0, -Len * 0.5f);
				T1 = FMath::Min(T1, Len * 0.5f);
				const FVector2D P = Dir * (Radius + Out) + Along * ((T0 + T1) * 0.5f);
				D.TurnedBox(FVector(P.X, P.Y, (Z0 + Z1) * 0.5f), FVector(T1 - T0, Depth, Z1 - Z0), Yaw, PartSlot);
			};
			const bool bDoorBefore = Doors.Contains((I + Segments - 1) % Segments);
			const bool bDoorAfter = Doors.Contains((I + 1) % Segments);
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
			else if (bDoorBefore || bDoorAfter)
			{
				// Beside a door: whole above the door's head, cut back below it, a post at the cut.
				const float T0 = bDoorBefore ? KeepFrom : -1e9f;
				const float T1 = bDoorAfter ? -KeepFrom : 1e9f;
				Piece(Z + DoorHeight, Z + Height, Thickness, Slot);
				Piece(Z, Z + DoorHeight, Thickness, Slot, 0.f, T0, T1);
				if (bDoorBefore) { Piece(Z, Z + DoorHeight, Thickness + 8.f, WWBuildSlot::Secondary, 0.f, KeepFrom, KeepFrom + 10.f); }
				if (bDoorAfter) { Piece(Z, Z + DoorHeight, Thickness + 8.f, WWBuildSlot::Secondary, 0.f, -KeepFrom - 10.f, -KeepFrom); }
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
		// Leaves: small flat blades scattered over it, each set on the surface and tipped out at its own angle,
		// lighter ones on the sunlit top, so the clump has a ragged leafy outline instead of a smooth one.
		const int32 Leaves = 72;
		for (int32 I = 0; I < Leaves; ++I)
		{
			const float H1 = FMath::Frac(I * 0.618034f + Twist * 0.013f);
			const float H2 = FMath::Frac(I * 0.414214f + Twist * 0.029f);
			const float Lon = 2.f * PI * H1;
			const float Lat = FMath::Asin(FMath::Lerp(-0.45f, 0.97f, H2));
			const FVector Dir(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
			const FVector Surface = At + FVector(Radius * Dir.X, Radius * Dir.Y, Height * 0.5f * Dir.Z);
			const FVector Normal = FVector(Dir.X / Radius, Dir.Y / Radius, Dir.Z / (Height * 0.5f)).GetSafeNormal();
			// Tip the blade a little away from lying flat on the surface.
			const FVector Along = FVector::CrossProduct(Normal, FVector(FMath::Cos(Lon + 1.3f * I), FMath::Sin(Lon + 1.3f * I), 0.4f)).GetSafeNormal();
			const FVector Up = (Normal + Along * (0.25f + 0.35f * FMath::Frac(I * 0.37f))).GetSafeNormal();
			const float L = Radius * (0.19f + 0.07f * FMath::Frac(I * 0.73f));
			const FRotator Turn = FRotationMatrix::MakeFromZX(Up, Along).Rotator();
			D.TurnedBox(Surface + Normal * 2.f, FVector(L, L * 0.6f, 2.f), Turn, Dir.Z > 0.35f ? WWBuildSlot::Accent : WWBuildSlot::Primary);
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
			// Doorway (opening x -66..66, z 0..221) with a heavy frame and a lamp-lit fanlight. 132 cm clear: the wizard
			// is 68 cm wide and walks in without lining up.
			FWWPieceDef D = Make(TEXT("LaneDoor"), TEXT("Timber Doorway"), TEXT("Town"), Plaster, Timber, LampGlass);
			D.Box(FVector(-114.f, 0.f, StoreyH * 0.5f), FVector(72.f, Thick, StoreyH));
			D.Box(FVector(114.f, 0.f, StoreyH * 0.5f), FVector(72.f, Thick, StoreyH));
			D.Box(FVector(0.f, 0.f, 257.5f), FVector(156.f, Thick, 45.f));
			Frame(D, 300.f, false);
			D.Box(FVector(-72.f, 0.f, 112.f), FVector(12.f, 32.f, 224.f), WWBuildSlot::Secondary);
			D.Box(FVector(72.f, 0.f, 112.f), FVector(12.f, 32.f, 224.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 228.f), FVector(168.f, 34.f, 14.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -9.f, 248.f), FVector(70.f, 4.f, 22.f), WWBuildSlot::Accent);
			Brace(D, FVector2D(-130.f, 22.f), FVector2D(-86.f, 140.f));
			Brace(D, FVector2D(130.f, 22.f), FVector2D(86.f, 140.f));
			// Two door leaves stand open into the house, each hinged behind its post and turned a little past square,
			// so neither reaches into the opening.
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const float Turn = FMath::DegreesToRadians(Side < 0 ? 100.f : 80.f);
				const FVector2D Hinge(72.f * Side, 18.f);
				const FVector2D Mid = Hinge + FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * 33.f;
				D.TurnedBox(FVector(Mid.X, Mid.Y, 106.f), FVector(66.f, 5.f, 208.f), FRotator(0.f, FMath::RadiansToDegrees(Turn), 0.f), WWBuildSlot::Secondary);
			}
			D.Emissive[WWBuildSlot::Accent] = LampGlow;
			Out.Add(D);
		}
		{
			// A shop front: a doorway on the left (x -111..8, 119 cm clear), and on the right a let-down counter board
			// under an opening, the upper shutter propped as an awning over both.
			FWWPieceDef D = Make(TEXT("LaneShopFront"), TEXT("Shop Front"), TEXT("Town"), Plaster, Timber, Madder);
			D.Box(FVector(-130.f, 0.f, StoreyH * 0.5f), FVector(38.f, Thick, StoreyH));
			D.Box(FVector(130.f, 0.f, StoreyH * 0.5f), FVector(38.f, Thick, StoreyH));
			D.Box(FVector(65.5f, 0.f, 37.5f), FVector(91.f, Thick, 75.f));
			D.Box(FVector(0.f, 0.f, 245.f), FVector(224.f, Thick, 70.f));
			Frame(D, 300.f, false);
			D.Box(FVector(65.5f, 0.f, 10.f), FVector(91.f, Thick + 6.f, 20.f), WWBuildSlot::Secondary);
			// The post between the door and the counter, and the door's head beam.
			D.Box(FVector(14.f, 0.f, 105.f), FVector(12.f, 30.f, 210.f), WWBuildSlot::Secondary);
			D.Box(FVector(-51.f, 0.f, 214.f), FVector(126.f, 30.f, 10.f), WWBuildSlot::Secondary);
			D.Box(FVector(65.f, -28.f, 78.f), FVector(104.f, 60.f, 7.f), WWBuildSlot::Secondary);
			D.Box(FVector(26.f, -50.f, 55.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.Box(FVector(104.f, -50.f, 55.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(0.f, -36.f, 232.f), FVector(236.f, 76.f, 5.f), FRotator(0.f, 0.f, 16.f), WWBuildSlot::Accent);
			// Goods on the counter: folded cloth and a few bolts.
			D.Box(FVector(36.f, -28.f, 87.f), FVector(28.f, 30.f, 12.f), WWBuildSlot::Accent);
			D.Box(FVector(64.f, -28.f, 85.f), FVector(24.f, 28.f, 8.f), WWBuildSlot::Primary);
			Bar(D, FVector(94.f, -22.f, 92.f), 30.f, 10.f, 8, WWBuildSlot::Accent);
			Bar(D, FVector(94.f, -40.f, 92.f), 30.f, 10.f, 8, WWBuildSlot::Primary);
			// The shop door stands open against the inside of the counter wall's post.
			D.TurnedBox(FVector(22.f, 76.f, 104.f), FVector(119.f, 5.f, 204.f), FRotator(0.f, 80.f, 0.f), WWBuildSlot::Secondary);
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
		// A deck on stilts (origin: deck top), HalfX either side, from y = Front to y = Back.
		auto StiltDeck = [&](FWWPieceDef& D, float HalfX, float Front, float Back)
		{
			const int32 Planks = FMath::RoundToInt((Back - Front) / 48.f);
			for (int32 I = 0; I < Planks; ++I)
			{
				const float Y = Front + (I + 0.5f) * (Back - Front) / Planks;
				D.Box(FVector(0.f, Y, -7.f), FVector(2.f * HalfX - 14.f * (I % 3), (Back - Front) / Planks - 2.f, 14.f), WWBuildSlot::Primary);
			}
			const float Mid = (Front + Back) * 0.5f, Len = Back - Front;
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector((HalfX - 20.f) * Sx, Mid, -24.f), FVector(20.f, Len, 20.f));
				for (int32 Iy = 0; Iy < 3; ++Iy)
				{
					const float Y = Front + 20.f + (Len - 40.f) * Iy / 2.f;
					D.TurnedBox(FVector((HalfX - 25.f) * Sx, Y, -360.f), FVector(22.f, 22.f, 700.f), FRotator(0.f, 0.f, 2.5f * Sx * (Iy - 1)));
				}
				D.TurnedBox(FVector((HalfX - 25.f) * Sx, Front + Len * 0.27f, -260.f), FVector(10.f, Len * 0.56f, 10.f), FRotator(0.f, 0.f, 38.f));
				D.TurnedBox(FVector((HalfX - 25.f) * Sx, Front + Len * 0.73f, -260.f), FVector(10.f, Len * 0.56f, 10.f), FRotator(0.f, 0.f, -38.f));
			}
		};
		// A plank wall from A to B (plan), H tall, with openings {s0, s1, z0, z1} measured along it; a window
		// (z0 > 0) gets a lit pane. Upright boards stand on its outer face (Out: which side is outside, +1 or -1).
		struct FOpening { float S0, S1, Z0, Z1; };
		auto PlankWall = [&](FWWPieceDef& D, const FVector2D& A, const FVector2D& B, float H, float T, float Out, const TArray<FOpening>& Openings)
		{
			const FVector2D Dir = (B - A).GetSafeNormal();
			const FVector2D Side(-Dir.Y * Out, Dir.X * Out);
			const float Len = FVector2D::Distance(A, B);
			const FRotator Yaw(0.f, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), 0.f);
			auto Part = [&](float S0, float S1, float Z0, float Z1, float Depth, float Off, int32 Slot)
			{
				if (S1 - S0 < 1.f || Z1 - Z0 < 1.f) { return; }
				const FVector2D P = A + Dir * ((S0 + S1) * 0.5f) + Side * Off;
				D.TurnedBox(FVector(P.X, P.Y, (Z0 + Z1) * 0.5f), FVector(S1 - S0, Depth, Z1 - Z0), Yaw, Slot);
			};
			auto Spans = [&](float S0, float S1, TFunctionRef<void(float, float, float, float, bool)> Emit)
			{
				// Cuts [S0, S1] at every opening; Emit(s0, s1, z0, z1, bPane) for the solid parts and panes.
				TArray<float> Cuts = { S0, S1 };
				for (const FOpening& O : Openings) { Cuts.Add(FMath::Clamp(O.S0, S0, S1)); Cuts.Add(FMath::Clamp(O.S1, S0, S1)); }
				Cuts.Sort();
				for (int32 K = 0; K + 1 < Cuts.Num(); ++K)
				{
					const float C0 = Cuts[K], C1 = Cuts[K + 1], M = (C0 + C1) * 0.5f;
					const FOpening* Hole = Openings.FindByPredicate([&](const FOpening& O) { return M > O.S0 && M < O.S1; });
					if (!Hole) { Emit(C0, C1, 0.f, H, false); continue; }
					Emit(C0, C1, 0.f, Hole->Z0, false);
					Emit(C0, C1, Hole->Z1, H, false);
					if (Hole->Z0 > 0.f) { Emit(C0, C1, Hole->Z0, Hole->Z1, true); }
				}
			};
			Spans(0.f, Len, [&](float S0, float S1, float Z0, float Z1, bool bPane)
			{
				Part(S0, S1, Z0, Z1, bPane ? 4.f : T, 0.f, bPane ? WWBuildSlot::Accent : WWBuildSlot::Primary);
			});
			for (float S = 18.f; S < Len - 10.f; S += 36.f)
			{
				Spans(S - 15.f, S + 15.f, [&](float S0, float S1, float Z0, float Z1, bool bPane)
				{
					if (!bPane) { Part(S0, S1, Z0, Z1, 3.f, T * 0.5f + 1.5f, WWBuildSlot::Primary); }
				});
			}
		};
		auto DoorLantern = [&](FWWPieceDef& D, const FVector& At)
		{
			D.Box(At + FVector(0.f, 8.f, 22.f), FVector(6.f, 30.f, 6.f));
			D.Box(At, FVector(18.f, 18.f, 26.f), WWBuildSlot::Accent);
		};
		{
			// A square plank hut on stilts with a steep thatched pyramid roof; the door faces -Y onto a porch.
			FWWPieceDef D = Make(TEXT("StiltHut"), TEXT("Stilt Hut"), TEXT("Town"), Weathered, Thatch, LampGlass);
			StiltDeck(D, 300.f, -380.f, 300.f);
			const float H = 250.f, Half = 240.f, T = 12.f, Y0 = 60.f;
			PlankWall(D, FVector2D(-Half, Y0 - Half), FVector2D(Half, Y0 - Half), H, T, -1.f, { { 185.f, 295.f, 0.f, 200.f } });
			PlankWall(D, FVector2D(Half, Y0 + Half), FVector2D(-Half, Y0 + Half), H, T, -1.f, {});
			PlankWall(D, FVector2D(Half, Y0 - Half), FVector2D(Half, Y0 + Half), H, T, -1.f, { { 195.f, 285.f, 100.f, 180.f } });
			PlankWall(D, FVector2D(-Half, Y0 + Half), FVector2D(-Half, Y0 - Half), H, T, -1.f, { { 195.f, 285.f, 100.f, 180.f } });
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(Half * Sx, Y0 + Half * Sy, H * 0.5f), FVector(22.f, 22.f, H + 4.f));
				}
				D.TurnedBox(FVector(Half * Sx + 10.f * Sx, Y0 - 82.f, 140.f), FVector(4.f, 70.f, 84.f), FRotator(0.f, 25.f * Sx, 0.f));
				D.Box(FVector(285.f * Sx, -260.f, 45.f), FVector(10.f, 10.f, 90.f));
				D.Box(FVector(285.f * Sx, -260.f, 88.f), FVector(6.f, 240.f, 6.f));
			}
			D.Column(FVector(0.f, Y0, H - 10.f), 420.f, 300.f, 4, WWBuildSlot::Secondary, 0.06f, 45.f);
			D.Column(FVector(0.f, Y0, H - 18.f), 430.f, 12.f, 4, WWBuildSlot::Secondary, 0.96f, 45.f);
			DoorLantern(D, FVector(80.f, Y0 - Half - 38.f, 178.f));
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}
		{
			// A long plank hut on stilts with a ridged thatch roof, gable ends and a side door; a smoke hole box on the ridge.
			FWWPieceDef D = Make(TEXT("StiltLongHut"), TEXT("Stilt Longhouse"), TEXT("Town"), Weathered, Thatch, LampGlass);
			StiltDeck(D, 380.f, -380.f, 300.f);
			const float H = 230.f, HX = 320.f, HY = 190.f, T = 12.f, Y0 = 70.f;
			PlankWall(D, FVector2D(-HX, Y0 - HY), FVector2D(HX, Y0 - HY), H, T, -1.f, { { 130.f, 240.f, 0.f, 195.f }, { 420.f, 520.f, 95.f, 170.f } });
			PlankWall(D, FVector2D(HX, Y0 + HY), FVector2D(-HX, Y0 + HY), H, T, -1.f, { { 270.f, 370.f, 95.f, 170.f } });
			PlankWall(D, FVector2D(HX, Y0 - HY), FVector2D(HX, Y0 + HY), H, T, -1.f, {});
			PlankWall(D, FVector2D(-HX, Y0 + HY), FVector2D(-HX, Y0 - HY), H, T, -1.f, { { 140.f, 240.f, 95.f, 170.f } });
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(HX * Sx, Y0 + HY * Sy, H * 0.5f), FVector(22.f, 22.f, H + 4.f));
				}
				// Gable end: a planked triangle under the ridge.
				D.Prism(FVector(HX * Sx, Y0, 0.f), 12.f, { FVector2D(-HY, H), FVector2D(HY, H), FVector2D(0.f, H + 190.f) });
			}
			// Two thatch slopes from the ridge out past the eaves, then a ridge roll.
			const float Ridge = H + 205.f, Reach = HY + 95.f, Eave = H - 20.f;
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				TArray<FVector2D> Slope = { FVector2D(0.f, Ridge), FVector2D(Reach * Sy, Eave), FVector2D(Reach * Sy, Eave + 32.f), FVector2D(0.f, Ridge + 32.f) };
				if (Sy < 0) { Algo::Reverse(Slope); }   // keep the outline counter-clockwise
				D.Prism(FVector(0.f, Y0, 0.f), 2.f * HX + 130.f, Slope, WWBuildSlot::Secondary);
			}
			D.TurnedBox(FVector(0.f, Y0, Ridge + 30.f), FVector(2.f * HX + 150.f, 44.f, 26.f), FRotator(0.f, 0.f, 45.f), WWBuildSlot::Secondary);
			D.Box(FVector(120.f, Y0, Ridge + 20.f), FVector(60.f, 50.f, 60.f));
			D.Box(FVector(120.f, Y0, Ridge + 54.f), FVector(76.f, 66.f, 8.f));
			DoorLantern(D, FVector(-HX + 280.f, Y0 - HY - 38.f, 172.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(365.f * Sx, -270.f, 45.f), FVector(10.f, 10.f, 90.f));
				D.Box(FVector(365.f * Sx, -270.f, 88.f), FVector(6.f, 250.f, 6.f));
			}
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}
		{
			// A round plank hut on stilts with a tall conical thatch and a little finial.
			FWWPieceDef D = Make(TEXT("StiltRoundHut"), TEXT("Stilt Roundhouse"), TEXT("Town"), Weathered, Thatch, LampGlass);
			StiltDeck(D, 290.f, -380.f, 300.f);
			const float Y0 = 60.f;
			FWWPieceDef Round = Make(TEXT("x"), TEXT("x"), TEXT("x"), Weathered, Thatch, LampGlass);
			RoundWall(Round, 0.f, 215.f, 235.f, 14.f, 14, { 0 }, { 4, 10 }, WWBuildSlot::Primary, 200.f);
			for (FWWPartDef& Part : Round.Parts) { Part.Center.Y += Y0; D.Parts.Add(Part); }
			D.Column(FVector(0.f, Y0, 222.f), 320.f, 290.f, 14, WWBuildSlot::Secondary, 0.05f);
			D.Column(FVector(0.f, Y0, 214.f), 326.f, 14.f, 14, WWBuildSlot::Secondary, 0.97f);
			D.Column(FVector(0.f, Y0, 500.f), 6.f, 60.f, 6, WWBuildSlot::Primary);
			D.Column(FVector(0.f, Y0, 556.f), 16.f, 16.f, 8, WWBuildSlot::Primary, 0.2f);
			DoorLantern(D, FVector(85.f, Y0 - 215.f - 40.f, 170.f));
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}
		{
			// A rowboat (origin at the waterline), 4 m along X, bow toward +X: a hull with a raised rim, two thwarts, oars shipped.
			FWWPieceDef D = Make(TEXT("Rowboat"), TEXT("Rowboat"), TEXT("Town"), FLinearColor(0.16f, 0.10f, 0.06f), FLinearColor(0.28f, 0.20f, 0.12f), Madder);
			const TArray<FVector2D> Hull = { FVector2D(-34.f, -24.f), FVector2D(34.f, -24.f), FVector2D(64.f, 6.f), FVector2D(-64.f, 6.f) };
			D.Prism(FVector(-20.f, 0.f, 0.f), 220.f, Hull);
			D.Prism(FVector(140.f, 0.f, 0.f), 100.f, Hull);
			D.Parts.Last().EndScale = 0.06f;
			D.Prism(FVector(-160.f, 0.f, 0.f), 60.f, Hull);
			D.Parts.Last().Rotation = FRotator(0.f, 180.f, 0.f);
			D.Parts.Last().EndScale = 0.75f;
			// Rim: gunwales along both sides and round the bow, standing above the hull's dark floor.
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				D.Box(FVector(-20.f, 61.f * Sy, 14.f), FVector(240.f, 7.f, 18.f), WWBuildSlot::Secondary);
				D.TurnedBox(FVector(140.f, 33.f * Sy, 14.f), FVector(112.f, 7.f, 18.f), FRotator(0.f, -30.f * Sy, 0.f), WWBuildSlot::Secondary);
			}
			D.Box(FVector(-188.f, 0.f, 14.f), FVector(7.f, 100.f, 18.f), WWBuildSlot::Secondary);
			D.Box(FVector(-40.f, 0.f, 12.f), FVector(28.f, 118.f, 5.f), WWBuildSlot::Secondary);
			D.Box(FVector(70.f, 0.f, 12.f), FVector(28.f, 104.f, 5.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(0.f, 22.f, 20.f), FVector(300.f, 5.f, 4.f), FRotator(2.f, 4.f, 0.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(0.f, -22.f, 20.f), FVector(300.f, 5.f, 4.f), FRotator(2.f, -4.f, 0.f), WWBuildSlot::Secondary);
			D.Box(FVector(-120.f, 22.f, 22.f), FVector(60.f, 14.f, 2.f), WWBuildSlot::Secondary);
			D.Box(FVector(-120.f, -22.f, 22.f), FVector(60.f, 14.f, 2.f), WWBuildSlot::Secondary);
			// A painted band under the rim.
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				D.Box(FVector(-20.f, 63.f * Sy, 1.f), FVector(236.f, 3.f, 6.f), WWBuildSlot::Accent);
			}
			Out.Add(D);
		}
		{
			// A fishing net hung to dry between two poles, sagging, with cork floats along its top rope.
			const FLinearColor NetRope(0.42f, 0.36f, 0.25f);
			FWWPieceDef D = Make(TEXT("NetRack"), TEXT("Net Drying Rack"), TEXT("Town"), Timber, NetRope, FLinearColor(0.55f, 0.36f, 0.16f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.TurnedBox(FVector(150.f * Sx, 0.f, 110.f), FVector(10.f, 10.f, 225.f), FRotator(-3.f * Sx, 0.f, 0.f));
			}
			D.Box(FVector(0.f, 0.f, 216.f), FVector(320.f, 6.f, 6.f));
			const int32 Across = 14, Down = 9;
			auto NetZ = [&](float X, int32 Row) { return 205.f - Row * 18.f - 20.f * (1.f - FMath::Square(X / 140.f)) * Row / Down; };
			for (int32 R = 0; R <= Down; ++R)
			{
				for (int32 C = 0; C < Across; ++C)
				{
					const float X0 = -140.f + 280.f * C / Across, X1 = -140.f + 280.f * (C + 1) / Across;
					const float Z0 = NetZ(X0, R), Z1 = NetZ(X1, R);
					D.TurnedBox(FVector((X0 + X1) * 0.5f, 0.f, (Z0 + Z1) * 0.5f), FVector(X1 - X0 + 1.f, 1.2f, 1.2f),
						FRotator(FMath::RadiansToDegrees(FMath::Atan2(Z1 - Z0, X1 - X0)), 0.f, 0.f), WWBuildSlot::Secondary);
				}
			}
			for (int32 C = 0; C <= Across; ++C)
			{
				const float X = -140.f + 280.f * C / Across;
				const float Top = NetZ(X, 0), Low = NetZ(X, Down);
				D.Box(FVector(X, 0.f, (Top + Low) * 0.5f), FVector(1.2f, 1.2f, Top - Low), WWBuildSlot::Secondary);
				if (C % 2 == 1)
				{
					D.Box(FVector(X, 0.f, Top + 4.f), FVector(9.f, 9.f, 6.f), WWBuildSlot::Accent);
				}
			}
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
			D.Parts.Last().bNoCollide = true;
			for (int32 I = 0; I < 6; ++I)
			{
				const float H = 90.f + 25.f * (I % 3);
				D.TurnedBox(FVector(-150.f + 60.f * I, 0.f, 245.f - H * 0.5f), FVector(44.f, 2.f, H), FRotator(0.f, 0.f, (I % 2 ? 4.f : -5.f)), I % 2 == 0 ? WWBuildSlot::Primary : WWBuildSlot::Accent);
				D.Parts.Last().bNoCollide = true;   // washing hangs loose: walk through it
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
				S.Add(I < 0 ? TEXT("StiltLongHut") : (I == 0 ? TEXT("StiltHut") : TEXT("StiltRoundHut")), FVector(X, Y, 0.f), 0.f);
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
			S.Add(TEXT("Barrel"), FVector(-1340.f, -380.f, 0.f), 20.f);
			S.Add(TEXT("Crate"), FVector(-760.f, -380.f, 0.f), 8.f);
			// The net dries on the porch's right, clear of the path from the walk to the longhouse door (x -1185).
			S.Add(TEXT("NetRack"), FVector(-850.f, -320.f, 0.f), 0.f);
			// The roundhouse's porch is too small for a 4 m washing line clear of its door and its thatch (the line hung
			// across the doorway): a crate and a barrel stand on its right instead.
			S.Add(TEXT("Crate"), FVector(1250.f, -360.f, 0.f), 12.f);
			S.Add(TEXT("Barrel"), FVector(1300.f, -260.f, 0.f));
			// Boats tied up along the pier and beside a hut's walk; their waterline is 70 below the decks.
			S.Add(TEXT("Rowboat"), FVector(150.f, -1900.f, -70.f), 92.f);
			S.Add(TEXT("Rowboat"), FVector(-150.f, -2500.f, -70.f), -84.f);
			S.Add(TEXT("Rowboat"), FVector(-1220.f, -780.f, -70.f), 100.f);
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
			// Along the west wall, clear of the door (in front of it, its 2.4 m box left an 80 cm squeeze).
			S.Add(TEXT("Planter"), FVector(-375.f, -60.f, 0.f), 90.f);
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

// Arcane Realms: The Worldweaver
#include "Building/WWBuildCatalog.h"

#include "Building/WWBuildColors.h"
#include "Building/WWBuildPiece.h"
#include "Building/WWPuzzleStructures.h"
#include "Building/WWTownPieces.h"
#include "Core/WWMechanisms.h"
#include "Engine/World.h"

namespace
{
	using namespace WWBuildColors;

	// Module dimensions (cm).
	const float WallLength = 300.f;
	const float WallThick = 20.f;
	const float WallHeight = 280.f;
	const float RoofRise = 252.f;   // ridge height above the wall top for a 6 m deep building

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

	/** Timber posts and top beam shared by the half-timbered wall pieces. */
	void AddTimberFrame(FWWPieceDef& Def, bool bBottomBeam)
	{
		Def.Box(FVector(-140.f, 0.f, WallHeight * 0.5f), FVector(20.f, 26.f, WallHeight), WWBuildSlot::Secondary);
		Def.Box(FVector(140.f, 0.f, WallHeight * 0.5f), FVector(20.f, 26.f, WallHeight), WWBuildSlot::Secondary);
		Def.Box(FVector(0.f, 0.f, WallHeight - 10.f), FVector(260.f, 26.f, 20.f), WWBuildSlot::Secondary);
		if (bBottomBeam)
		{
			Def.Box(FVector(0.f, 0.f, 10.f), FVector(260.f, 26.f, 20.f), WWBuildSlot::Secondary);
		}
	}

	// ------------------------------------------------------- Doors and mechanisms
	// Player-made puzzles (rules in Core/WWMechanisms.h): triggers tied by the Enchant spell to things that open.

	/** Castle-wall stonework, 300 wide, 300 tall, 50 thick (sinking and illusory walls). */
	void AddStoneSlab(FWWPieceDef& D, float Z0)
	{
		D.Box(FVector(0.f, 0.f, Z0 + 150.f), FVector(300.f, 50.f, 300.f));
		for (int32 Row = 0; Row < 5; ++Row)
		{
			// Mortar lines a few millimetres proud of the face, so the courses read from a distance.
			D.Box(FVector(0.f, 0.f, Z0 + 60.f * (Row + 1)), FVector(302.f, 52.f, 2.5f), WWBuildSlot::Secondary);
		}
	}

	void AddMechanismPieces(TArray<FWWPieceDef>& Out)
	{
		using namespace WWMechanisms;
		const TCHAR* Cat = TEXT("Doors and mechanisms");
		const FLinearColor Parchment(0.86f, 0.80f, 0.64f);
		const FLinearColor Violet(0.45f, 0.2f, 1.f);
		const FLinearColor Azure(0.35f, 0.85f, 1.f);
		{
			// Hangs in a Doorway Wall's opening (x -55..55, z 0..220) and swings inward (+Y) on iron straps.
			FWWPieceDef D = Make(TEXT("PlankDoor"), TEXT("Plank Door"), Cat, Oak, Timber, Iron);
			D.Opens = Door;
			D.bFitsDoorway = true;
			D.Box(FVector(0.f, 0.f, 1.f), FVector(110.f, 24.f, 2.f), WWBuildSlot::Secondary);
			D.Moving(FVector(-53.f, 0.f, 0.f), FRotator(0.f, 100.f, 0.f), FVector::ZeroVector, 0.9f);
			for (int32 I = 0; I < 4; ++I)
			{
				D.Box(FVector(-39.75f + I * 26.5f, 0.f, 110.f), FVector(26.f, 5.f, 216.f));
			}
			D.Box(FVector(0.f, 4.5f, 50.f), FVector(100.f, 4.f, 12.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 4.5f, 175.f), FVector(100.f, 4.f, 12.f), WWBuildSlot::Secondary);
			for (const float Z : { 45.f, 180.f })
			{
				D.Box(FVector(-30.f, -3.f, Z), FVector(46.f, 2.f, 6.f), WWBuildSlot::Accent);
			}
			D.Box(FVector(38.f, -4.f, 105.f), FVector(9.f, 3.f, 9.f), WWBuildSlot::Accent);
			D.Box(FVector(38.f, 4.f, 105.f), FVector(9.f, 3.f, 9.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.45f;
			Out.Add(D);
		}
		{
			// A secret door: a full bookshelf in a doorway that swings aside on a hidden hinge.
			FWWPieceDef D = Make(TEXT("ShelfDoor"), TEXT("Bookshelf Door"), Cat, Oak, FLinearColor(0.30f, 0.06f, 0.05f), FLinearColor(0.06f, 0.12f, 0.28f));
			D.Opens = Door;
			D.bFitsDoorway = true;
			D.Box(FVector(0.f, 0.f, 1.f), FVector(110.f, 24.f, 2.f), WWBuildSlot::Primary);
			D.Moving(FVector(-54.f, 13.f, 0.f), FRotator(0.f, 90.f, 0.f), FVector::ZeroVector, 1.6f);
			D.Box(FVector(-51.f, 0.f, 109.f), FVector(4.f, 26.f, 218.f));
			D.Box(FVector(51.f, 0.f, 109.f), FVector(4.f, 26.f, 218.f));
			D.Box(FVector(0.f, 11.f, 109.f), FVector(98.f, 4.f, 218.f));
			for (int32 Shelf = 0; Shelf < 5; ++Shelf)
			{
				const float Z = 4.f + Shelf * 53.f;
				D.Box(FVector(0.f, 0.f, Z), FVector(98.f, 26.f, 4.f));
				if (Shelf < 4)
				{
					D.Box(FVector(-24.f, -1.f, Z + 20.f), FVector(44.f, 18.f, 36.f), WWBuildSlot::Secondary);
					D.Box(FVector(24.f, -1.f, Z + 17.f), FVector(44.f, 17.f, 30.f), WWBuildSlot::Accent);
				}
			}
			D.Roughness[WWBuildSlot::Accent] = 0.7f;
			Out.Add(D);
		}
		{
			// A hatch in a floor. It falls open downward: over a pit, a trap.
			FWWPieceDef D = Make(TEXT("Trapdoor"), TEXT("Trapdoor"), Cat, Oak, Timber, Iron);
			D.Opens = Trapdoor;
			D.Box(FVector(0.f, 60.f, 3.f), FVector(130.f, 10.f, 6.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -60.f, 3.f), FVector(130.f, 10.f, 6.f), WWBuildSlot::Secondary);
			D.Box(FVector(60.f, 0.f, 3.f), FVector(10.f, 110.f, 6.f), WWBuildSlot::Secondary);
			D.Box(FVector(-60.f, 0.f, 3.f), FVector(10.f, 110.f, 6.f), WWBuildSlot::Secondary);
			D.Moving(FVector(-55.f, 0.f, 6.f), FRotator(-95.f, 0.f, 0.f), FVector::ZeroVector, 0.35f);
			for (int32 I = 0; I < 4; ++I)
			{
				D.Box(FVector(0.f, -41.25f + I * 27.5f, 3.f), FVector(108.f, 27.f, 5.f));
			}
			D.Box(FVector(-20.f, 0.f, 6.f), FVector(6.f, 100.f, 2.f), WWBuildSlot::Accent);
			D.Box(FVector(30.f, 0.f, 6.f), FVector(6.f, 100.f, 2.f), WWBuildSlot::Accent);
			Out.Add(D);
		}
		{
			// A stretch of stonework that sinks into the ground: a secret passage.
			FWWPieceDef D = Make(TEXT("SinkingWall"), TEXT("Sinking Stone Wall"), Cat, Stone, Cobble, Glass);
			D.Opens = Wall;
			D.Box(FVector(0.f, 0.f, 1.f), FVector(304.f, 56.f, 2.f), WWBuildSlot::Secondary);
			D.Moving(FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.f, 0.f, -305.f), 2.6f);
			AddStoneSlab(D, 0.f);
			Out.Add(D);
		}
		{
			// Fourteen stone steps hidden under the ground. Opened, they rise into a stair 2.8 m high.
			FWWPieceDef D = Make(TEXT("RisingStair"), TEXT("Rising Stair"), Cat, Stone, Cobble, Glass);
			D.Opens = Stair;
			D.Box(FVector(0.f, 0.f, 1.f), FVector(424.f, 126.f, 2.f), WWBuildSlot::Secondary);
			D.Moving(FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.f, 0.f, 282.f), 3.f);
			for (int32 I = 0; I < 14; ++I)
			{
				const float Height = (I + 1) * 20.f;
				D.Box(FVector(-195.f + I * 30.f, 0.f, -282.f + Height * 0.5f), FVector(30.f, 120.f, Height));
			}
			Out.Add(D);
		}
		{
			// Indistinguishable from stonework; the wizard walks straight through it.
			FWWPieceDef D = Make(TEXT("IllusoryWall"), TEXT("Illusory Wall"), Cat, Stone, Cobble, Glass);
			D.bWalkThrough = true;
			AddStoneSlab(D, 0.f);
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Lever"), TEXT("Lever"), Cat, Stone, Iron, Oak);
			D.Trigger = Lever;
			D.Box(FVector(0.f, 0.f, 12.f), FVector(36.f, 30.f, 24.f));
			D.Box(FVector(0.f, 0.f, 25.f), FVector(28.f, 8.f, 3.f), WWBuildSlot::Secondary);
			// The handle leans back 30 degrees; pulled, it leans 30 degrees forward.
			D.Moving(FVector(0.f, 0.f, 24.f), FRotator(-60.f, 0.f, 0.f), FVector::ZeroVector, 0.3f);
			D.TurnedBox(FVector(-20.f, 0.f, 24.f + 34.6f), FVector(5.f, 5.f, 80.f), FRotator(30.f, 0.f, 0.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(-40.f, 0.f, 24.f + 69.3f), FVector(10.f, 10.f, 16.f), FRotator(30.f, 0.f, 0.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Secondary] = 0.45f;
			Out.Add(D);
		}
		{
			// Pressed by the wizard's weight, or by anything heavy set down on it (a crate, a rune block).
			FWWPieceDef D = Make(TEXT("PressurePlate"), TEXT("Pressure Plate"), Cat, Stone, Cobble, Glass);
			D.Trigger = Plate;
			D.Box(FVector(0.f, 0.f, 2.f), FVector(104.f, 104.f, 4.f), WWBuildSlot::Secondary);
			D.Moving(FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.f, 0.f, -3.5f), 0.12f);
			D.Box(FVector(0.f, 0.f, 6.f), FVector(88.f, 88.f, 6.f));
			Out.Add(D);
		}
		{
			// Speak its word (R) and it is set off. The book glows while it holds the right word.
			FWWPieceDef D = Make(TEXT("Lectern"), TEXT("Password Lectern"), Cat, Oak, Timber, Parchment);
			D.Trigger = Lectern;
			D.Box(FVector(0.f, 0.f, 4.f), FVector(54.f, 44.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 58.f), FVector(16.f, 16.f, 104.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(0.f, 0.f, 112.f), FVector(60.f, 44.f, 6.f), FRotator(0.f, 0.f, 22.f));
			D.TurnedBox(FVector(-12.f, -1.f, 116.f), FVector(22.f, 32.f, 2.5f), FRotator(0.f, 0.f, 22.f), WWBuildSlot::Accent);
			D.TurnedBox(FVector(12.f, -1.f, 116.f), FVector(22.f, 32.f, 2.5f), FRotator(0.f, 0.f, 22.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 0.02f;
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			// Set the thing it wants in its bowl (R) and it is set off; take it back and it lets go.
			FWWPieceDef D = Make(TEXT("OfferingBowl"), TEXT("Offering Bowl"), Cat, Stone, Iron, FLinearColor(1.f, 0.72f, 0.35f));
			D.Trigger = Bowl;
			D.Column(FVector(0.f, 0.f, 0.f), 26.f, 10.f, 8, WWBuildSlot::Primary);
			D.Column(FVector(0.f, 0.f, 10.f), 15.f, 80.f, 8, WWBuildSlot::Primary, 0.85f);
			D.Column(FVector(0.f, 0.f, 90.f), 20.f, 12.f, 12, WWBuildSlot::Secondary, 1.45f);
			D.Column(FVector(0.f, 0.f, 99.f), 24.f, 2.f, 12, WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 0.02f;
			D.Roughness[WWBuildSlot::Secondary] = 0.45f;
			Out.Add(D);
		}
		{
			// Turn it (R) through the builders' numerals 0 to 9; it is set off while it shows the right one.
			FWWPieceDef D = Make(TEXT("RuneDial"), TEXT("Rune Dial"), Cat, Stone, Cobble, Azure);
			D.Trigger = Dial;
			D.Box(FVector(0.f, 0.f, 6.f), FVector(56.f, 56.f, 12.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 66.f), FVector(44.f, 44.f, 108.f));
			D.Box(FVector(0.f, 0.f, 124.f), FVector(52.f, 52.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -22.5f, 74.f), FVector(34.f, 1.f, 70.f), WWBuildSlot::Accent);
			D.FaceCenter = FVector(0.f, -23.2f, 74.f);
			D.FaceOut = FVector(0.f, -1.f, 0.f);
			D.Emissive[WWBuildSlot::Accent] = 0.03f;
			D.Colors[WWBuildSlot::Accent] = FLinearColor(0.05f, 0.07f, 0.09f);
			Out.Add(D);
		}
		{
			// Step into it while it is awake and you step out of the circle it is paired with.
			FWWPieceDef D = Make(TEXT("TeleportCircle"), TEXT("Teleport Circle"), Cat, Stone, Cobble, Violet);
			D.Opens = Circle;
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = 2.f * PI * I / 12.f;
				D.Column(FVector(100.f * FMath::Cos(A), 100.f * FMath::Sin(A), 0.f), 10.f, 16.f, 6, WWBuildSlot::Primary, 0.8f);
			}
			for (int32 I = 0; I < 24; ++I)
			{
				const float A = 2.f * PI * I / 24.f;
				D.TurnedBox(FVector(82.f * FMath::Cos(A), 82.f * FMath::Sin(A), 1.f), FVector(6.f, 22.f, 2.f),
					FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), WWBuildSlot::Accent);
			}
			D.Column(FVector(0.f, 0.f, 0.f), 12.f, 1.5f, 8, WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 0.4f;
			Out.Add(D);
		}
		{
			// A reward: whatever the builder put in it. Locked while its triggers are not set off.
			FWWPieceDef D = Make(TEXT("Chest"), TEXT("Treasure Chest"), Cat, Oak, Timber, Iron);
			D.Opens = Chest;
			D.Box(FVector(0.f, 0.f, 25.f), FVector(90.f, 56.f, 50.f));
			D.Box(FVector(-30.f, 0.f, 25.f), FVector(6.f, 58.f, 52.f), WWBuildSlot::Accent);
			D.Box(FVector(30.f, 0.f, 25.f), FVector(6.f, 58.f, 52.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, 0.f, 2.f), FVector(94.f, 60.f, 4.f), WWBuildSlot::Secondary);
			D.Moving(FVector(0.f, 28.f, 50.f), FRotator(0.f, 0.f, 105.f), FVector::ZeroVector, 0.7f);
			D.Box(FVector(0.f, 0.f, 58.f), FVector(92.f, 58.f, 16.f));
			D.Box(FVector(-30.f, 0.f, 58.f), FVector(6.f, 60.f, 18.f), WWBuildSlot::Accent);
			D.Box(FVector(30.f, 0.f, 58.f), FVector(6.f, 60.f, 18.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, -29.5f, 52.f), FVector(12.f, 3.f, 14.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.4f;
			Out.Add(D);
		}

		// ---- Traps that do no harm: a gate that drops, a vent that throws, a rune that holds.
		{
			// An iron grille between two stone posts, 3 m wide. Open, it is drawn up into the lintel; shut, it bars the way.
			// Tied "the other way round" to a pressure plate, it stands open and drops behind whoever steps on the plate.
			FWWPieceDef D = Make(TEXT("Portcullis"), TEXT("Portcullis"), Cat, Stone, Iron, Glass);
			D.Opens = Wall;
			D.Box(FVector(-162.f, 0.f, 170.f), FVector(34.f, 56.f, 340.f));
			D.Box(FVector(162.f, 0.f, 170.f), FVector(34.f, 56.f, 340.f));
			D.Box(FVector(0.f, 0.f, 320.f), FVector(358.f, 56.f, 40.f));
			D.Box(FVector(0.f, 0.f, 341.f), FVector(370.f, 62.f, 6.f), WWBuildSlot::Secondary);
			D.Moving(FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.f, 0.f, 262.f), 0.9f);
			for (int32 I = 0; I < 10; ++I)
			{
				D.Box(FVector(-130.f + I * 28.9f, 0.f, 150.f), FVector(7.f, 7.f, 296.f), WWBuildSlot::Secondary);
			}
			for (const float Z : { 40.f, 120.f, 200.f, 280.f })
			{
				D.Box(FVector(0.f, -1.f, Z), FVector(276.f, 6.f, 8.f), WWBuildSlot::Secondary);
			}
			D.Roughness[WWBuildSlot::Secondary] = 0.5f;
			Out.Add(D);
		}
		{
			// An iron grate over a glowing well of wind. Awake, it throws whoever steps on it up and away toward its
			// front (local -Y), the way the arrow on the grate points.
			FWWPieceDef D = Make(TEXT("GustVent"), TEXT("Gust Vent"), Cat, Stone, Iron, FLinearColor(0.55f, 0.95f, 1.f));
			D.Opens = Vent;
			D.Box(FVector(0.f, 0.f, 2.f), FVector(116.f, 116.f, 2.f), WWBuildSlot::Accent);
			for (int32 S = -1; S <= 1; S += 2)
			{
				D.Box(FVector(64.f * S, 0.f, 4.f), FVector(12.f, 140.f, 8.f));
				D.Box(FVector(0.f, 64.f * S, 4.f), FVector(116.f, 12.f, 8.f));
			}
			for (int32 I = 0; I < 6; ++I)
			{
				D.Box(FVector(-48.f + I * 19.2f, 0.f, 6.5f), FVector(5.f, 116.f, 3.f), WWBuildSlot::Secondary);
			}
			// The arrow: a chevron on the front edge.
			D.TurnedBox(FVector(-10.f, -54.f, 9.f), FVector(26.f, 5.f, 2.f), FRotator(0.f, -38.7f, 0.f), WWBuildSlot::Accent);
			D.TurnedBox(FVector(10.f, -54.f, 9.f), FVector(26.f, 5.f, 2.f), FRotator(0.f, 38.7f, 0.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 0.3f;
			D.Roughness[WWBuildSlot::Secondary] = 0.5f;
			Out.Add(D);
		}
		{
			// A ring of runes cut in a dark stone. Awake, it holds whoever steps on it where they stand for a few seconds.
			FWWPieceDef D = Make(TEXT("SnareRune"), TEXT("Snare Rune"), Cat, FLinearColor(0.10f, 0.09f, 0.11f), Cobble, FLinearColor(1.f, 0.3f, 0.55f));
			D.Opens = Snare;
			D.Column(FVector::ZeroVector, 68.f, 2.f, 16, WWBuildSlot::Primary);
			D.Column(FVector(0.f, 0.f, 0.f), 72.f, 1.f, 16, WWBuildSlot::Secondary);
			for (int32 I = 0; I < 8; ++I)
			{
				const float A = 2.f * PI * I / 8.f;
				const float Deg = FMath::RadiansToDegrees(A);
				D.TurnedBox(FVector(52.f * FMath::Cos(A), 52.f * FMath::Sin(A), 2.6f), FVector(20.f, 4.f, 1.4f), FRotator(0.f, Deg, 0.f), WWBuildSlot::Accent);
				D.TurnedBox(FVector(46.f * FMath::Cos(A + 0.2f), 46.f * FMath::Sin(A + 0.2f), 2.6f), FVector(4.f, 12.f, 1.4f),
					FRotator(0.f, Deg + 20.f, 0.f), WWBuildSlot::Accent);
			}
			for (int32 I = 0; I < 3; ++I)
			{
				const float A = 2.f * PI * I / 3.f + PI * 0.5f;
				D.TurnedBox(FVector(12.f * FMath::Cos(A + PI / 3.f), 12.f * FMath::Sin(A + PI / 3.f), 2.6f), FVector(42.f, 4.f, 1.4f),
					FRotator(0.f, FMath::RadiansToDegrees(A + PI / 3.f) + 90.f, 0.f), WWBuildSlot::Accent);
			}
			D.Emissive[WWBuildSlot::Accent] = 0.3f;
			Out.Add(D);
		}
	}

	// ------------------------------------------------------- Decor
	void AddDecorPieces(TArray<FWWPieceDef>& Out)
	{
		const TCHAR* Cat = TEXT("Decor");
		{
			FWWPieceDef D = Make(TEXT("Rug"), TEXT("Woven Rug"), Cat, FLinearColor(0.32f, 0.07f, 0.06f), FLinearColor(0.07f, 0.045f, 0.03f), FLinearColor(0.72f, 0.52f, 0.20f));
			D.Box(FVector(0.f, 0.f, 0.6f), FVector(240.f, 160.f, 1.2f));
			D.Box(FVector(0.f, 72.f, 0.8f), FVector(240.f, 10.f, 1.4f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -72.f, 0.8f), FVector(240.f, 10.f, 1.4f), WWBuildSlot::Secondary);
			D.Box(FVector(112.f, 0.f, 0.8f), FVector(10.f, 134.f, 1.4f), WWBuildSlot::Secondary);
			D.Box(FVector(-112.f, 0.f, 0.8f), FVector(10.f, 134.f, 1.4f), WWBuildSlot::Secondary);
			for (int32 I = -2; I <= 2; ++I)
			{
				D.TurnedBox(FVector(36.f * I, 0.f, 0.9f), FVector(22.f, 22.f, 1.4f), FRotator(0.f, 45.f, 0.f), WWBuildSlot::Accent);
			}
			D.Roughness[WWBuildSlot::Primary] = D.Roughness[WWBuildSlot::Accent] = 0.98f;
			Out.Add(D);
		}
		{
			// Hangs flat against a wall (back toward +Y), its rod 2.4 m up.
			FWWPieceDef D = Make(TEXT("Tapestry"), TEXT("Tapestry"), Cat, FLinearColor(0.06f, 0.10f, 0.24f), Timber, FLinearColor(0.75f, 0.56f, 0.22f));
			D.Box(FVector(0.f, 0.f, 238.f), FVector(160.f, 5.f, 5.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 1.f, 160.f), FVector(140.f, 2.f, 150.f));
			D.Box(FVector(0.f, -0.5f, 228.f), FVector(140.f, 1.5f, 8.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, -0.5f, 92.f), FVector(140.f, 1.5f, 8.f), WWBuildSlot::Accent);
			D.TurnedBox(FVector(0.f, -0.5f, 162.f), FVector(46.f, 1.5f, 46.f), FRotator(0.f, 0.f, 45.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, -0.8f, 162.f), FVector(16.f, 1.5f, 16.f), WWBuildSlot::Secondary);
			D.Roughness[WWBuildSlot::Primary] = D.Roughness[WWBuildSlot::Accent] = 0.97f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("CandleStand"), TEXT("Candle Stand"), Cat, FLinearColor(0.80f, 0.74f, 0.58f), Iron, FLinearColor(1.f, 0.55f, 0.15f));
			D.Column(FVector(0.f, 0.f, 0.f), 18.f, 3.f, 8, WWBuildSlot::Secondary);
			D.Column(FVector(0.f, 0.f, 3.f), 2.5f, 120.f, 6, WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 122.f), FVector(50.f, 3.f, 3.f), WWBuildSlot::Secondary);
			for (int32 I = -1; I <= 1; ++I)
			{
				D.Column(FVector(22.f * I, 0.f, 123.5f), 3.f, I == 0 ? 20.f : 16.f, 8, WWBuildSlot::Primary);
				D.Column(FVector(22.f * I, 0.f, 123.5f + (I == 0 ? 20.f : 16.f)), 1.2f, 4.f, 6, WWBuildSlot::Accent, 0.1f);
			}
			D.Emissive[WWBuildSlot::Accent] = 4.f;
			Out.Add(D);
		}
		{
			// A shelf fixed to a wall at 1.5 m (back toward +Y), with jars and two books.
			FWWPieceDef D = Make(TEXT("WallShelf"), TEXT("Wall Shelf"), Cat, Oak, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 150.f), FVector(120.f, 26.f, 4.f));
			D.TurnedBox(FVector(-48.f, 6.f, 140.f), FVector(4.f, 4.f, 26.f), FRotator(0.f, 0.f, -35.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(48.f, 6.f, 140.f), FVector(4.f, 4.f, 26.f), FRotator(0.f, 0.f, -35.f), WWBuildSlot::Secondary);
			D.Column(FVector(-38.f, 0.f, 152.f), 7.f, 18.f, 10, WWBuildSlot::Accent);
			D.Column(FVector(-20.f, 0.f, 152.f), 5.f, 13.f, 10, WWBuildSlot::Accent);
			D.Box(FVector(18.f, 2.f, 166.f), FVector(6.f, 18.f, 28.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(28.f, 2.f, 164.f), FVector(6.f, 18.f, 25.f), FRotator(-14.f, 0.f, 0.f), WWBuildSlot::Secondary);
			D.Column(FVector(46.f, 0.f, 152.f), 6.f, 9.f, 10, WWBuildSlot::Primary, 0.75f);
			D.Roughness[WWBuildSlot::Accent] = 0.1f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("PottedFern"), TEXT("Potted Fern"), Cat, FLinearColor(0.45f, 0.20f, 0.10f), FLinearColor(0.05f, 0.035f, 0.02f), FLinearColor(0.10f, 0.26f, 0.07f));
			D.Column(FVector(0.f, 0.f, 0.f), 16.f, 32.f, 12, WWBuildSlot::Primary, 1.35f);
			D.Column(FVector(0.f, 0.f, 30.f), 20.f, 2.f, 12, WWBuildSlot::Secondary);
			for (int32 I = 0; I < 9; ++I)
			{
				const float Yaw = I * 40.f;
				const float Lean = 38.f + 14.f * ((I * 7) % 3);
				const FVector Dir = FRotator(0.f, Yaw, 0.f).RotateVector(FVector(1.f, 0.f, 0.f));
				const float L = FMath::DegreesToRadians(Lean);
				// A frond 46 cm long rising from the pot's middle and leaning out by Lean degrees.
				D.TurnedBox(FVector(0.f, 0.f, 32.f) + Dir * (23.f * FMath::Sin(L)) + FVector(0.f, 0.f, 23.f * FMath::Cos(L)),
					FVector(6.f, 1.5f, 46.f), FRotator(-Lean, Yaw, 0.f), WWBuildSlot::Accent);
			}
			D.Roughness[WWBuildSlot::Accent] = 0.75f;
			Out.Add(D);
		}
	}


	// ------------------------------------------------------- Interiors (phase 4): rooms to live in
	void AddInteriorPieces(TArray<FWWPieceDef>& Out)
	{
		const FLinearColor Brass(0.72f, 0.52f, 0.20f);
		const FLinearColor Wax(0.80f, 0.74f, 0.58f);
		const FLinearColor Flame(1.f, 0.55f, 0.15f);
		{
			// A desk with pigeonholes at the back (+Y), a drawer, a sheet of paper, a book, an inkwell and a quill.
			FWWPieceDef D = Make(TEXT("WritingDesk"), TEXT("Writing Desk"), TEXT("Furniture"), Oak, Timber, FLinearColor(0.80f, 0.74f, 0.58f));
			D.Box(FVector(0.f, 0.f, 76.f), FVector(130.f, 64.f, 5.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(60.f * Sx, 27.f * Sy, 37.f), FVector(6.f, 6.f, 74.f), WWBuildSlot::Secondary);
				}
			}
			D.Box(FVector(34.f, 0.f, 64.f), FVector(56.f, 56.f, 18.f));
			D.Box(FVector(34.f, -28.6f, 64.f), FVector(48.f, 1.5f, 12.f), WWBuildSlot::Secondary);
			D.Box(FVector(34.f, -30.f, 64.f), FVector(6.f, 2.f, 3.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 29.f, 100.f), FVector(130.f, 6.f, 44.f));
			D.Box(FVector(0.f, 21.f, 121.f), FVector(130.f, 16.f, 3.f));
			for (int32 I = -2; I <= 2; ++I)
			{
				D.Box(FVector(26.f * I, 21.f, 100.f), FVector(2.f, 14.f, 40.f), WWBuildSlot::Secondary);
			}
			D.TurnedBox(FVector(-30.f, -6.f, 78.9f), FVector(30.f, 22.f, 0.8f), FRotator(0.f, 10.f, 0.f), WWBuildSlot::Accent);
			D.Box(FVector(8.f, 4.f, 81.5f), FVector(22.f, 16.f, 6.f), WWBuildSlot::Secondary);
			D.Column(FVector(40.f, 6.f, 78.5f), 3.2f, 5.f, 10, WWBuildSlot::Secondary);
			D.TurnedBox(FVector(43.f, 6.f, 89.f), FVector(1.2f, 1.2f, 18.f), FRotator(0.f, 0.f, 22.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			// Deep green padded armchair; its back toward -Y, like the plain chair.
			FWWPieceDef D = Make(TEXT("Armchair"), TEXT("Armchair"), TEXT("Furniture"), FLinearColor(0.08f, 0.17f, 0.10f), Oak, Brass);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Column(FVector(28.f * Sx, 25.f * Sy, 0.f), 3.5f, 12.f, 8, WWBuildSlot::Secondary, 0.8f);
				}
			}
			D.Box(FVector(0.f, 0.f, 22.f), FVector(72.f, 66.f, 20.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 3.f, 40.f), FVector(54.f, 56.f, 16.f));
			D.Box(FVector(0.f, -29.f, 78.f), FVector(70.f, 12.f, 92.f));
			D.Box(FVector(0.f, -29.f, 126.f), FVector(62.f, 14.f, 8.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(31.f * Sx, 2.f, 56.f), FVector(10.f, 60.f, 24.f));
				D.Box(FVector(31.f * Sx, 3.f, 69.f), FVector(13.f, 64.f, 3.f), WWBuildSlot::Secondary);
				D.Box(FVector(31.f * Sx, 34.6f, 56.f), FVector(4.f, 1.f, 4.f), WWBuildSlot::Accent);
			}
			D.Roughness[WWBuildSlot::Primary] = 0.97f;
			Out.Add(D);
		}
		{
			// A tall two-door wardrobe; its doors face -Y.
			FWWPieceDef D = Make(TEXT("Wardrobe"), TEXT("Wardrobe"), TEXT("Furniture"), Oak, Timber, Brass);
			D.Box(FVector(0.f, 0.f, 8.f), FVector(116.f, 64.f, 16.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 112.f), FVector(110.f, 60.f, 192.f));
			D.Box(FVector(0.f, 0.f, 212.f), FVector(120.f, 68.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 218.f), FVector(112.f, 62.f, 4.f), WWBuildSlot::Secondary);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(27.f * Sx, -30.8f, 112.f), FVector(51.f, 1.6f, 182.f));
				D.Box(FVector(27.f * Sx, -31.8f, 148.f), FVector(37.f, 1.f, 74.f), WWBuildSlot::Secondary);
				D.Box(FVector(27.f * Sx, -31.8f, 66.f), FVector(37.f, 1.f, 62.f), WWBuildSlot::Secondary);
				D.Box(FVector(5.f * Sx, -33.f, 112.f), FVector(3.f, 2.f, 16.f), WWBuildSlot::Accent);
			}
			Out.Add(D);
		}
		{
			// A high-backed oak settle for the fireside, with a red wool cushion; its back toward -Y.
			FWWPieceDef D = Make(TEXT("Settle"), TEXT("Fireside Settle"), TEXT("Furniture"), Oak, Timber, FLinearColor(0.42f, 0.08f, 0.06f));
			D.Box(FVector(0.f, 0.f, 44.f), FVector(152.f, 46.f, 6.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(78.f * Sx, 0.f, 60.f), FVector(6.f, 48.f, 120.f), WWBuildSlot::Secondary);
			}
			D.Box(FVector(0.f, -21.f, 92.f), FVector(152.f, 5.f, 98.f));
			D.Box(FVector(0.f, -21.f, 143.f), FVector(162.f, 9.f, 5.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 21.f, 22.f), FVector(152.f, 3.f, 40.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 2.f, 49.5f), FVector(146.f, 40.f, 5.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.96f;
			Out.Add(D);
		}
		{
			// A washstand with a glazed basin and jug.
			FWWPieceDef D = Make(TEXT("Washstand"), TEXT("Washstand"), TEXT("Furniture"), Oak, Timber, FLinearColor(0.84f, 0.84f, 0.79f));
			D.Box(FVector(0.f, 0.f, 82.f), FVector(70.f, 46.f, 4.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(31.f * Sx, 19.f * Sy, 40.f), FVector(4.f, 4.f, 80.f), WWBuildSlot::Secondary);
				}
			}
			D.Box(FVector(0.f, 0.f, 22.f), FVector(64.f, 40.f, 3.f));
			D.Box(FVector(0.f, 21.f, 96.f), FVector(70.f, 4.f, 24.f));
			D.Column(FVector(-6.f, -2.f, 84.f), 17.f, 8.f, 16, WWBuildSlot::Accent, 1.25f);
			D.Column(FVector(-6.f, -2.f, 84.5f), 15.f, 7.f, 16, WWBuildSlot::Secondary, 1.2f);
			D.Column(FVector(22.f, 8.f, 84.f), 7.f, 16.f, 12, WWBuildSlot::Accent, 0.7f);
			D.Column(FVector(22.f, 8.f, 100.f), 4.9f, 6.f, 12, WWBuildSlot::Accent, 1.35f);
			D.TurnedBox(FVector(29.f, 8.f, 95.f), FVector(2.f, 2.f, 12.f), FRotator(0.f, 0.f, 0.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.15f;
			Out.Add(D);
		}
		{
			// An iron sconce fixed to a wall at 1.8 m (back toward +Y), holding a lit candle: it lights the room.
			FWWPieceDef D = Make(TEXT("WallSconce"), TEXT("Wall Sconce"), TEXT("Decor"), Wax, Iron, Flame);
			D.Box(FVector(0.f, 2.f, 178.f), FVector(14.f, 3.f, 30.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -8.f, 170.f), FVector(3.f, 20.f, 3.f), WWBuildSlot::Secondary);
			D.TurnedBox(FVector(0.f, -5.f, 178.f), FVector(2.f, 2.f, 18.f), FRotator(0.f, 0.f, 50.f), WWBuildSlot::Secondary);
			D.Column(FVector(0.f, -18.f, 171.f), 7.f, 3.f, 10, WWBuildSlot::Secondary);
			D.Column(FVector(0.f, -18.f, 174.f), 3.f, 14.f, 8);
			D.Column(FVector(0.f, -18.f, 188.f), 1.4f, 5.f, 6, WWBuildSlot::Accent, 0.1f);
			D.Emissive[WWBuildSlot::Accent] = 12.f;
			Out.Add(D);
		}
		{
			// A lantern hung on a chain from a ceiling 2.8 m up (a timber wall's height).
			FWWPieceDef D = Make(TEXT("HangingLantern"), TEXT("Hanging Lantern"), TEXT("Decor"), Iron, Iron, FLinearColor(1.f, 0.62f, 0.22f));
			D.Box(FVector(0.f, 0.f, 278.f), FVector(14.f, 14.f, 4.f));
			for (int32 I = 0; I < 6; ++I)
			{
				D.TurnedBox(FVector(0.f, 0.f, 272.f - 8.f * I), FVector(1.5f, 5.f, 8.f), FRotator(0.f, I % 2 == 0 ? 0.f : 90.f, 0.f), WWBuildSlot::Secondary);
			}
			D.Column(FVector(0.f, 0.f, 220.f), 15.f, 10.f, 4, WWBuildSlot::Primary, 0.15f, 45.f);
			D.Box(FVector(0.f, 0.f, 205.f), FVector(18.f, 18.f, 28.f), WWBuildSlot::Accent);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(10.f * Sx, 10.f * Sy, 205.f), FVector(2.5f, 2.5f, 30.f));
				}
			}
			D.Box(FVector(0.f, 0.f, 189.f), FVector(24.f, 24.f, 3.f));
			D.Emissive[WWBuildSlot::Accent] = 25.f;
			Out.Add(D);
		}
		{
			// Red curtains for a window wall (its opening is 1.2 m wide, 1 to 2.2 m up), hung just in front of it.
			FWWPieceDef D = Make(TEXT("Curtains"), TEXT("Window Curtains"), TEXT("Decor"), FLinearColor(0.38f, 0.06f, 0.06f), Iron, Brass);
			D.Box(FVector(0.f, -14.f, 236.f), FVector(200.f, 3.f, 3.f), WWBuildSlot::Secondary);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				D.Box(FVector(102.f * Sx, -14.f, 236.f), FVector(6.f, 6.f, 6.f), WWBuildSlot::Secondary);
				for (int32 K = 0; K < 5; ++K)
				{
					// Folds: narrow panels in and out, the drape gathered beside the opening.
					D.Box(FVector(Sx * (94.f - 7.5f * K), -14.f + (K % 2 == 0 ? 2.f : -2.f), 160.f), FVector(8.5f, 2.5f, 148.f));
				}
				D.Box(FVector(78.f * Sx, -19.f, 142.f), FVector(36.f, 1.5f, 4.f), WWBuildSlot::Accent);
			}
			D.Box(FVector(0.f, -17.f, 227.f), FVector(200.f, 2.f, 16.f));
			D.Roughness[WWBuildSlot::Primary] = 0.96f;
			Out.Add(D);
		}
		{
			// An iron ring of six candles hung from a ceiling 2.8 m up: it lights the room.
			FWWPieceDef D = Make(TEXT("Chandelier"), TEXT("Candle Chandelier"), TEXT("Decor"), Wax, Iron, Flame);
			D.Box(FVector(0.f, 0.f, 278.f), FVector(12.f, 12.f, 4.f), WWBuildSlot::Secondary);
			D.Column(FVector(0.f, 0.f, 234.f), 1.6f, 42.f, 6, WWBuildSlot::Secondary);
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = I * 30.f;
				const FVector At = FRotator(0.f, A, 0.f).RotateVector(FVector(50.f, 0.f, 0.f));
				D.TurnedBox(At + FVector(0.f, 0.f, 232.f), FVector(27.f, 3.f, 3.f), FRotator(0.f, A + 90.f, 0.f), WWBuildSlot::Secondary);
			}
			for (int32 I = 0; I < 3; ++I)
			{
				D.TurnedBox(FVector(0.f, 0.f, 234.f), FVector(100.f, 2.f, 2.f), FRotator(0.f, I * 60.f, 0.f), WWBuildSlot::Secondary);
			}
			for (int32 I = 0; I < 6; ++I)
			{
				const FVector At = FRotator(0.f, I * 60.f + 30.f, 0.f).RotateVector(FVector(50.f, 0.f, 0.f));
				D.Column(At + FVector(0.f, 0.f, 233.5f), 5.f, 2.f, 8, WWBuildSlot::Secondary);
				D.Column(At + FVector(0.f, 0.f, 235.5f), 2.5f, 12.f, 8);
				D.Column(At + FVector(0.f, 0.f, 247.5f), 1.2f, 4.f, 6, WWBuildSlot::Accent, 0.1f);
			}
			D.Emissive[WWBuildSlot::Accent] = 12.f;
			Out.Add(D);
		}
	}

	TArray<FWWPieceDef> BuildPieces()
	{
		TArray<FWWPieceDef> Out;

		// ---------------------------------------------------------------- Structure
		{
			FWWPieceDef D = Make(TEXT("Foundation"), TEXT("Stone Floor"), TEXT("Structure"), Stone, Timber, Glass);
			D.Box(FVector(0.f, 0.f, -10.f), FVector(300.f, 300.f, 60.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("WoodFloor"), TEXT("Plank Floor"), TEXT("Structure"), Oak, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 5.f), FVector(300.f, 300.f, 10.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Wall"), TEXT("Timber Wall"), TEXT("Structure"), Plaster, Timber, Glass);
			D.Box(FVector(0.f, 0.f, WallHeight * 0.5f), FVector(WallLength - 2.f, WallThick, WallHeight));
			AddTimberFrame(D, true);
			Out.Add(D);
		}
		{
			// Opening: x -60..60, z 100..220.
			FWWPieceDef D = Make(TEXT("WallWindow"), TEXT("Window Wall"), TEXT("Structure"), Plaster, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 50.f), FVector(WallLength - 2.f, WallThick, 100.f));
			D.Box(FVector(0.f, 0.f, 250.f), FVector(WallLength - 2.f, WallThick, 60.f));
			D.Box(FVector(-104.5f, 0.f, 160.f), FVector(89.f, WallThick, 120.f));
			D.Box(FVector(104.5f, 0.f, 160.f), FVector(89.f, WallThick, 120.f));
			D.Box(FVector(0.f, 0.f, 160.f), FVector(120.f, 4.f, 120.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, 0.f, 98.f), FVector(134.f, 32.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 160.f), FVector(6.f, 8.f, 120.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 160.f), FVector(120.f, 8.f, 6.f), WWBuildSlot::Secondary);
			AddTimberFrame(D, true);
			D.Roughness[WWBuildSlot::Accent] = 0.08f;
			Out.Add(D);
		}
		{
			// Opening: x -55..55, z 0..220. Open doorway the wizard can walk through.
			FWWPieceDef D = Make(TEXT("WallDoor"), TEXT("Doorway Wall"), TEXT("Structure"), Plaster, Timber, Glass);
			D.Box(FVector(-102.f, 0.f, WallHeight * 0.5f), FVector(94.f, WallThick, WallHeight));
			D.Box(FVector(102.f, 0.f, WallHeight * 0.5f), FVector(94.f, WallThick, WallHeight));
			D.Box(FVector(0.f, 0.f, 250.f), FVector(110.f, WallThick, 60.f));
			D.Box(FVector(-59.f, 0.f, 110.f), FVector(8.f, 28.f, 220.f), WWBuildSlot::Secondary);
			D.Box(FVector(59.f, 0.f, 110.f), FVector(8.f, 28.f, 220.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 224.f), FVector(126.f, 28.f, 8.f), WWBuildSlot::Secondary);
			AddTimberFrame(D, false);
			Out.Add(D);
		}
		{
			// One half of a gable roof. Origin on the ridge line at wall-top height; slopes down towards +Y.
			FWWPieceDef D = Make(TEXT("Roof"), TEXT("Roof Slope"), TEXT("Structure"), Slate, Timber, Glass);
			D.Prism(FVector::ZeroVector, 320.f,
				{ FVector2D(0.f, RoofRise - 2.f), FVector2D(345.f, -40.f), FVector2D(345.f, -22.f), FVector2D(0.f, RoofRise + 16.f) });
			Out.Add(D);
		}
		{
			// Triangular wall under the roof for a 6 m deep building. Thin along X.
			FWWPieceDef D = Make(TEXT("Gable"), TEXT("Gable End"), TEXT("Structure"), Plaster, Timber, Glass);
			D.Prism(FVector::ZeroVector, WallThick, { FVector2D(-300.f, 0.f), FVector2D(300.f, 0.f), FVector2D(0.f, RoofRise) });
			D.Box(FVector(0.f, 0.f, RoofRise * 0.5f - 6.f), FVector(26.f, 20.f, RoofRise - 12.f), WWBuildSlot::Secondary);
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Chimney"), TEXT("Stone Chimney"), TEXT("Structure"), Stone, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 290.f), FVector(80.f, 80.f, 620.f));
			D.Box(FVector(0.f, 0.f, 606.f), FVector(96.f, 96.f, 14.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Fireplace"), TEXT("Fireplace"), TEXT("Structure"), Stone, Timber, FLinearColor(1.f, 0.35f, 0.05f));
			D.Box(FVector(-55.f, 0.f, 60.f), FVector(30.f, 60.f, 120.f));
			D.Box(FVector(55.f, 0.f, 60.f), FVector(30.f, 60.f, 120.f));
			D.Box(FVector(0.f, 0.f, 135.f), FVector(150.f, 66.f, 30.f));
			D.Box(FVector(0.f, 22.f, 60.f), FVector(80.f, 14.f, 120.f));
			D.Box(FVector(0.f, -4.f, 14.f), FVector(60.f, 30.f, 16.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 12.f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Stairs"), TEXT("Wooden Stairs"), TEXT("Structure"), Oak, Timber, Glass);
			for (int32 I = 0; I < 14; ++I)
			{
				const float Height = (I + 1) * 20.f;
				D.Box(FVector(-195.f + I * 30.f, 0.f, Height * 0.5f), FVector(30.f, 120.f, Height));
			}
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("StoneWall"), TEXT("Castle Wall"), TEXT("Structure"), Stone, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 200.f), FVector(300.f, 60.f, 400.f));
			D.Box(FVector(-112.5f, 18.f, 430.f), FVector(75.f, 24.f, 60.f));
			D.Box(FVector(0.f, 18.f, 430.f), FVector(75.f, 24.f, 60.f));
			D.Box(FVector(112.5f, 18.f, 430.f), FVector(75.f, 24.f, 60.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Pillar"), TEXT("Stone Pillar"), TEXT("Structure"), Stone, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 10.f), FVector(70.f, 70.f, 20.f));
			D.Box(FVector(0.f, 0.f, 200.f), FVector(50.f, 50.f, 360.f));
			D.Box(FVector(0.f, 0.f, 390.f), FVector(70.f, 70.f, 20.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("PortalArch"), TEXT("Portal Arch"), TEXT("Structure"), Stone, Timber, FLinearColor(0.45f, 0.2f, 1.f));
			D.Box(FVector(-90.f, 0.f, 140.f), FVector(40.f, 40.f, 280.f));
			D.Box(FVector(90.f, 0.f, 140.f), FVector(40.f, 40.f, 280.f));
			D.Box(FVector(0.f, 0.f, 300.f), FVector(240.f, 46.f, 40.f));
			D.Box(FVector(0.f, 0.f, 140.f), FVector(140.f, 4.f, 280.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 6.f;
			Out.Add(D);
		}

		// ---------------------------------------------------------------- Furniture
		{
			FWWPieceDef D = Make(TEXT("Table"), TEXT("Oak Table"), TEXT("Furniture"), Oak, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 78.f), FVector(160.f, 90.f, 6.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(72.f * Sx, 37.f * Sy, 37.5f), FVector(8.f, 8.f, 75.f), WWBuildSlot::Secondary);
				}
			}
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Chair"), TEXT("Chair"), TEXT("Furniture"), Oak, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 45.f), FVector(45.f, 45.f, 5.f));
			D.Box(FVector(0.f, -20.f, 78.f), FVector(45.f, 5.f, 60.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(19.f * Sx, 19.f * Sy, 21.f), FVector(5.f, 5.f, 43.f), WWBuildSlot::Secondary);
				}
			}
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Bed"), TEXT("Bed"), TEXT("Furniture"), Linen, Oak, FLinearColor(0.35f, 0.08f, 0.10f));
			D.Box(FVector(0.f, 0.f, 22.f), FVector(200.f, 100.f, 28.f), WWBuildSlot::Secondary);
			D.Box(FVector(-98.f, 0.f, 55.f), FVector(6.f, 100.f, 110.f), WWBuildSlot::Secondary);
			D.Box(FVector(4.f, 0.f, 43.f), FVector(188.f, 92.f, 14.f));
			D.Box(FVector(-70.f, 0.f, 55.f), FVector(34.f, 62.f, 10.f));
			D.Box(FVector(35.f, 0.f, 52.f), FVector(126.f, 96.f, 5.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Bookshelf"), TEXT("Spellbook Shelf"), TEXT("Furniture"), Oak, FLinearColor(0.30f, 0.06f, 0.05f), FLinearColor(0.06f, 0.12f, 0.28f));
			D.Box(FVector(-58.f, 0.f, 100.f), FVector(4.f, 32.f, 200.f));
			D.Box(FVector(58.f, 0.f, 100.f), FVector(4.f, 32.f, 200.f));
			D.Box(FVector(0.f, 14.f, 100.f), FVector(112.f, 4.f, 200.f));
			for (int32 Shelf = 0; Shelf < 5; ++Shelf)
			{
				const float Z = 2.f + Shelf * 49.f;
				D.Box(FVector(0.f, 0.f, Z), FVector(112.f, 32.f, 4.f));
				if (Shelf < 4)
				{
					D.Box(FVector(-28.f, -1.f, Z + 19.f), FVector(48.f, 22.f, 34.f), WWBuildSlot::Secondary);
					D.Box(FVector(26.f, -1.f, Z + 16.f), FVector(52.f, 20.f, 28.f), WWBuildSlot::Accent);
				}
			}
			D.Roughness[WWBuildSlot::Accent] = 0.7f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Cauldron"), TEXT("Cauldron"), TEXT("Furniture"), Iron, Iron, FLinearColor(0.15f, 0.9f, 0.25f));
			const TArray<FVector2D> Octagon = {
				FVector2D(-17.f, -40.f), FVector2D(17.f, -40.f), FVector2D(40.f, -17.f), FVector2D(40.f, 17.f),
				FVector2D(17.f, 40.f), FVector2D(-17.f, 40.f), FVector2D(-40.f, 17.f), FVector2D(-40.f, -17.f) };
			D.Prism(FVector(0.f, 0.f, 52.f), 70.f, Octagon);
			D.Box(FVector(0.f, 0.f, 88.f), FVector(60.f, 60.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 93.f), FVector(48.f, 48.f, 3.f), WWBuildSlot::Accent);
			D.Box(FVector(-24.f, -24.f, 8.f), FVector(8.f, 8.f, 16.f), WWBuildSlot::Secondary);
			D.Box(FVector(24.f, -24.f, 8.f), FVector(8.f, 8.f, 16.f), WWBuildSlot::Secondary);
			D.Box(FVector(-24.f, 24.f, 8.f), FVector(8.f, 8.f, 16.f), WWBuildSlot::Secondary);
			D.Box(FVector(24.f, 24.f, 8.f), FVector(8.f, 8.f, 16.f), WWBuildSlot::Secondary);
			D.Roughness[WWBuildSlot::Primary] = 0.5f;
			D.Emissive[WWBuildSlot::Accent] = 5.f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Workbench"), TEXT("Alchemy Bench"), TEXT("Furniture"), Oak, Timber, FLinearColor(0.2f, 0.6f, 0.9f));
			D.Box(FVector(0.f, 0.f, 88.f), FVector(180.f, 70.f, 8.f));
			D.Box(FVector(-80.f, 0.f, 42.f), FVector(10.f, 60.f, 84.f), WWBuildSlot::Secondary);
			D.Box(FVector(80.f, 0.f, 42.f), FVector(10.f, 60.f, 84.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 25.f), FVector(150.f, 56.f, 4.f), WWBuildSlot::Secondary);
			D.Box(FVector(-50.f, 10.f, 103.f), FVector(10.f, 10.f, 22.f), WWBuildSlot::Accent);
			D.Box(FVector(-30.f, -8.f, 99.f), FVector(8.f, 8.f, 14.f), WWBuildSlot::Accent);
			D.Box(FVector(40.f, 5.f, 106.f), FVector(12.f, 12.f, 28.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 2.f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Crate"), TEXT("Storage Crate"), TEXT("Furniture"), Oak, Timber, Glass);
			D.Box(FVector(0.f, 0.f, 35.f), FVector(70.f, 70.f, 70.f));
			D.Box(FVector(0.f, 0.f, 35.f), FVector(74.f, 74.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 66.f), FVector(74.f, 74.f, 8.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 4.f), FVector(74.f, 74.f, 8.f), WWBuildSlot::Secondary);
			Out.Add(D);
		}

		{
			// Carried to its ring in the "scattered runes" mysteries; also free to build with.
			FWWPieceDef D = Make(TEXT("RuneBlock"), TEXT("Rune Block"), TEXT("Furniture"), Stone, Stone, FLinearColor(0.35f, 0.85f, 1.f));
			D.Box(FVector(0.f, 0.f, 40.f), FVector(80.f, 80.f, 80.f));
			D.Box(FVector(0.f, 0.f, 40.f), FVector(82.f, 82.f, 10.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, 0.f, 81.f), FVector(40.f, 40.f, 3.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 4.f;
			Out.Add(D);
		}

		AddInteriorPieces(Out);

		// ---------------------------------------------------------------- Garden
		{
			FWWPieceDef D = Make(TEXT("Lantern"), TEXT("Lantern Post"), TEXT("Garden"), Iron, Iron, FLinearColor(1.f, 0.62f, 0.22f));
			D.Box(FVector(0.f, 0.f, 6.f), FVector(30.f, 30.f, 12.f));
			D.Box(FVector(0.f, 0.f, 115.f), FVector(8.f, 8.f, 230.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 246.f), FVector(22.f, 22.f, 30.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, 0.f, 264.f), FVector(30.f, 30.f, 6.f));
			D.Emissive[WWBuildSlot::Accent] = 25.f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Fence"), TEXT("Garden Fence"), TEXT("Garden"), Oak, Timber, Glass);
			D.Box(FVector(-140.f, 0.f, 55.f), FVector(12.f, 12.f, 110.f), WWBuildSlot::Secondary);
			D.Box(FVector(140.f, 0.f, 55.f), FVector(12.f, 12.f, 110.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 45.f), FVector(270.f, 5.f, 10.f));
			D.Box(FVector(0.f, 0.f, 85.f), FVector(270.f, 5.f, 10.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Planter"), TEXT("Herb Planter"), TEXT("Garden"), Oak, FLinearColor(0.05f, 0.035f, 0.02f), FLinearColor(0.08f, 0.25f, 0.06f));
			D.Box(FVector(0.f, -56.f, 20.f), FVector(240.f, 8.f, 40.f));
			D.Box(FVector(0.f, 56.f, 20.f), FVector(240.f, 8.f, 40.f));
			D.Box(FVector(-116.f, 0.f, 20.f), FVector(8.f, 104.f, 40.f));
			D.Box(FVector(116.f, 0.f, 20.f), FVector(8.f, 104.f, 40.f));
			D.Box(FVector(0.f, 0.f, 16.f), FVector(224.f, 104.f, 32.f), WWBuildSlot::Secondary);
			for (int32 I = 0; I < 5; ++I)
			{
				D.Box(FVector(-88.f + I * 44.f, (I % 2 == 0) ? -18.f : 20.f, 44.f), FVector(22.f, 22.f, 26.f), WWBuildSlot::Accent);
			}
			D.Roughness[WWBuildSlot::Accent] = 0.8f;
			Out.Add(D);
		}

		// ---------------------------------------------------------------- Textiles
		// Work stations of the clothier's craft. Each one opens its own panel when the wizard presses R at it.
		const FLinearColor Wool(0.80f, 0.76f, 0.66f);
		const FLinearColor Madder(0.55f, 0.08f, 0.06f);
		const FLinearColor Woad(0.07f, 0.13f, 0.38f);
		const FLinearColor Moss(0.12f, 0.24f, 0.10f);
		{
			// Wheel stands upright in the piece's YZ plane (prisms extrude along X).
			FWWPieceDef D = Make(TEXT("SpinningWheel"), TEXT("Spinning Wheel"), TEXT("Textiles"), Oak, Timber, Wool);
			D.Box(FVector(0.f, 0.f, 42.f), FVector(28.f, 110.f, 10.f));
			D.Box(FVector(0.f, -45.f, 20.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 45.f, 20.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 20.f), FVector(8.f, 8.f, 40.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -25.f, 75.f), FVector(6.f, 6.f, 60.f), WWBuildSlot::Secondary);
			TArray<FVector2D> Rim;
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = I * PI / 6.f;
				Rim.Add(FVector2D(38.f * FMath::Cos(A), 38.f * FMath::Sin(A)));
			}
			D.Prism(FVector(0.f, -25.f, 108.f), 6.f, Rim);
			D.Box(FVector(0.f, -25.f, 108.f), FVector(8.f, 12.f, 12.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 32.f, 70.f), FVector(10.f, 10.f, 50.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 32.f, 98.f), FVector(16.f, 16.f, 14.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, 32.f, 120.f), FVector(4.f, 4.f, 30.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("Loom"), TEXT("Floor Loom"), TEXT("Textiles"), Oak, Timber, Woad);
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(70.f * Sx, 55.f * Sy, 80.f), FVector(10.f, 10.f, 160.f), WWBuildSlot::Secondary);
				}
				D.Box(FVector(70.f * Sx, 0.f, 155.f), FVector(10.f, 120.f, 10.f), WWBuildSlot::Secondary);
				D.Box(FVector(70.f * Sx, 0.f, 20.f), FVector(10.f, 120.f, 10.f), WWBuildSlot::Secondary);
			}
			D.Box(FVector(0.f, -55.f, 90.f), FVector(150.f, 14.f, 14.f));
			D.Box(FVector(0.f, 55.f, 120.f), FVector(150.f, 14.f, 14.f));
			D.Box(FVector(0.f, 0.f, 105.f), FVector(128.f, 108.f, 1.5f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, -45.f, 92.f), FVector(128.f, 16.f, 10.f), WWBuildSlot::Accent);
			D.Box(FVector(0.f, 10.f, 140.f), FVector(140.f, 6.f, 40.f));
			D.Box(FVector(0.f, -95.f, 45.f), FVector(110.f, 35.f, 6.f));
			D.Box(FVector(-45.f, -95.f, 21.f), FVector(8.f, 30.f, 42.f), WWBuildSlot::Secondary);
			D.Box(FVector(45.f, -95.f, 21.f), FVector(8.f, 30.f, 42.f), WWBuildSlot::Secondary);
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("DyeVat"), TEXT("Dye Vats"), TEXT("Textiles"), Oak, Iron, Madder);
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const float X = 55.f * Side;
				D.Box(FVector(X, 0.f, 40.f), FVector(90.f, 90.f, 80.f));
				D.Box(FVector(X, 0.f, 22.f), FVector(94.f, 94.f, 6.f), WWBuildSlot::Secondary);
				D.Box(FVector(X, 0.f, 62.f), FVector(94.f, 94.f, 6.f), WWBuildSlot::Secondary);
				D.Box(FVector(X, 0.f, 78.f), FVector(78.f, 78.f, 3.f), WWBuildSlot::Accent);
			}
			// A drying pole with skeins hung over it.
			D.Box(FVector(0.f, 70.f, 90.f), FVector(6.f, 6.f, 180.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 70.f, 176.f), FVector(180.f, 5.f, 5.f), WWBuildSlot::Secondary);
			for (int32 I = 0; I < 5; ++I)
			{
				D.Box(FVector(-70.f + 35.f * I, 70.f, 150.f), FVector(12.f, 8.f, 46.f), WWBuildSlot::Accent);
			}
			D.Roughness[WWBuildSlot::Accent] = 0.35f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("SewingTable"), TEXT("Tailor's Table"), TEXT("Textiles"), Oak, Timber, Moss);
			D.Box(FVector(0.f, 0.f, 84.f), FVector(200.f, 100.f, 8.f));
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					D.Box(FVector(90.f * Sx, 42.f * Sy, 40.f), FVector(10.f, 10.f, 80.f), WWBuildSlot::Secondary);
				}
			}
			D.Box(FVector(-20.f, 0.f, 89.f), FVector(120.f, 70.f, 2.f), WWBuildSlot::Accent);
			D.Box(FVector(70.f, 20.f, 92.f), FVector(30.f, 18.f, 8.f), WWBuildSlot::Accent);
			D.Box(FVector(70.f, -25.f, 90.f), FVector(4.f, 30.f, 2.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 25.f), FVector(180.f, 80.f, 4.f));
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("MerchantCounter"), TEXT("Clothier's Counter"), TEXT("Textiles"), Oak, Timber, Madder);
			D.Box(FVector(0.f, 0.f, 50.f), FVector(240.f, 60.f, 100.f));
			D.Box(FVector(0.f, 0.f, 103.f), FVector(250.f, 70.f, 6.f), WWBuildSlot::Secondary);
			// Bolts of cloth on the counter.
			D.Box(FVector(-80.f, 0.f, 114.f), FVector(70.f, 22.f, 16.f), WWBuildSlot::Accent);
			D.Box(FVector(-75.f, 2.f, 130.f), FVector(70.f, 20.f, 14.f));
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("BoutiqueCounter"), TEXT("Your Boutique Counter"), TEXT("Textiles"), FLinearColor(0.30f, 0.08f, 0.22f), Timber, FLinearColor(0.85f, 0.65f, 0.25f));
			D.Box(FVector(0.f, 0.f, 50.f), FVector(200.f, 60.f, 100.f));
			D.Box(FVector(0.f, 0.f, 103.f), FVector(210.f, 70.f, 6.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, -31.f, 60.f), FVector(150.f, 2.f, 40.f), WWBuildSlot::Accent);
			D.Roughness[WWBuildSlot::Accent] = 0.3f;
			Out.Add(D);
		}
		{
			// The dressed form itself is a figure that stands on this base.
			FWWPieceDef D = Make(TEXT("Mannequin"), TEXT("Mannequin Stand"), TEXT("Textiles"), Oak, Timber, Iron);
			D.Box(FVector(0.f, 0.f, 4.f), FVector(60.f, 60.f, 8.f));
			D.Box(FVector(0.f, 0.f, 10.f), FVector(10.f, 10.f, 12.f), WWBuildSlot::Secondary);
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("ClothesRack"), TEXT("Clothes Rack"), TEXT("Textiles"), Timber, Iron, Woad);
			D.Box(FVector(-90.f, 0.f, 3.f), FVector(10.f, 50.f, 6.f), WWBuildSlot::Secondary);
			D.Box(FVector(90.f, 0.f, 3.f), FVector(10.f, 50.f, 6.f), WWBuildSlot::Secondary);
			D.Box(FVector(0.f, 0.f, 165.f), FVector(190.f, 4.f, 4.f), WWBuildSlot::Secondary);
			for (int32 I = 0; I < 6; ++I)
			{
				const float X = -70.f + 28.f * I;
				D.Box(FVector(X, 0.f, 160.f), FVector(4.f, 40.f, 3.f), WWBuildSlot::Secondary);
				D.Box(FVector(X, 0.f, 118.f - 6.f * (I % 3)), FVector(5.f, 38.f, 80.f + 12.f * (I % 3)), (I % 2) ? WWBuildSlot::Accent : WWBuildSlot::Primary);
			}
			D.Colors[WWBuildSlot::Primary] = FLinearColor(0.32f, 0.06f, 0.07f);
			D.Roughness[WWBuildSlot::Accent] = 0.9f;
			D.Box(FVector(-90.f, 0.f, 85.f), FVector(8.f, 8.f, 170.f), WWBuildSlot::Secondary);
			D.Box(FVector(90.f, 0.f, 85.f), FVector(8.f, 8.f, 170.f), WWBuildSlot::Secondary);
			Out.Add(D);
		}
		{
			FWWPieceDef D = Make(TEXT("BoltShelf"), TEXT("Shelf of Cloth Bolts"), TEXT("Textiles"), Oak, Madder, Woad);
			for (int32 Level = 0; Level < 4; ++Level)
			{
				D.Box(FVector(0.f, 0.f, 10.f + 55.f * Level), FVector(200.f, 45.f, 5.f));
			}
			D.Box(FVector(-98.f, 0.f, 95.f), FVector(5.f, 45.f, 190.f));
			D.Box(FVector(98.f, 0.f, 95.f), FVector(5.f, 45.f, 190.f));
			D.Box(FVector(0.f, 21.f, 95.f), FVector(200.f, 3.f, 190.f));
			for (int32 Level = 0; Level < 3; ++Level)
			{
				for (int32 I = 0; I < 6; ++I)
				{
					D.Box(FVector(-80.f + 32.f * I, -4.f, 26.f + 55.f * Level), FVector(26.f, 36.f, 26.f), ((I + Level) % 2) ? WWBuildSlot::Accent : WWBuildSlot::Secondary);
				}
			}
			D.Roughness[WWBuildSlot::Secondary] = 0.95f;
			D.Roughness[WWBuildSlot::Accent] = 0.95f;
			Out.Add(D);
		}
		{
			// A hanging sign on a bracket: a needle and thread in gold on a plum board.
			FWWPieceDef D = Make(TEXT("ShopSign"), TEXT("Hanging Shop Sign"), TEXT("Textiles"), Iron, FLinearColor(0.22f, 0.05f, 0.16f), FLinearColor(0.95f, 0.72f, 0.28f));
			D.Box(FVector(0.f, -60.f, 10.f), FVector(8.f, 120.f, 8.f));
			D.Box(FVector(0.f, -110.f, -2.f), FVector(4.f, 4.f, 24.f));
			D.Box(FVector(0.f, -110.f, -45.f), FVector(6.f, 80.f, 60.f), WWBuildSlot::Secondary);
			D.Box(FVector(-3.5f, -110.f, -45.f), FVector(1.f, 6.f, 44.f), WWBuildSlot::Accent);
			D.Box(FVector(-3.5f, -110.f, -24.f), FVector(1.f, 14.f, 4.f), WWBuildSlot::Accent);
			D.Box(FVector(3.5f, -110.f, -45.f), FVector(1.f, 6.f, 44.f), WWBuildSlot::Accent);
			D.Emissive[WWBuildSlot::Accent] = 0.4f;
			D.Roughness[WWBuildSlot::Accent] = 0.3f;
			Out.Add(D);
		}

		AddMechanismPieces(Out);
		AddDecorPieces(Out);
		WWTown::AddPieces(Out);
		return Out;
	}

	TArray<FWWStructureDef> BuildStructures()
	{
		TArray<FWWStructureDef> Out;

		// A 6 m x 6 m half-timbered cottage. The door faces -Y. Ground level is z = 0;
		// the stone floor rises 20 cm above it and sinks 40 cm below to hide uneven ground.
		FWWStructureDef C;
		C.Id = TEXT("Cottage");
		C.DisplayName = TEXT("Wizard's Cottage");
		C.FootprintRadius = 560.f;

		const float FloorTop = 20.f;
		const float WallTop = FloorTop + WallHeight;
		const float Edge = 290.f;

		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		{
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				C.Add(TEXT("Foundation"), FVector(150.f * Sx, 150.f * Sy, 0.f));
			}
		}

		// Front (-Y) and back (+Y) walls run along X.
		C.Add(TEXT("WallDoor"), FVector(-150.f, -Edge, FloorTop));
		C.Add(TEXT("WallWindow"), FVector(150.f, -Edge, FloorTop));
		C.Add(TEXT("Wall"), FVector(-150.f, Edge, FloorTop));
		C.Add(TEXT("WallWindow"), FVector(150.f, Edge, FloorTop));
		// Side walls run along Y.
		C.Add(TEXT("Wall"), FVector(Edge, -150.f, FloorTop), 90.f);
		C.Add(TEXT("WallWindow"), FVector(Edge, 150.f, FloorTop), 90.f);
		C.Add(TEXT("Wall"), FVector(-Edge, -150.f, FloorTop), 90.f);
		C.Add(TEXT("Wall"), FVector(-Edge, 150.f, FloorTop), 90.f);

		// Roof: ridge along X.
		C.Add(TEXT("Gable"), FVector(Edge, 0.f, WallTop));
		C.Add(TEXT("Gable"), FVector(-Edge, 0.f, WallTop));
		C.Add(TEXT("Roof"), FVector(-160.f, 0.f, WallTop), 0.f);
		C.Add(TEXT("Roof"), FVector(160.f, 0.f, WallTop), 0.f);
		C.Add(TEXT("Roof"), FVector(-160.f, 0.f, WallTop), 180.f);
		C.Add(TEXT("Roof"), FVector(160.f, 0.f, WallTop), 180.f);

		// Hearth on the west wall with its chimney outside.
		C.Add(TEXT("Chimney"), FVector(-340.f, -150.f, 0.f));
		C.Add(TEXT("Fireplace"), FVector(-248.f, -150.f, FloorTop), 90.f);

		// A furnished single room.
		C.Add(TEXT("Bed"), FVector(170.f, 215.f, FloorTop));
		C.Add(TEXT("Bookshelf"), FVector(-120.f, 262.f, FloorTop));
		C.Add(TEXT("Table"), FVector(150.f, -120.f, FloorTop), 90.f);
		C.Add(TEXT("Chair"), FVector(70.f, -120.f, FloorTop), -90.f);
		C.Add(TEXT("Cauldron"), FVector(-150.f, 60.f, FloorTop));
		C.Add(TEXT("Workbench"), FVector(-235.f, 170.f, FloorTop), 90.f);
		C.Add(TEXT("Crate"), FVector(225.f, 30.f, FloorTop), 12.f);

		// Outside.
		C.Add(TEXT("Lantern"), FVector(-290.f, -390.f, 0.f));
		C.Add(TEXT("Planter"), FVector(180.f, -420.f, 0.f));
		Out.Add(C);

		// A small walled herb garden.
		FWWStructureDef G;
		G.Id = TEXT("Garden");
		G.DisplayName = TEXT("Herb Garden");
		G.FootprintRadius = 520.f;
		for (int32 I = -1; I <= 1; ++I)
		{
			G.Add(TEXT("Fence"), FVector(300.f * I, 450.f, 0.f));
			G.Add(TEXT("Fence"), FVector(450.f, 300.f * I, 0.f), 90.f);
			G.Add(TEXT("Fence"), FVector(-450.f, 300.f * I, 0.f), 90.f);
			if (I != 0)
			{
				G.Add(TEXT("Fence"), FVector(300.f * I, -450.f, 0.f));
			}
		}
		for (int32 Row = -1; Row <= 1; ++Row)
		{
			G.Add(TEXT("Planter"), FVector(-150.f, 250.f * Row, 0.f));
			G.Add(TEXT("Planter"), FVector(150.f, 250.f * Row, 0.f));
		}
		G.Add(TEXT("Lantern"), FVector(-190.f, -450.f, 0.f));
		G.Add(TEXT("Lantern"), FVector(190.f, -450.f, 0.f));
		Out.Add(G);

		// The clothier's shop: a long half-timbered house (9 m x 6 m), its door on the -Y side under a hanging sign.
		// Inside: the counter with the clothier behind it, shelves of cloth, racks, mannequins and the four work stations.
		FWWStructureDef S;
		S.Id = TEXT("Clothier");
		S.DisplayName = TEXT("Clothier's Shop");
		S.FootprintRadius = 720.f;
		{
			const float ShopFloor = 20.f;
			const float ShopTop = ShopFloor + WallHeight;
			const float EdgeY = 290.f, EdgeX = 440.f;
			for (int32 Ix = -1; Ix <= 1; ++Ix)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					S.Add(TEXT("Foundation"), FVector(300.f * Ix, 150.f * Sy, 0.f));
				}
			}
			S.Add(TEXT("WallWindow"), FVector(-300.f, -EdgeY, ShopFloor));
			S.Add(TEXT("WallDoor"), FVector(0.f, -EdgeY, ShopFloor));
			S.Add(TEXT("WallWindow"), FVector(300.f, -EdgeY, ShopFloor));
			S.Add(TEXT("Wall"), FVector(-300.f, EdgeY, ShopFloor));
			S.Add(TEXT("WallWindow"), FVector(0.f, EdgeY, ShopFloor));
			S.Add(TEXT("Wall"), FVector(300.f, EdgeY, ShopFloor));
			S.Add(TEXT("WallWindow"), FVector(EdgeX, -150.f, ShopFloor), 90.f);
			S.Add(TEXT("Wall"), FVector(EdgeX, 150.f, ShopFloor), 90.f);
			S.Add(TEXT("Wall"), FVector(-EdgeX, -150.f, ShopFloor), 90.f);
			S.Add(TEXT("WallWindow"), FVector(-EdgeX, 150.f, ShopFloor), 90.f);
			S.Add(TEXT("Gable"), FVector(EdgeX, 0.f, ShopTop));
			S.Add(TEXT("Gable"), FVector(-EdgeX, 0.f, ShopTop));
			for (int32 Ix = -1; Ix <= 1; ++Ix)
			{
				S.Add(TEXT("Roof"), FVector(305.f * Ix, 0.f, ShopTop), 0.f);
				S.Add(TEXT("Roof"), FVector(305.f * Ix, 0.f, ShopTop), 180.f);
			}
			S.Add(TEXT("Chimney"), FVector(-490.f, 150.f, 0.f));

			// Shop floor: counter across the back, the clothier behind it.
			S.Add(TEXT("MerchantCounter"), FVector(0.f, 150.f, ShopFloor), 180.f);
			S.Add(TEXT("BoltShelf"), FVector(0.f, 255.f, ShopFloor), 180.f);
			S.Add(TEXT("ClothesRack"), FVector(-300.f, 200.f, ShopFloor), 0.f);
			S.Add(TEXT("Mannequin"), FVector(-150.f, -150.f, ShopFloor), 200.f);
			S.Add(TEXT("Mannequin"), FVector(150.f, -150.f, ShopFloor), 160.f);
			S.Add(TEXT("Mannequin"), FVector(-360.f, -40.f, ShopFloor), 120.f);
			// Workroom end: the four stations.
			S.Add(TEXT("Loom"), FVector(300.f, 160.f, ShopFloor), 0.f);
			S.Add(TEXT("SpinningWheel"), FVector(360.f, -40.f, ShopFloor), 90.f);
			S.Add(TEXT("SewingTable"), FVector(220.f, -30.f, ShopFloor), 90.f);
			S.Add(TEXT("DyeVat"), FVector(330.f, -430.f, 0.f), 0.f);

			// Street front: sign over the door, lanterns, a rack outside.
			S.Add(TEXT("ShopSign"), FVector(150.f, -EdgeY - 12.f, ShopFloor + 260.f), 0.f);
			S.Add(TEXT("Lantern"), FVector(-160.f, -400.f, 0.f));
			S.Add(TEXT("Lantern"), FVector(160.f, -400.f, 0.f));
			S.Add(TEXT("ClothesRack"), FVector(-330.f, -420.f, 0.f), 0.f);
		}
		Out.Add(S);

		WWTown::AddStructures(Out);
		WWPuzzleStructures::AddStructures(Out);

		// A furnished study (phase 4 interiors): the cottage's 6 m shell, door facing -Y, curtained windows, a writing
		// desk under two sconces, a hearth with a rug and settle, a reading chair, a wardrobe, a washstand, and a
		// chandelier and a lantern hung from the ceiling.
		{
			FWWStructureDef Y;
			Y.Id = TEXT("Study");
			Y.DisplayName = TEXT("Wizard's Study");
			Y.FootprintRadius = 560.f;
			Y.Note = TEXT("The Wizard's Study: a furnished room lit by its sconces, chandelier and hearth.");
			for (int32 Sx = -1; Sx <= 1; Sx += 2)
			{
				for (int32 Sy = -1; Sy <= 1; Sy += 2)
				{
					Y.Add(TEXT("Foundation"), FVector(150.f * Sx, 150.f * Sy, 0.f));
					Y.Add(TEXT("WoodFloor"), FVector(140.f * Sx, 140.f * Sy, FloorTop - 9.f));
				}
			}
			Y.Add(TEXT("WallDoor"), FVector(-150.f, -Edge, FloorTop));
			Y.Add(TEXT("WallWindow"), FVector(150.f, -Edge, FloorTop));
			Y.Add(TEXT("Wall"), FVector(-150.f, Edge, FloorTop));
			Y.Add(TEXT("WallWindow"), FVector(150.f, Edge, FloorTop));
			Y.Add(TEXT("WallWindow"), FVector(Edge, -150.f, FloorTop), 90.f);
			Y.Add(TEXT("Wall"), FVector(Edge, 150.f, FloorTop), 90.f);
			Y.Add(TEXT("Wall"), FVector(-Edge, -150.f, FloorTop), 90.f);
			Y.Add(TEXT("Wall"), FVector(-Edge, 150.f, FloorTop), 90.f);
			Y.Add(TEXT("Gable"), FVector(Edge, 0.f, WallTop));
			Y.Add(TEXT("Gable"), FVector(-Edge, 0.f, WallTop));
			Y.Add(TEXT("Roof"), FVector(-160.f, 0.f, WallTop), 0.f);
			Y.Add(TEXT("Roof"), FVector(160.f, 0.f, WallTop), 0.f);
			Y.Add(TEXT("Roof"), FVector(-160.f, 0.f, WallTop), 180.f);
			Y.Add(TEXT("Roof"), FVector(160.f, 0.f, WallTop), 180.f);
			Y.Add(TEXT("Chimney"), FVector(-340.f, -150.f, 0.f));
			Y.Add(TEXT("Fireplace"), FVector(-248.f, -150.f, FloorTop), 90.f);

			// Curtains hang inside each window.
			Y.Add(TEXT("Curtains"), FVector(150.f, -Edge, FloorTop), 180.f);
			Y.Add(TEXT("Curtains"), FVector(150.f, Edge, FloorTop), 0.f);
			Y.Add(TEXT("Curtains"), FVector(Edge, -150.f, FloorTop), -90.f);
			// The writing corner on the north wall, lit by two sconces.
			Y.Add(TEXT("WritingDesk"), FVector(-120.f, 246.f, FloorTop));
			Y.Add(TEXT("Chair"), FVector(-120.f, 178.f, FloorTop));
			Y.Add(TEXT("WallSconce"), FVector(-215.f, 276.f, FloorTop));
			Y.Add(TEXT("WallSconce"), FVector(-25.f, 276.f, FloorTop));
			Y.Add(TEXT("Bookshelf"), FVector(-262.f, 150.f, FloorTop), 90.f);
			// The hearth: a rug, the settle facing the fire, a reading chair turned toward it.
			Y.Add(TEXT("Rug"), FVector(-140.f, -150.f, FloorTop), 90.f);
			Y.Add(TEXT("Settle"), FVector(-30.f, -150.f, FloorTop), 90.f);
			Y.Add(TEXT("Armchair"), FVector(-150.f, 40.f, FloorTop), 155.f);
			// The east side: wardrobe and washstand, a sconce by the door.
			Y.Add(TEXT("Wardrobe"), FVector(236.f, 150.f, FloorTop), -90.f);
			Y.Add(TEXT("Washstand"), FVector(240.f, -40.f, FloorTop), -90.f);
			Y.Add(TEXT("WallSconce"), FVector(20.f, -276.f, FloorTop), 180.f);
			// Hung from the ceiling.
			Y.Add(TEXT("Chandelier"), FVector(60.f, 20.f, FloorTop));
			Y.Add(TEXT("HangingLantern"), FVector(180.f, -200.f, FloorTop));
			Y.Add(TEXT("PottedFern"), FVector(240.f, -245.f, FloorTop));
			Out.Add(Y);
		}
		return Out;
	}
}

const TArray<FWWPieceDef>& FWWBuildCatalog::Pieces()
{
	static const TArray<FWWPieceDef> Catalog = BuildPieces();
	return Catalog;
}

const FWWPieceDef* FWWBuildCatalog::Find(FName Id)
{
	for (const FWWPieceDef& Def : Pieces())
	{
		if (Def.Id == Id)
		{
			return &Def;
		}
	}
	return nullptr;
}

EWWSurface FWWBuildCatalog::SurfaceOf(FName Id)
{
	static const FName StoneIds[] = { TEXT("Foundation"), TEXT("Chimney"), TEXT("Fireplace"), TEXT("StoneWall"), TEXT("Pillar"), TEXT("PortalArch"),
		TEXT("CobbleLane"), TEXT("TowerBase"), TEXT("TowerStorey"), TEXT("TowerStoreyLit") };
	for (const FName& StoneId : StoneIds)
	{
		if (Id == StoneId)
		{
			return EWWSurface::Stone;
		}
	}
	return EWWSurface::Wood;
}

const TArray<FWWStructureDef>& FWWBuildCatalog::Structures()
{
	static const TArray<FWWStructureDef> Catalog = BuildStructures();
	return Catalog;
}

const TCHAR* FWWBuildCatalog::SurfaceNameOf(const FLinearColor& Color)
{
	if (Color.Equals(Plaster)) { return TEXT("Plaster"); }
	if (Color.Equals(Timber))  { return TEXT("Timber"); }
	if (Color.Equals(Oak))     { return TEXT("Oak"); }
	if (Color.Equals(Stone))   { return TEXT("Stone"); }
	if (Color.Equals(Slate))   { return TEXT("Slate"); }
	if (Color.Equals(Iron))    { return TEXT("Iron"); }
	if (Color.Equals(Thatch))  { return TEXT("Thatch"); }
	if (Color.Equals(Cobble))  { return TEXT("Cobble"); }
	if (Color.Equals(Bark))    { return TEXT("Bark"); }
	if (Color.Equals(MossyStone)) { return TEXT("MossyStone"); }
	return nullptr;
}

const TArray<FLinearColor>& FWWBuildCatalog::Palette()
{
	static const TArray<FLinearColor> Colors = {
		Plaster, FLinearColor(0.78f, 0.76f, 0.70f), Stone, FLinearColor(0.33f, 0.10f, 0.07f),
		FLinearColor(0.16f, 0.24f, 0.12f), FLinearColor(0.07f, 0.11f, 0.25f), FLinearColor(0.20f, 0.08f, 0.26f),
		Oak, Timber, Slate };
	return Colors;
}

AWWBuildPiece* FWWBuildCatalog::SpawnPiece(UWorld* World, FName Id, const FTransform& Transform, bool bGhost)
{
	if (!World || !Find(Id))
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AWWBuildPiece* Piece = World->SpawnActor<AWWBuildPiece>(AWWBuildPiece::StaticClass(), Transform, Params);
	if (Piece)
	{
		Piece->InitPiece(Id, bGhost);
	}
	return Piece;
}

TArray<AWWBuildPiece*> FWWBuildCatalog::SpawnStructure(UWorld* World, const FWWStructureDef& Structure, const FTransform& Origin)
{
	TArray<AWWBuildPiece*> Spawned;
	Spawned.Reserve(Structure.Entries.Num());
	for (const FWWStructureEntry& Entry : Structure.Entries)
	{
		const FTransform Local(FRotator(0.f, Entry.Yaw, 0.f), Entry.Location);
		AWWBuildPiece* Piece = SpawnPiece(World, Entry.PieceId, Local * Origin);
		Spawned.Add(Piece);
		if (Piece && Entry.Paint.A > 0.f)
		{
			TArray<FLinearColor> Colors = Piece->GetColors();
			if (Colors.Num() > 0)
			{
				Colors[0] = FLinearColor(Entry.Paint.R, Entry.Paint.G, Entry.Paint.B, 1.f);
				Piece->SetColors(Colors);
			}
		}
	}

	// Ready-made puzzles: threads and settings, as if the Enchant spell had set them (each piece got its id when spawned).
	auto Uid = [&Spawned](int32 Index) { return Spawned.IsValidIndex(Index) && Spawned[Index] ? Spawned[Index]->Mechanism().Uid : 0; };
	for (const FWWStructurePuzzle& P : Structure.Puzzles)
	{
		AWWBuildPiece* Piece = Spawned.IsValidIndex(P.Entry) ? Spawned[P.Entry] : nullptr;
		if (!Piece || !Piece->HasMechanism())
		{
			continue;
		}
		FWWMechanismData& M = Piece->Mechanism();
		for (const int32 Index : P.TiedTo)
		{
			if (Uid(Index) > 0 && Spawned[Index]->GetTrigger() >= 0 && M.Ties.Num() < WWMechanisms::MaxThreads)
			{
				M.Ties.AddUnique(Uid(Index));
			}
		}
		if (P.PairedWith >= 0 && Uid(P.PairedWith) > 0)
		{
			M.Partner = Uid(P.PairedWith);
			Spawned[P.PairedWith]->Mechanism().Partner = M.Uid;
		}
		M.Word = P.Word;
		M.Number = P.Number;
		M.Rule.When = static_cast<WWMechanisms::EWhen>(FMath::Clamp(P.When, 0, static_cast<int32>(WWMechanisms::WhenCount) - 1));
		M.Rule.bStays = P.bStays;
		M.Rule.Seconds = WWMechanisms::ClampSeconds(P.Seconds);
		M.Rule.bReversed = P.bReversed;
		M.Items = P.Items;
		// Something that stands open until its rule is met starts open, not swinging open as it arrives.
		if (P.bReversed && M.Ties.Num() > 0 && Piece->GetOpens() >= 0 && !WWMechanisms::Wakes(Piece->GetOpens()))
		{
			Piece->SetOpen(true, true);
		}
	}
	return Spawned;
}

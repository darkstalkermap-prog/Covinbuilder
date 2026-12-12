// Arcane Realms: The Worldweaver
#include "Building/WWPuzzleStructures.h"

namespace
{
	// Module sizes shared with the catalogue (cm).
	const float PuzzleWallHeight = 280.f;

	/** Adds a piece and returns its entry index (for threads and settings). */
	int32 Put(FWWStructureDef& S, const TCHAR* PieceId, const FVector& Location, float Yaw = 0.f)
	{
		S.Add(PieceId, Location, Yaw);
		return S.LastEntry();
	}

	/** A walled stone vault: its door is a sinking wall that goes down when three rune dials show 3, 1 and 4. */
	FWWStructureDef RuneVault()
	{
		FWWStructureDef V;
		V.Id = TEXT("RuneVault");
		V.DisplayName = TEXT("Rune Vault");
		V.FootprintRadius = 620.f;
		V.Note = TEXT("Rune Vault: set the three dials to 3, 1 and 4 and its stone door sinks. (R turns a dial; the Enchant spell shows and changes the numbers.)");

		for (int32 Ix = -1; Ix <= 1; ++Ix)
		{
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				V.Add(TEXT("Foundation"), FVector(300.f * Ix, 150.f * Sy, 0.f));
			}
		}
		// Front (-Y): castle walls either side of the door, stone pillars framing it.
		V.Add(TEXT("StoneWall"), FVector(-300.f, -300.f, 0.f));
		V.Add(TEXT("StoneWall"), FVector(300.f, -300.f, 0.f));
		const int32 Door = Put(V, TEXT("SinkingWall"), FVector(0.f, -300.f, 0.f));
		V.Add(TEXT("Pillar"), FVector(-150.f, -300.f, 0.f));
		V.Add(TEXT("Pillar"), FVector(150.f, -300.f, 0.f));
		// Back and sides.
		for (int32 Ix = -1; Ix <= 1; ++Ix)
		{
			V.Add(TEXT("StoneWall"), FVector(300.f * Ix, 300.f, 0.f), 180.f);
		}
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		{
			V.Add(TEXT("StoneWall"), FVector(480.f * Sx, -150.f, 0.f), Sx < 0 ? 90.f : -90.f);
			V.Add(TEXT("StoneWall"), FVector(480.f * Sx, 150.f, 0.f), Sx < 0 ? 90.f : -90.f);
			V.Add(TEXT("Pillar"), FVector(480.f * Sx, -300.f, 0.f));
			V.Add(TEXT("Pillar"), FVector(480.f * Sx, 300.f, 0.f));
		}
		// A stone roof laid across the wall tops; light comes in over the door.
		for (int32 Ix = -1; Ix <= 1; ++Ix)
		{
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				V.Add(TEXT("Foundation"), FVector(300.f * Ix, 150.f * Sy, 420.f));
			}
		}
		// Inside: the reward chest under a tapestry, candles either side.
		const int32 Chest = Put(V, TEXT("Chest"), FVector(0.f, 190.f, 20.f));
		V.Add(TEXT("Tapestry"), FVector(0.f, 266.f, 20.f));
		V.Add(TEXT("CandleStand"), FVector(-330.f, 170.f, 20.f));
		V.Add(TEXT("CandleStand"), FVector(330.f, 170.f, 20.f));
		// Outside, in front of the left-hand wall (clear of the way in): the three dials, and lanterns to read them by.
		const int32 DialA = Put(V, TEXT("RuneDial"), FVector(-410.f, -440.f, 0.f));
		const int32 DialB = Put(V, TEXT("RuneDial"), FVector(-295.f, -440.f, 0.f));
		const int32 DialC = Put(V, TEXT("RuneDial"), FVector(-180.f, -440.f, 0.f));
		V.Add(TEXT("Lantern"), FVector(-560.f, -450.f, 0.f));
		V.Add(TEXT("Lantern"), FVector(250.f, -450.f, 0.f));

		V.Puzzle(DialA).Number = 3;
		V.Puzzle(DialB).Number = 1;
		V.Puzzle(DialC).Number = 4;
		FWWStructurePuzzle& Sink = V.Puzzle(Door);
		Sink.TiedTo = { DialA, DialB, DialC };
		Sink.When = 1;   // all
		Sink.bStays = true;
		V.Puzzle(Chest).Items = { TPair<FString, int32>(TEXT("Flint"), 3), TPair<FString, int32>(TEXT("Ochre"), 2) };
		return V;
	}

	/** A long timber house: a reading room, and behind a bookshelf that swings aside when the lectern hears its word, a hidden room. */
	FWWStructureDef SecretLibrary()
	{
		FWWStructureDef L;
		L.Id = TEXT("SecretLibrary");
		L.DisplayName = TEXT("Secret Library");
		L.FootprintRadius = 720.f;
		L.Note = TEXT("Secret Library: speak \"lumen\" at the lectern and one of the bookshelves swings aside.");

		const float Floor = 20.f;
		const float Top = Floor + PuzzleWallHeight;
		const float EdgeY = 290.f, EdgeX = 440.f;
		for (int32 Ix = -1; Ix <= 1; ++Ix)
		{
			for (int32 Sy = -1; Sy <= 1; Sy += 2)
			{
				L.Add(TEXT("Foundation"), FVector(300.f * Ix, 150.f * Sy, 0.f));
			}
		}
		// Front: a window, the door, and a blank wall (nothing shows of the hidden room).
		L.Add(TEXT("WallWindow"), FVector(-300.f, -EdgeY, Floor));
		L.Add(TEXT("WallDoor"), FVector(0.f, -EdgeY, Floor));
		L.Add(TEXT("PlankDoor"), FVector(0.f, -EdgeY, Floor));
		L.Add(TEXT("Wall"), FVector(300.f, -EdgeY, Floor));
		L.Add(TEXT("Wall"), FVector(-300.f, EdgeY, Floor));
		L.Add(TEXT("WallWindow"), FVector(0.f, EdgeY, Floor));
		L.Add(TEXT("Wall"), FVector(300.f, EdgeY, Floor));
		L.Add(TEXT("WallWindow"), FVector(-EdgeX, -150.f, Floor), 90.f);
		L.Add(TEXT("Wall"), FVector(-EdgeX, 150.f, Floor), 90.f);
		L.Add(TEXT("Wall"), FVector(EdgeX, -150.f, Floor), 90.f);
		L.Add(TEXT("Wall"), FVector(EdgeX, 150.f, Floor), 90.f);
		// The partition: a doorway filled by the bookshelf door, a plain wall, and a gable up to the roof.
		L.Add(TEXT("WallDoor"), FVector(150.f, -150.f, Floor), 90.f);
		const int32 Shelf = Put(L, TEXT("ShelfDoor"), FVector(150.f, -150.f, Floor), 90.f);
		L.Add(TEXT("Wall"), FVector(150.f, 150.f, Floor), 90.f);
		L.Add(TEXT("Gable"), FVector(150.f, 0.f, Top));
		L.Add(TEXT("Gable"), FVector(EdgeX, 0.f, Top));
		L.Add(TEXT("Gable"), FVector(-EdgeX, 0.f, Top));
		for (int32 Ix = -1; Ix <= 1; ++Ix)
		{
			L.Add(TEXT("Roof"), FVector(305.f * Ix, 0.f, Top), 0.f);
			L.Add(TEXT("Roof"), FVector(305.f * Ix, 0.f, Top), 180.f);
		}
		// The reading room: shelves of spellbooks, the lectern on a rug, a writing table.
		L.Add(TEXT("Bookshelf"), FVector(-360.f, 264.f, Floor));
		L.Add(TEXT("Bookshelf"), FVector(-230.f, 264.f, Floor));
		L.Add(TEXT("Bookshelf"), FVector(-414.f, 100.f, Floor), 90.f);
		L.Add(TEXT("Bookshelf"), FVector(-414.f, 225.f, Floor), 90.f);
		L.Add(TEXT("Rug"), FVector(-150.f, -40.f, Floor));
		const int32 Lectern = Put(L, TEXT("Lectern"), FVector(-150.f, 10.f, Floor));
		L.Add(TEXT("Table"), FVector(-340.f, -150.f, Floor), 90.f);
		L.Add(TEXT("Chair"), FVector(-262.f, -150.f, Floor), 90.f);
		L.Add(TEXT("CandleStand"), FVector(-40.f, 160.f, Floor));
		L.Add(TEXT("CandleStand"), FVector(90.f, 230.f, Floor));
		// The hidden room.
		const int32 Chest = Put(L, TEXT("Chest"), FVector(380.f, 120.f, Floor), -90.f);
		L.Add(TEXT("Rug"), FVector(300.f, -20.f, Floor), 90.f);
		L.Add(TEXT("CandleStand"), FVector(300.f, 235.f, Floor));
		L.Add(TEXT("Tapestry"), FVector(427.f, -120.f, Floor), -90.f);

		L.Puzzle(Lectern).Word = TEXT("lumen");
		L.Puzzle(Shelf).TiedTo = { Lectern };
		L.Puzzle(Chest).Items = { TPair<FString, int32>(TEXT("Herbs"), 3), TPair<FString, int32>(TEXT("Resin"), 2) };
		return L;
	}

	/** A pair of teleport circles: one on the ground, woken by a lever, one on a stone platform four metres up. */
	FWWStructureDef TeleportShrine()
	{
		FWWStructureDef T;
		T.Id = TEXT("TeleportShrine");
		T.DisplayName = TEXT("Teleport Shrine");
		T.FootprintRadius = 560.f;
		T.Note = TEXT("Teleport Shrine: pull the lever to wake the lower circle, then step into it. The upper circle brings you back.");

		const int32 Low = Put(T, TEXT("TeleportCircle"), FVector(0.f, -270.f, 0.f));
		const int32 Lever = Put(T, TEXT("Lever"), FVector(170.f, -400.f, 0.f));
		T.Add(TEXT("Lantern"), FVector(-190.f, -410.f, 0.f));
		// The platform: two stone slabs on four pillars, a fence round it.
		const float Deck = 440.f;
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		{
			T.Add(TEXT("Pillar"), FVector(260.f * Sx, 40.f, 0.f));
			T.Add(TEXT("Pillar"), FVector(260.f * Sx, 260.f, 0.f));
			T.Add(TEXT("Foundation"), FVector(150.f * Sx, 150.f, Deck - 20.f));
			T.Add(TEXT("Fence"), FVector(150.f * Sx, 292.f, Deck));
			T.Add(TEXT("Fence"), FVector(150.f * Sx, 8.f, Deck));
			T.Add(TEXT("Fence"), FVector(292.f * Sx, 150.f, Deck), 90.f);
		}
		const int32 High = Put(T, TEXT("TeleportCircle"), FVector(-140.f, 150.f, Deck));
		const int32 Chest = Put(T, TEXT("Chest"), FVector(170.f, 150.f, Deck), -90.f);
		T.Add(TEXT("Lantern"), FVector(250.f, 255.f, Deck));

		FWWStructurePuzzle& Down = T.Puzzle(Low);
		Down.TiedTo = { Lever };
		Down.PairedWith = High;
		T.Puzzle(Chest).Items = { TPair<FString, int32>(TEXT("Clay"), 3), TPair<FString, int32>(TEXT("Kindling"), 2) };
		return T;
	}

	/** A walled corridor of harmless traps, a chest at its end. */
	FWWStructureDef TrapCorridor()
	{
		FWWStructureDef C;
		C.Id = TEXT("TrapCorridor");
		C.DisplayName = TEXT("Trap Corridor");
		C.FootprintRadius = 700.f;
		C.Note = TEXT("Trap Corridor: a plate drops the gate behind you, the vents throw you back (the lever on the right puts them to sleep), "
			"the runes hold you, and the last gate rises when the dial shows 5.");

		for (int32 I = 0; I < 4; ++I)
		{
			const float Y = -450.f + 300.f * I;
			C.Add(TEXT("StoneWall"), FVector(-190.f, Y, 0.f), 90.f);
			C.Add(TEXT("StoneWall"), FVector(190.f, Y, 0.f), -90.f);
		}
		C.Add(TEXT("StoneWall"), FVector(0.f, 630.f, 0.f), 180.f);
		for (int32 Sx = -1; Sx <= 1; Sx += 2)
		{
			C.Add(TEXT("Pillar"), FVector(190.f * Sx, 630.f, 0.f));
			C.Add(TEXT("Pillar"), FVector(190.f * Sx, -600.f, 0.f));
			C.Add(TEXT("Lantern"), FVector(260.f * Sx, -660.f, 0.f));
		}
		// The way in: a gate that stands open until the plate past it is stepped on.
		const int32 GateIn = Put(C, TEXT("Portcullis"), FVector(0.f, -540.f, 0.f));
		const int32 Plate = Put(C, TEXT("PressurePlate"), FVector(0.f, -380.f, 0.f));
		// The vents, and the lever that puts them to sleep.
		const int32 Lever = Put(C, TEXT("Lever"), FVector(118.f, -250.f, 0.f), 90.f);
		const int32 VentL = Put(C, TEXT("GustVent"), FVector(-70.f, -80.f, 0.f));
		const int32 VentR = Put(C, TEXT("GustVent"), FVector(70.f, -80.f, 0.f));
		// The snares.
		const int32 SnareL = Put(C, TEXT("SnareRune"), FVector(-70.f, 150.f, 0.f));
		const int32 SnareR = Put(C, TEXT("SnareRune"), FVector(70.f, 150.f, 0.f));
		// The last gate, its dial, and the chest behind.
		const int32 Dial = Put(C, TEXT("RuneDial"), FVector(122.f, 310.f, 0.f), -90.f);
		const int32 GateOut = Put(C, TEXT("Portcullis"), FVector(0.f, 420.f, 0.f));
		const int32 Chest = Put(C, TEXT("Chest"), FVector(0.f, 545.f, 0.f));
		C.Add(TEXT("CandleStand"), FVector(-128.f, -250.f, 0.f));
		C.Add(TEXT("CandleStand"), FVector(-128.f, 310.f, 0.f));
		C.Add(TEXT("CandleStand"), FVector(118.f, 560.f, 0.f));

		FWWStructurePuzzle& In = C.Puzzle(GateIn);
		In.TiedTo = { Plate };
		In.bReversed = true;
		In.Seconds = 6.f;
		for (const int32 Vent : { VentL, VentR })
		{
			FWWStructurePuzzle& V = C.Puzzle(Vent);
			V.TiedTo = { Lever };
			V.bReversed = true;
			V.Number = 1;   // soft: 3 m, back to the plate in front of the shut gate
		}
		C.Puzzle(SnareL).Number = 3;
		C.Puzzle(SnareR).Number = 3;
		C.Puzzle(Dial).Number = 5;
		FWWStructurePuzzle& Out = C.Puzzle(GateOut);
		Out.TiedTo = { Dial };
		Out.bStays = true;
		C.Puzzle(Chest).Items = { TPair<FString, int32>(TEXT("Fieldstone"), 3), TPair<FString, int32>(TEXT("Kindling"), 2) };
		return C;
	}
}

void WWPuzzleStructures::AddStructures(TArray<FWWStructureDef>& Out)
{
	Out.Add(RuneVault());
	Out.Add(SecretLibrary());
	Out.Add(TeleportShrine());
	Out.Add(TrapCorridor());
}

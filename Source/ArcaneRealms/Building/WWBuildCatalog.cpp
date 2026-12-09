// Arcane Realms: The Worldweaver
#include "Building/WWBuildCatalog.h"

#include "Building/WWBuildPiece.h"
#include "Engine/World.h"

namespace
{
	// Shared colours.
	const FLinearColor Plaster(0.62f, 0.57f, 0.47f);
	const FLinearColor Timber(0.075f, 0.048f, 0.028f);
	const FLinearColor Oak(0.22f, 0.13f, 0.06f);
	const FLinearColor Stone(0.26f, 0.25f, 0.23f);
	const FLinearColor Slate(0.085f, 0.095f, 0.11f);
	const FLinearColor Glass(0.25f, 0.42f, 0.50f);
	const FLinearColor Iron(0.03f, 0.03f, 0.035f);
	const FLinearColor Linen(0.70f, 0.66f, 0.56f);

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
	static const FName StoneIds[] = { TEXT("Foundation"), TEXT("Chimney"), TEXT("Fireplace"), TEXT("StoneWall"), TEXT("Pillar"), TEXT("PortalArch") };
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

void FWWBuildCatalog::SpawnStructure(UWorld* World, const FWWStructureDef& Structure, const FTransform& Origin)
{
	for (const FWWStructureEntry& Entry : Structure.Entries)
	{
		const FTransform Local(FRotator(0.f, Entry.Yaw, 0.f), Entry.Location);
		SpawnPiece(World, Entry.PieceId, Local * Origin);
	}
}

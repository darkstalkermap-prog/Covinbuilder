// Tests for underground rooms and the ground's holes (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWDelve.h"
#include "../../Source/ArcaneRealms/Core/WWHeightField.h"

#include <cmath>
#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWDelve;

static FRoom Entrance(float X, float Y, float Yaw, float Top, int32_t Size)
{
	FRoom R;
	R.X = X;
	R.Y = Y;
	R.Yaw = Yaw;
	R.Top = Top;
	R.Size = Size;
	return R;
}

static void TestPlanOnFlatGround()
{
	FRoom R = Entrance(0.f, 0.f, 0.f, 1000.f, 1);
	CHECK(PlanFloor(R, 0.f, [](float, float) { return 1000.f; }) == EPlan::Ok);
	// Cover + ceiling + room = 530 cm under flat ground, made a whole number of 20 cm steps: 27 steps, 540 cm.
	CHECK(std::fabs(R.Floor - 460.f) < 0.01f);
	CHECK(Steps(R) == 27);
	CHECK(std::fabs(R.Top - Steps(R) * StepRise - R.Floor) < 0.01f);
	CHECK(std::fabs(Run(R) - 27 * StepRun) < 0.01f);
	// Fifteen steps are open to the sky (the 300 cm tunnel ceiling goes under the ground at the fifteenth).
	CHECK(std::fabs(OpenLength(R) - 15 * StepRun) < 0.01f);
	CHECK(TreadAt(R, -10.f) == R.Top && TreadAt(R, 5.f) == R.Top - StepRise && TreadAt(R, 1e5f) == R.Floor);
}

static void TestPlanRefusals()
{
	// Low land near the water table: the chamber would flood.
	FRoom Low = Entrance(0.f, 0.f, 0.f, 400.f, 0);
	CHECK(PlanFloor(Low, 0.f, [](float, float) { return 400.f; }) == EPlan::Flooded);
	// A hill rising ahead: the chamber has more cover than it needs, at the least depth.
	FRoom Hill = Entrance(0.f, 0.f, 0.f, 1000.f, 2);
	CHECK(PlanFloor(Hill, -5000.f, [](float X, float) { return 1000.f + 3.f * (X > 0.f ? X : 0.f); }) == EPlan::Ok);
	FRoom Dip = Entrance(0.f, 0.f, 0.f, 3000.f, 2);
	// Ground falling away ahead: the chamber must go deep to keep its cover, deeper than allowed.
	CHECK(PlanFloor(Dip, -5000.f, [](float X, float) { return 3000.f - 2.f * (X > 0.f ? X : 0.f); }) == EPlan::TooDeep);
	// Ground falling a little ahead: deeper than on flat ground, settled, and every cover point keeps its cover.
	FRoom Slope = Entrance(0.f, 0.f, 0.f, 2000.f, 1);
	auto Ground = [](float X, float) { return 2000.f - 0.2f * (X > 0.f ? X : 0.f); };
	CHECK(PlanFloor(Slope, 0.f, Ground) == EPlan::Ok);
	CHECK(Slope.Top - Slope.Floor > 540.f && Slope.Top - Slope.Floor <= MaxDepth);
	std::vector<std::pair<float, float>> Points;
	CoverPoints(Slope, 100.f, Points);
	bool bCovered = !Points.empty();
	for (const std::pair<float, float>& P : Points)
	{
		bCovered = bCovered && Ground(P.first, P.second) - (Slope.Floor + RoomHeight + CeilingThick) >= Cover - 0.5f;
	}
	CHECK(bCovered);
}

static void TestFrameAndContains()
{
	FRoom R = Entrance(500.f, -200.f, 90.f, 1000.f, 0);
	CHECK(PlanFloor(R, 0.f, [](float, float) { return 1000.f; }) == EPlan::Ok);
	float Cx, Cy;
	Centre(R, Cx, Cy);
	// Yaw 90: the stair runs toward world +Y.
	CHECK(std::fabs(Cx - 500.f) < 0.1f && std::fabs(Cy - (-200.f + Run(R) + 300.f)) < 0.1f);
	float Lx, Ly, Wx, Wy;
	ToLocal(R, 123.f, 456.f, Lx, Ly);
	ToWorld(R, Lx, Ly, Wx, Wy);
	CHECK(std::fabs(Wx - 123.f) < 0.01f && std::fabs(Wy - 456.f) < 0.01f);
	CHECK(Contains(R, Cx, Cy, R.Floor + 100.f));
	CHECK(!Contains(R, Cx, Cy, R.Top + 50.f));                  // above the chamber: solid earth, then sky
	CHECK(!Contains(R, Cx, Cy, R.Floor - 80.f));                // under its floor
	CHECK(!Contains(R, Cx + 400.f, Cy, R.Floor + 100.f));       // beyond its side wall
	// On the stair, halfway down, at head height; beside the stair's wall it is rock.
	ToWorld(R, 0.5f * Run(R), 0.f, Wx, Wy);
	CHECK(Contains(R, Wx, Wy, TreadAt(R, 0.5f * Run(R)) + 150.f));
	ToWorld(R, 0.5f * Run(R), 0.5f * StairWidth + 40.f, Wx, Wy);
	CHECK(!Contains(R, Wx, Wy, TreadAt(R, 0.5f * Run(R)) + 150.f));
	// In the open part of the stair the sky is part of it; past the opening the tunnel has a ceiling.
	ToWorld(R, 0.2f * OpenLength(R), 0.f, Wx, Wy);
	CHECK(Contains(R, Wx, Wy, R.Top + 200.f));
	ToWorld(R, OpenLength(R) + 64.f, 0.f, Wx, Wy);
	CHECK(!Contains(R, Wx, Wy, R.Top));
}

static void TestHoleCells()
{
	const float Cell = 200.f, Half = 51200.f;
	const int32_t Cells = 512;
	FRoom R = Entrance(1000.f, 1000.f, 0.f, 1000.f, 1);
	CHECK(PlanFloor(R, 0.f, [](float, float) { return 1000.f; }) == EPlan::Ok);
	std::vector<std::pair<int32_t, int32_t>> Holes;
	HoleCells(R, Cell, Half, Cells, Holes);
	auto Has = [&](float Wx, float Wy)
	{
		const int32_t I = static_cast<int32_t>(std::floor((Wx + Half) / Cell)), J = static_cast<int32_t>(std::floor((Wy + Half) / Cell));
		for (const std::pair<int32_t, int32_t>& H : Holes) { if (H.first == I && H.second == J) { return true; } }
		return false;
	};
	CHECK(!Holes.empty());
	// Every point of the opening is over a hole; the chamber and the ground well beside the stair are not.
	bool bAll = true;
	for (float Lx = 0.f; Lx <= OpenLength(R); Lx += 20.f)
	{
		for (float Ly = -0.5f * StairWidth; Ly <= 0.5f * StairWidth; Ly += 20.f)
		{
			float Wx, Wy;
			ToWorld(R, Lx, Ly, Wx, Wy);
			bAll = bAll && Has(Wx, Wy);
		}
	}
	CHECK(bAll);
	float Cx, Cy;
	Centre(R, Cx, Cy);
	CHECK(!Has(Cx, Cy));
	CHECK(!Has(R.X + 0.5f * OpenLength(R), R.Y + 600.f));
	// A 480 x 250 cm opening covers at most 4 x 3 cells of 2 m.
	CHECK(Holes.size() <= 12);

	// Turned 45 degrees, it still covers its opening, with few spare cells.
	FRoom T = R;
	T.Yaw = 45.f;
	HoleCells(T, Cell, Half, Cells, Holes);
	bool bTurned = true;
	for (float Lx = 0.f; Lx <= OpenLength(T); Lx += 20.f)
	{
		for (float Ly = -0.5f * StairWidth; Ly <= 0.5f * StairWidth; Ly += 20.f)
		{
			float Wx, Wy;
			ToWorld(T, Lx, Ly, Wx, Wy);
			bTurned = bTurned && Has(Wx, Wy);
		}
	}
	CHECK(bTurned && Holes.size() <= 20);
}

static void TestOverlaps()
{
	FRoom A = Entrance(0.f, 0.f, 0.f, 1000.f, 1);
	PlanFloor(A, 0.f, [](float, float) { return 1000.f; });
	FRoom B = A;
	CHECK(Overlaps(A, B));
	B.X = 6000.f;
	CHECK(!Overlaps(A, B));
	// Side by side with their stairs parallel: apart when the chambers' walls and the gap fit between them.
	B.X = 0.f;
	B.Y = Side(1) + 2.f * WallThick + 50.f;
	CHECK(Overlaps(A, B, 100.f));
	B.Y = Side(1) + 2.f * WallThick + 150.f;
	CHECK(!Overlaps(A, B, 100.f));
	// A stair running into the other's chamber from the side.
	FRoom C = Entrance(Run(A) + 450.f, -1200.f, 90.f, 1000.f, 0);
	PlanFloor(C, 0.f, [](float, float) { return 1000.f; });
	CHECK(Overlaps(A, C));
}

static void TestCircleMeets()
{
	FRoom A = Entrance(0.f, 0.f, 0.f, 1000.f, 1);
	PlanFloor(A, 0.f, [](float, float) { return 1000.f; });
	const float Mid = Run(A) + 0.5f * Side(1);
	// Behind the stair's head: the stairwell's back wall is 60 cm behind the entrance.
	CHECK(!CircleMeets(A, -500.f, 0.f, 300.f));
	CHECK(CircleMeets(A, -500.f, 0.f, 500.f));
	// Over the chamber, and beside it (its side wall is half a side plus a wall's thickness out).
	CHECK(CircleMeets(A, Mid, 0.f, 10.f));
	CHECK(!CircleMeets(A, Mid, 1000.f, 400.f));
	CHECK(CircleMeets(A, Mid, 1000.f, 500.f));
	// A room turned a quarter: its stair runs along +Y.
	FRoom B = Entrance(0.f, 0.f, 90.f, 1000.f, 1);
	PlanFloor(B, 0.f, [](float, float) { return 1000.f; });
	CHECK(!CircleMeets(B, 0.f, -500.f, 300.f));
	CHECK(CircleMeets(B, 0.f, 500.f, 50.f));
	CHECK(!CircleMeets(B, 500.f, 0.f, 200.f));
}

static void TestHoleMask()
{
	WWCore::FHeightField F;
	F.Init(9, 200.f, 0.f);
	CHECK(F.Cells() == 8 && F.HoleCount() == 0 && !F.IsHole(2, 3));
	F.SetHole(2, 3, true);
	F.SetHole(2, 3, true);   // twice: still one
	CHECK(F.IsHole(2, 3) && F.HoleCount() == 1);
	// Cell (2, 3) spans x -400..-200, y -200..0 on this 16 m field centred on the origin.
	CHECK(F.IsHoleAt(-300.f, -100.f) && !F.IsHoleAt(-100.f, -100.f) && !F.IsHoleAt(-300.f, 100.f));
	F.SetHole(-1, 0, true);
	F.SetHole(8, 0, true);   // outside: ignored
	CHECK(F.HoleCount() == 1);
	F.SetHole(2, 3, false);
	CHECK(!F.IsHole(2, 3) && F.HoleCount() == 0);
	F.SetHole(5, 5, true);
	F.ClearHoles();
	CHECK(F.HoleCount() == 0 && !F.IsHole(5, 5));
	// A brush does not touch the mask; a fresh Init clears it.
	F.SetHole(1, 1, true);
	F.ApplyBrush(WWCore::EBrush::Raise, 0.f, 0.f, 500.f, 100.f, 0.f);
	CHECK(F.IsHole(1, 1));
	F.Init(9, 200.f, 0.f);
	CHECK(F.HoleCount() == 0 && !F.IsHole(1, 1));
}

int main()
{
	TestPlanOnFlatGround();
	TestPlanRefusals();
	TestFrameAndContains();
	TestHoleCells();
	TestOverlaps();
	TestCircleMeets();
	TestHoleMask();
	if (GFailures == 0)
	{
		std::printf("test_delve: all passed\n");
		return 0;
	}
	std::printf("test_delve: %d FAILED\n", GFailures);
	return 1;
}

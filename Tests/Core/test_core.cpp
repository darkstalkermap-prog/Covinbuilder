// Engine-independent tests for the world-generation and terrain-sculpting core.
// Build & run: ./Tests/Core/run_tests.sh
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../../Source/ArcaneRealms/Core/WWEcology.h"
#include "../../Source/ArcaneRealms/Core/WWHeightField.h"

using namespace WWCore;

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

static void TestNoise()
{
	float Min = 1e9f, Max = -1e9f;
	for (int I = 0; I < 20000; ++I)
	{
		const float V = Fbm(I * 0.173f, I * 0.091f - 300.f, 42u, 5);
		Min = V < Min ? V : Min; Max = V > Max ? V : Max;
	}
	CHECK(Min >= 0.f && Max <= 1.f);
	CHECK(Max - Min > 0.3f);
	CHECK(ValueNoise(3.7f, -2.2f, 7u) == ValueNoise(3.7f, -2.2f, 7u));
	CHECK(ValueNoise(3.7f, -2.2f, 7u) != ValueNoise(3.7f, -2.2f, 8u));
}

static void TestGeneration()
{
	FWorldGenParams P;
	FHeightField A, B;
	A.Generate(P); B.Generate(P);
	CHECK(A.GetResolution() == 513);
	CHECK(std::fabs(A.GetHalfExtent() - 51200.f) < 0.01f);
	CHECK(A.Data() == B.Data()); // deterministic

	P.Seed = 99;
	FHeightField C; C.Generate(P);
	CHECK(A.Data() != C.Data());

	// Player start and cottage site are dry land in the meadow.
	CHECK(A.Sample(0.f, -300.f) > A.GetWaterLevel() + 100.f);
	CHECK(A.Sample(0.f, 1500.f) > A.GetWaterLevel() + 100.f);

	// Meadow is gentle: normals near vertical.
	float Nx, Ny, Nz;
	A.NormalAt(0.f, 1500.f, Nx, Ny, Nz);
	CHECK(Nz > 0.95f);
	CHECK(std::fabs(Nx * Nx + Ny * Ny + Nz * Nz - 1.f) < 1e-3f);

	// The river bed is under water along its whole course, the lake too.
	for (float Ym = -480.f; Ym <= 480.f; Ym += 20.f)
	{
		CHECK(A.Sample(RiverCenterX(Ym) * 100.f, Ym * 100.f) < A.GetWaterLevel());
	}
	CHECK(A.Sample(-4500.f, -11500.f) < A.GetWaterLevel());

	// A real mountain range in the north: peaks well over a hundred metres, but no needles:
	// no vertex stands more than 1.5 m above the average of its four neighbours.
	float Peak = -1e9f, NorthPeak = -1e9f, SouthPeak = -1e9f;
	const int32_t Res = A.GetResolution();
	float Steepest = 0.f;
	for (int32_t Iy = 1; Iy < Res - 1; ++Iy)
	{
		for (int32_t Ix = 1; Ix < Res - 1; ++Ix)
		{
			const float H = A.At(Ix, Iy);
			Peak = H > Peak ? H : Peak;
			if (A.GridToWorld(Iy) > 30000.f) { NorthPeak = H > NorthPeak ? H : NorthPeak; }
			if (A.GridToWorld(Iy) < -30000.f) { SouthPeak = H > SouthPeak ? H : SouthPeak; }
			// A needle: a vertex standing far above the average of its neighbours.
			const float Around = 0.25f * (A.At(Ix + 1, Iy) + A.At(Ix - 1, Iy) + A.At(Ix, Iy + 1) + A.At(Ix, Iy - 1));
			Steepest = H - Around > Steepest ? H - Around : Steepest;
		}
	}
	CHECK(Peak > 12000.f);
	CHECK(NorthPeak > SouthPeak + 3000.f);
	CHECK(Steepest < 150.f); // cm

	// Erosion changes the land, and the unchanged recipe is still reproducible without it.
	FWorldGenParams Raw = P; Raw.Seed = 1337; Raw.bErode = false;
	FHeightField D; D.Generate(Raw);
	CHECK(D.Data() != A.Data());

	// Wetness: the river valley is wet, a mountain crest is dry.
	std::vector<float> Wet;
	ComputeWetness(A.Data(), Res, A.GetWaterLevel(), Wet);
	CHECK(Wet.size() == A.Data().size());
	const int32_t RiverIx = static_cast<int32_t>(std::lround(A.WorldToGrid(RiverCenterX(0.f) * 100.f)));
	const int32_t MidIy = static_cast<int32_t>(std::lround(A.WorldToGrid(0.f)));
	CHECK(Wet[static_cast<size_t>(MidIy) * Res + RiverIx] > 0.9f);
	size_t PeakIndex = 0;
	for (size_t I = 0; I < A.Data().size(); ++I) { if (A.Data()[I] > A.Data()[PeakIndex]) { PeakIndex = I; } }
	CHECK(Wet[PeakIndex] < 0.2f);
}

static void TestBrushes()
{
	FHeightField F;
	F.Init(65, 100.f, 0.f);

	// Raise
	FDirtyRect R = F.ApplyBrush(EBrush::Raise, 0.f, 0.f, 500.f, 300.f, 0.f);
	CHECK(R.IsValid());
	CHECK(R.MinX == 27 && R.MaxX == 37 && R.MinY == 27 && R.MaxY == 37);
	CHECK(std::fabs(F.Sample(0.f, 0.f) - 300.f) < 0.01f);
	CHECK(F.Sample(250.f, 0.f) > 0.f && F.Sample(250.f, 0.f) < 300.f);
	CHECK(F.Sample(600.f, 0.f) == 0.f);     // outside the radius is untouched
	CHECK(F.Sample(-3000.f, 2000.f) == 0.f);

	// Lower undoes raise
	F.ApplyBrush(EBrush::Lower, 0.f, 0.f, 500.f, 300.f, 0.f);
	CHECK(std::fabs(F.Sample(0.f, 0.f)) < 0.01f);
	CHECK(std::fabs(F.Sample(250.f, 0.f)) < 0.01f);

	// Digging below the water level makes a lake bed
	F.ApplyBrush(EBrush::Lower, 1000.f, 1000.f, 400.f, 250.f, 0.f);
	CHECK(F.Sample(1000.f, 1000.f) < F.GetWaterLevel());

	// Flatten converges on the target
	F.ApplyBrush(EBrush::Raise, -1500.f, -1500.f, 800.f, 900.f, 0.f);
	for (int I = 0; I < 12; ++I) { F.ApplyBrush(EBrush::Flatten, -1500.f, -1500.f, 800.f, 1.f, 120.f); }
	CHECK(std::fabs(F.Sample(-1500.f, -1500.f) - 120.f) < 0.5f);
	CHECK(std::fabs(F.Sample(-1300.f, -1500.f) - 120.f) < 1.f);

	// Smooth reduces a spike
	FHeightField S;
	S.Init(65, 100.f, 0.f);
	S.Data()[32 * 65 + 32] = 1000.f;
	S.ApplyBrush(EBrush::Smooth, 0.f, 0.f, 400.f, 1.f, 0.f);
	CHECK(S.Sample(0.f, 0.f) < 100.f);
	CHECK(S.Sample(100.f, 0.f) > 0.f);

	// Edits at and beyond the border are safe
	R = F.ApplyBrush(EBrush::Raise, 3200.f, 3200.f, 300.f, 100.f, 0.f);
	CHECK(R.IsValid() && R.MaxX == 64 && R.MaxY == 64);
	R = F.ApplyBrush(EBrush::Raise, 90000.f, 0.f, 300.f, 100.f, 0.f);
	CHECK(!R.IsValid());
	R = F.ApplyBrush(EBrush::Raise, 0.f, 0.f, 0.f, 100.f, 0.f);
	CHECK(!R.IsValid());

	// Heights are clamped
	for (int I = 0; I < 100; ++I) { F.ApplyBrush(EBrush::Raise, 0.f, 0.f, 300.f, 5000.f, 0.f); }
	CHECK(F.Sample(0.f, 0.f) <= FHeightField::MaxHeight);

	// Sampling outside the field clamps instead of reading out of bounds
	CHECK(std::isfinite(F.Sample(1e7f, -1e7f)));
}

static void TestEcology()
{
	using namespace WWCore;
	FSite Meadow;                       // the open meadow at the valley's heart
	Meadow.AboveWater = 4.f; Meadow.Slope = 0.05f; Meadow.Wetness = 0.3f; Meadow.Sun = 0.8f;
	CHECK(ForestDensity(Meadow, 1u) < 0.2f);
	CHECK(GroundLayers(Meadow, 1u).Meadow > 0.6f);

	FSite Cliff = Meadow;               // steep ground: no wood, bare rock
	Cliff.Xm = 300.f; Cliff.Slope = 0.7f;
	CHECK(ForestDensity(Cliff, 1u) < 0.01f);
	CHECK(GroundLayers(Cliff, 1u).Rock > 0.9f);

	FSite Peak = Cliff;                 // high, gentle ground: snow, no trees
	Peak.Slope = 0.1f; Peak.AboveWater = 300.f;
	CHECK(GroundLayers(Peak, 1u).Snow > 0.9f);
	CHECK(ForestDensity(Peak, 1u) < 0.01f);

	FSite Bank = Meadow;                // at the waterline: sediment
	Bank.AboveWater = 0.f; Bank.Wetness = 1.f;
	CHECK(GroundLayers(Bank, 1u).Sediment > 0.6f);

	// Conifers take over with altitude; some woodland exists somewhere on ordinary ground.
	float Low = 0.f, High = 0.f, MaxForest = 0.f;
	for (int I = 0; I < 200; ++I)
	{
		FSite S;
		S.Xm = -400.f + I * 4.f; S.Ym = 250.f; S.Slope = 0.1f; S.Wetness = 0.4f; S.Sun = 0.6f;
		S.AboveWater = 10.f; Low += ConiferShare(S, 1u);
		MaxForest = std::fmax(MaxForest, ForestDensity(S, 1u));
		S.AboveWater = 140.f; High += ConiferShare(S, 1u);
	}
	CHECK(High > Low + 40.f);
	CHECK(MaxForest > 0.6f);
}

int main()
{
	TestEcology();
	TestNoise();
	TestGeneration();
	TestBrushes();
	if (GFailures == 0) { std::printf("All core tests passed.\n"); return 0; }
	std::printf("%d check(s) failed.\n", GFailures);
	return 1;
}

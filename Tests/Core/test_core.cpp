// Engine-independent tests for the world-generation and terrain-sculpting core.
// Build & run: ./Tests/Core/run_tests.sh
#include <cmath>
#include <cstdio>
#include <cstdlib>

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
	CHECK(A.GetResolution() == 257);
	CHECK(std::fabs(A.GetHalfExtent() - 25600.f) < 0.01f);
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
	for (float Ym = -240.f; Ym <= 240.f; Ym += 20.f)
	{
		CHECK(A.Sample(RiverCenterX(Ym) * 100.f, Ym * 100.f) < A.GetWaterLevel());
	}
	CHECK(A.Sample(-4500.f, -11500.f) < A.GetWaterLevel());

	// Mountains rim the world.
	float Peak = -1e9f;
	for (float V : A.Data()) { Peak = V > Peak ? V : Peak; }
	CHECK(Peak > 5000.f);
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

int main()
{
	TestNoise();
	TestGeneration();
	TestBrushes();
	if (GFailures == 0) { std::printf("All core tests passed.\n"); return 0; }
	std::printf("%d check(s) failed.\n", GFailures);
	return 1;
}

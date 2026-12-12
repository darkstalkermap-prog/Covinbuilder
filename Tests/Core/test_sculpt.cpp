// Tests for sculpted blocks (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWSculpt.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWSculpt;

struct FMeshOut
{
	std::vector<float> P, N;
	std::vector<int32_t> T;
};

static FMeshOut MeshOf(const FBlock& B)
{
	FMeshOut M;
	B.Mesh(M.P, M.N, M.T);
	return M;
}

/** Every edge is shared by exactly two triangles, once each way round: a closed, consistently wound surface. */
static bool Closed(const FMeshOut& M)
{
	std::map<std::pair<int32_t, int32_t>, int> Edges;
	for (size_t I = 0; I + 2 < M.T.size(); I += 3)
	{
		for (int K = 0; K < 3; ++K)
		{
			const int32_t A = M.T[I + K], B = M.T[I + (K + 1) % 3];
			++Edges[{ A, B }];
		}
	}
	for (const auto& E : Edges)
	{
		const auto Back = Edges.find({ E.first.second, E.first.first });
		if (E.second != 1 || Back == Edges.end() || Back->second != 1) { return false; }
	}
	return !M.T.empty();
}

/** Every triangle faces away from the point (Cx, Cy, Cz) (true of a convex shape round it). */
static bool FacesOut(const FMeshOut& M, float Cx, float Cy, float Cz, float& OutWorst)
{
	OutWorst = 1.f;
	for (size_t I = 0; I + 2 < M.T.size(); I += 3)
	{
		const float* A = &M.P[3 * M.T[I]];
		const float* B = &M.P[3 * M.T[I + 1]];
		const float* C = &M.P[3 * M.T[I + 2]];
		const float Ux = B[0] - A[0], Uy = B[1] - A[1], Uz = B[2] - A[2];
		const float Vx = C[0] - A[0], Vy = C[1] - A[1], Vz = C[2] - A[2];
		const float Nx = Uy * Vz - Uz * Vy, Ny = Uz * Vx - Ux * Vz, Nz = Ux * Vy - Uy * Vx;
		const float Mx = (A[0] + B[0] + C[0]) / 3.f - Cx, My = (A[1] + B[1] + C[1]) / 3.f - Cy, Mz = (A[2] + B[2] + C[2]) / 3.f - Cz;
		const float Ln = std::sqrt(Nx * Nx + Ny * Ny + Nz * Nz), Lm = std::sqrt(Mx * Mx + My * My + Mz * Mz);
		if (Ln < 1e-6f || Lm < 1e-6f) { continue; }
		OutWorst = std::min(OutWorst, (Nx * Mx + Ny * My + Nz * Mz) / (Ln * Lm));
	}
	return OutWorst > 0.f;
}

static void TestBlock()
{
	FBlock B;
	B.InitBlock(75.f, 60.f, 180.f);
	CHECK(B.D.size() == static_cast<size_t>(Res) * Res * Res);
	// About 150 x 120 x 180 cm of stone.
	const float Want = 150.f * 120.f * 180.f;
	CHECK(std::fabs(B.Volume() - Want) < 0.08f * Want);
	CHECK(B.Sample(0.f, 0.f, 90.f) > 0.9f && B.Sample(100.f, 0.f, 90.f) < 0.1f && B.Sample(0.f, 0.f, 200.f) < 0.1f);
	const FMeshOut M = MeshOf(B);
	CHECK(Closed(M));
	CHECK(M.P.size() == M.N.size() && M.P.size() % 3 == 0);
	// Every vertex lies on the box's surface (within a voxel) and its normal points out of it.
	bool bOnBox = true, bNormalsOut = true;
	for (size_t I = 0; I < M.P.size(); I += 3)
	{
		const float X = M.P[I], Y = M.P[I + 1], Z = M.P[I + 2];
		bOnBox = bOnBox && std::fabs(X) < 75.f + B.Voxel() && std::fabs(Y) < 60.f + B.Voxel() && Z > -B.Voxel() && Z < 180.f + B.Voxel();
		bNormalsOut = bNormalsOut && (M.N[I] * X + M.N[I + 1] * Y + M.N[I + 2] * (Z - 90.f)) > 0.f;
	}
	CHECK(bOnBox && bNormalsOut);
	float Worst = 0.f;
	CHECK(FacesOut(M, 0.f, 0.f, 90.f, Worst));
}

static void TestCarveAndAdd()
{
	FBlock B;
	B.InitBlock(75.f, 75.f, 180.f);
	const float Full = B.Volume();
	const uint32_t Before = B.Hash();
	// Carve a ball out of the top's middle, in several strokes (each goes part of the way).
	int32_t Changed = 0;
	for (int I = 0; I < 6; ++I) { Changed += B.Apply(EBrush::Carve, 0.f, 0.f, 180.f, 40.f, 0.5f); }
	CHECK(Changed > 0 && B.Hash() != Before);
	CHECK(B.Sample(0.f, 0.f, 165.f) < 0.5f);    // the ball's inside is empty now
	CHECK(B.Sample(0.f, 0.f, 120.f) > 0.5f);    // below it, stone
	CHECK(B.Sample(60.f, 60.f, 170.f) > 0.5f);  // the corners untouched
	const float Carved = B.Volume();
	// Half a 40 cm ball is about 134,000 cm^3.
	CHECK(Full - Carved > 80000.f && Full - Carved < 200000.f);
	CHECK(Closed(MeshOf(B)));

	// Fill it back, and add a knob on the side.
	for (int I = 0; I < 6; ++I) { B.Apply(EBrush::Add, 0.f, 0.f, 180.f, 40.f, 0.5f); }
	CHECK(B.Sample(0.f, 0.f, 165.f) > 0.5f);
	for (int I = 0; I < 6; ++I) { B.Apply(EBrush::Add, 75.f, 0.f, 90.f, 25.f, 0.5f); }
	CHECK(B.Sample(90.f, 0.f, 90.f) > 0.5f && B.Volume() > Full);
	CHECK(Closed(MeshOf(B)));

	// Adding near the lattice's edge never fills its outer layer: the surface stays closed.
	for (int I = 0; I < 10; ++I) { B.Apply(EBrush::Add, 120.f, 120.f, 230.f, 60.f, 1.f); }
	bool bRim = true;
	for (int32_t K = 0; K < Res; ++K)
		for (int32_t J = 0; J < Res; ++J)
			for (int32_t I = 0; I < Res; ++I)
				if (FBlock::Edge(I, J, K)) { bRim = bRim && B.D[FBlock::Index(I, J, K)] == Empty; }
	CHECK(bRim && Closed(MeshOf(B)));

	// Carving everything away leaves nothing (the block is then taken away by the game).
	FBlock E;
	E.InitBlock(50.f, 50.f, 100.f);
	for (int I = 0; I < 4; ++I) { E.Apply(EBrush::Carve, 0.f, 0.f, 60.f, 200.f, 1.f); }
	CHECK(E.SolidCount() == 0 && E.Volume() < 1.f && MeshOf(E).T.empty());
}

static void TestSmooth()
{
	FBlock B;
	B.InitBlock(60.f, 60.f, 120.f);
	const float Full = B.Volume();
	// A box's top corner is sharp: smoothing rounds it (the corner's sample loses stone) and keeps most of the volume.
	const float CornerBefore = B.Sample(55.f, 55.f, 115.f);
	for (int I = 0; I < 8; ++I) { B.Apply(EBrush::Smooth, 60.f, 60.f, 120.f, 50.f, 1.f); }
	CHECK(B.Sample(55.f, 55.f, 115.f) < CornerBefore);
	CHECK(std::fabs(B.Volume() - Full) < 0.1f * Full);
	CHECK(Closed(MeshOf(B)));
	// Smoothing far from the stone changes nothing.
	const uint32_t H = B.Hash();
	CHECK(B.Apply(EBrush::Smooth, -100.f, -100.f, 220.f, 15.f, 1.f) == 0 && B.Hash() == H);
}

static void TestBall()
{
	// A ball carved in the middle of nothing and then added: its triangles all face out, its normals too.
	FBlock B;
	B.InitBlock(0.f, 0.f, 0.f);
	CHECK(B.SolidCount() == 0);
	B.Apply(EBrush::Add, 0.f, 0.f, 110.f, 70.f, 1.f);
	const FMeshOut M = MeshOf(B);
	CHECK(Closed(M));
	float Worst = 0.f;
	CHECK(FacesOut(M, 0.f, 0.f, 110.f, Worst));
	CHECK(Worst > 0.3f);
	bool bOut = true;
	for (size_t I = 0; I < M.P.size(); I += 3)
	{
		const float X = M.P[I], Y = M.P[I + 1], Z = M.P[I + 2] - 110.f;
		const float R = std::sqrt(X * X + Y * Y + Z * Z);
		bOut = bOut && std::fabs(R - 70.f) < B.Voxel() && (M.N[I] * X + M.N[I + 1] * Y + M.N[I + 2] * Z) / R > 0.8f;
	}
	CHECK(bOut);
	const float Want = 4.f / 3.f * 3.14159265f * 70.f * 70.f * 70.f;
	CHECK(std::fabs(B.Volume() - Want) < 0.1f * Want);
}

int main()
{
	TestBlock();
	TestCarveAndAdd();
	TestSmooth();
	TestBall();
	if (GFailures == 0)
	{
		std::printf("test_sculpt: all passed\n");
		return 0;
	}
	std::printf("test_sculpt: %d FAILED\n", GFailures);
	return 1;
}

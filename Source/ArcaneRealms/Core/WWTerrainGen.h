// Arcane Realms: The Worldweaver
// Engine-independent world generation: the shape of the land, then erosion, then the water courses.
// Plain C++ only so it can be unit tested outside the engine (see Tests/Core).
//
// Recipe (all distances in metres, the world centred on the origin):
//   1. Rolling ground from warped multi-octave gradient noise, so no two hills repeat or line up.
//   2. A mountain range along the north edge and lower ranges on the other edges, built from
//      ridged multifractal noise: connected ridgelines and spurs instead of isolated spikes,
//      with foothills where the range begins. The ranges hide the edge of the world.
//   3. A broad valley around the river and a basin for the lake, the open meadow in the centre,
//      and small rock outcrops on the hills.
//   4. Hydraulic erosion (simulated rain droplets carving gullies and laying sediment down in the
//      valleys), then thermal erosion (slopes steeper than loose rock can stand collapse).
//   5. The river channel and lake bed are cut last so erosion cannot fill them in.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "WWNoise.h"

namespace WWCore
{
	/** Centre line of the river (metres), running along Y from the northern mountains to the south edge. */
	inline float RiverCenterX(float Ym)
	{
		return 70.f + 35.f * std::sin(Ym / 90.f) + 15.f * std::sin(Ym / 37.f + 1.3f);
	}

	/** 1 in the central meadow, 0 outside. Inputs in metres. */
	inline float MeadowMask(float Xm, float Ym)
	{
		return 1.f - SmoothStep(55.f, 130.f, std::sqrt(Xm * Xm + Ym * Ym));
	}

	const float GLakeX = -45.f, GLakeY = -115.f;

	/** Distance to the river's channel line (metres); the line wanders a little off the smooth centre line. */
	inline float RiverDistance(float Xm, float Ym, uint32_t Seed)
	{
		return std::fabs(Xm - RiverCenterX(Ym) - 3.5f * GradientFbm(Ym / 55.f, 3.1f, Seed + 81u, 3));
	}

	/** Half the river's width (metres): it narrows and widens along its course. */
	inline float RiverHalfWidth(float Ym, uint32_t Seed)
	{
		return 7.5f + 2.5f * GradientFbm(Ym / 70.f, 7.7f, Seed + 91u, 2);
	}

	/** Distance from the lake's middle, roughened so the shore has bays and points. */
	inline float LakeDistance(float Xm, float Ym, uint32_t Seed)
	{
		const float Dx = Xm - GLakeX, Dy = Ym - GLakeY;
		// Stretched along a north-east line and roughened: bays, points and an uneven outline.
		const float Ax = (Dx + Dy) * 0.7071068f, Ay = (Dy - Dx) * 0.7071068f;
		return std::sqrt(Ax * Ax * 0.55f + Ay * Ay * 1.3f) + 17.f * GradientFbm(Xm / 34.f, Ym / 34.f, Seed + 71u, 4);
	}

	/** 0 in the valley, rising to 1 in the heart of the mountain ranges. HalfM is half the world's width. */
	inline float MountainMask(float Xm, float Ym, uint32_t Seed, float HalfM)
	{
		// Each range's inner edge wanders in and out by up to ~150 m, so the valley is never a box.
		const float Wobble = 110.f * GradientFbm(Xm / 430.f, Ym / 430.f, Seed + 21u, 4);
		auto Range = [&](float Along, float Inward, float Strength, uint32_t S)
		{
			const float Start = HalfM * (0.44f + 0.16f * GradientFbm(Along / 330.f, 1.7f, Seed + S, 3));
			return Strength * SmoothStep(Start, HalfM * 0.97f, Inward + Wobble);
		};
		const float North = Range(Xm, Ym, 1.f, 31u);
		const float West = Range(Ym, -Xm, 0.80f, 32u);
		const float East = Range(Ym, Xm, 0.65f, 33u);
		const float South = Range(Xm, -Ym, 0.55f, 34u);
		float M = 1.f - (1.f - North) * (1.f - West) * (1.f - East) * (1.f - South);
		// Spurs: ridges that run out from the ranges into the valley.
		const float Spur = SmoothStep(0.45f, 0.8f, RidgedMultifractal(Xm / 300.f + 4.1f, Ym / 300.f, Seed + 35u, 3));
		M = std::fmax(M, Spur * SmoothStep(0.02f, 0.35f, M) * 0.6f);
		// The river keeps its way through the ranges: a gorge in the north, a gap in the south.
		const float River = 1.f - SmoothStep(30.f, 120.f, RiverDistance(Xm, Ym, Seed));
		M *= 1.f - 0.8f * River;
		return Clamp(M, 0.f, 1.f);
	}

	/** Height before erosion and before the water courses are cut (metres). */
	inline float BaseHeightM(float Xm, float Ym, uint32_t Seed, float HalfM)
	{
		// Domain warp: bends every later feature so hills and ridges never sit on a visible grid.
		const float Wx = Xm + 70.f * GradientFbm(Xm / 520.f + 3.1f, Ym / 520.f, Seed + 1u, 3);
		const float Wy = Ym + 70.f * GradientFbm(Xm / 520.f, Ym / 520.f + 8.3f, Seed + 2u, 3);

		// Rolling ground: long swells plus small undulations.
		float H = 10.f + 20.f * GradientFbm(Wx / 420.f, Wy / 420.f, Seed + 3u, 5) + 7.f * GradientFbm(Wx / 160.f, Wy / 160.f, Seed + 8u, 3)
			+ 2.f * GradientFbm(Wx / 60.f, Wy / 60.f, Seed + 4u, 3);

		// Mountains: ridged multifractal gives connected crests and spurs; foothills where the range begins.
		const float Mask = MountainMask(Xm, Ym, Seed, HalfM);
		const float Ridge = RidgedMultifractal(Wx / 430.f, Wy / 430.f, Seed + 5u, 8);
		const float Foot = SmoothStep(0.f, 0.45f, Mask);
		const float High = SmoothStep(0.22f, 1.f, Mask);
		H += Foot * (10.f + 40.f * Ridge);
		H += High * High * (30.f + 200.f * Ridge * Ridge);

		// Rock outcrops: short craggy ridges on the open hills (never in the meadow).
		const float Meadow = MeadowMask(Xm, Ym);
		const float Crag = SmoothStep(0.55f, 0.85f, RidgedMultifractal(Wx / 75.f, Wy / 75.f, Seed + 6u, 3));
		H += Crag * 7.f * (1.f - Meadow) * (1.f - High);

		// The meadow: a gentle, almost level clearing around the cottage.
		H = Lerp(H, 6.f + 0.8f * GradientFbm(Xm / 50.f, Ym / 50.f, Seed + 7u, 2), Meadow * 0.88f);

		// Broad river valley and lake basin: the ground falls gently towards the water.
		const float RiverD = RiverDistance(Xm, Ym, Seed);
		const float Valley = 1.f - SmoothStep(15.f, 130.f, RiverD);
		H = Lerp(H, std::fmin(H, 1.4f + RiverD * 0.07f), Valley);
		const float Basin = 1.f - SmoothStep(30.f, 95.f, LakeDistance(Xm, Ym, Seed));
		H = Lerp(H, std::fmin(H, 1.2f), Basin * 0.85f);
		return H;
	}

	/** Cuts the river channel and the lake bed into a height (metres). */
	inline float CarveWater(float Xm, float Ym, float H, uint32_t Seed)
	{
		const float RiverD = RiverDistance(Xm, Ym, Seed);
		const float Half = RiverHalfWidth(Ym, Seed);
		const float Channel = 1.f - SmoothStep(Half * 0.55f, Half * 1.45f, RiverD);
		const float T = Clamp(RiverD / Half, 0.f, 1.f);
		const float Bed = -2.9f + 2.2f * T * T;   // deepest in the middle, shelving to the banks
		H = Lerp(H, std::fmin(H, Bed), Channel);
		// Banks: no high ground right at the water's edge.
		const float Bank = 1.f - SmoothStep(Half * 1.2f, Half * 2.6f, RiverD);
		H = Lerp(H, std::fmin(H, 0.6f + (RiverD - Half) * 0.12f), Bank * 0.8f);

		const float LakeD = LakeDistance(Xm, Ym, Seed);
		const float Lake = 1.f - SmoothStep(24.f, 46.f, LakeD);
		const float L = Clamp(LakeD / 46.f, 0.f, 1.f);
		H = Lerp(H, std::fmin(H, -5.f * (1.f - L * L) + 0.3f), Lake);
		return H;
	}

	struct FErosionParams
	{
		int32_t Droplets = 0;          // 0 = 0.7 per grid cell
		int32_t MaxSteps = 70;
		float Inertia = 0.06f;
		float Capacity = 4.f;
		float MinCapacity = 0.01f;
		float ErodeRate = 0.3f;
		float DepositRate = 0.3f;
		float Evaporate = 0.015f;
		float Gravity = 4.f;
		int32_t Radius = 3;
		float HeightScale = 300.f;     // metres per unit the droplets work in
		int32_t ThermalPasses = 24;
		float TalusDegrees = 36.f;
	};

	/**
	 * Hydraulic erosion by simulated droplets (after Hans Theobald Beyer's 2015 thesis), then thermal
	 * erosion. Heights in metres, Cell in metres. Deterministic for a given seed.
	 */
	inline void Erode(std::vector<float>& H, int32_t Res, float Cell, uint32_t Seed, const FErosionParams& P = FErosionParams())
	{
		if (Res < 8 || static_cast<int32_t>(H.size()) != Res * Res)
		{
			return;
		}
		const float Scale = 1.f / P.HeightScale;
		for (float& V : H) { V *= Scale; }

		// Erosion brush: cells within the radius, weighted by closeness.
		std::vector<int32_t> Ox, Oy;
		std::vector<float> W;
		float WSum = 0.f;
		for (int32_t Y = -P.Radius; Y <= P.Radius; ++Y)
		{
			for (int32_t X = -P.Radius; X <= P.Radius; ++X)
			{
				const float D = std::sqrt(static_cast<float>(X * X + Y * Y));
				if (D <= static_cast<float>(P.Radius))
				{
					Ox.push_back(X); Oy.push_back(Y);
					W.push_back(1.f - D / static_cast<float>(P.Radius));
					WSum += W.back();
				}
			}
		}
		for (float& V : W) { V /= WSum; }

		auto At = [&H, Res](int32_t X, int32_t Y) -> float& { return H[static_cast<size_t>(Y) * Res + X]; };
		auto HeightGrad = [&](float Px, float Py, float& Gx, float& Gy) -> float
		{
			const int32_t X = static_cast<int32_t>(Px), Y = static_cast<int32_t>(Py);
			const float U = Px - X, V = Py - Y;
			const float A = At(X, Y), B = At(X + 1, Y), C = At(X, Y + 1), D = At(X + 1, Y + 1);
			Gx = (B - A) * (1.f - V) + (D - C) * V;
			Gy = (C - A) * (1.f - U) + (D - B) * U;
			return A * (1.f - U) * (1.f - V) + B * U * (1.f - V) + C * (1.f - U) * V + D * U * V;
		};

		uint32_t Rng = Seed * 2654435761u + 0x9E3779B9u;
		auto Rand01 = [&Rng]()
		{
			Rng ^= Rng << 13; Rng ^= Rng >> 17; Rng ^= Rng << 5;
			return static_cast<float>(Rng & 0xffffffu) / 16777216.f;
		};

		const int32_t Count = P.Droplets > 0 ? P.Droplets : static_cast<int32_t>(0.7f * Res * Res);
		const float Edge = static_cast<float>(P.Radius + 1);
		const float Max = static_cast<float>(Res - 2) - static_cast<float>(P.Radius);
		for (int32_t N = 0; N < Count; ++N)
		{
			float Px = Edge + Rand01() * (Max - Edge), Py = Edge + Rand01() * (Max - Edge);
			float Dx = 0.f, Dy = 0.f, Speed = 1.f, Water = 1.f, Sediment = 0.f;
			for (int32_t Step = 0; Step < P.MaxSteps; ++Step)
			{
				const int32_t Cx = static_cast<int32_t>(Px), Cy = static_cast<int32_t>(Py);
				const float U = Px - Cx, V = Py - Cy;
				float Gx, Gy;
				const float Height = HeightGrad(Px, Py, Gx, Gy);
				Dx = Dx * P.Inertia - Gx * (1.f - P.Inertia);
				Dy = Dy * P.Inertia - Gy * (1.f - P.Inertia);
				const float Len = std::sqrt(Dx * Dx + Dy * Dy);
				if (Len < 1e-9f) { break; }
				Dx /= Len; Dy /= Len;
				Px += Dx; Py += Dy;
				if (Px < Edge || Py < Edge || Px >= Max || Py >= Max) { break; }

				float Ngx, Ngy;
				const float NewHeight = HeightGrad(Px, Py, Ngx, Ngy);
				const float Delta = NewHeight - Height;
				const float Cap = std::fmax(-Delta * Speed * Water * P.Capacity, P.MinCapacity);
				if (Sediment > Cap || Delta > 0.f)
				{
					// Deposit at the old position, split over its four corners.
					const float Amount = Delta > 0.f ? std::fmin(Delta, Sediment) : (Sediment - Cap) * P.DepositRate;
					Sediment -= Amount;
					At(Cx, Cy) += Amount * (1.f - U) * (1.f - V);
					At(Cx + 1, Cy) += Amount * U * (1.f - V);
					At(Cx, Cy + 1) += Amount * (1.f - U) * V;
					At(Cx + 1, Cy + 1) += Amount * U * V;
				}
				else
				{
					// Erode around the old position, never more than the height difference.
					const float Amount = std::fmin((Cap - Sediment) * P.ErodeRate, -Delta);
					for (size_t I = 0; I < W.size(); ++I)
					{
						float& Cell2 = At(Cx + Ox[I], Cy + Oy[I]);
						const float Take = std::fmin(Cell2 < 0.f ? 0.f : Amount * W[I], Amount * W[I]);
						Cell2 -= Take;
						Sediment += Take;
					}
				}
				Speed = std::sqrt(std::fmax(0.f, Speed * Speed - Delta * P.Gravity));
				Water *= 1.f - P.Evaporate;
			}
		}

		// Thermal erosion: material slides from any slope steeper than the talus angle.
		const float Talus = std::tan(P.TalusDegrees * 0.01745329f) * Cell * Scale;
		const int32_t NX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
		const int32_t NY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
		const float ND[8] = { 1.f, 1.f, 1.f, 1.f, 1.41421356f, 1.41421356f, 1.41421356f, 1.41421356f };
		for (int32_t Pass = 0; Pass < P.ThermalPasses; ++Pass)
		{
			for (int32_t Y = 1; Y < Res - 1; ++Y)
			{
				for (int32_t X = 1; X < Res - 1; ++X)
				{
					float& Hc = At(X, Y);
					for (int32_t K = 0; K < 8; ++K)
					{
						float& Hn = At(X + NX[K], Y + NY[K]);
						const float Excess = (Hc - Hn) - Talus * ND[K];
						if (Excess > 0.f)
						{
							const float Move = Excess * 0.12f;
							Hc -= Move;
							Hn += Move;
						}
					}
				}
			}
		}

		// Droplets never reach the outermost cells: carry the eroded surface out to the edge
		// instead of leaving a step of uneroded ground there.
		const int32_t B = P.Radius + 2;
		for (int32_t Y = 0; Y < Res; ++Y)
		{
			for (int32_t X = 0; X < Res; ++X)
			{
				if (X >= B && Y >= B && X < Res - B && Y < Res - B) { continue; }
				const int32_t Cx = X < B ? B : (X >= Res - B ? Res - B - 1 : X);
				const int32_t Cy = Y < B ? B : (Y >= Res - B ? Res - B - 1 : Y);
				At(X, Y) = At(Cx, Cy);
			}
		}

		for (float& V : H) { V *= P.HeightScale; }
	}

	/** The whole recipe, written into a Res x Res grid of heights in cm centred on the origin. */
	inline void GenerateTerrainCm(std::vector<float>& OutCm, int32_t Res, float CellCm, uint32_t Seed, bool bErode = true)
	{
		OutCm.assign(static_cast<size_t>(Res) * Res, 0.f);
		const float CellM = CellCm * 0.01f;
		const float HalfM = 0.5f * (Res - 1) * CellM;
		for (int32_t Iy = 0; Iy < Res; ++Iy)
		{
			for (int32_t Ix = 0; Ix < Res; ++Ix)
			{
				OutCm[static_cast<size_t>(Iy) * Res + Ix] = BaseHeightM(Ix * CellM - HalfM, Iy * CellM - HalfM, Seed, HalfM);
			}
		}
		if (bErode)
		{
			Erode(OutCm, Res, CellM, Seed);
		}
		for (int32_t Iy = 0; Iy < Res; ++Iy)
		{
			for (int32_t Ix = 0; Ix < Res; ++Ix)
			{
				float& H = OutCm[static_cast<size_t>(Iy) * Res + Ix];
				H = CarveWater(Ix * CellM - HalfM, Iy * CellM - HalfM, H, Seed) * 100.f;
			}
		}
	}

	/**
	 * Wetness in [0,1] per grid vertex from flow accumulation: every vertex sends what it has
	 * collected, plus its own rain, to its lowest neighbour (D8). Streams, gullies and valley
	 * floors come out wet, ridges dry. Vertices at or below the water level count as fully wet.
	 */
	inline void ComputeWetness(const std::vector<float>& Hcm, int32_t Res, float WaterLevelCm, std::vector<float>& OutWet)
	{
		const size_t Count = static_cast<size_t>(Res) * Res;
		OutWet.assign(Count, 0.f);
		if (Res < 3 || Hcm.size() != Count) { return; }
		std::vector<int32_t> Order(Count);
		for (size_t I = 0; I < Count; ++I) { Order[I] = static_cast<int32_t>(I); }
		std::sort(Order.begin(), Order.end(), [&Hcm](int32_t A, int32_t B) { return Hcm[A] > Hcm[B] || (Hcm[A] == Hcm[B] && A < B); });
		std::vector<float> Acc(Count, 1.f);
		for (int32_t I : Order)
		{
			const int32_t X = I % Res, Y = I / Res;
			int32_t Best = -1;
			float BestDrop = 0.f;
			for (int32_t Ny = Y - 1; Ny <= Y + 1; ++Ny)
			{
				for (int32_t Nx = X - 1; Nx <= X + 1; ++Nx)
				{
					if ((Nx == X && Ny == Y) || Nx < 0 || Ny < 0 || Nx >= Res || Ny >= Res) { continue; }
					const int32_t J = Ny * Res + Nx;
					const float Drop = (Hcm[I] - Hcm[J]) / ((Nx != X && Ny != Y) ? 1.41421356f : 1.f);
					if (Drop > BestDrop) { BestDrop = Drop; Best = J; }
				}
			}
			if (Best >= 0) { Acc[Best] += Acc[I]; }
		}
		const float LogMax = std::log(1.f + 3000.f);
		for (size_t I = 0; I < Count; ++I)
		{
			float Wet = Clamp(std::log(Acc[I]) / LogMax, 0.f, 1.f);
			// Ground just above the water soaks it up.
			Wet = std::fmax(Wet, 1.f - SmoothStep(0.f, 140.f, Hcm[I] - WaterLevelCm));
			OutWet[I] = Wet;
		}
	}
}

// Arcane Realms: The Worldweaver
// Engine-independent noise helpers. Plain C++ only (no Unreal types) so the
// world-generation maths can be unit tested outside the engine (see Tests/Core).
#pragma once

#include <cmath>
#include <cstdint>

namespace WWCore
{
	inline float Clamp(float X, float A, float B) { return X < A ? A : (X > B ? B : X); }
	inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }

	inline float SmoothStep(float A, float B, float X)
	{
		if (B == A) { return X < A ? 0.f : 1.f; }
		const float T = Clamp((X - A) / (B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	inline uint32_t Hash2(int32_t X, int32_t Y, uint32_t Seed)
	{
		uint32_t H = Seed ^ (static_cast<uint32_t>(X) * 0x85ebca6bu) ^ (static_cast<uint32_t>(Y) * 0xc2b2ae35u);
		H ^= H >> 16; H *= 0x7feb352du;
		H ^= H >> 15; H *= 0x846ca68bu;
		H ^= H >> 16;
		return H;
	}

	inline float Hash01(int32_t X, int32_t Y, uint32_t Seed)
	{
		return static_cast<float>(Hash2(X, Y, Seed) & 0xffffffu) / 16777216.f;
	}

	/** Smooth value noise in [0,1]. */
	inline float ValueNoise(float X, float Y, uint32_t Seed)
	{
		const float Fx = std::floor(X), Fy = std::floor(Y);
		const int32_t Ix = static_cast<int32_t>(Fx), Iy = static_cast<int32_t>(Fy);
		float Tx = X - Fx, Ty = Y - Fy;
		Tx = Tx * Tx * Tx * (Tx * (Tx * 6.f - 15.f) + 10.f);
		Ty = Ty * Ty * Ty * (Ty * (Ty * 6.f - 15.f) + 10.f);
		const float A = Hash01(Ix, Iy, Seed), B = Hash01(Ix + 1, Iy, Seed);
		const float C = Hash01(Ix, Iy + 1, Seed), D = Hash01(Ix + 1, Iy + 1, Seed);
		return Lerp(Lerp(A, B, Tx), Lerp(C, D, Tx), Ty);
	}

	/** Fractal Brownian motion, normalised to [0,1] (mean ~0.5). */
	inline float Fbm(float X, float Y, uint32_t Seed, int32_t Octaves)
	{
		float Sum = 0.f, Amp = 1.f, Norm = 0.f, Freq = 1.f;
		for (int32_t I = 0; I < Octaves; ++I)
		{
			Sum += Amp * ValueNoise(X * Freq, Y * Freq, Seed + static_cast<uint32_t>(I) * 1013u);
			Norm += Amp;
			Amp *= 0.5f;
			Freq *= 2.f;
		}
		return Norm > 0.f ? Sum / Norm : 0.f;
	}
	/** Gradient (Perlin-style) noise in [-1,1]; smoother and less blocky than value noise. */
	inline float GradientNoise(float X, float Y, uint32_t Seed)
	{
		const float Fx = std::floor(X), Fy = std::floor(Y);
		const int32_t Ix = static_cast<int32_t>(Fx), Iy = static_cast<int32_t>(Fy);
		const float Tx = X - Fx, Ty = Y - Fy;
		// 16 evenly spread unit gradients.
		static const float GX[16] = { 1.f, 0.9238795f, 0.7071068f, 0.3826834f, 0.f, -0.3826834f, -0.7071068f, -0.9238795f,
			-1.f, -0.9238795f, -0.7071068f, -0.3826834f, 0.f, 0.3826834f, 0.7071068f, 0.9238795f };
		static const float GY[16] = { 0.f, 0.3826834f, 0.7071068f, 0.9238795f, 1.f, 0.9238795f, 0.7071068f, 0.3826834f,
			0.f, -0.3826834f, -0.7071068f, -0.9238795f, -1.f, -0.9238795f, -0.7071068f, -0.3826834f };
		auto Grad = [Seed](int32_t Cx, int32_t Cy, float Dx, float Dy)
		{
			const uint32_t G = Hash2(Cx, Cy, Seed) & 15u;
			return GX[G] * Dx + GY[G] * Dy;
		};
		const float Ux = Tx * Tx * Tx * (Tx * (Tx * 6.f - 15.f) + 10.f);
		const float Uy = Ty * Ty * Ty * (Ty * (Ty * 6.f - 15.f) + 10.f);
		const float A = Grad(Ix, Iy, Tx, Ty), B = Grad(Ix + 1, Iy, Tx - 1.f, Ty);
		const float C = Grad(Ix, Iy + 1, Tx, Ty - 1.f), D = Grad(Ix + 1, Iy + 1, Tx - 1.f, Ty - 1.f);
		return Clamp(Lerp(Lerp(A, B, Ux), Lerp(C, D, Ux), Uy) * 1.41421356f, -1.f, 1.f);
	}

	/** Fractal gradient noise in [-1,1]. Each octave is rotated so features never line up with the axes. */
	inline float GradientFbm(float X, float Y, uint32_t Seed, int32_t Octaves, float Lacunarity = 2.03f, float Gain = 0.5f)
	{
		float Sum = 0.f, Amp = 1.f, Norm = 0.f;
		const float Cr = 0.8090170f, Sr = 0.5877853f; // 36 degrees
		for (int32_t I = 0; I < Octaves; ++I)
		{
			Sum += Amp * GradientNoise(X, Y, Seed + static_cast<uint32_t>(I) * 7919u);
			Norm += Amp;
			Amp *= Gain;
			const float Nx = (X * Cr - Y * Sr) * Lacunarity + 17.31f;
			Y = (X * Sr + Y * Cr) * Lacunarity - 9.17f;
			X = Nx;
		}
		return Norm > 0.f ? Sum / Norm : 0.f;
	}

	/**
	 * Ridged multifractal in [0,1]: sharp crests where the noise crosses zero, each octave
	 * weighted by the one before, so detail gathers on the ridges and the valleys stay smooth.
	 */
	inline float RidgedMultifractal(float X, float Y, uint32_t Seed, int32_t Octaves)
	{
		float Sum = 0.f, Amp = 1.f, Norm = 0.f, Weight = 1.f;
		const float Cr = 0.8090170f, Sr = 0.5877853f;
		for (int32_t I = 0; I < Octaves; ++I)
		{
			float N = 1.f - std::fabs(GradientNoise(X, Y, Seed + static_cast<uint32_t>(I) * 4271u));
			N *= N;
			N *= Weight;
			Weight = Clamp(N * 1.8f, 0.f, 1.f);
			Sum += N * Amp;
			Norm += Amp;
			Amp *= 0.5f;
			const float Nx = (X * Cr - Y * Sr) * 2.07f + 5.71f;
			Y = (X * Sr + Y * Cr) * 2.07f + 3.13f;
			X = Nx;
		}
		return Norm > 0.f ? Sum / Norm : 0.f;
	}
}

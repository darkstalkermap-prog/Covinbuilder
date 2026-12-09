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
}

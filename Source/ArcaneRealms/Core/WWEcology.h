// Arcane Realms: The Worldweaver
// Engine-independent ecology: what grows where and what the ground is made of.
// The same rules drive the ground's layers (AWWTerrain) and the plants (AWWVegetationManager),
// so leaf litter lies under broadleaf trees, needles under conifers, moss where it is damp and shaded.
// Plain C++ only so it can be unit tested outside the engine (see Tests/Core).
#pragma once

#include <cmath>
#include <cstdint>

#include "WWNoise.h"
#include "WWTerrainGen.h"

namespace WWCore
{
	/** What a spot of ground offers a plant. Heights in metres above the water, slope = 1 - normal.z. */
	struct FSite
	{
		float Xm = 0.f, Ym = 0.f;
		float AboveWater = 0.f;
		float Slope = 0.f;
		float Wetness = 0.f;   // 0 dry ridge .. 1 stream bed
		float Sun = 1.f;       // 0 shaded north face .. 1 open south face
	};

	/** How much direct sun a slope receives (the day's sun stands in the south-east of the sky). */
	inline float SunExposure(float Nx, float Ny, float Nz)
	{
		const float Sx = 0.55f, Sy = -0.25f, Sz = 0.80f;   // normalised enough for a blend weight
		return Clamp(0.35f + 0.75f * (Nx * Sx + Ny * Sy + Nz * Sz) - 0.25f * (1.f - Nz), 0.f, 1.f);
	}

	/**
	 * Woodland cover in [0,1]: large woods with clearings and ragged edges, thinning on the open
	 * meadow, on cliffs, near the tree line and right at the water.
	 */
	inline float ForestDensity(const FSite& S, uint32_t Seed)
	{
		const float Patches = 0.5f + 0.5f * GradientFbm(S.Xm / 180.f, S.Ym / 180.f, Seed + 501u, 4);
		const float Edge = 0.12f * GradientFbm(S.Xm / 25.f, S.Ym / 25.f, Seed + 502u, 2);   // ragged woodland edge
		float D = SmoothStep(0.36f, 0.62f, Patches + Edge);
		D *= 1.f - MeadowMask(S.Xm, S.Ym) * 0.95f;
		D *= 1.f - SmoothStep(0.30f, 0.50f, S.Slope);               // no woods on cliffs
		D *= 1.f - SmoothStep(150.f, 200.f, S.AboveWater);          // tree line
		D *= SmoothStep(0.6f, 3.f, S.AboveWater);                   // not in the water's edge
		// Damp valley ground carries the densest wood.
		D = Clamp(D * (0.85f + 0.3f * S.Wetness), 0.f, 1.f);
		return D;
	}

	/** Share of conifers among the trees: pines on high, dry or cold ground, broadleaf in the warm valley. */
	inline float ConiferShare(const FSite& S, uint32_t Seed)
	{
		const float Altitude = SmoothStep(25.f, 110.f, S.AboveWater);
		const float Mix = 0.5f + 0.5f * GradientFbm(S.Xm / 140.f, S.Ym / 140.f, Seed + 511u, 3);
		return Clamp(0.32f + 0.70f * Altitude + 0.35f * (Mix - 0.5f) + 0.2f * (1.f - S.Sun) - 0.25f * S.Wetness, 0.f, 1.f);
	}

	/**
	 * Ground layers as blend weights, applied in this order over the base layer (broadleaf leaf
	 * litter): meadow grass, pine needles, moss, mud, river sediment, scree, rock, snow.
	 * Each later layer covers the earlier ones by its weight.
	 */
	struct FGroundLayers
	{
		float Meadow = 0.f, Needles = 0.f, Moss = 0.f, Mud = 0.f, Sediment = 0.f, Scree = 0.f, Rock = 0.f, Snow = 0.f;
	};

	inline FGroundLayers GroundLayers(const FSite& S, uint32_t Seed)
	{
		FGroundLayers L;
		const float Breakup = GradientFbm(S.Xm / 9.f, S.Ym / 9.f, Seed + 521u, 3);           // metre-scale patchiness
		const float Broad = GradientFbm(S.Xm / 60.f, S.Ym / 60.f, Seed + 522u, 3);
		const float Forest = ForestDensity(S, Seed);
		const float Conifer = ConiferShare(S, Seed);

		// Grass wherever the canopy is open and the ground not too steep; thinning on dry, sunny crests.
		L.Meadow = Clamp((1.f - SmoothStep(0.25f, 0.65f, Forest + Breakup * 0.15f)) * (1.f - SmoothStep(0.22f, 0.36f, S.Slope)), 0.f, 1.f);
		L.Meadow *= 1.f - 0.4f * SmoothStep(60.f, 160.f, S.AboveWater);
		L.Needles = SmoothStep(0.25f, 0.6f, Forest) * SmoothStep(0.35f, 0.7f, Conifer + Broad * 0.15f);
		// Moss: damp, shaded ground and the shady side of slopes, in and near woodland.
		L.Moss = SmoothStep(0.35f, 0.75f, S.Wetness * 0.7f + (1.f - S.Sun) * 0.5f + Forest * 0.2f + Breakup * 0.2f) * (1.f - S.Slope * 1.5f);
		L.Moss = Clamp(L.Moss * 0.85f, 0.f, 1.f);
		// Mud in wet hollows, gullies and along the banks.
		L.Mud = SmoothStep(0.62f, 0.9f, S.Wetness + Breakup * 0.12f) * (1.f - SmoothStep(4.f, 25.f, S.AboveWater) * 0.6f);
		// River sediment: sand and pebbles laid down at and just below the waterline.
		L.Sediment = 1.f - SmoothStep(0.3f, 1.6f, S.AboveWater + Breakup * 0.6f);
		// Scree: loose stones at the foot of steep slopes and on high ground.
		L.Scree = SmoothStep(0.17f, 0.30f, S.Slope + Breakup * 0.05f) * SmoothStep(20.f, 70.f, S.AboveWater);
		L.Scree = std::fmax(L.Scree, SmoothStep(140.f, 200.f, S.AboveWater + Broad * 25.f) * 0.8f);
		// Bare rock on cliffs and crags; more of it exposed high up.
		const float RockStart = 0.30f - 0.08f * SmoothStep(80.f, 180.f, S.AboveWater);
		L.Rock = SmoothStep(RockStart, RockStart + 0.16f, S.Slope + Breakup * 0.06f + Broad * 0.04f);
		// Snow on the high peaks, sliding off the steepest faces.
		L.Snow = SmoothStep(215.f, 255.f, S.AboveWater + Broad * 20.f) * (1.f - SmoothStep(0.35f, 0.6f, S.Slope));
		return L;
	}
}

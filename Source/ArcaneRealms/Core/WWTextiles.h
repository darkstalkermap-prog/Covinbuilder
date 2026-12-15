// Arcane Realms: The Worldweaver
// Engine-independent rules of the textile trades: fibres, preparing and spinning them, natural dyeing,
// weaving, sewing patterns, embroidery, enchanted cloth and the clothing trade. Plain data and pure
// functions, unit tested without Unreal Engine (Tests/Core/test_textiles.cpp).
//
// Design rules (GAME_DESIGN.md): no levels, no experience. What a person can make follows from what they
// understand (knowledge topics, Core/WWKnowledgeData.h) and the materials in their hands. Care shows in
// quality; nothing is locked behind a number. Clothing has no class, sex or school of magic attached to it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace WWTextiles
{
	// ---------------------------------------------------------------- colour

	/** Linear RGB reflectance, 0..1. */
	struct FColour
	{
		float R = 1.f, G = 1.f, B = 1.f;
	};

	inline FColour Mix(const FColour& A, const FColour& B, float T)
	{
		return { A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T };
	}

	inline float Luma(const FColour& C) { return 0.2126f * C.R + 0.7152f * C.G + 0.0722f * C.B; }

	inline float ColourDistance(const FColour& A, const FColour& B)
	{
		return std::sqrt((A.R - B.R) * (A.R - B.R) + (A.G - B.G) * (A.G - B.G) + (A.B - B.B) * (A.B - B.B));
	}

	/** Hue in degrees (0 red, 120 green, 240 blue); -1 for greys. */
	inline float Hue(const FColour& C)
	{
		const float Mx = std::max(C.R, std::max(C.G, C.B)), Mn = std::min(C.R, std::min(C.G, C.B));
		const float D = Mx - Mn;
		if (D < 0.02f * std::max(Mx, 0.05f)) { return -1.f; }
		float H;
		if (Mx == C.R) { H = std::fmod((C.G - C.B) / D, 6.f); }
		else if (Mx == C.G) { H = (C.B - C.R) / D + 2.f; }
		else { H = (C.R - C.G) / D + 4.f; }
		H *= 60.f;
		return H < 0.f ? H + 360.f : H;
	}

	/** Special finishes a yarn, fabric or garment can carry. */
	enum EEffect : uint32_t
	{
		NoEffect = 0,
		Luminous = 1,      // glows softly by moonlight
		ColourShift = 2,   // turns between its colour and its second colour as it moves
		Iridescent = 4,    // a sheen of shifting hue
		Variegated = 8,    // multicoloured: its colour and second colour in turns along the thread
	};

	// ---------------------------------------------------------------- fibres

	/** What has to be done to a raw fibre before it can be spun, in order. */
	enum EStep : int32_t { Wash, Ret, Dry, Break, Scutch, Hackle, Gin, Card, Comb, Degum, Spin, StepCount };

	inline const char* StepName(int32_t Step)
	{
		static const char* const Names[StepCount] = { "Wash", "Ret", "Dry", "Break", "Scutch", "Hackle", "Gin", "Card", "Comb", "Degum", "Spin" };
		return Step >= 0 && Step < StepCount ? Names[Step] : "?";
	}

	enum EFibre : int32_t { Cotton, Flax, Hemp, Wool, Alpaca, Silk, Moonpetal, GryphonDown, Starsilk, FibreCount };

	struct FFibreDef
	{
		const char* Id;
		const char* Name;
		/** Animal fibres take most dyes far more readily than plant fibres. */
		bool bProtein;
		// Each 0..1.
		float Softness, Strength, Warmth, Weight, Durability, Sheen, Magic;
		FColour Natural;
		/** Bits for one hank's worth of raw fibre at an ordinary market. */
		int32_t Price;
		/** Steps from raw to spinnable, in order; ends at StepCount. Spin is always last and not listed. */
		int32_t Steps[6];
		/** Where it comes from. */
		const char* Source;
		/** Knowledge topic that tells how to prepare it. */
		const char* Knowledge;
		uint32_t Effects;
	};

	const FFibreDef GFibres[FibreCount] =
	{
		{ "Cotton", "Cotton", false, 0.80f, 0.55f, 0.40f, 0.35f, 0.55f, 0.20f, 0.10f, { 0.93f, 0.91f, 0.86f }, 60,
			{ Gin, Card, StepCount }, "Grown: cotton bolls in warm, sunny fields", "Textile.Fibre.Cotton", NoEffect },
		{ "Flax", "Linen (flax)", false, 0.45f, 0.80f, 0.25f, 0.40f, 0.80f, 0.35f, 0.15f, { 0.80f, 0.74f, 0.60f }, 50,
			{ Ret, Dry, Break, Scutch, Hackle, StepCount }, "Grown: flax pulled by the root in late summer", "Textile.Fibre.Flax", NoEffect },
		{ "Hemp", "Hemp", false, 0.25f, 0.95f, 0.30f, 0.55f, 0.95f, 0.15f, 0.10f, { 0.70f, 0.64f, 0.50f }, 35,
			{ Ret, Dry, Break, Scutch, Hackle, StepCount }, "Grown: tall hemp, cut green", "Textile.Fibre.Hemp", NoEffect },
		{ "Wool", "Sheep's wool", true, 0.60f, 0.55f, 0.90f, 0.60f, 0.70f, 0.15f, 0.20f, { 0.88f, 0.84f, 0.74f }, 70,
			{ Wash, Dry, Card, StepCount }, "Raised: sheep shorn in spring", "Textile.Fibre.Wool", NoEffect },
		{ "Alpaca", "Alpaca wool", true, 0.90f, 0.60f, 0.95f, 0.45f, 0.65f, 0.35f, 0.25f, { 0.78f, 0.68f, 0.55f }, 150,
			{ Wash, Dry, Card, StepCount }, "Raised: alpaca in high pastures", "Textile.Fibre.Alpaca", NoEffect },
		{ "Silk", "Silk", true, 0.95f, 0.85f, 0.45f, 0.20f, 0.60f, 0.95f, 0.35f, { 0.96f, 0.93f, 0.82f }, 300,
			{ Degum, StepCount }, "Kept: silkworms on mulberry leaves", "Textile.Fibre.Silk", NoEffect },
		{ "Moonpetal", "Moonpetal floss", false, 0.85f, 0.40f, 0.35f, 0.15f, 0.45f, 0.70f, 0.85f, { 0.86f, 0.90f, 0.98f }, 420,
			{ Dry, Comb, StepCount }, "Gathered: moonpetal blooms that open only under a full moon", "Textile.Fibre.Moonpetal", Luminous },
		{ "GryphonDown", "Gryphon down", true, 0.95f, 0.50f, 1.00f, 0.10f, 0.60f, 0.50f, 0.70f, { 0.74f, 0.62f, 0.44f }, 600,
			{ Wash, Dry, Card, StepCount }, "Gathered: down that gryphons shed in their moulting season (never plucked)", "Textile.Fibre.GryphonDown", NoEffect },
		{ "Starsilk", "Starsilk", true, 1.00f, 1.00f, 0.60f, 0.05f, 0.90f, 1.00f, 1.00f, { 0.92f, 0.92f, 1.00f }, 1500,
			{ Degum, Comb, StepCount }, "Rare: the cast threads of the star-spinner moth, found after meteor nights", "Textile.Fibre.Starsilk", Iridescent },
	};

	inline int32_t FindFibre(const char* Id)
	{
		for (int32_t I = 0; I < FibreCount; ++I) { if (std::strcmp(GFibres[I].Id, Id) == 0) { return I; } }
		return -1;
	}

	inline int32_t NumSteps(int32_t Fibre)
	{
		int32_t N = 0;
		while (N < 6 && GFibres[Fibre].Steps[N] != StepCount) { ++N; }
		return N;
	}

	/** A lot of raw fibre on its way to becoming yarn. */
	struct FFibreLot
	{
		int32_t Fibre = Wool;
		/** How many of its preparation steps are done (they are done in order). */
		int32_t StepsDone = 0;
		/** 0..1; each step done carefully keeps it, a rushed step lowers it. */
		float Quality = 1.f;
		/** How many hanks' worth of fibre the lot holds. */
		int32_t Hanks = 1;
	};

	/** The next step this lot needs, or Spin when it is ready to spin. */
	inline int32_t NextStep(const FFibreLot& Lot)
	{
		return Lot.StepsDone < NumSteps(Lot.Fibre) ? GFibres[Lot.Fibre].Steps[Lot.StepsDone] : Spin;
	}

	/** Does a step. Care 0..1: how carefully (in the simplified crafting mode it is always 0.8). Returns false if it is not the next step. */
	inline bool DoStep(FFibreLot& Lot, int32_t Step, float Care)
	{
		if (Step != NextStep(Lot) || Step == Spin) { return false; }
		Care = std::clamp(Care, 0.f, 1.f);
		Lot.Quality = std::clamp(Lot.Quality * (0.75f + 0.25f * Care), 0.f, 1.f);
		++Lot.StepsDone;
		return true;
	}

	inline bool ReadyToSpin(const FFibreLot& Lot) { return Lot.StepsDone >= NumSteps(Lot.Fibre); }

	// ---------------------------------------------------------------- yarn

	enum EYarnWeight : int32_t { Fine, Medium, Bulky };

	struct FYarn
	{
		int32_t Fibre = Wool;
		/** Optional second fibre spun in. */
		int32_t Fibre2 = -1;
		/** Share of the second fibre, 0..1. */
		float Blend = 0.f;
		int32_t Weight = Medium;
		FColour Colour;
		FColour Colour2;
		uint32_t Effects = NoEffect;
		float Quality = 1.f;
		int32_t Hanks = 1;
	};

	/** A property of a yarn's fibres (by member pointer), blended by share. */
	inline float FibreProp(const FYarn& Y, float FFibreDef::* Member)
	{
		const float A = GFibres[Y.Fibre].*Member;
		return Y.Fibre2 >= 0 ? A + (GFibres[Y.Fibre2].*Member - A) * Y.Blend : A;
	}

	inline bool YarnIsProtein(const FYarn& Y)
	{
		const float P = (GFibres[Y.Fibre].bProtein ? 1.f : 0.f) * (1.f - (Y.Fibre2 >= 0 ? Y.Blend : 0.f))
			+ (Y.Fibre2 >= 0 && GFibres[Y.Fibre2].bProtein ? Y.Blend : 0.f);
		return P >= 0.5f;
	}

	/** Spins a prepared lot (and optionally a second for a blend). Care 0..1 sets evenness. */
	inline bool SpinYarn(const FFibreLot& A, const FFibreLot* B, float Blend, int32_t Weight, float Care, FYarn& Out)
	{
		if (!ReadyToSpin(A) || (B && !ReadyToSpin(*B))) { return false; }
		Out = FYarn();
		Out.Fibre = A.Fibre;
		Out.Fibre2 = B ? B->Fibre : -1;
		Out.Blend = B ? std::clamp(Blend, 0.f, 1.f) : 0.f;
		Out.Weight = std::clamp(Weight, 0, 2);
		Out.Colour = B ? Mix(GFibres[A.Fibre].Natural, GFibres[B->Fibre].Natural, Out.Blend) : GFibres[A.Fibre].Natural;
		Out.Colour2 = Out.Colour;
		Out.Effects = GFibres[A.Fibre].Effects | (B ? GFibres[B->Fibre].Effects : 0u);
		const float Prep = B ? A.Quality + (B->Quality - A.Quality) * Out.Blend : A.Quality;
		Out.Quality = std::clamp(Prep * (0.7f + 0.3f * std::clamp(Care, 0.f, 1.f)), 0.f, 1.f);
		return true;
	}

	// ---------------------------------------------------------------- dyeing

	enum EDye : int32_t
	{
		Madder, Indigo, Woad, Walnut, OnionSkin, Marigold, OakGall, Elderberry, Lichen, Ochre,
		Moonbloom, EmberCap, Shimmerwing, DyeCount
	};

	struct FDyeDef
	{
		const char* Id;
		const char* Name;
		/** Light each channel takes away at full strength (optical density); colour = fibre x 10^-(density). */
		FColour Absorb;
		/** How well it takes on animal and on plant fibre without a mordant, 0..1. */
		float ProteinAffinity, PlantAffinity;
		/** Vat dyes (indigo, woad) need no mordant and take on any fibre; mordants do nothing to them. */
		bool bVat;
		/** Best bath temperature in C; far above it the colour dulls and browns. */
		float BestTemp;
		/** 0..1: how well it resists light and washing. */
		float Fastness;
		uint32_t Effects;
		FColour Second;
		const char* Source;
		const char* Knowledge;
		int32_t Price;
	};

	const FDyeDef GDyes[DyeCount] =
	{
		{ "Madder", "Madder root", { 0.12f, 0.95f, 0.85f }, 0.75f, 0.35f, false, 70.f, 0.85f, NoEffect, {}, "Root of the madder plant, dug in its third year", "Textile.Dye.Madder", 40 },
		{ "Indigo", "Indigo", { 0.95f, 0.45f, 0.10f }, 0.80f, 0.80f, true, 50.f, 0.90f, NoEffect, {}, "Fermented leaves of the indigo plant", "Textile.Dye.Indigo", 90 },
		{ "Woad", "Woad", { 0.70f, 0.35f, 0.12f }, 0.70f, 0.70f, true, 50.f, 0.80f, NoEffect, {}, "Crushed and balled woad leaves", "Textile.Dye.Woad", 30 },
		{ "Walnut", "Walnut husks", { 0.45f, 0.60f, 0.75f }, 0.70f, 0.60f, false, 90.f, 0.90f, NoEffect, {}, "Green husks of fallen walnuts, left to rot", "Textile.Dye.Walnut", 10 },
		{ "OnionSkin", "Onion skins", { 0.05f, 0.30f, 0.85f }, 0.65f, 0.40f, false, 85.f, 0.65f, NoEffect, {}, "Dry outer skins of onions, saved from the kitchen", "Textile.Dye.OnionSkin", 5 },
		{ "Marigold", "Marigold", { 0.02f, 0.12f, 0.90f }, 0.60f, 0.35f, false, 80.f, 0.55f, NoEffect, {}, "Flower heads of the pot marigold", "Textile.Dye.Marigold", 15 },
		{ "OakGall", "Oak galls", { 0.30f, 0.32f, 0.35f }, 0.70f, 0.60f, false, 85.f, 0.90f, NoEffect, {}, "Galls the oak grows round a wasp's egg", "Textile.Dye.OakGall", 25 },
		{ "Elderberry", "Elderberries", { 0.40f, 0.85f, 0.25f }, 0.60f, 0.30f, false, 60.f, 0.30f, NoEffect, {}, "Ripe elderberries, crushed", "Textile.Dye.Elderberry", 10 },
		{ "Lichen", "Orchil lichen", { 0.25f, 0.80f, 0.20f }, 0.75f, 0.20f, false, 60.f, 0.45f, NoEffect, {}, "Rock lichen steeped for weeks in stale water", "Textile.Dye.Lichen", 20 },
		{ "Ochre", "Red ochre", { 0.10f, 0.45f, 0.65f }, 0.40f, 0.40f, false, 40.f, 0.95f, NoEffect, {}, "Earth coloured by iron, ground fine", "Textile.Dye.Ochre", 8 },
		{ "Moonbloom", "Moonbloom", { 0.15f, 0.05f, 0.02f }, 0.65f, 0.55f, false, 30.f, 0.70f, Luminous, { 0.70f, 0.85f, 1.0f }, "Pale flowers that bloom on moonlit cliffs", "Textile.Dye.Moonbloom", 160 },
		{ "EmberCap", "Ember-cap fungus", { 0.05f, 0.55f, 0.95f }, 0.70f, 0.50f, false, 95.f, 0.75f, ColourShift, { 0.85f, 0.15f, 0.08f }, "A fungus that grows warm on old charcoal burns", "Textile.Dye.EmberCap", 140 },
		{ "Shimmerwing", "Shimmerwing scales", { 0.30f, 0.10f, 0.30f }, 0.60f, 0.50f, false, 40.f, 0.80f, Iridescent, { 0.35f, 0.85f, 0.75f }, "Scales shed by shimmerwing moths, swept from their roosts", "Textile.Dye.Shimmerwing", 220 },
	};

	enum EMordant : int32_t { NoMordant, Alum, Iron, Copper, Tin, MordantCount };

	inline const char* MordantName(int32_t M)
	{
		static const char* const Names[MordantCount] = { "no mordant", "alum", "iron", "copper", "tin" };
		return M >= 0 && M < MordantCount ? Names[M] : "?";
	}

	const int32_t MaxBathDyes = 4;

	struct FDyeBath
	{
		int32_t Dye[MaxBathDyes] = { -1, -1, -1, -1 };
		/** Strength of each, 0..1 (how much dyestuff for the weight of fibre). */
		float Amount[MaxBathDyes] = {};
		int32_t Mordant = NoMordant;
		float Temperature = 80.f;
		float Minutes = 60.f;
	};

	/** How much of a dye a fibre takes up in this bath, 0..~1.6. */
	inline float Uptake(const FDyeDef& D, bool bProtein, const FDyeBath& Bath)
	{
		float A = bProtein ? D.ProteinAffinity : D.PlantAffinity;
		if (!D.bVat)
		{
			switch (Bath.Mordant)
			{
			case Alum: A *= 1.45f; break;
			case Iron: A *= 1.25f; break;
			case Copper: A *= 1.25f; break;
			case Tin: A *= 1.6f; break;
			default: break;
			}
		}
		// Too cold: slow to take. Too hot hurts protein fibres and dulls the colour (handled in Dye).
		const float T = Bath.Temperature;
		const float Heat = T < D.BestTemp ? std::clamp(0.25f + 0.75f * (T - 15.f) / std::max(D.BestTemp - 15.f, 1.f), 0.1f, 1.f) : 1.f;
		const float Time = 1.f - std::exp(-std::max(Bath.Minutes, 0.f) / 40.f);
		return A * Heat * Time;
	}

	/**
	 * Dyes a yarn in a bath. Colours combine the way dyes really do: each takes away its own part of the light,
	 * so overdyeing (calling this again) and mixing dyes in one bath both darken toward the combined colour.
	 */
	inline void Dye(FYarn& Y, const FDyeBath& Bath)
	{
		const bool bProtein = YarnIsProtein(Y);
		FColour Density{ 0.f, 0.f, 0.f };
		float Hottest = 0.f;
		for (int32_t I = 0; I < MaxBathDyes; ++I)
		{
			if (Bath.Dye[I] < 0 || Bath.Dye[I] >= DyeCount || Bath.Amount[I] <= 0.f) { continue; }
			const FDyeDef& D = GDyes[Bath.Dye[I]];
			const float K = std::clamp(Bath.Amount[I], 0.f, 1.f) * Uptake(D, bProtein, Bath) * (0.6f + 0.6f * FibreProp(Y, &FFibreDef::Softness));
			Density.R += D.Absorb.R * K; Density.G += D.Absorb.G * K; Density.B += D.Absorb.B * K;
			Hottest = std::max(Hottest, Bath.Temperature - D.BestTemp);
			if (D.Effects != NoEffect)
			{
				Y.Effects |= D.Effects;
				Y.Colour2 = D.Second;
			}
		}
		switch (Bath.Mordant)
		{
		case Iron:   // "saddens": greys and deepens every colour
			Density.R += 0.18f; Density.G += 0.16f; Density.B += 0.12f; break;
		case Copper: // greens: takes a little red and blue
			Density.R += 0.10f; Density.B += 0.06f; break;
		case Tin:    // brightens: the dye's weakest channel takes less
		{
			const float Mn = std::min(Density.R, std::min(Density.G, Density.B));
			Density.R -= 0.4f * Mn; Density.G -= 0.4f * Mn; Density.B -= 0.4f * Mn; break;
		}
		default: break;
		}
		if (Hottest > 12.f)   // overheated: browns and dulls
		{
			const float B = std::min((Hottest - 12.f) / 40.f, 0.5f);
			Density.B += 0.25f * B; Density.G += 0.1f * B;
		}
		Y.Colour = { Y.Colour.R * std::pow(10.f, -Density.R), Y.Colour.G * std::pow(10.f, -Density.G), Y.Colour.B * std::pow(10.f, -Density.B) };
		if (!(Y.Effects & (ColourShift | Luminous | Iridescent))) { Y.Colour2 = Y.Colour; }
	}

	/** Dyes only part of each skein (tied or waxed resist, or a second bath for the rest): a multicoloured yarn. */
	inline void DyeVariegated(FYarn& Y, const FDyeBath& First, const FDyeBath& Second)
	{
		FYarn A = Y, B = Y;
		Dye(A, First);
		Dye(B, Second);
		Y.Colour = A.Colour;
		Y.Colour2 = B.Colour;
		Y.Effects |= (A.Effects | B.Effects) | Variegated;
	}

	/** How lasting a bath's colour is on this yarn, 0..1 (fugitive berries fade; mordanted madder keeps). */
	inline float BathFastness(const FDyeBath& Bath)
	{
		float Sum = 0.f, W = 0.f;
		for (int32_t I = 0; I < MaxBathDyes; ++I)
		{
			if (Bath.Dye[I] < 0 || Bath.Amount[I] <= 0.f) { continue; }
			const FDyeDef& D = GDyes[Bath.Dye[I]];
			const float F = D.bVat || Bath.Mordant != NoMordant ? D.Fastness : D.Fastness * 0.6f;
			Sum += F * Bath.Amount[I];
			W += Bath.Amount[I];
		}
		return W > 0.f ? Sum / W : 1.f;
	}

	/** A short written recipe, as the grimoire records it. */
	inline std::string RecipeText(const FDyeBath& Bath)
	{
		std::string S;
		for (int32_t I = 0; I < MaxBathDyes; ++I)
		{
			if (Bath.Dye[I] < 0 || Bath.Amount[I] <= 0.f) { continue; }
			if (!S.empty()) { S += " + "; }
			S += GDyes[Bath.Dye[I]].Name;
			S += Bath.Amount[I] >= 0.66f ? " (strong)" : Bath.Amount[I] >= 0.33f ? " (moderate)" : " (light)";
		}
		if (S.empty()) { S = "plain water"; }
		S += ", ";
		S += MordantName(Bath.Mordant);
		S += ", " + std::to_string(static_cast<int>(Bath.Temperature + 0.5f)) + " C for " + std::to_string(static_cast<int>(Bath.Minutes + 0.5f)) + " min";
		return S;
	}

	// ---------------------------------------------------------------- motifs

	/** A decorative motif: a 16x16 grid of stitches/pixels. Built-in ones are drawn here; players draw their own. */
	struct FMotif
	{
		std::string Name;
		uint16_t Rows[16] = {};
		bool Get(int32_t X, int32_t Y) const { return X >= 0 && X < 16 && Y >= 0 && Y < 16 && ((Rows[Y] >> X) & 1u); }
		void Set(int32_t X, int32_t Y, bool bOn)
		{
			if (X < 0 || X >= 16 || Y < 0 || Y >= 16) { return; }
			if (bOn) { Rows[Y] = static_cast<uint16_t>(Rows[Y] | (1u << X)); }
			else { Rows[Y] = static_cast<uint16_t>(Rows[Y] & ~(1u << X)); }
		}
		int32_t Count() const
		{
			int32_t N = 0;
			for (int32_t Y = 0; Y < 16; ++Y) { for (int32_t X = 0; X < 16; ++X) { N += Get(X, Y) ? 1 : 0; } }
			return N;
		}
	};

	enum EBuiltinMotif : int32_t { MotifStars, MotifMoons, MotifFlowers, MotifVines, MotifLeaves, MotifStag, MotifOwl, MotifDiamonds, MotifChevrons, MotifKnot, MotifRunes, MotifSun, BuiltinMotifCount };

	inline const char* BuiltinMotifName(int32_t M)
	{
		static const char* const Names[BuiltinMotifCount] = { "Stars", "Moons", "Flowers", "Vines", "Leaves", "Stag", "Owl", "Diamonds", "Chevrons", "Knotwork", "Runes", "Sun" };
		return M >= 0 && M < BuiltinMotifCount ? Names[M] : "?";
	}

	inline FMotif BuiltinMotif(int32_t Which)
	{
		FMotif M;
		M.Name = BuiltinMotifName(Which);
		auto Disc = [&M](float CX, float CY, float R, bool bOn)
		{
			for (int32_t Y = 0; Y < 16; ++Y) { for (int32_t X = 0; X < 16; ++X) { if ((X + 0.5f - CX) * (X + 0.5f - CX) + (Y + 0.5f - CY) * (Y + 0.5f - CY) <= R * R) { M.Set(X, Y, bOn); } } }
		};
		auto Line = [&M](float X0, float Y0, float X1, float Y1)
		{
			const int32_t N = 24;
			for (int32_t I = 0; I <= N; ++I) { const float T = static_cast<float>(I) / N; M.Set(static_cast<int32_t>(X0 + (X1 - X0) * T), static_cast<int32_t>(Y0 + (Y1 - Y0) * T), true); }
		};
		switch (Which)
		{
		case MotifStars:
		{
			static const float Stars[3][3] = { { 4.f, 4.f, 2.f }, { 11.f, 9.f, 3.f }, { 5.f, 12.f, 1.5f } };
			for (const float* P : Stars)
			{
				Line(P[0] - P[2], P[1], P[0] + P[2], P[1]);
				Line(P[0], P[1] - P[2], P[0], P[1] + P[2]);
				Line(P[0] - P[2] * 0.6f, P[1] - P[2] * 0.6f, P[0] + P[2] * 0.6f, P[1] + P[2] * 0.6f);
				Line(P[0] - P[2] * 0.6f, P[1] + P[2] * 0.6f, P[0] + P[2] * 0.6f, P[1] - P[2] * 0.6f);
			}
			break;
		}
		case MotifMoons: Disc(8.f, 8.f, 6.f, true); Disc(10.5f, 6.5f, 5.f, false); M.Set(13, 12, true); M.Set(3, 3, true); break;
		case MotifFlowers:
			for (int32_t K = 0; K < 5; ++K) { const float A = K * 1.2566f; Disc(8.f + 3.5f * std::cos(A), 8.f + 3.5f * std::sin(A), 2.2f, true); }
			Disc(8.f, 8.f, 1.6f, false);
			break;
		case MotifVines:
			for (int32_t Y = 0; Y < 16; ++Y) { M.Set(8 + static_cast<int32_t>(std::lround(3.f * std::sin(Y * 0.785f))), Y, true); }
			Disc(4.f, 4.f, 1.6f, true); Disc(12.f, 12.f, 1.6f, true); Disc(12.5f, 3.f, 1.2f, true);
			break;
		case MotifLeaves:
			for (int32_t Y = 2; Y < 15; ++Y) { const float W = 4.5f * std::sin((Y - 2) / 12.f * 3.1416f); for (int32_t X = 0; X < 16; ++X) { if (std::fabs(X + 0.5f - 8.f) < W) { M.Set(X, Y, true); } } }
			Line(8.f, 1.f, 8.f, 15.f);
			for (int32_t Y = 3; Y < 14; ++Y) { M.Set(8, Y, false); }
			break;
		case MotifStag:
			Disc(8.f, 10.f, 3.f, true); Disc(8.f, 6.f, 1.8f, true);
			Line(7.f, 5.f, 3.f, 1.f); Line(9.f, 5.f, 13.f, 1.f); Line(5.f, 3.f, 3.f, 4.f); Line(11.f, 3.f, 13.f, 4.f);
			Line(6.f, 12.f, 6.f, 15.f); Line(10.f, 12.f, 10.f, 15.f);
			break;
		case MotifOwl:
			Disc(8.f, 9.f, 5.f, true); Disc(6.f, 7.f, 1.5f, false); Disc(10.f, 7.f, 1.5f, false); M.Set(4, 3, true); M.Set(11, 3, true); M.Set(8, 9, false);
			break;
		case MotifDiamonds:
			for (int32_t Y = 0; Y < 16; ++Y) { for (int32_t X = 0; X < 16; ++X) { const int32_t D = std::abs(X - 8) + std::abs(Y - 8); if (D == 6 || D == 3) { M.Set(X, Y, true); } } }
			break;
		case MotifChevrons:
			for (int32_t X = 0; X < 16; ++X) { const int32_t Y0 = std::abs(X - 8) / 2; M.Set(X, Y0 + 2, true); M.Set(X, Y0 + 7, true); M.Set(X, Y0 + 12, true); }
			break;
		case MotifKnot:
			for (int32_t I = 2; I < 14; ++I) { M.Set(I, 4, true); M.Set(I, 11, true); M.Set(4, I, true); M.Set(11, I, true); }
			M.Set(4, 7, false); M.Set(11, 8, false); M.Set(7, 11, false); M.Set(8, 4, false);
			break;
		case MotifRunes:
			Line(3.f, 2.f, 3.f, 14.f); Line(3.f, 2.f, 7.f, 6.f); Line(3.f, 8.f, 7.f, 4.f);
			Line(10.f, 2.f, 10.f, 14.f); Line(10.f, 8.f, 14.f, 4.f); Line(10.f, 8.f, 14.f, 12.f);
			break;
		case MotifSun:
			Disc(8.f, 8.f, 3.f, true);
			for (int32_t K = 0; K < 8; ++K) { const float A = K * 0.7854f; Line(8.f + 4.f * std::cos(A), 8.f + 4.f * std::sin(A), 8.f + 7.f * std::cos(A), 8.f + 7.f * std::sin(A)); }
			break;
		default: break;
		}
		return M;
	}

	// ---------------------------------------------------------------- weaving

	enum EWeave : int32_t { PlainWeave, Twill, Satin, Jacquard, Brocade, Damask, Tapestry, Spellweave, WeaveCount };

	struct FWeaveDef
	{
		const char* Id;
		const char* Name;
		/** Multipliers on the yarns' own qualities. */
		float Durability, Drape, Sheen, Warmth;
		/** Hours at the loom for a metre. */
		float Hours;
		/** Shows a motif in the cloth itself. */
		bool bPattern;
		/** Needs a magical fibre in the weft. */
		bool bNeedsMagic;
		const char* Knowledge;
	};

	const FWeaveDef GWeaves[WeaveCount] =
	{
		{ "Plain", "Plain weave", 1.00f, 0.80f, 0.85f, 1.00f, 2.0f, false, false, "Textile.Weave.Plain" },
		{ "Twill", "Twill", 1.15f, 1.00f, 1.00f, 1.05f, 2.6f, false, false, "Textile.Weave.Twill" },
		{ "Satin", "Satin", 0.75f, 1.25f, 1.60f, 0.95f, 3.5f, false, false, "Textile.Weave.Satin" },
		{ "Jacquard", "Figured weave", 1.00f, 1.00f, 1.10f, 1.00f, 5.0f, true, false, "Textile.Weave.Jacquard" },
		{ "Brocade", "Brocade", 0.95f, 0.70f, 1.40f, 1.10f, 7.0f, true, false, "Textile.Weave.Brocade" },
		{ "Damask", "Damask", 1.05f, 1.10f, 1.35f, 1.00f, 6.0f, true, false, "Textile.Weave.Damask" },
		{ "Tapestry", "Tapestry", 1.20f, 0.45f, 0.80f, 1.30f, 9.0f, true, false, "Textile.Weave.Tapestry" },
		{ "Spellweave", "Spellweave", 1.10f, 1.10f, 1.30f, 1.10f, 6.0f, true, true, "Textile.Weave.Spellweave" },
	};

	enum EDensity : int32_t { Loose, Standard, Dense };

	/** What the cloth is for decides nothing about it; the same fabric can become a robe, a curtain or a banner. */
	struct FFabric
	{
		int32_t Weave = PlainWeave;
		FYarn Warp, Weft;
		int32_t Density = Standard;
		/** Motif shown by the weave (-1 none; 0..BuiltinMotifCount-1 built in; 100+ the player's own, by index). */
		int32_t Motif = -1;
		float MotifScale = 1.f;
		float MotifAngle = 0.f;
		/** Colour of the figure (supplementary weft; gold or silver for brocade). */
		FColour Figure{ 0.80f, 0.62f, 0.25f };
		bool bMetallicFigure = false;
		float Metres = 1.f;
		float Quality = 1.f;
	};

	struct FFabricProps
	{
		float Weight;      // grams per square metre
		float Warmth;      // 0..1+
		float Softness;    // 0..1
		float Durability;  // 0..1+
		float Drape;       // 0 stiff .. 1+ fluid
		float Sheen;       // 0..1+
		float Magic;       // 0..1
		FColour Colour;    // how it reads from a distance
		uint32_t Effects;
	};

	inline FFabricProps FabricProps(const FFabric& F)
	{
		const FWeaveDef& W = GWeaves[std::clamp(F.Weave, 0, WeaveCount - 1)];
		const float Thick = 0.75f + 0.35f * static_cast<float>(F.Warp.Weight + F.Weft.Weight) * 0.5f;
		const float Pack = F.Density == Loose ? 0.8f : F.Density == EDensity::Dense ? 1.25f : 1.f;
		auto Avg = [&F](float FFibreDef::* M) { return 0.5f * (FibreProp(F.Warp, M) + FibreProp(F.Weft, M)); };
		FFabricProps P;
		P.Weight = (60.f + 260.f * Avg(&FFibreDef::Weight)) * Thick * Pack;
		P.Warmth = Avg(&FFibreDef::Warmth) * W.Warmth * Thick * (F.Density == Loose ? 0.85f : 1.f);
		P.Softness = std::clamp(Avg(&FFibreDef::Softness) * (F.Density == Dense ? 0.85f : 1.f), 0.f, 1.f);
		P.Durability = Avg(&FFibreDef::Durability) * W.Durability * Pack * (0.6f + 0.4f * F.Quality);
		P.Drape = std::clamp(W.Drape * (1.25f - 0.5f * Avg(&FFibreDef::Weight)) / Pack / Thick, 0.f, 1.5f);
		P.Sheen = Avg(&FFibreDef::Sheen) * W.Sheen;
		P.Magic = std::max(FibreProp(F.Warp, &FFibreDef::Magic), FibreProp(F.Weft, &FFibreDef::Magic)) * (F.Weave == Spellweave ? 1.f : 0.6f);
		// Twill and satin show the warp more than the weft.
		const float WarpShare = F.Weave == Satin ? 0.8f : F.Weave == Twill || F.Weave == Damask ? 0.65f : F.Weave == Tapestry ? 0.1f : 0.5f;
		P.Colour = Mix(F.Weft.Colour, F.Warp.Colour, WarpShare);
		P.Effects = F.Warp.Effects | F.Weft.Effects;
		return P;
	}

	/** Can these yarns make this weave? (Spellweave needs a magical fibre in the weft.) */
	inline bool CanWeave(int32_t Weave, const FYarn& Warp, const FYarn& Weft)
	{
		if (Weave < 0 || Weave >= WeaveCount) { return false; }
		if (GWeaves[Weave].bNeedsMagic && FibreProp(Weft, &FFibreDef::Magic) < 0.5f) { return false; }
		return true;
	}

	/** Weaves cloth. Care 0..1 sets evenness. Metres of cloth per pair of yarn hanks depends on yarn weight and density. */
	inline bool Weave(int32_t Weave, const FYarn& Warp, const FYarn& Weft, int32_t Density, int32_t Motif, float Care, FFabric& Out)
	{
		if (!CanWeave(Weave, Warp, Weft)) { return false; }
		Out = FFabric();
		Out.Weave = Weave;
		Out.Warp = Warp;
		Out.Weft = Weft;
		Out.Density = std::clamp(Density, 0, 2);
		Out.Motif = GWeaves[Weave].bPattern ? Motif : -1;
		Out.Metres = std::max(0.5f, 2.5f - 0.5f * static_cast<float>(Warp.Weight + Weft.Weight) * 0.5f - 0.4f * static_cast<float>(Out.Density - 1));
		Out.Quality = std::clamp(0.5f * (Warp.Quality + Weft.Quality) * (0.7f + 0.3f * std::clamp(Care, 0.f, 1.f)), 0.f, 1.f);
		return true;
	}

	// ---------------------------------------------------------------- sewing patterns and garments

	/** Where a garment is worn. Several layers can be worn at once; each slot holds one garment. */
	enum ESlot : int32_t { SlotHead, SlotNeck, SlotUnder, SlotBody, SlotOuter, SlotCloak, SlotHands, SlotWaist, SlotLegs, SlotFeet, SlotBag, SlotCount };

	inline const char* SlotName(int32_t S)
	{
		static const char* const Names[SlotCount] = { "Head", "Neck", "Shirt", "Tunic or dress", "Robe or coat", "Cloak", "Hands", "Belt", "Legs", "Feet", "Bag" };
		return S >= 0 && S < SlotCount ? Names[S] : "?";
	}

	/** Techniques a sewing pattern calls for. Each is a knowledge topic (Textile.Sew.*). */
	enum ETechnique : uint32_t
	{
		Measure = 1, Draft = 2, Cut = 4, Seams = 8, Hem = 16, Sleeves = 32, Hood = 64, Lining = 128,
		Pleats = 256, Gather = 512, Collar = 1024, Fasteners = 2048, Blocking = 4096, Leatherwork = 8192,
	};
	const int32_t TechniqueCount = 14;

	inline const char* TechniqueTopic(int32_t Bit)
	{
		static const char* const Ids[TechniqueCount] = { "Textile.Sew.Measure", "Textile.Sew.Draft", "Textile.Sew.Cut", "Textile.Sew.Seams", "Textile.Sew.Hem",
			"Textile.Sew.Sleeves", "Textile.Sew.Hood", "Textile.Sew.Lining", "Textile.Sew.Pleats", "Textile.Sew.Gather", "Textile.Sew.Collar",
			"Textile.Sew.Fasteners", "Textile.Sew.Blocking", "Textile.Sew.Leather" };
		return Bit >= 0 && Bit < TechniqueCount ? Ids[Bit] : "";
	}

	const int32_t MaxParams = 6;

	/** One measurement the wearer or designer can change; drives a morph target of the same name on the garment mesh. */
	struct FParamDef
	{
		const char* Name;
		/** Morph target on the garment mesh (0..1 maps Min..Max of the morph). Empty: changes only the cloth needed. */
		const char* Morph;
		float Default;
		/** Extra metres of cloth at 1 compared with 0. */
		float Metres;
	};

	enum EPattern : int32_t
	{
		CeremonialRobe, TravelRobe, PointedHat, WideBrimHat, Cloak, Tunic, Trousers, Dress, Waistcoat, Boots, Belt, Satchel, Gloves, Shawl, Undershirt, ElvenGown,
		// A named wizard's own pieces (made for him, painted, never sewn or sold): new ones go here, before PatternCount (saves keep the numbers).
		AshroadRobes, AshroadHat, AshroadBoots, PatternCount
	};

	struct FPatternDef
	{
		const char* Id;
		const char* Name;
		int32_t Slot;
		/** Unreal mesh: /Game/ArcaneRealms/Characters/Garments/SKM_Garment_<Mesh>; a named wizard's own piece: /Game/ArcaneRealms/Characters/Wizards/<Wearer>/SKM_<Mesh>. */
		const char* Mesh;
		float Metres;
		uint32_t Techniques;
		float Hours;
		FParamDef Params[MaxParams];
		/** Knowledge topic for the pattern itself (discoverable in books, from tailors, by studying a garment). */
		const char* Knowledge;
		/** Leather goods use hides, not woven cloth. */
		bool bLeather;
		/** Part of everyone's first wardrobe: a person always knows how their own shirt is made. */
		bool bCommon;
		/** Empty for everyone's patterns. Else the named wizard the piece was made for: his own painted mesh, worn and swapped like any
		 *  garment, but never cut at the sewing table, dyed by the cloth material, sold or put in the boutique. */
		const char* Wearer;
	};

	const FPatternDef GPatterns[PatternCount] =
	{
		{ "CeremonialRobe", "Ceremonial robe", SlotOuter, "Robe", 4.5f, Measure | Draft | Cut | Seams | Hem | Sleeves | Collar | Lining, 16.f,
			{ { "Length", "Length", 1.0f, 1.2f }, { "Sleeve width", "SleeveWidth", 0.6f, 0.9f }, { "Sleeve length", "SleeveLength", 0.5f, 0.4f },
			  { "Fullness", "Fullness", 0.5f, 1.2f }, { "Open front", "OpenFront", 0.0f, 0.f }, { "Collar", "Collar", 0.4f, 0.1f } },
			"Textile.Pattern.CeremonialRobe", false, false, "" },
		{ "TravelRobe", "Hooded travelling robe", SlotOuter, "TravelRobe", 3.6f, Measure | Draft | Cut | Seams | Hem | Sleeves | Hood, 12.f,
			{ { "Length", "Length", 0.4f, 1.0f }, { "Sleeve width", "SleeveWidth", 0.5f, 0.8f }, { "Sleeve length", "SleeveLength", 0.5f, 0.4f },
			  { "Hood size", "HoodSize", 0.5f, 0.5f }, { "Hood up", "HoodUp", 0.0f, 0.f }, { "Fullness", "Fullness", 0.4f, 0.9f } },
			"Textile.Pattern.TravelRobe", false, false, "" },
		{ "PointedHat", "Pointed wizard hat", SlotHead, "PointedHat", 0.9f, Measure | Draft | Cut | Seams | Blocking, 5.f,
			{ { "Height", "Height", 0.5f, 0.3f }, { "Brim width", "BrimWidth", 0.5f, 0.4f }, { "Droop", "Droop", 0.4f, 0.f },
			  { "Crumple", "Crumple", 0.4f, 0.f }, { "Brim tilt", "BrimTilt", 0.3f, 0.f }, {} },
			"Textile.Pattern.PointedHat", false, false, "" },
		{ "WideBrimHat", "Wide-brimmed witch hat", SlotHead, "WideBrimHat", 1.1f, Measure | Draft | Cut | Seams | Blocking, 6.f,
			{ { "Height", "Height", 0.5f, 0.3f }, { "Brim width", "BrimWidth", 0.7f, 0.6f }, { "Droop", "Droop", 0.2f, 0.f }, { "Crumple", "Crumple", 0.2f, 0.f }, {}, {} },
			"Textile.Pattern.WideBrimHat", false, false, "" },
		{ "Cloak", "Hooded cloak", SlotCloak, "Cloak", 4.0f, Measure | Draft | Cut | Seams | Hem | Hood | Fasteners, 10.f,
			{ { "Length", "Length", 0.8f, 1.5f }, { "Hood size", "HoodSize", 0.5f, 0.5f }, { "Hood up", "HoodUp", 0.0f, 0.f },
			  { "Fullness", "Fullness", 0.5f, 1.4f }, { "Capelet", "Capelet", 0.0f, -2.f }, {} },
			"Textile.Pattern.Cloak", false, false, "" },
		{ "Tunic", "Layered tunic", SlotBody, "Tunic", 2.2f, Measure | Draft | Cut | Seams | Hem | Sleeves | Collar, 8.f,
			{ { "Length", "Length", 0.4f, 0.8f }, { "Sleeve length", "SleeveLength", 0.9f, 0.4f }, { "Neckline", "Neckline", 0.3f, 0.f }, { "Fullness", "Fullness", 0.3f, 0.5f }, {}, {} },
			"Textile.Pattern.Tunic", false, true, "" },
		{ "Trousers", "Trousers", SlotLegs, "Trousers", 1.8f, Measure | Draft | Cut | Seams | Hem, 6.f,
			{ { "Width", "Width", 0.4f, 0.6f }, { "Gathered cuffs", "Gathered", 0.0f, 0.f }, {}, {}, {}, {} },
			"Textile.Pattern.Trousers", false, true, "" },
		{ "Dress", "Long dress", SlotBody, "Dress", 4.0f, Measure | Draft | Cut | Seams | Hem | Sleeves | Gather | Pleats, 14.f,
			{ { "Length", "Length", 1.0f, 1.0f }, { "Sleeve length", "SleeveLength", 0.8f, 0.5f }, { "Sleeve width", "SleeveWidth", 0.6f, 0.8f },
			  { "Waistline", "Waistline", 0.5f, 0.f }, { "Fullness", "Fullness", 0.6f, 1.5f }, { "Neckline", "Neckline", 0.4f, 0.f } },
			"Textile.Pattern.Dress", false, false, "" },
		{ "Waistcoat", "Waistcoat or corset", SlotBody, "Waistcoat", 1.2f, Measure | Draft | Cut | Seams | Lining | Fasteners, 9.f,
			{ { "Length", "Length", 0.4f, 0.3f }, { "Fitted", "Fitted", 0.5f, 0.f }, { "Neckline", "Neckline", 0.4f, 0.f }, {}, {}, {} },
			"Textile.Pattern.Waistcoat", false, false, "" },
		{ "Boots", "Leather boots", SlotFeet, "Boots", 0.6f, Measure | Cut | Leatherwork, 10.f,
			{ { "Height", "Height", 0.5f, 0.3f }, { "Cuff", "Cuff", 0.3f, 0.1f }, {}, {}, {}, {} },
			"Textile.Pattern.Boots", true, true, "" },
		{ "Belt", "Leather belt", SlotWaist, "Belt", 0.2f, Cut | Leatherwork | Fasteners, 2.f,
			{ { "Width", "Width", 0.5f, 0.1f }, { "Pouches", "Pouches", 0.5f, 0.1f }, {}, {}, {}, {} },
			"Textile.Pattern.Belt", true, true, "" },
		{ "Satchel", "Spellbook satchel", SlotBag, "Satchel", 0.5f, Cut | Leatherwork | Fasteners, 6.f,
			{ { "Size", "Size", 0.5f, 0.3f }, {}, {}, {}, {}, {} }, "Textile.Pattern.Satchel", true, false, "" },
		{ "Gloves", "Gloves", SlotHands, "Gloves", 0.2f, Measure | Cut | Seams | Leatherwork, 5.f,
			{ { "Cuff length", "CuffLength", 0.3f, 0.1f }, {}, {}, {}, {}, {} }, "Textile.Pattern.Gloves", true, false, "" },
		{ "Shawl", "Shawl or scarf", SlotNeck, "Shawl", 1.2f, Cut | Hem, 3.f,
			{ { "Length", "Length", 0.5f, 0.6f }, { "Wrapped", "Wrapped", 0.5f, 0.f }, {}, {}, {}, {} }, "Textile.Pattern.Shawl", false, false, "" },
		{ "Undershirt", "Linen undershirt", SlotUnder, "Undershirt", 1.6f, Measure | Cut | Seams | Hem | Sleeves, 5.f,
			{ { "Sleeve length", "SleeveLength", 0.9f, 0.3f }, {}, {}, {}, {}, {} }, "Textile.Pattern.Undershirt", false, true, "" },
		{ "ElvenGown", "Elven gown", SlotBody, "ElvenGown", 5.0f, Measure | Draft | Cut | Seams | Hem | Sleeves | Gather, 18.f,
			{ { "Length", "Length", 1.0f, 1.0f }, { "Sleeve length", "SleeveLength", 1.0f, 0.4f }, { "Trailing sleeves", "Trail", 0.7f, 0.8f },
			  { "Sleeve width", "SleeveWidth", 0.4f, 0.5f }, { "Fullness", "Fullness", 0.5f, 1.5f }, {} },
			"Textile.Pattern.ElvenGown", false, false, "" },
		// Ashroad's own, generated from his sheet (docs/TEXTILES.md): one size, no cut to change; the knowledge a study of them gives is the
		// nearest everyday pattern's.
		{ "AshroadRobes", "Ashroad's mantle and robes", SlotOuter, "Ashroad_Robes", 6.0f, Measure | Draft | Cut | Seams | Hem | Sleeves | Lining, 20.f,
			{ { "Fit", "", 0.5f, 0.f }, {}, {}, {}, {}, {} }, "Textile.Pattern.TravelRobe", false, false, "Ashroad" },
		{ "AshroadHat", "Ashroad's hat", SlotHead, "Ashroad_OHat", 0.9f, Measure | Draft | Cut | Seams | Blocking, 5.f,
			{ { "Fit", "", 0.5f, 0.f }, {}, {}, {}, {}, {} }, "Textile.Pattern.PointedHat", false, false, "Ashroad" },
		{ "AshroadBoots", "Ashroad's boots", SlotFeet, "Ashroad_OBoots", 0.6f, Measure | Cut | Leatherwork, 10.f,
			{ { "Fit", "", 0.5f, 0.f }, {}, {}, {}, {}, {} }, "Textile.Pattern.Boots", true, true, "Ashroad" },
	};

	inline int32_t FindPattern(const char* Id)
	{
		for (int32_t I = 0; I < PatternCount; ++I) { if (std::strcmp(GPatterns[I].Id, Id) == 0) { return I; } }
		return -1;
	}

	/** A named wizard's own piece (made for him; not sewn, dyed or sold). */
	inline bool IsOwnPiece(int32_t Pattern)
	{
		return Pattern >= 0 && Pattern < PatternCount && GPatterns[Pattern].Wearer && GPatterns[Pattern].Wearer[0] != 0;
	}

	inline int32_t NumParams(int32_t Pattern)
	{
		int32_t N = 0;
		while (N < MaxParams && GPatterns[Pattern].Params[N].Name) { ++N; }
		return N;
	}

	/** Cloth a pattern needs at these measurements. */
	inline float MetresNeeded(int32_t Pattern, const float* Params)
	{
		const FPatternDef& P = GPatterns[Pattern];
		float M = P.Metres;
		for (int32_t I = 0; I < NumParams(Pattern); ++I) { M += P.Params[I].Metres * (Params[I] - P.Params[I].Default); }
		return std::max(0.1f, M);
	}

	// ---------------------------------------------------------------- embroidery and enchantment

	enum EPlacement : int32_t { AtCollar, AtCuffs, AtHem, AtFront, AtBack, AtBand, AtAllOver, PlacementCount };

	inline const char* PlacementName(int32_t P)
	{
		static const char* const Names[PlacementCount] = { "collar", "cuffs", "hem", "front", "back", "hat band", "all over" };
		return P >= 0 && P < PlacementCount ? Names[P] : "?";
	}

	enum EThread : int32_t { WoolThread, SilkThread, GoldThread, SilverThread, Beads, Gemstones, Lace, ThreadCount };

	inline const char* ThreadName(int32_t T)
	{
		static const char* const Names[ThreadCount] = { "wool", "silk", "gold thread", "silver thread", "beads", "gemstones", "lace" };
		return T >= 0 && T < ThreadCount ? Names[T] : "?";
	}

	/** Bits per placement for the materials. */
	inline int32_t ThreadCost(int32_t T)
	{
		static const int32_t Cost[ThreadCount] = { 20, 80, 600, 400, 150, 1200, 250 };
		return T >= 0 && T < ThreadCount ? Cost[T] : 0;
	}

	struct FEmbroidery
	{
		int32_t Motif = MotifStars;
		int32_t Placement = AtHem;
		int32_t Thread = SilkThread;
		FColour Colour{ 0.85f, 0.75f, 0.45f };
		float Scale = 1.f;
		/** Runes stitched with understanding protect; anything else is ornament. */
		bool bWarding = false;
	};

	enum EEnchantment : uint32_t
	{
		SelfCleaning = 1, Waterproof = 2, TemperateWeave = 4, FireWard = 8, ColourChanging = 16, MoonGlow = 32,
		Camouflage = 64, DeepPockets = 128, SelfMending = 256, Featherlight = 512, WardingRunes = 1024, ManaSense = 2048,
	};
	const int32_t EnchantmentCount = 12;

	struct FEnchantmentDef
	{
		const char* Id;
		const char* Name;
		const char* Knowledge;
		/** What the cloth must already hold for the enchantment to take (fibre magic, an effect, warding runes...). */
		float MinMagic;
		const char* Needs;
		int32_t Price;
	};

	const FEnchantmentDef GEnchantments[EnchantmentCount] =
	{
		{ "SelfCleaning", "Self-cleaning", "Textile.Enchant.SelfCleaning", 0.1f, "", 400 },
		{ "Waterproof", "Rain-shedding", "Textile.Enchant.Waterproof", 0.1f, "", 350 },
		{ "Temperate", "Temperate weave", "Textile.Enchant.Temperate", 0.2f, "", 600 },
		{ "FireWard", "Fire-warded", "Textile.Enchant.FireWard", 0.3f, "", 800 },
		{ "ColourChanging", "Colour-changing", "Textile.Enchant.ColourChanging", 0.3f, "a colour-shifting dye", 700 },
		{ "MoonGlow", "Moonlit glow", "Textile.Enchant.MoonGlow", 0.3f, "a luminous fibre or dye", 650 },
		{ "Camouflage", "Woodland camouflage", "Textile.Enchant.Camouflage", 0.4f, "", 900 },
		{ "DeepPockets", "Deep pockets", "Textile.Enchant.DeepPockets", 0.4f, "", 1100 },
		{ "SelfMending", "Self-mending", "Textile.Enchant.SelfMending", 0.3f, "", 750 },
		{ "Featherlight", "Featherlight", "Textile.Enchant.Featherlight", 0.5f, "", 1000 },
		{ "WardingRunes", "Warding runes", "Textile.Enchant.Warding", 0.2f, "runes stitched with understanding", 1200 },
		{ "ManaSense", "Mana-sensing", "Textile.Enchant.ManaSense", 0.5f, "", 1300 },
	};

	inline int32_t EnchantIndex(uint32_t Flag)
	{
		for (int32_t I = 0; I < EnchantmentCount; ++I) { if ((1u << I) == Flag) { return I; } }
		return -1;
	}

	/** One garment, as it exists in the world: what it is cut as, from what, by whom, and how it is decorated. */
	struct FGarment
	{
		int32_t Pattern = Tunic;
		float Params[MaxParams] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
		FFabric Main;
		bool bLined = false;
		FFabric Lining;
		/** Trim along edges: 0 none, 1 cloth band in TrimColour, 2 braid, 3 gold or silver band. */
		int32_t Trim = 0;
		FColour TrimColour{ 0.75f, 0.62f, 0.35f };
		std::vector<FEmbroidery> Embroidery;
		/** 0 none, 1 buttons, 2 clasp, 3 brooch, 4 ties. */
		int32_t Fastener = 0;
		uint32_t Enchantments = 0;
		float Quality = 1.f;
		/** Wear 0 (new) .. 1 (in rags); mended back by hand or by self-mending. */
		float Wear = 0.f;
		std::string Name;
		std::string Maker;
		std::string Design;
	};

	inline void DefaultParams(int32_t Pattern, float* Params)
	{
		for (int32_t I = 0; I < MaxParams; ++I) { Params[I] = I < NumParams(Pattern) ? GPatterns[Pattern].Params[I].Default : 0.f; }
	}

	/** Can this garment take this enchantment? Returns a reason when not (empty when it can). */
	inline std::string EnchantBlocker(const FGarment& G, uint32_t Flag)
	{
		const int32_t E = EnchantIndex(Flag);
		if (E < 0) { return "no such enchantment"; }
		const FFabricProps P = FabricProps(G.Main);
		if (P.Magic + 0.05f < GEnchantments[E].MinMagic) { return "the cloth will not hold it: weave in a more magical fibre"; }
		if (Flag == ColourChanging && !(P.Effects & ColourShift)) { return std::string("it needs ") + GEnchantments[E].Needs; }
		if (Flag == MoonGlow && !(P.Effects & Luminous)) { return std::string("it needs ") + GEnchantments[E].Needs; }
		if (Flag == WardingRunes)
		{
			bool bRunes = false;
			for (const FEmbroidery& Em : G.Embroidery) { bRunes = bRunes || (Em.Motif == MotifRunes && Em.bWarding); }
			if (!bRunes) { return std::string("it needs ") + GEnchantments[E].Needs; }
		}
		return std::string();
	}

	struct FGarmentProps
	{
		float Warmth, Weight, Protection, WaterResist, Beauty;
		/** Bits: a fair price for it at an ordinary market. */
		int32_t Value;
	};

	inline FGarmentProps GarmentProps(const FGarment& G)
	{
		const FPatternDef& P = GPatterns[G.Pattern];
		const FFabricProps M = FabricProps(G.Main);
		const float Metres = MetresNeeded(G.Pattern, G.Params);
		FGarmentProps R;
		R.Weight = M.Weight * Metres * 1.4f / 1000.f * (G.Enchantments & Featherlight ? 0.1f : 1.f);
		R.Warmth = M.Warmth * std::min(Metres / 3.f, 1.5f) + (G.bLined ? FabricProps(G.Lining).Warmth * 0.4f : 0.f);
		R.Protection = M.Durability * 0.3f + (G.Enchantments & WardingRunes ? 0.5f : 0.f) + (G.Enchantments & FireWard ? 0.2f : 0.f);
		R.WaterResist = (G.Enchantments & Waterproof) ? 1.f : std::clamp(0.2f + 0.5f * FibreProp(G.Main.Warp, &FFibreDef::Weight) * (G.Main.Density == Dense ? 1.3f : 1.f), 0.f, 0.8f);
		R.Beauty = std::clamp(0.3f * G.Quality + 0.2f * M.Sheen + 0.12f * static_cast<float>(G.Embroidery.size()) + 0.08f * static_cast<float>(G.Trim)
			+ (G.Main.Motif >= 0 ? 0.1f : 0.f) + (M.Effects != NoEffect ? 0.15f : 0.f), 0.f, 1.f);
		// Materials: two hanks of yarn per pass of cloth, priced by fibre; plus labour at a skilled day's wage.
		const float FibreCost = 0.5f * (GFibres[G.Main.Warp.Fibre].Price + GFibres[G.Main.Weft.Fibre].Price);
		const float ClothCost = FibreCost * 2.2f * Metres / std::max(G.Main.Metres, 0.5f) + GWeaves[G.Main.Weave].Hours * Metres * 30.f;
		float Value = ClothCost + P.Hours * 40.f + (G.bLined ? ClothCost * 0.5f : 0.f) + 120.f * static_cast<float>(G.Trim);
		for (const FEmbroidery& E : G.Embroidery) { Value += ThreadCost(E.Thread) * (E.Placement == AtAllOver ? 4.f : 1.f) + 150.f; }
		for (int32_t I = 0; I < EnchantmentCount; ++I) { if (G.Enchantments & (1u << I)) { Value += static_cast<float>(GEnchantments[I].Price); } }
		Value *= (0.55f + 0.6f * G.Quality) * (1.f - 0.7f * std::clamp(G.Wear, 0.f, 1.f));
		R.Value = static_cast<int32_t>(std::max(10.f, Value));
		return R;
	}

	/** Stitches a garment from cloth. Care 0..1 sets the quality of the seams. Returns false if there is not enough cloth. */
	inline bool Sew(int32_t Pattern, const float* Params, const FFabric& Main, float Care, FGarment& Out, float* LeftoverMetres = nullptr)
	{
		if (Pattern < 0 || Pattern >= PatternCount) { return false; }
		const float Need = MetresNeeded(Pattern, Params);
		if (!GPatterns[Pattern].bLeather && Main.Metres + 1e-3f < Need) { return false; }
		Out = FGarment();
		Out.Pattern = Pattern;
		for (int32_t I = 0; I < MaxParams; ++I) { Out.Params[I] = Params[I]; }
		Out.Main = Main;
		Out.Quality = std::clamp(Main.Quality * (0.65f + 0.35f * std::clamp(Care, 0.f, 1.f)), 0.f, 1.f);
		Out.Name = GPatterns[Pattern].Name;
		if (LeftoverMetres) { *LeftoverMetres = GPatterns[Pattern].bLeather ? Main.Metres : Main.Metres - Need; }
		return true;
	}

	/** Mends wear by hand (or by itself if self-mending). */
	inline void Mend(FGarment& G, float Care) { G.Wear = std::max(0.f, G.Wear - (0.3f + 0.5f * std::clamp(Care, 0.f, 1.f))); }

	// ---------------------------------------------------------------- fashion: taste and the shop

	/** What a person or a place likes to wear. Built from personality, culture, work, climate and wealth. */
	struct FTaste
	{
		float Hue = -1.f;          // favourite hue in degrees, -1 for none
		float Brightness = 0.5f;   // 0 sober .. 1 vivid
		float Warmth = 0.5f;       // how much warmth they need (climate)
		float Ornament = 0.5f;     // 0 plain .. 1 richly decorated
		float Wealth = 0.5f;       // 0 poor .. 1 rich: what they can pay
		float Novelty = 0.3f;      // 0 traditional .. 1 follows new designs
	};

	/** How much someone with this taste wants this garment, 0..1. Everyone can wear everything; taste only weighs. */
	inline float Appeal(const FTaste& T, const FGarment& G)
	{
		const FFabricProps F = FabricProps(G.Main);
		const FGarmentProps P = GarmentProps(G);
		float A = 0.4f;
		const float H = Hue(F.Colour);
		if (T.Hue >= 0.f && H >= 0.f)
		{
			float D = std::fabs(H - T.Hue);
			D = std::min(D, 360.f - D);
			A += 0.25f * (1.f - D / 180.f) - 0.08f;
		}
		const float Vivid = std::clamp((std::max(F.Colour.R, std::max(F.Colour.G, F.Colour.B)) - std::min(F.Colour.R, std::min(F.Colour.G, F.Colour.B))) * 1.6f, 0.f, 1.f);
		A += 0.15f * (1.f - std::fabs(Vivid - T.Brightness));
		A += 0.25f * (1.f - std::fabs(std::min(P.Warmth, 1.f) - T.Warmth));
		A += 0.15f * (1.f - std::fabs(P.Beauty - T.Ornament));
		return std::clamp(A, 0.f, 1.f);
	}

	/** One kind of thing a shop keeps: a garment design, a cloth, yarn or dye. */
	struct FShopLine
	{
		FGarment Item;            // for cloth/yarn/dye lines the garment's fabric and name describe it
		int32_t Kind = 0;         // 0 garment, 1 cloth (per metre), 2 yarn (per hank), 3 dye (per measure), 4 raw fibre
		int32_t Index = 0;        // dye or fibre index for kinds 3 and 4
		int32_t Stock = 0;
		int32_t Target = 3;
		int32_t BaseValue = 100;
		float Price = 100.f;
		/** Smoothed units sold per day. */
		float Sold = 0.f;
		/** Made by the player and sold to the shop. */
		bool bPlayerMade = false;
	};

	struct FShop
	{
		std::vector<FShopLine> Lines;
		int64_t Money = 20000;
		/** Garments the shop's own tailors can finish in a day. */
		float TailorHours = 16.f;
		float Progress = 0.f;
		FTaste Taste;              // what the shop's customers like (the region's tradition)
		int32_t Day = 0;
		uint32_t Seed = 12345;
		int64_t Earned = 0, Spent = 0;
	};

	inline uint32_t NextRandom(uint32_t& S) { S = S * 1664525u + 1013904223u; return S >> 8; }
	inline float Random01(uint32_t& S) { return static_cast<float>(NextRandom(S) & 0xFFFF) / 65535.f; }

	/** The shop's asking price: dear when scarce, cheap when it has too many, nudged by what sells. */
	inline float AskingPrice(const FShopLine& L)
	{
		const float Scarcity = std::pow((static_cast<float>(L.Target) + 1.f) / (static_cast<float>(L.Stock) + 1.f), 0.35f);
		const float Demand = 1.f + 0.15f * std::clamp(L.Sold - 0.5f, -1.f, 2.f);
		return static_cast<float>(L.BaseValue) * std::clamp(Scarcity * Demand, 0.6f, 2.2f);
	}

	/** What the shop will pay for one more of something (it needs to sell at a profit). 0 when it does not want it. */
	inline int32_t OfferPrice(const FShop& S, const FShopLine& L)
	{
		if (L.Stock >= 2 * L.Target + 2) { return 0; }
		const int32_t Offer = static_cast<int32_t>(0.6f * AskingPrice(L));
		return Offer <= S.Money ? Offer : 0;
	}

	inline FShopLine MakeGarmentLine(const FGarment& G, int32_t Stock, int32_t Target)
	{
		FShopLine L;
		L.Item = G;
		L.Kind = 0;
		L.Stock = Stock;
		L.Target = Target;
		L.BaseValue = GarmentProps(G).Value;
		L.Price = AskingPrice(L);
		return L;
	}

	/** The player buys one of a line. Money moves from Purse to the shop; nothing is created or lost. */
	inline bool Buy(FShop& S, int32_t Line, int64_t& Purse, int32_t* PricePaid = nullptr)
	{
		if (Line < 0 || Line >= static_cast<int32_t>(S.Lines.size())) { return false; }
		FShopLine& L = S.Lines[Line];
		const int32_t Price = static_cast<int32_t>(AskingPrice(L) + 0.5f);
		if (L.Stock <= 0 || Purse < Price) { return false; }
		Purse -= Price;
		S.Money += Price;
		S.Earned += Price;
		--L.Stock;
		L.Sold += 0.3f;
		L.Price = AskingPrice(L);
		if (PricePaid) { *PricePaid = Price; }
		return true;
	}

	/** The player sells a garment they made to the shop. Adds or extends a line. Returns the price paid (0 if refused). */
	inline int32_t SellGarment(FShop& S, const FGarment& G, int64_t& Purse)
	{
		// A named wizard's own clothes were made for him: no shop wants them.
		if (IsOwnPiece(G.Pattern)) { return 0; }
		int32_t Line = -1;
		for (int32_t I = 0; I < static_cast<int32_t>(S.Lines.size()); ++I)
		{
			const FShopLine& L = S.Lines[I];
			if (L.Kind == 0 && L.Item.Pattern == G.Pattern && L.Item.Design == G.Design && L.Item.Maker == G.Maker && ColourDistance(FabricProps(L.Item.Main).Colour, FabricProps(G.Main).Colour) < 0.05f)
			{
				Line = I;
				break;
			}
		}
		FShopLine Probe = Line >= 0 ? S.Lines[Line] : MakeGarmentLine(G, 0, 2);
		Probe.BaseValue = GarmentProps(G).Value;
		// A design the shop's customers like is worth more to it.
		const float Like = 0.75f + 0.5f * Appeal(S.Taste, G);
		const int32_t Price = static_cast<int32_t>(OfferPrice(S, Probe) * Like);
		if (Price <= 0 || Price > S.Money) { return 0; }
		S.Money -= Price;
		S.Spent += Price;
		Purse += Price;
		if (Line >= 0) { ++S.Lines[Line].Stock; }
		else
		{
			Probe.Stock = 1;
			Probe.bPlayerMade = true;
			S.Lines.push_back(Probe);
		}
		return Price;
	}

	/**
	 * One day of the shop's life: customers come in and buy what appeals to them at the price asked; the tailors
	 * make more of whatever is short, buying cloth for it (money leaves the shop to its suppliers); prices follow.
	 */
	inline void StepShopDay(FShop& S, int32_t Customers = 8)
	{
		++S.Day;
		for (FShopLine& L : S.Lines) { L.Sold *= 0.85f; }
		for (int32_t C = 0; C < Customers; ++C)
		{
			FTaste T = S.Taste;
			T.Hue = T.Hue < 0.f ? -1.f : std::fmod(T.Hue + (Random01(S.Seed) - 0.5f) * 90.f + 360.f, 360.f);
			T.Wealth = std::clamp(T.Wealth + (Random01(S.Seed) - 0.5f) * 0.6f, 0.f, 1.f);
			const float Budget = 200.f + 6000.f * T.Wealth * T.Wealth;
			int32_t Best = -1;
			float BestScore = 0.45f;
			for (int32_t I = 0; I < static_cast<int32_t>(S.Lines.size()); ++I)
			{
				const FShopLine& L = S.Lines[I];
				if (L.Stock <= 0 || L.Kind != 0 || AskingPrice(L) > Budget) { continue; }
				const float Score = Appeal(T, L.Item) * (0.8f + 0.4f * Random01(S.Seed)) * (L.bPlayerMade ? 1.f + 0.3f * T.Novelty : 1.f);
				if (Score > BestScore) { BestScore = Score; Best = I; }
			}
			if (Best >= 0)
			{
				FShopLine& L = S.Lines[Best];
				const int32_t Price = static_cast<int32_t>(AskingPrice(L) + 0.5f);
				--L.Stock;
				L.Sold += 1.f;
				S.Money += Price;
				S.Earned += Price;
			}
		}
		// Production: the tailors work on the most needed line of the shop's own designs.
		S.Progress += S.TailorHours;
		for (int32_t Guard = 0; Guard < 8; ++Guard)
		{
			int32_t Need = -1;
			float Worst = 1.f;
			for (int32_t I = 0; I < static_cast<int32_t>(S.Lines.size()); ++I)
			{
				const FShopLine& L = S.Lines[I];
				if (L.Kind != 0 || L.bPlayerMade || L.Target <= 0) { continue; }
				const float Fill = static_cast<float>(L.Stock) / static_cast<float>(L.Target);
				if (Fill < Worst) { Worst = Fill; Need = I; }
			}
			if (Need < 0) { break; }
			FShopLine& L = S.Lines[Need];
			const float Hours = GPatterns[L.Item.Pattern].Hours;
			const int64_t Materials = static_cast<int64_t>(0.35f * static_cast<float>(L.BaseValue));
			if (S.Progress < Hours || S.Money < Materials) { break; }
			S.Progress -= Hours;
			S.Money -= Materials;
			S.Spent += Materials;
			++L.Stock;
		}
		S.Progress = std::min(S.Progress, 40.f);
		for (FShopLine& L : S.Lines) { L.Price = AskingPrice(L); }
	}

	// ---------------------------------------------------------------- what a person owns

	struct FInventory
	{
		/** Money in bits (WWEconomy: 100 bits = 1 copper, 12 copper = 1 silver, 20 silver = 1 gold). */
		int64_t Coins = 0;
		/** Raw fibre, in hanks' worth. */
		int32_t Raw[FibreCount] = {};
		std::vector<FFibreLot> Lots;
		std::vector<FYarn> Yarns;
		std::vector<FFabric> Fabrics;
		std::vector<FGarment> Garments;
		/** Dyestuff in measures (one measure dyes one hank at full strength). */
		int32_t Dyes[DyeCount] = {};
		int32_t Mordants[MordantCount] = {};
		/** Tanned hides for boots, belts, satchels and gloves. */
		int32_t Hides = 0;
	};

	inline bool SameYarn(const FYarn& A, const FYarn& B)
	{
		return A.Fibre == B.Fibre && A.Fibre2 == B.Fibre2 && std::fabs(A.Blend - B.Blend) < 0.01f && A.Weight == B.Weight && A.Effects == B.Effects
			&& ColourDistance(A.Colour, B.Colour) < 0.01f && ColourDistance(A.Colour2, B.Colour2) < 0.01f && std::fabs(A.Quality - B.Quality) < 0.02f;
	}

	inline void AddYarn(FInventory& Inv, const FYarn& Y)
	{
		for (FYarn& Have : Inv.Yarns) { if (SameYarn(Have, Y)) { Have.Hanks += Y.Hanks; return; } }
		Inv.Yarns.push_back(Y);
	}

	/** Takes raw fibre from the store to begin preparing it. */
	inline bool StartLot(FInventory& Inv, int32_t Fibre, int32_t Hanks)
	{
		if (Fibre < 0 || Fibre >= FibreCount || Hanks <= 0 || Inv.Raw[Fibre] < Hanks) { return false; }
		Inv.Raw[Fibre] -= Hanks;
		FFibreLot Lot;
		Lot.Fibre = Fibre;
		Lot.Hanks = Hanks;
		Inv.Lots.push_back(Lot);
		return true;
	}

	inline bool PrepareLot(FInventory& Inv, int32_t LotIndex, float Care)
	{
		if (LotIndex < 0 || LotIndex >= static_cast<int32_t>(Inv.Lots.size())) { return false; }
		FFibreLot& Lot = Inv.Lots[LotIndex];
		return DoStep(Lot, NextStep(Lot), Care);
	}

	/** Spins a prepared lot (optionally blended with a second prepared lot of the same size) into yarn. */
	inline bool SpinLot(FInventory& Inv, int32_t LotIndex, int32_t SecondLot, float Blend, int32_t Weight, float Care)
	{
		const int32_t N = static_cast<int32_t>(Inv.Lots.size());
		if (LotIndex < 0 || LotIndex >= N || SecondLot >= N || SecondLot == LotIndex) { return false; }
		const FFibreLot* B = SecondLot >= 0 ? &Inv.Lots[SecondLot] : nullptr;
		FYarn Y;
		if (!SpinYarn(Inv.Lots[LotIndex], B, Blend, Weight, Care, Y)) { return false; }
		Y.Hanks = Inv.Lots[LotIndex].Hanks + (B ? B->Hanks : 0);
		AddYarn(Inv, Y);
		const int32_t Hi = std::max(LotIndex, SecondLot), Lo = std::min(LotIndex, SecondLot);
		Inv.Lots.erase(Inv.Lots.begin() + Hi);
		if (Lo >= 0) { Inv.Lots.erase(Inv.Lots.begin() + Lo); }
		return true;
	}

	/** Measures of each dye and of mordant a bath needs for this many hanks. */
	inline int32_t DyeMeasures(float Amount, int32_t Hanks) { return Amount > 0.f ? std::max(1, static_cast<int32_t>(std::ceil(Amount * static_cast<float>(Hanks) - 1e-4f))) : 0; }
	inline int32_t MordantMeasures(int32_t Mordant, int32_t Hanks) { return Mordant == NoMordant ? 0 : std::max(1, (Hanks + 1) / 2); }

	/** Why a bath cannot be made for these hanks ("" when it can). */
	inline std::string DyeBlocker(const FInventory& Inv, const FDyeBath& Bath, int32_t Hanks)
	{
		int32_t Need[DyeCount] = {};
		for (int32_t I = 0; I < MaxBathDyes; ++I) { if (Bath.Dye[I] >= 0 && Bath.Dye[I] < DyeCount) { Need[Bath.Dye[I]] += DyeMeasures(Bath.Amount[I], Hanks); } }
		for (int32_t D = 0; D < DyeCount; ++D) { if (Inv.Dyes[D] < Need[D]) { return std::string("not enough ") + GDyes[D].Name; } }
		if (Inv.Mordants[Bath.Mordant] < MordantMeasures(Bath.Mordant, Hanks)) { return std::string("not enough ") + MordantName(Bath.Mordant); }
		return std::string();
	}

	/** Dyes some hanks of a yarn; they become a new yarn (the rest stays as it was). */
	inline bool DyeHanks(FInventory& Inv, int32_t YarnIndex, int32_t Hanks, const FDyeBath& Bath)
	{
		if (YarnIndex < 0 || YarnIndex >= static_cast<int32_t>(Inv.Yarns.size()) || Hanks <= 0 || Inv.Yarns[YarnIndex].Hanks < Hanks) { return false; }
		if (!DyeBlocker(Inv, Bath, Hanks).empty()) { return false; }
		for (int32_t I = 0; I < MaxBathDyes; ++I) { if (Bath.Dye[I] >= 0 && Bath.Dye[I] < DyeCount) { Inv.Dyes[Bath.Dye[I]] -= DyeMeasures(Bath.Amount[I], Hanks); } }
		Inv.Mordants[Bath.Mordant] -= MordantMeasures(Bath.Mordant, Hanks);
		FYarn Y = Inv.Yarns[YarnIndex];
		Y.Hanks = Hanks;
		Dye(Y, Bath);
		Inv.Yarns[YarnIndex].Hanks -= Hanks;
		if (Inv.Yarns[YarnIndex].Hanks == 0) { Inv.Yarns.erase(Inv.Yarns.begin() + YarnIndex); }
		AddYarn(Inv, Y);
		return true;
	}

	/** Weaves a bolt from hanks of warp and weft yarn (the same yarn may be both: it needs twice the hanks). */
	inline bool WeaveBolt(FInventory& Inv, int32_t WarpIndex, int32_t WeftIndex, int32_t Hanks, int32_t WeaveKind, int32_t Density, int32_t Motif, const FColour& Figure, float Care)
	{
		const int32_t N = static_cast<int32_t>(Inv.Yarns.size());
		if (WarpIndex < 0 || WarpIndex >= N || WeftIndex < 0 || WeftIndex >= N || Hanks <= 0) { return false; }
		const int32_t NeedWarp = WarpIndex == WeftIndex ? 2 * Hanks : Hanks;
		if (Inv.Yarns[WarpIndex].Hanks < NeedWarp || Inv.Yarns[WeftIndex].Hanks < Hanks) { return false; }
		FFabric F;
		if (!Weave(WeaveKind, Inv.Yarns[WarpIndex], Inv.Yarns[WeftIndex], Density, Motif, Care, F)) { return false; }
		F.Metres *= static_cast<float>(Hanks);
		F.Figure = Figure;
		F.Warp.Hanks = F.Weft.Hanks = 1;
		Inv.Fabrics.push_back(F);
		Inv.Yarns[WarpIndex].Hanks -= WarpIndex == WeftIndex ? 2 * Hanks : Hanks;
		if (WarpIndex != WeftIndex) { Inv.Yarns[WeftIndex].Hanks -= Hanks; }
		for (int32_t I = static_cast<int32_t>(Inv.Yarns.size()) - 1; I >= 0; --I) { if (Inv.Yarns[I].Hanks <= 0) { Inv.Yarns.erase(Inv.Yarns.begin() + I); } }
		return true;
	}

	/** Hides a leather pattern needs. */
	inline int32_t HidesNeeded(int32_t Pattern, const float* Params) { return std::max(1, static_cast<int32_t>(std::ceil(MetresNeeded(Pattern, Params) * 2.f - 1e-4f))); }

	/**
	 * Cuts and sews a garment from a bolt (and a lining bolt if Lining >= 0), using up the cloth it needs.
	 * Leather patterns use hides; Fabric is then ignored and may be -1. The garment is added to the inventory.
	 */
	inline bool SewFromInventory(FInventory& Inv, const FGarment& Design, int32_t Fabric, int32_t Lining, float Care)
	{
		const int32_t Pattern = Design.Pattern;
		if (Pattern < 0 || Pattern >= PatternCount || IsOwnPiece(Pattern)) { return false; }
		const FPatternDef& P = GPatterns[Pattern];
		const float Need = MetresNeeded(Pattern, Design.Params);
		FGarment G;
		if (P.bLeather)
		{
			const int32_t Hides = HidesNeeded(Pattern, Design.Params);
			if (Inv.Hides < Hides) { return false; }
			FFabric Leather;
			Leather.Warp.Fibre = Leather.Weft.Fibre = Wool;
			Leather.Warp.Colour = Leather.Weft.Colour = Design.Main.Warp.Colour;
			Leather.Density = Dense;
			Leather.Metres = Need;
			if (!Sew(Pattern, Design.Params, Leather, Care, G)) { return false; }
			Inv.Hides -= Hides;
		}
		else
		{
			const int32_t N = static_cast<int32_t>(Inv.Fabrics.size());
			if (Fabric < 0 || Fabric >= N || Lining >= N || Lining == Fabric) { return false; }
			if (Lining >= 0 && Inv.Fabrics[Lining].Metres + 1e-3f < Need * 0.8f) { return false; }
			float Left = 0.f;
			if (!Sew(Pattern, Design.Params, Inv.Fabrics[Fabric], Care, G, &Left)) { return false; }
			if (Lining >= 0) { G.bLined = true; G.Lining = Inv.Fabrics[Lining]; Inv.Fabrics[Lining].Metres -= Need * 0.8f; }
			Inv.Fabrics[Fabric].Metres = Left;
			for (int32_t I = N - 1; I >= 0; --I) { if (Inv.Fabrics[I].Metres < 0.2f) { Inv.Fabrics.erase(Inv.Fabrics.begin() + I); } }
		}
		G.Trim = Design.Trim;
		G.TrimColour = Design.TrimColour;
		G.Embroidery = Design.Embroidery;
		G.Fastener = Design.Fastener;
		G.Name = Design.Name.empty() ? G.Name : Design.Name;
		G.Maker = Design.Maker;
		G.Design = Design.Design;
		Inv.Garments.push_back(G);
		return true;
	}

	// ---------------------------------------------------------------- text form (saves)

	inline std::string EncodeWord(const std::string& S)
	{
		std::string O;
		for (char C : S) { O += (C == ' ') ? '~' : (C == '~' || C == '\n' || C == '\t') ? '_' : C; }
		return O.empty() ? std::string("-") : O;
	}

	inline std::string DecodeWord(const std::string& S)
	{
		if (S == "-") { return std::string(); }
		std::string O = S;
		for (char& C : O) { if (C == '~') { C = ' '; } }
		return O;
	}

	/** Writes numbers and words separated by spaces; reads them back in the same order. */
	struct FWriter
	{
		std::string S;
		FWriter& operator<<(int64_t V) { S += std::to_string(V); S += ' '; return *this; }
		FWriter& operator<<(int32_t V) { return *this << static_cast<int64_t>(V); }
		FWriter& operator<<(uint32_t V) { return *this << static_cast<int64_t>(V); }
		FWriter& operator<<(bool V) { return *this << static_cast<int64_t>(V ? 1 : 0); }
		FWriter& operator<<(float V) { char B[32]; std::snprintf(B, sizeof(B), "%.5g ", static_cast<double>(V)); S += B; return *this; }
		FWriter& operator<<(const FColour& C) { return *this << C.R << C.G << C.B; }
		FWriter& operator<<(const std::string& W) { S += EncodeWord(W); S += ' '; return *this; }
	};

	struct FReader
	{
		const std::string& S;
		size_t Pos = 0;
		bool bOk = true;
		explicit FReader(const std::string& In) : S(In) {}
		std::string Token()
		{
			while (Pos < S.size() && S[Pos] == ' ') { ++Pos; }
			const size_t Start = Pos;
			while (Pos < S.size() && S[Pos] != ' ') { ++Pos; }
			if (Start == Pos) { bOk = false; }
			return S.substr(Start, Pos - Start);
		}
		FReader& operator>>(int64_t& V) { const std::string T = Token(); char* End = nullptr; V = std::strtoll(T.c_str(), &End, 10); bOk = bOk && End && *End == 0; return *this; }
		FReader& operator>>(int32_t& V) { int64_t W = 0; *this >> W; V = static_cast<int32_t>(W); return *this; }
		FReader& operator>>(uint32_t& V) { int64_t W = 0; *this >> W; V = static_cast<uint32_t>(W); return *this; }
		FReader& operator>>(bool& V) { int64_t W = 0; *this >> W; V = W != 0; return *this; }
		FReader& operator>>(float& V) { const std::string T = Token(); char* End = nullptr; V = std::strtof(T.c_str(), &End); bOk = bOk && End && *End == 0; return *this; }
		FReader& operator>>(FColour& C) { return *this >> C.R >> C.G >> C.B; }
		FReader& operator>>(std::string& W) { W = DecodeWord(Token()); return *this; }
	};

	inline void Put(FWriter& W, const FYarn& Y) { W << Y.Fibre << Y.Fibre2 << Y.Blend << Y.Weight << Y.Colour << Y.Colour2 << Y.Effects << Y.Quality << Y.Hanks; }
	inline void Get(FReader& R, FYarn& Y) { R >> Y.Fibre >> Y.Fibre2 >> Y.Blend >> Y.Weight >> Y.Colour >> Y.Colour2 >> Y.Effects >> Y.Quality >> Y.Hanks; }
	inline void Put(FWriter& W, const FFabric& F)
	{
		W << F.Weave << F.Density << F.Motif << F.MotifScale << F.MotifAngle << F.Figure << F.bMetallicFigure << F.Metres << F.Quality;
		Put(W, F.Warp);
		Put(W, F.Weft);
	}
	inline void Get(FReader& R, FFabric& F)
	{
		R >> F.Weave >> F.Density >> F.Motif >> F.MotifScale >> F.MotifAngle >> F.Figure >> F.bMetallicFigure >> F.Metres >> F.Quality;
		Get(R, F.Warp);
		Get(R, F.Weft);
	}
	inline void Put(FWriter& W, const FGarment& G)
	{
		W << G.Pattern;
		for (float P : G.Params) { W << P; }
		Put(W, G.Main);
		W << G.bLined;
		Put(W, G.Lining);
		W << G.Trim << G.TrimColour << G.Fastener << G.Enchantments << G.Quality << G.Wear << G.Name << G.Maker << G.Design;
		W << static_cast<int32_t>(G.Embroidery.size());
		for (const FEmbroidery& E : G.Embroidery) { W << E.Motif << E.Placement << E.Thread << E.Colour << E.Scale << E.bWarding; }
	}
	inline void Get(FReader& R, FGarment& G)
	{
		R >> G.Pattern;
		for (float& P : G.Params) { R >> P; }
		Get(R, G.Main);
		R >> G.bLined;
		Get(R, G.Lining);
		R >> G.Trim >> G.TrimColour >> G.Fastener >> G.Enchantments >> G.Quality >> G.Wear >> G.Name >> G.Maker >> G.Design;
		int32_t N = 0;
		R >> N;
		G.Embroidery.clear();
		for (int32_t I = 0; I < N && I < 64 && R.bOk; ++I)
		{
			FEmbroidery E;
			R >> E.Motif >> E.Placement >> E.Thread >> E.Colour >> E.Scale >> E.bWarding;
			G.Embroidery.push_back(E);
		}
		G.Pattern = std::clamp(G.Pattern, 0, PatternCount - 1);
	}

	inline std::string GarmentToText(const FGarment& G) { FWriter W; Put(W, G); return W.S; }
	inline bool GarmentFromText(const std::string& S, FGarment& G) { FReader R(S); Get(R, G); return R.bOk; }

	inline std::string MotifToText(const FMotif& M)
	{
		FWriter W;
		W << M.Name;
		for (uint16_t Row : M.Rows) { W << static_cast<int32_t>(Row); }
		return W.S;
	}

	inline bool MotifFromText(const std::string& S, FMotif& M)
	{
		FReader R(S);
		R >> M.Name;
		for (uint16_t& Row : M.Rows) { int32_t V = 0; R >> V; Row = static_cast<uint16_t>(V); }
		return R.bOk;
	}

	inline std::string InventoryToText(const FInventory& Inv)
	{
		FWriter W;
		W << std::string("INV1") << Inv.Coins << Inv.Hides;
		for (int32_t V : Inv.Raw) { W << V; }
		for (int32_t V : Inv.Dyes) { W << V; }
		for (int32_t V : Inv.Mordants) { W << V; }
		W << static_cast<int32_t>(Inv.Lots.size());
		for (const FFibreLot& L : Inv.Lots) { W << L.Fibre << L.StepsDone << L.Quality << L.Hanks; }
		W << static_cast<int32_t>(Inv.Yarns.size());
		for (const FYarn& Y : Inv.Yarns) { Put(W, Y); }
		W << static_cast<int32_t>(Inv.Fabrics.size());
		for (const FFabric& F : Inv.Fabrics) { Put(W, F); }
		W << static_cast<int32_t>(Inv.Garments.size());
		for (const FGarment& G : Inv.Garments) { Put(W, G); }
		return W.S;
	}

	inline bool InventoryFromText(const std::string& S, FInventory& Out)
	{
		FReader R(S);
		std::string Tag;
		R >> Tag;
		if (Tag != "INV1") { return false; }
		FInventory Inv;
		R >> Inv.Coins >> Inv.Hides;
		for (int32_t& V : Inv.Raw) { R >> V; }
		for (int32_t& V : Inv.Dyes) { R >> V; }
		for (int32_t& V : Inv.Mordants) { R >> V; }
		int32_t N = 0;
		R >> N;
		for (int32_t I = 0; I < N && R.bOk && I < 10000; ++I)
		{
			FFibreLot L;
			R >> L.Fibre >> L.StepsDone >> L.Quality >> L.Hanks;
			L.Fibre = std::clamp(L.Fibre, 0, FibreCount - 1);
			Inv.Lots.push_back(L);
		}
		R >> N;
		for (int32_t I = 0; I < N && R.bOk && I < 10000; ++I) { FYarn Y; Get(R, Y); Inv.Yarns.push_back(Y); }
		R >> N;
		for (int32_t I = 0; I < N && R.bOk && I < 10000; ++I) { FFabric F; Get(R, F); Inv.Fabrics.push_back(F); }
		R >> N;
		for (int32_t I = 0; I < N && R.bOk && I < 10000; ++I) { FGarment G; Get(R, G); Inv.Garments.push_back(G); }
		if (!R.bOk) { return false; }
		Out = Inv;
		return true;
	}

	inline std::string ShopToText(const FShop& S)
	{
		FWriter W;
		W << std::string("SHOP1") << S.Money << S.TailorHours << S.Progress << S.Day << S.Seed << S.Earned << S.Spent;
		W << S.Taste.Hue << S.Taste.Brightness << S.Taste.Warmth << S.Taste.Ornament << S.Taste.Wealth << S.Taste.Novelty;
		W << static_cast<int32_t>(S.Lines.size());
		for (const FShopLine& L : S.Lines)
		{
			W << L.Kind << L.Index << L.Stock << L.Target << L.BaseValue << L.Price << L.Sold << L.bPlayerMade;
			Put(W, L.Item);
		}
		return W.S;
	}

	inline bool ShopFromText(const std::string& Text, FShop& Out)
	{
		FReader R(Text);
		std::string Tag;
		R >> Tag;
		if (Tag != "SHOP1") { return false; }
		FShop S;
		R >> S.Money >> S.TailorHours >> S.Progress >> S.Day >> S.Seed >> S.Earned >> S.Spent;
		R >> S.Taste.Hue >> S.Taste.Brightness >> S.Taste.Warmth >> S.Taste.Ornament >> S.Taste.Wealth >> S.Taste.Novelty;
		int32_t N = 0;
		R >> N;
		for (int32_t I = 0; I < N && R.bOk && I < 1000; ++I)
		{
			FShopLine L;
			R >> L.Kind >> L.Index >> L.Stock >> L.Target >> L.BaseValue >> L.Price >> L.Sold >> L.bPlayerMade;
			Get(R, L.Item);
			S.Lines.push_back(L);
		}
		if (!R.bOk) { return false; }
		Out = S;
		return true;
	}

	/** A plain cloth of one fibre, already dyed: what a weaver's stall sells by the bolt, and what new wardrobes are made of. */
	inline FFabric PlainCloth(int32_t Fibre, int32_t WeaveKind, const FColour& Colour, float Metres, float Quality = 0.85f)
	{
		FFabric F;
		F.Weave = WeaveKind;
		F.Warp.Fibre = F.Weft.Fibre = Fibre;
		F.Warp.Colour = F.Weft.Colour = F.Warp.Colour2 = F.Weft.Colour2 = Colour;
		F.Warp.Effects = F.Weft.Effects = GFibres[Fibre].Effects;
		F.Warp.Quality = F.Weft.Quality = Quality;
		F.Metres = Metres;
		F.Quality = Quality;
		return F;
	}

	/** A ready-made garment cut from plain cloth at its pattern's default measurements. */
	inline FGarment ReadyMade(int32_t Pattern, const FFabric& Cloth, const char* Name, const char* Maker)
	{
		float Params[MaxParams];
		DefaultParams(Pattern, Params);
		FFabric Bolt = Cloth;
		Bolt.Metres = std::max(Bolt.Metres, MetresNeeded(Pattern, Params) + 0.1f);
		FGarment G;
		Sew(Pattern, Params, Bolt, 0.9f, G);
		if (Name) { G.Name = Name; }
		if (Maker) { G.Maker = Maker; }
		return G;
	}
}

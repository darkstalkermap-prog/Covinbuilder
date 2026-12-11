// Arcane Realms: The Worldweaver
// Engine-independent rules for items: what exists, what the land gives, what can be
// made from what, and what books teach. Plain data and plain C++ so the design rules
// (every recipe can be reached from what the land gives, books teach only what can be
// read, recipes rest on understanding and not on levels) are checked by tests
// (Tests/Core/test_items.cpp). Adding an item, a recipe or a book is adding a row.
#pragma once

#include "WWEconomyLogic.h"
#include "WWTextiles.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace WWItems
{
	enum EKind : int32_t { Material, Tool, Food, Drink, Book, Keepsake, KindCount };

	inline const char* KindName(int32_t Kind)
	{
		static const char* const Names[KindCount] = { "Materials", "Tools", "Food", "Drink", "Books", "Keepsakes" };
		return Kind >= 0 && Kind < KindCount ? Names[Kind] : "";
	}

	const int32_t MaxTeaches = 4;

	/** One kind of thing that can be carried. */
	struct FItemDef
	{
		const char* Id;
		const char* Name;
		const char* Text;
		int32_t Kind;
		/** The economy good it counts as when traded (WWEconomy::EGood), or -1. */
		int32_t Good;
		/** Food and drink: share of full mana given back (0 = none). Mana is a short-term resource only. */
		float Mana;
		/** Books: the ideas it teaches, in reading order (an idea that rests on an earlier one comes after it). */
		const char* Teaches[MaxTeaches];
	};

	const FItemDef GItems[] =
	{
		// --- What the land gives.
		{ "Branches", "Fallen branches", "Dry wood picked up under trees. Burns well and carves where it is sound.", Material, WWEconomy::Timber, 0.f, {} },
		{ "Resin", "Pine resin", "Sticky amber from a pine's wounds. Holds a remedy for a season and lights at a spark.", Material, -1, 0.f, {} },
		{ "Fieldstone", "Fieldstone", "A hand-sized stone, hard and heavy. Ground, not cut.", Material, WWEconomy::Ore, 0.f, {} },
		{ "Flint", "Flint", "A nodule that breaks in shells, each edge sharper than steel.", Material, WWEconomy::Ore, 0.f, {} },
		{ "Clay", "Clay", "Wet clay dug at the water's edge. It holds the print of a thumb, and in a fire it keeps it forever.", Material, -1, 0.f, {} },
		{ "Herbs", "Meadow herbs", "Yarrow, chamomile and mint, picked by their leaves.", Material, WWEconomy::Herbs, 0.f, {} },
		{ "Fronds", "Fern fronds", "Curled young fronds of the bracken. Bitter, and good in a draught that should keep.", Material, WWEconomy::Herbs, 0.f, {} },
		{ "Elderberries", "Elderberries", "Dark, sour berries. Cooked they are food; crushed they are dye.", Food, -1, 0.f, {} },
		{ "Ochre", "Red ochre", "Iron-red earth, still in lumps. Ground fine, it colours anything.", Material, -1, 0.f, {} },

		// --- What can be made.
		{ "Kindling", "Kindling", "Split twigs bound with a twist of grass. Starts a fire in a hearth or a kiln.", Material, WWEconomy::Timber, 0.f, {} },
		{ "Mortar", "Stone mortar and pestle", "A bowl ground out of one stone and a pestle to fit it. Kept, not used up.", Tool, WWEconomy::Tools, 0.f, {} },
		{ "Knife", "Flint knife", "A flint blade bound into a branch handle. Kept, not used up.", Tool, WWEconomy::Tools, 0.f, {} },
		{ "WoodCup", "Carved wooden cup", "A cup carved from sound branch wood.", Material, -1, 0.f, {} },
		{ "ClayCup", "Fired clay cup", "A small cup fired in the hearth. Rings when tapped.", Material, -1, 0.f, {} },
		{ "Tea", "Herbal tea", "Mint and chamomile steeped in hot water. Clears the head and gives back some of your strength for magic.", Drink, -1, 0.35f, {} },
		{ "Draught", "Restorative draught", "Herbs and fronds drawn into resin and water. Gives back all of your strength for magic.", Drink, WWEconomy::Potion, 1.f, {} },
		{ "Preserve", "Elderberry preserve", "Berries cooked down and sealed in a cup. Keeps through the winter.", Food, -1, 0.15f, {} },

		// --- Books. Reading one teaches through the Book route.
		{ "Book.Hedgerow", "Hedgerow and Hearth", "A hedge-witch's notebook: which leaves to pick and what to do with them at the fire.", Book, -1, 0.f,
			{ "Herb.Meadow", "Cooking.Hearth" } },
		{ "Book.Woodwright", "The Woodwright's Notebook", "Drawings of grain, edges and joints, in a careful hand.", Book, -1, 0.f,
			{ "Craft.Woodwork", "Craft.Stonework" } },
		{ "Book.Elements", "On the Four Elements", "An old treatise on fire, water, earth and air. It says nothing of lightning.", Book, -1, 0.f,
			{ "Element.Fire", "Element.Water", "Element.Earth", "Element.Air" } },
		{ "Book.Remedies", "Simple Remedies of the Valley", "Receipts for salves and draughts, most of them crossed out and written again.", Book, -1, 0.f,
			{ "Herb.Meadow", "Alchemy.Remedies" } },
		{ "Book.Dyer", "A Dyer's Almanac", "Mordants, galls and lichens, month by month, and a page on the flower that blooms under the moon.", Book, -1, 0.f,
			{ "Textile.Dye.Mordants", "Textile.Dye.OakGall", "Textile.Dye.Lichen", "Textile.Dye.Moonbloom" } },
		{ "Book.Numerals", "Counting Like the Builders", "A schoolbook of bars, dots and strokes.", Book, -1, 0.f,
			{ "Rune.Numerals" } },
		{ "Book.Vaults", "Notes on the Old Places", "Someone's lifetime of sketches of vaults and stone circles.", Book, -1, 0.f,
			{ "Rune.Numerals", "Lore.Vaults", "Lore.Circles" } },
		{ "Book.NightSky", "What the Moon Shows", "On carvings that can only be read at night.", Book, -1, 0.f,
			{ "Sky.MoonCarvings" } },

		// --- Keepsakes: what the old places give up. Names match the mystery rewards (older saves are moved by name).
		{ "Keepsake.MoonpetalSeeds", "A pouch of moonpetal seeds", "Pale seeds that glint like frost.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.PearlDust", "A vial of river-pearl dust", "It swirls by itself when the vial is still.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.Everbloom", "A sprig of everbloom", "Cut long ago and still in flower.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.Silverleaf", "A bundle of silverleaf", "Leaves with a metal sheen on their undersides.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.RuneDoorPlan", "A blueprint for a rune-locked door", "The lock is drawn; the key is not.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.StarlightDust", "A jar of starlight dust", "Faintly bright, even in a closed pocket.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.ReadingLamp", "An enchanted reading lamp", "It lights when a book is opened near it.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.WhisperingIvy", "A cutting of whispering ivy", "Hold it to your ear. It is talking, but not to you.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.StormOak", "A wand core of storm-struck oak", "Black heartwood that smells of rain.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.DragonGlass", "A shard of dragon-glass", "Glass that was once sand under something very hot.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.FloatingStairPlan", "A blueprint for a floating stair", "Each step is drawn a little higher than the last, with nothing under it.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.HiddenLens", "A lens that shows hidden writing", "Through it, a blank page is not always blank.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.EmberWrenEgg", "The egg of an ember wren", "Warm to the touch, and getting warmer.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.AmberStaffHead", "A staff head of living amber", "Something small moves inside it.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.KeyNoLock", "A key with no lock", "It turns in the air with a click.", Keepsake, -1, 0.f, {} },
		{ "Keepsake.NightMap", "A map of a place that is not there by day", "By daylight the paper is blank.", Keepsake, -1, 0.f, {} },
	};
	const int32_t GNumItems = static_cast<int32_t>(sizeof(GItems) / sizeof(GItems[0]));

	inline int32_t FindItem(const char* Id)
	{
		for (int32_t I = 0; Id && I < GNumItems; ++I)
		{
			if (std::strcmp(GItems[I].Id, Id) == 0) { return I; }
		}
		return -1;
	}

	inline int32_t FindItemByName(const char* Name)
	{
		for (int32_t I = 0; Name && I < GNumItems; ++I)
		{
			if (std::strcmp(GItems[I].Name, Name) == 0) { return I; }
		}
		return -1;
	}

	// ---------------------------------------------------------------- the satchel

	struct FStack
	{
		std::string Id;
		int32_t Count = 0;
	};

	/** Everything carried. Stacks keep the order things were first picked up. */
	struct FBag
	{
		std::vector<FStack> Stacks;

		int32_t Count(const char* Id) const
		{
			for (const FStack& S : Stacks) { if (S.Id == Id) { return S.Count; } }
			return 0;
		}
		bool Has(const char* Id, int32_t N = 1) const { return Count(Id) >= N; }
		/** Unknown ids are refused, so a bad row can never put a nameless thing in the satchel. */
		bool Add(const char* Id, int32_t N = 1)
		{
			if (N <= 0 || FindItem(Id) < 0) { return false; }
			for (FStack& S : Stacks) { if (S.Id == Id) { S.Count += N; return true; } }
			Stacks.push_back({ Id, N });
			return true;
		}
		bool Remove(const char* Id, int32_t N = 1)
		{
			for (size_t I = 0; I < Stacks.size(); ++I)
			{
				if (Stacks[I].Id != Id) { continue; }
				if (Stacks[I].Count < N) { return false; }
				Stacks[I].Count -= N;
				if (Stacks[I].Count == 0) { Stacks.erase(Stacks.begin() + static_cast<std::ptrdiff_t>(I)); }
				return true;
			}
			return N <= 0;
		}
		int32_t Total() const
		{
			int32_t N = 0;
			for (const FStack& S : Stacks) { N += S.Count; }
			return N;
		}
	};

	// ---------------------------------------------------------------- gathering

	enum ESource : int32_t { Oak, Pine, Bush, Wildflower, Fern, Deadwood, Boulder, Riverbank, HighGround, SourceCount };

	const int32_t MaxYields = 3;

	/** One thing a source can give. Either an item or a dye measure for the vats. */
	struct FYield
	{
		const char* Item;      // item id, or nullptr for a dye
		int32_t Dye;           // WWTextiles::EDye when Item is nullptr, else -1
		int32_t Min, Max;
		/** Chance (0..1) it is there at all on one gathering. */
		float Chance;
		/** Only seen by someone who understands this (nullptr: anyone). */
		const char* Needs;
		/** Only at night (moon flowers). */
		bool bNight;
		/** Only on high ground. */
		bool bHigh;
		/** In place of every other yield of the source when it applies (moonbloom replaces the day's flowers). */
		bool bReplaces;
	};

	/** Unused rows of a source's table are all zeros (a zero dye number is madder, so the count decides). */
	inline bool IsEmpty(const FYield& Y) { return !Y.Item && Y.Max <= 0; }

	struct FSourceDef
	{
		const char* Name;
		/** What the prompt says: "R gather <verb>". */
		const char* Verb;
		/** Hours until it gives again; 0 = never runs out. */
		float RecoverHours;
		FYield Yields[MaxYields];
	};

	const FSourceDef GSources[SourceCount] =
	{
		{ "Oak", "fallen branches", 24.f, {
			{ "Branches", -1, 2, 3, 1.f, nullptr, false, false, false },
			{ nullptr, WWTextiles::OakGall, 1, 2, 0.4f, nullptr, false, false, false } } },
		{ "Pine", "branches and resin", 24.f, {
			{ "Branches", -1, 2, 3, 1.f, nullptr, false, false, false },
			{ "Resin", -1, 1, 1, 0.7f, nullptr, false, false, false } } },
		{ "Bush", "elderberries", 48.f, {
			{ "Elderberries", -1, 2, 4, 1.f, nullptr, false, false, false },
			{ nullptr, WWTextiles::Elderberry, 1, 1, 0.5f, nullptr, false, false, false } } },
		{ "Wildflower", "flowers and herbs", 48.f, {
			{ "Herbs", -1, 1, 2, 1.f, nullptr, false, false, false },
			{ nullptr, WWTextiles::Marigold, 1, 2, 0.5f, nullptr, false, false, false },
			{ nullptr, WWTextiles::Moonbloom, 1, 1, 1.f, nullptr, true, true, true } } },
		{ "Fern", "fern fronds", 48.f, {
			{ "Fronds", -1, 1, 2, 1.f, nullptr, false, false, false } } },
		{ "Deadwood", "an armful of wood", 72.f, {
			{ "Branches", -1, 3, 5, 1.f, nullptr, false, false, false } } },
		{ "Boulder", "stone", 72.f, {
			{ "Fieldstone", -1, 1, 2, 1.f, nullptr, false, false, false },
			{ "Flint", -1, 1, 1, 0.35f, nullptr, false, false, false },
			{ nullptr, WWTextiles::Lichen, 1, 1, 0.4f, nullptr, false, false, false } } },
		{ "Riverbank", "clay", 0.f, {
			{ "Clay", -1, 2, 2, 1.f, nullptr, false, false, false } } },
		{ "HighGround", "red earth", 0.f, {
			{ "Ochre", -1, 1, 1, 1.f, "Element.Earth", false, false, false } } },
	};

	struct FGathered
	{
		std::string Item;   // empty for a dye
		int32_t Dye = -1;
		int32_t Count = 0;
	};

	/** Where and when the gathering happens. */
	struct FGatherContext
	{
		bool bNight = false;
		bool bHigh = false;
		/** Asked whether the wizard understands an idea. */
		std::function<bool(const char*)> Knows;
	};

	/** Small, repeatable random numbers: the same seed always gives the same handful. */
	inline uint32_t Hash(uint32_t X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return X;
	}
	inline float Unit(uint32_t Seed) { return static_cast<float>(Hash(Seed) & 0xFFFFFF) / static_cast<float>(0x1000000); }

	/** What one gathering at a source gives. Seed picks the counts (a plant's place and how often it has been picked). */
	inline std::vector<FGathered> Gather(int32_t Source, const FGatherContext& Ctx, uint32_t Seed)
	{
		std::vector<FGathered> Out;
		if (Source < 0 || Source >= SourceCount) { return Out; }
		auto Applies = [&Ctx](const FYield& Y)
		{
			if (IsEmpty(Y)) { return false; }
			if (Y.bNight && !Ctx.bNight) { return false; }
			if (Y.bHigh && !Ctx.bHigh) { return false; }
			if (Y.Needs && !(Ctx.Knows && Ctx.Knows(Y.Needs))) { return false; }
			return true;
		};
		const FSourceDef& Def = GSources[Source];
		for (int32_t I = 0; I < MaxYields; ++I)
		{
			const FYield& Y = Def.Yields[I];
			if (Y.bReplaces && Applies(Y))
			{
				Out.push_back({ Y.Item ? Y.Item : "", Y.Item ? -1 : Y.Dye, Y.Min });
				return Out;
			}
		}
		for (int32_t I = 0; I < MaxYields; ++I)
		{
			const FYield& Y = Def.Yields[I];
			if (Y.bReplaces || !Applies(Y) || Unit(Seed * 7u + static_cast<uint32_t>(I) * 131u) >= Y.Chance) { continue; }
			const int32_t Span = Y.Max - Y.Min + 1;
			const int32_t N = Y.Min + static_cast<int32_t>(Unit(Seed * 13u + static_cast<uint32_t>(I) * 977u + 5u) * static_cast<float>(Span)) % Span;
			Out.push_back({ Y.Item ? Y.Item : "", Y.Item ? -1 : Y.Dye, N });
		}
		return Out;
	}

	// ---------------------------------------------------------------- crafting

	enum EStation : int32_t { Hand, Workbench, Hearth, Cauldron, StationCount };

	inline const char* StationName(int32_t Station)
	{
		static const char* const Names[StationCount] = { "By hand", "Workbench", "Hearth", "Cauldron" };
		return Station >= 0 && Station < StationCount ? Names[Station] : "";
	}

	const int32_t MaxInputs = 4;

	struct FInput
	{
		const char* Item;
		/** Either this or Item will do (a cup is a cup). */
		const char* Or;
		int32_t Count;
	};

	struct FRecipe
	{
		const char* Id;
		/** Item made, or nullptr when the recipe makes dye. */
		const char* Makes;
		int32_t Dye;
		int32_t Count;
		int32_t Station;
		FInput Inputs[MaxInputs];
		/** Kept, not used up. */
		const char* Tool;
		/** Ideas that must be understood. There is no other requirement. */
		const char* Needs[2];
		float Hours;
	};

	const FRecipe GRecipes[] =
	{
		{ "Kindling", "Kindling", -1, 1, Hand, { { "Branches", nullptr, 2 } }, nullptr, {}, 0.1f },
		{ "Mortar", "Mortar", -1, 1, Workbench, { { "Fieldstone", nullptr, 2 } }, nullptr, { "Craft.Stonework" }, 1.5f },
		{ "Knife", "Knife", -1, 1, Workbench, { { "Flint", nullptr, 1 }, { "Branches", nullptr, 1 } }, nullptr, { "Craft.Stonework" }, 0.75f },
		{ "WoodCup", "WoodCup", -1, 1, Workbench, { { "Branches", nullptr, 2 } }, "Knife", { "Craft.Woodwork" }, 1.f },
		{ "ClayCup", "ClayCup", -1, 2, Hearth, { { "Clay", nullptr, 2 }, { "Kindling", nullptr, 1 } }, nullptr, { "Compound.Clay" }, 2.f },
		{ "Tea", "Tea", -1, 1, Hearth, { { "Herbs", nullptr, 2 }, { "ClayCup", "WoodCup", 1 } }, nullptr, { "Herb.Meadow" }, 0.25f },
		{ "Draught", "Draught", -1, 1, Cauldron, { { "Herbs", nullptr, 3 }, { "Fronds", nullptr, 1 }, { "Resin", nullptr, 1 } }, "Mortar", { "Alchemy.Remedies" }, 1.f },
		{ "Ochre", nullptr, WWTextiles::Ochre, 2, Workbench, { { "Ochre", nullptr, 1 } }, "Mortar", { "Element.Earth" }, 0.5f },
		{ "Preserve", "Preserve", -1, 1, Hearth, { { "Elderberries", nullptr, 4 }, { "ClayCup", nullptr, 1 } }, nullptr, { "Cooking.Hearth" }, 1.f },
	};
	const int32_t GNumRecipes = static_cast<int32_t>(sizeof(GRecipes) / sizeof(GRecipes[0]));

	inline int32_t FindRecipe(const char* Id)
	{
		for (int32_t I = 0; Id && I < GNumRecipes; ++I)
		{
			if (std::strcmp(GRecipes[I].Id, Id) == 0) { return I; }
		}
		return -1;
	}

	/**
	 * Trying something at a work place: two understood ideas brought together, as the Elements spell weaves two elements.
	 * The outcome is the knowledge catalogue's reaction for the pair (WWKnowledge::GReactions). Uses one of an item.
	 */
	struct FTrial
	{
		int32_t Station;
		const char* A;
		const char* B;
		const char* Uses;
		const char* Label;
	};

	const FTrial GTrials[] =
	{
		{ Cauldron, "Herb.Meadow", "Element.Water", "Herbs", "Steep meadow herbs in warm water" },
	};
	const int32_t GNumTrials = static_cast<int32_t>(sizeof(GTrials) / sizeof(GTrials[0]));

	enum ECraftIssue { CraftOk, WrongPlace, NotUnderstood, MissingItem, MissingTool };

	struct FCraftCheck
	{
		ECraftIssue Issue = CraftOk;
		/** The idea, item or tool that is missing (empty when Ok). */
		std::string What;
	};

	/** Which of an input's two items to take: the one there is enough of, preferring the first. */
	inline const char* PickInput(const FInput& In, const FBag& Bag)
	{
		if (In.Item && Bag.Has(In.Item, In.Count)) { return In.Item; }
		if (In.Or && Bag.Has(In.Or, In.Count)) { return In.Or; }
		return nullptr;
	}

	inline FCraftCheck CheckCraft(const FRecipe& R, const FBag& Bag, int32_t At, const std::function<bool(const char*)>& Knows)
	{
		FCraftCheck C;
		for (const char* Need : R.Needs)
		{
			if (Need && !(Knows && Knows(Need))) { C.Issue = NotUnderstood; C.What = Need; return C; }
		}
		// A recipe for the hand can be made at any station too.
		if (R.Station != Hand && R.Station != At) { C.Issue = WrongPlace; C.What = StationName(R.Station); return C; }
		if (R.Tool && !Bag.Has(R.Tool)) { C.Issue = MissingTool; C.What = R.Tool; return C; }
		for (const FInput& In : R.Inputs)
		{
			if (In.Item && !PickInput(In, Bag)) { C.Issue = MissingItem; C.What = In.Item; return C; }
		}
		return C;
	}

	/**
	 * Makes the recipe once. Takes the inputs and adds the result in one step: either all of it happens or none.
	 * Dye results are not put in the bag; OutDye/OutDyeCount say what to add to the vats.
	 */
	inline bool Craft(const FRecipe& R, FBag& Bag, int32_t At, const std::function<bool(const char*)>& Knows, int32_t* OutDye = nullptr, int32_t* OutDyeCount = nullptr)
	{
		if (CheckCraft(R, Bag, At, Knows).Issue != CraftOk) { return false; }
		FBag After = Bag;
		for (const FInput& In : R.Inputs)
		{
			const char* Take = In.Item ? PickInput(In, After) : nullptr;
			if (In.Item && (!Take || !After.Remove(Take, In.Count))) { return false; }
		}
		if (R.Makes)
		{
			if (!After.Add(R.Makes, R.Count)) { return false; }
		}
		else if (OutDye && OutDyeCount)
		{
			*OutDye = R.Dye;
			*OutDyeCount = R.Count;
		}
		Bag = After;
		return true;
	}
}

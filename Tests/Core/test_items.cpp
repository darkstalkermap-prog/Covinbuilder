// Items, gathering, crafting and books (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWItems.h"
#include "../../Source/ArcaneRealms/Core/WWKnowledgeData.h"

#include <cstdio>
#include <set>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWItems;

static const WWKnowledge::FTopic* Topic(const char* Id)
{
	const int32_t I = WWKnowledge::FindTopic(WWKnowledge::GTopics, WWKnowledge::GNumTopics, Id);
	return I >= 0 ? &WWKnowledge::GTopics[I] : nullptr;
}

static std::function<bool(const char*)> KnowsAll() { return [](const char*) { return true; }; }
static std::function<bool(const char*)> KnowsNone() { return [](const char*) { return false; }; }

static void TestCatalogue()
{
	// Ids are unique, every row has a name and words, and every number points at something real.
	for (int32_t I = 0; I < GNumItems; ++I)
	{
		CHECK(FindItem(GItems[I].Id) == I);
		CHECK(FindItemByName(GItems[I].Name) == I);
		CHECK(GItems[I].Text && GItems[I].Text[0]);
		CHECK(GItems[I].Kind >= 0 && GItems[I].Kind < KindCount);
		CHECK(GItems[I].Good >= -1 && GItems[I].Good < WWEconomy::GoodCount);
		CHECK(GItems[I].Mana >= 0.f && GItems[I].Mana <= 1.f);
		// Only food and drink restore anything, and nothing raises a statistic: there is no field for it.
		CHECK(GItems[I].Mana == 0.f || GItems[I].Kind == Food || GItems[I].Kind == Drink);
	}
	// Recipes: unique ids, real items, real ideas, sensible places.
	for (int32_t R = 0; R < GNumRecipes; ++R)
	{
		const FRecipe& Rec = GRecipes[R];
		CHECK(FindRecipe(Rec.Id) == R);
		CHECK((Rec.Makes && FindItem(Rec.Makes) >= 0 && Rec.Dye < 0) || (!Rec.Makes && Rec.Dye >= 0 && Rec.Dye < WWTextiles::DyeCount));
		CHECK(Rec.Count >= 1 && Rec.Station >= 0 && Rec.Station < StationCount && Rec.Hours > 0.f);
		CHECK(!Rec.Tool || (FindItem(Rec.Tool) >= 0 && GItems[FindItem(Rec.Tool)].Kind == Tool));
		bool bAnyInput = false;
		for (const FInput& In : Rec.Inputs)
		{
			if (!In.Item) { CHECK(!In.Or); continue; }
			bAnyInput = true;
			CHECK(FindItem(In.Item) >= 0 && In.Count >= 1);
			CHECK(!In.Or || FindItem(In.Or) >= 0);
		}
		CHECK(bAnyInput);   // nothing is made from nothing
		for (const char* Need : Rec.Needs) { CHECK(!Need || Topic(Need)); }
	}
	// Gathering rows.
	for (int32_t S = 0; S < SourceCount; ++S)
	{
		CHECK(GSources[S].Name && GSources[S].Verb && GSources[S].RecoverHours >= 0.f);
		bool bAny = false;
		for (const FYield& Y : GSources[S].Yields)
		{
			if (IsEmpty(Y)) { continue; }
			bAny = true;
			CHECK(Y.Item ? (FindItem(Y.Item) >= 0 && Y.Dye == -1) : (Y.Dye >= 0 && Y.Dye < WWTextiles::DyeCount));
			CHECK(Y.Min >= 1 && Y.Max >= Y.Min && Y.Chance > 0.f && Y.Chance <= 1.f);
			CHECK(!Y.Needs || Topic(Y.Needs));
		}
		CHECK(bAny);
	}
}

static void TestBooks()
{
	// A book teaches only what the catalogue says can be learned from a book, and teaches at least one thing.
	// Within a book an idea comes after the ideas it rests on, so reading it through never stalls on its own pages.
	std::set<std::string> Taught;
	for (int32_t I = 0; I < GNumItems; ++I)
	{
		if (GItems[I].Kind != Book)
		{
			for (const char* T : GItems[I].Teaches) { CHECK(!T); }
			continue;
		}
		int32_t Count = 0;
		for (int32_t K = 0; K < MaxTeaches; ++K)
		{
			const char* T = GItems[I].Teaches[K];
			if (!T) { continue; }
			++Count;
			const WWKnowledge::FTopic* Tp = Topic(T);
			CHECK(Tp != nullptr);
			if (!Tp) { continue; }
			CHECK((Tp->Paths & WWKnowledge::Book) != 0);
			Taught.insert(T);
			for (const char* Pre : Tp->Prereqs)
			{
				if (!Pre) { continue; }
				// Groundwork the same book also teaches must come before the idea that rests on it.
				for (int32_t L = K + 1; L < MaxTeaches; ++L)
				{
					CHECK(!(GItems[I].Teaches[L] && std::strcmp(GItems[I].Teaches[L], Pre) == 0));
				}
			}
		}
		CHECK(Count >= 1);
	}
	// Every idea a recipe rests on can be read somewhere, so a wizard who only reads can make everything.
	for (int32_t R = 0; R < GNumRecipes; ++R)
	{
		for (const char* Need : GRecipes[R].Needs)
		{
			if (Need && std::strcmp(Need, "Compound.Clay") != 0)   // clay is learned by weaving water and earth
			{
				CHECK(Taught.count(Need) == 1);
			}
		}
	}
}

static void TestReachable()
{
	// Everything a recipe asks for comes from the land or from other recipes that end in the land: no loops,
	// no ingredient that exists only in a shop or a puzzle.
	std::set<std::string> Have;
	for (int32_t S = 0; S < SourceCount; ++S)
	{
		for (const FYield& Y : GSources[S].Yields) { if (Y.Item) { Have.insert(Y.Item); } }
	}
	for (bool bProgress = true; bProgress;)
	{
		bProgress = false;
		for (int32_t R = 0; R < GNumRecipes; ++R)
		{
			const FRecipe& Rec = GRecipes[R];
			if (!Rec.Makes || Have.count(Rec.Makes)) { continue; }
			bool bReady = !Rec.Tool || Have.count(Rec.Tool);
			for (const FInput& In : Rec.Inputs)
			{
				if (In.Item && !Have.count(In.Item) && !(In.Or && Have.count(In.Or))) { bReady = false; }
			}
			if (bReady) { Have.insert(Rec.Makes); bProgress = true; }
		}
	}
	for (int32_t R = 0; R < GNumRecipes; ++R)
	{
		CHECK(!GRecipes[R].Makes || Have.count(GRecipes[R].Makes) == 1);
	}
}

static void TestBag()
{
	FBag Bag;
	CHECK(!Bag.Add("NoSuchThing"));
	CHECK(Bag.Total() == 0);
	CHECK(Bag.Add("Branches", 3));
	CHECK(Bag.Add("Clay", 2));
	CHECK(Bag.Add("Branches", 2));
	CHECK(Bag.Count("Branches") == 5 && Bag.Stacks.size() == 2);
	CHECK(!Bag.Remove("Branches", 6));
	CHECK(Bag.Count("Branches") == 5);
	CHECK(Bag.Remove("Branches", 5));
	CHECK(Bag.Count("Branches") == 0 && Bag.Stacks.size() == 1);
	CHECK(!Bag.Add("Clay", 0));
}

static void TestCrafting()
{
	const FRecipe& Cup = GRecipes[FindRecipe("WoodCup")];
	FBag Bag;
	Bag.Add("Branches", 2);
	// Understanding comes first, then the place, then the tool, then the materials; nothing is taken when it fails.
	CHECK(CheckCraft(Cup, Bag, Workbench, KnowsNone()).Issue == NotUnderstood);
	CHECK(CheckCraft(Cup, Bag, Hand, KnowsAll()).Issue == WrongPlace);
	CHECK(CheckCraft(Cup, Bag, Workbench, KnowsAll()).Issue == MissingTool);
	CHECK(!Craft(Cup, Bag, Workbench, KnowsAll()));
	CHECK(Bag.Count("Branches") == 2);
	Bag.Add("Knife");
	CHECK(Craft(Cup, Bag, Workbench, KnowsAll()));
	CHECK(Bag.Count("WoodCup") == 1 && Bag.Count("Branches") == 0 && Bag.Count("Knife") == 1);   // the tool is kept

	// A hand recipe works anywhere.
	const FRecipe& Kind = GRecipes[FindRecipe("Kindling")];
	Bag.Add("Branches", 2);
	CHECK(Craft(Kind, Bag, Cauldron, KnowsNone()));
	CHECK(Bag.Count("Kindling") == 1);

	// Either cup will do for tea; the wooden one is taken when it is the only one.
	const FRecipe& Tea = GRecipes[FindRecipe("Tea")];
	Bag.Add("Herbs", 2);
	CHECK(Craft(Tea, Bag, Hearth, KnowsAll()));
	CHECK(Bag.Count("Tea") == 1 && Bag.Count("WoodCup") == 0);
	CHECK(CheckCraft(Tea, Bag, Hearth, KnowsAll()).Issue == MissingItem);

	// Same inputs, same result, every time.
	FBag A, B;
	A.Add("Clay", 2); A.Add("Kindling", 1);
	B = A;
	const FRecipe& Fire = GRecipes[FindRecipe("ClayCup")];
	CHECK(Craft(Fire, A, Hearth, KnowsAll()) && Craft(Fire, B, Hearth, KnowsAll()));
	CHECK(A.Count("ClayCup") == 2 && B.Count("ClayCup") == 2);

	// A dye recipe adds to the vats, not to the satchel.
	const FRecipe& Ochre = GRecipes[FindRecipe("Ochre")];
	FBag C;
	C.Add("Ochre", 1); C.Add("Mortar", 1);
	int32_t Dye = -1, N = 0;
	CHECK(Craft(Ochre, C, Workbench, KnowsAll(), &Dye, &N));
	CHECK(Dye == WWTextiles::Ochre && N == 2 && C.Count("Ochre") == 0 && C.Count("Mortar") == 1);
}

static void TestGathering()
{
	FGatherContext Day;
	Day.Knows = KnowsNone();
	// The same plant picked the same time gives the same handful.
	for (uint32_t Seed = 1; Seed < 200; ++Seed)
	{
		const std::vector<FGathered> A = Gather(Oak, Day, Seed), B = Gather(Oak, Day, Seed);
		CHECK(A.size() == B.size());
		bool bBranches = false;
		for (size_t I = 0; I < A.size() && I < B.size(); ++I)
		{
			CHECK(A[I].Item == B[I].Item && A[I].Dye == B[I].Dye && A[I].Count == B[I].Count);
			const FYield* Row = nullptr;
			for (const FYield& Y : GSources[Oak].Yields) { if ((Y.Item && A[I].Item == Y.Item) || (!Y.Item && Y.Dye == A[I].Dye)) { Row = &Y; } }
			CHECK(Row && A[I].Count >= Row->Min && A[I].Count <= Row->Max);
			bBranches = bBranches || A[I].Item == "Branches";
		}
		CHECK(bBranches);   // a sure yield is always there
	}
	// Ochre is only told apart from plain earth by someone who understands earth.
	CHECK(Gather(HighGround, Day, 7).empty());
	FGatherContext Knowing = Day;
	Knowing.Knows = KnowsAll();
	CHECK(Gather(HighGround, Knowing, 7).size() == 1 && Gather(HighGround, Knowing, 7)[0].Item == "Ochre");
	// Moonbloom grows only on high ground and opens only at night, in place of the day's flowers.
	FGatherContext Night = Day;
	Night.bNight = true;
	Night.bHigh = true;
	const std::vector<FGathered> Moon = Gather(Wildflower, Night, 3);
	CHECK(Moon.size() == 1 && Moon[0].Dye == WWTextiles::Moonbloom);
	Night.bHigh = false;
	for (const FGathered& G : Gather(Wildflower, Night, 3)) { CHECK(G.Dye != WWTextiles::Moonbloom); }
	// Chances are kept to over many pickings.
	int32_t Flint = 0;
	for (uint32_t Seed = 0; Seed < 2000; ++Seed)
	{
		for (const FGathered& G : Gather(Boulder, Day, Seed)) { Flint += G.Item == "Flint" ? 1 : 0; }
	}
	CHECK(Flint > 500 && Flint < 900);   // 35 % of 2000 = 700
}

static void TestTrials()
{
	// Every trial has an outcome in the knowledge catalogue, uses a real item, and happens at a real place.
	for (int32_t I = 0; I < GNumTrials; ++I)
	{
		const FTrial& T = GTrials[I];
		CHECK(T.Station > Hand && T.Station < StationCount && T.Label && T.Label[0]);
		CHECK(Topic(T.A) && Topic(T.B) && FindItem(T.Uses) >= 0);
		const WWKnowledge::FReaction* R = WWKnowledge::FindReaction(WWKnowledge::GReactions, WWKnowledge::GNumReactions, T.A, T.B);
		CHECK(R && R->Result && Topic(R->Result) && (Topic(R->Result)->Paths & WWKnowledge::Experiment));
	}
	// The ideas recipes rest on that can be learned by experiment have a trial or an element weaving that gives them.
	for (int32_t R = 0; R < GNumRecipes; ++R)
	{
		for (const char* Need : GRecipes[R].Needs)
		{
			const WWKnowledge::FTopic* Tp = Need ? Topic(Need) : nullptr;
			if (!Tp || !(Tp->Paths & WWKnowledge::Experiment)) { continue; }
			bool bWay = false;
			for (int32_t X = 0; X < WWKnowledge::GNumReactions; ++X)
			{
				const WWKnowledge::FReaction& Re = WWKnowledge::GReactions[X];
				if (!Re.Result || std::strcmp(Re.Result, Need) != 0) { continue; }
				const bool bElements = std::strncmp(Re.A, "Element.", 8) == 0 && std::strncmp(Re.B, "Element.", 8) == 0;
				bool bTrial = false;
				for (int32_t T = 0; T < GNumTrials; ++T)
				{
					bTrial = bTrial || (WWKnowledge::FindReaction(WWKnowledge::GReactions, WWKnowledge::GNumReactions, GTrials[T].A, GTrials[T].B) == &Re);
				}
				bWay = bWay || bElements || bTrial;
			}
			CHECK(bWay);
		}
	}
}

static void TestKeepsakesMatchRewards()
{
	// The sixteen rewards of the old places, as the puzzle manager names them: each is an item, so older saves move by name.
	const char* const Rewards[] = {
		"A pouch of moonpetal seeds", "A vial of river-pearl dust", "A sprig of everbloom", "A bundle of silverleaf",
		"A blueprint for a rune-locked door", "A jar of starlight dust", "An enchanted reading lamp", "A cutting of whispering ivy",
		"A wand core of storm-struck oak", "A shard of dragon-glass", "A blueprint for a floating stair", "A lens that shows hidden writing",
		"The egg of an ember wren", "A staff head of living amber", "A key with no lock", "A map of a place that is not there by day",
	};
	for (const char* Name : Rewards)
	{
		const int32_t I = FindItemByName(Name);
		CHECK(I >= 0 && GItems[I].Kind == Keepsake);
	}
}

int main()
{
	TestCatalogue();
	TestBooks();
	TestReachable();
	TestBag();
	TestCrafting();
	TestGathering();
	TestTrials();
	TestKeepsakesMatchRewards();
	// The knowledge catalogue still obeys its rules with the new crafts in it.
	int32_t Bad = -1;
	CHECK(WWKnowledge::ValidateCatalogue(WWKnowledge::GTopics, WWKnowledge::GNumTopics, &Bad) == WWKnowledge::Ok);
	if (GFailures == 0) { std::printf("items: all tests passed\n"); }
	return GFailures == 0 ? 0 : 1;
}

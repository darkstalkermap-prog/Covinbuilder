// Textile trades tests (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWTextiles.h"
#include "../../Source/ArcaneRealms/Core/WWKnowledgeData.h"

#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWTextiles;

static FYarn PreparedYarn(int32_t Fibre, float Care = 1.f)
{
	FFibreLot Lot;
	Lot.Fibre = Fibre;
	while (!ReadyToSpin(Lot)) { CHECK(DoStep(Lot, NextStep(Lot), Care)); }
	FYarn Y;
	CHECK(SpinYarn(Lot, nullptr, 0.f, Medium, Care, Y));
	return Y;
}

static void TestTables()
{
	for (int32_t F = 0; F < FibreCount; ++F)
	{
		CHECK(FindFibre(GFibres[F].Id) == F);
		CHECK(NumSteps(F) >= 1 && NumSteps(F) <= 5);
		CHECK(GFibres[F].Knowledge && std::strncmp(GFibres[F].Knowledge, "Textile.", 8) == 0);
	}
	for (int32_t P = 0; P < PatternCount; ++P)
	{
		CHECK(FindPattern(GPatterns[P].Id) == P);
		CHECK(NumParams(P) >= 1);
		float Params[MaxParams];
		DefaultParams(P, Params);
		CHECK(std::fabs(MetresNeeded(P, Params) - GPatterns[P].Metres) < 1e-4f);
	}
	// Nothing in the wardrobe belongs to a sex or a class: no such field exists, and every slot is used.
	bool Used[SlotCount] = {};
	for (int32_t P = 0; P < PatternCount; ++P) { Used[GPatterns[P].Slot] = true; }
	for (int32_t S = 0; S < SlotCount; ++S) { CHECK(Used[S]); }
	// A named wizard's own pieces: whose they are is written on them, and everyone else's patterns name no one.
	int32_t Own = 0;
	for (int32_t P = 0; P < PatternCount; ++P)
	{
		CHECK(GPatterns[P].Wearer != nullptr);
		if (IsOwnPiece(P))
		{
			++Own;
			CHECK(std::strcmp(GPatterns[P].Wearer, "Ashroad") == 0);
		}
	}
	CHECK(Own == 3 && IsOwnPiece(AshroadRobes) && IsOwnPiece(AshroadHat) && IsOwnPiece(AshroadBoots) && !IsOwnPiece(Boots) && !IsOwnPiece(-1));
}

static void TestPreparation()
{
	FFibreLot Lin;
	Lin.Fibre = WWTextiles::Flax;
	CHECK(NextStep(Lin) == Ret);
	CHECK(!DoStep(Lin, Hackle, 1.f));   // steps must be done in order
	CHECK(!ReadyToSpin(Lin));
	FYarn Y;
	CHECK(!SpinYarn(Lin, nullptr, 0.f, Medium, 1.f, Y));
	while (!ReadyToSpin(Lin)) { CHECK(DoStep(Lin, NextStep(Lin), 1.f)); }
	CHECK(NextStep(Lin) == Spin);
	CHECK(SpinYarn(Lin, nullptr, 0.f, Fine, 1.f, Y));
	CHECK(Y.Fibre == Lin.Fibre && Y.Quality > 0.99f);
	// Rushing costs quality but never blocks.
	FFibreLot Rushed;
	Rushed.Fibre = Wool;
	while (!ReadyToSpin(Rushed)) { CHECK(DoStep(Rushed, NextStep(Rushed), 0.f)); }
	FYarn R;
	CHECK(SpinYarn(Rushed, nullptr, 0.f, Medium, 0.f, R));
	CHECK(R.Quality < 0.5f && R.Quality > 0.f);
	// A blend carries both fibres and the magic fibre's effect.
	FFibreLot Moon;
	Moon.Fibre = Moonpetal;
	while (!ReadyToSpin(Moon)) { DoStep(Moon, NextStep(Moon), 1.f); }
	FFibreLot W;
	W.Fibre = Wool;
	while (!ReadyToSpin(W)) { DoStep(W, NextStep(W), 1.f); }
	FYarn B;
	CHECK(SpinYarn(W, &Moon, 0.3f, Medium, 1.f, B));
	CHECK(B.Fibre2 == Moonpetal && (B.Effects & Luminous));
	CHECK(FibreProp(B, &FFibreDef::Magic) > GFibres[Wool].Magic);
}

static void TestDyeing()
{
	// Madder with alum on wool is red; on cotton without mordant it is far paler.
	FYarn Wool1 = PreparedYarn(Wool), Cotton1 = PreparedYarn(Cotton);
	FDyeBath Red;
	Red.Dye[0] = Madder; Red.Amount[0] = 0.8f; Red.Mordant = Alum; Red.Temperature = 70.f; Red.Minutes = 90.f;
	Dye(Wool1, Red);
	const float H = Hue(Wool1.Colour);
	CHECK(H >= 0.f && (H < 30.f || H > 340.f));
	FDyeBath Plain = Red;
	Plain.Mordant = NoMordant;
	Dye(Cotton1, Plain);
	CHECK(Luma(Cotton1.Colour) > Luma(Wool1.Colour));
	// Indigo is blue and needs no mordant.
	FYarn Blue = PreparedYarn(Cotton);
	FDyeBath Vat;
	Vat.Dye[0] = Indigo; Vat.Amount[0] = 0.9f; Vat.Temperature = 50.f;
	Dye(Blue, Vat);
	const float HB = Hue(Blue.Colour);
	CHECK(HB > 190.f && HB < 260.f);
	// Overdyeing yellow on blue gives green, like real dyers do.
	FDyeBath Yellow;
	Yellow.Dye[0] = Marigold; Yellow.Amount[0] = 0.9f; Yellow.Mordant = Alum; Yellow.Temperature = 80.f;
	FYarn Green = Blue;
	Dye(Green, Yellow);
	const float HG = Hue(Green.Colour);
	CHECK(HG > 80.f && HG < 180.f);
	// Mixing both in one bath also goes green.
	FYarn Mixed = PreparedYarn(Wool);
	FDyeBath Both;
	Both.Dye[0] = Indigo; Both.Amount[0] = 0.7f; Both.Dye[1] = Marigold; Both.Amount[1] = 0.9f; Both.Mordant = Alum; Both.Temperature = 60.f;
	Dye(Mixed, Both);
	const float HM = Hue(Mixed.Colour);
	CHECK(HM > 70.f && HM < 190.f);
	// An iron mordant saddens: darker than alum.
	FYarn Sad = PreparedYarn(Wool), Bright = PreparedYarn(Wool);
	FDyeBath IronBath = Red;
	IronBath.Mordant = Iron;
	Dye(Sad, IronBath);
	Dye(Bright, Red);
	CHECK(Luma(Sad.Colour) < Luma(Bright.Colour));
	// More dye, darker colour; no dye, unchanged.
	FYarn Light = PreparedYarn(Wool), Dark = PreparedYarn(Wool), Undyed = PreparedYarn(Wool);
	FDyeBath L = Red, D = Red;
	L.Amount[0] = 0.2f; D.Amount[0] = 1.f;
	Dye(Light, L);
	Dye(Dark, D);
	CHECK(Luma(Dark.Colour) < Luma(Light.Colour));
	const FColour Before = Undyed.Colour;
	Dye(Undyed, FDyeBath());
	CHECK(ColourDistance(Before, Undyed.Colour) < 1e-5f);
	// Magical dyes bring their effect; fastness follows mordanting.
	FYarn Glow = PreparedYarn(Silk);
	FDyeBath MoonBath;
	MoonBath.Dye[0] = Moonbloom; MoonBath.Amount[0] = 0.6f; MoonBath.Mordant = Alum; MoonBath.Temperature = 30.f;
	Dye(Glow, MoonBath);
	CHECK(Glow.Effects & Luminous);
	FDyeBath Berries;
	Berries.Dye[0] = Elderberry; Berries.Amount[0] = 0.8f;
	FDyeBath BerriesAlum = Berries;
	BerriesAlum.Mordant = Alum;
	CHECK(BathFastness(Berries) < BathFastness(BerriesAlum));
	CHECK(BathFastness(Berries) < BathFastness(Red));
	// Variegated yarn keeps two colours.
	FYarn Var = PreparedYarn(Wool);
	DyeVariegated(Var, Red, Vat);
	CHECK((Var.Effects & Variegated) && ColourDistance(Var.Colour, Var.Colour2) > 0.1f);
	// The grimoire's recipe text names what was used.
	const std::string Text = RecipeText(Both);
	CHECK(Text.find("Indigo") != std::string::npos && Text.find("alum") != std::string::npos);
}

static void TestMotifs()
{
	for (int32_t M = 0; M < BuiltinMotifCount; ++M)
	{
		const FMotif Motif = BuiltinMotif(M);
		CHECK(Motif.Count() > 6 && Motif.Count() < 200);
		CHECK(Motif.Name == BuiltinMotifName(M));
	}
	FMotif Own;
	Own.Set(3, 4, true);
	CHECK(Own.Get(3, 4) && !Own.Get(4, 3) && Own.Count() == 1);
	Own.Set(3, 4, false);
	CHECK(Own.Count() == 0);
	Own.Set(-1, 40, true);   // out of the grid: ignored
	CHECK(Own.Count() == 0);
}

static void TestWeaving()
{
	const FYarn Wool1 = PreparedYarn(Wool), Silk1 = PreparedYarn(Silk), Hemp1 = PreparedYarn(Hemp);
	FFabric PlainWool, SatinSilk, Canvas;
	CHECK(Weave(PlainWeave, Wool1, Wool1, Standard, -1, 1.f, PlainWool));
	CHECK(Weave(Satin, Silk1, Silk1, Standard, -1, 1.f, SatinSilk));
	CHECK(Weave(Twill, Hemp1, Hemp1, Dense, -1, 1.f, Canvas));
	const FFabricProps W = FabricProps(PlainWool), S = FabricProps(SatinSilk), C = FabricProps(Canvas);
	CHECK(W.Warmth > S.Warmth);          // wool is warmer than silk
	CHECK(S.Sheen > W.Sheen);            // satin silk shines
	CHECK(S.Drape > C.Drape);            // and drapes where dense hemp twill stands stiff
	CHECK(C.Durability > S.Durability);  // the canvas outlasts it
	// Only patterned weaves keep a motif.
	FFabric P;
	CHECK(Weave(PlainWeave, Wool1, Wool1, Standard, MotifStars, 1.f, P) && P.Motif == -1);
	CHECK(Weave(Brocade, Silk1, Silk1, Standard, MotifStars, 1.f, P) && P.Motif == MotifStars);
	// Spellweave needs a magical weft.
	CHECK(!CanWeave(Spellweave, Wool1, Wool1));
	const FYarn Star = PreparedYarn(Starsilk);
	CHECK(CanWeave(Spellweave, Wool1, Star));
	FFabric Spell;
	CHECK(Weave(Spellweave, Wool1, Star, Standard, MotifRunes, 1.f, Spell));
	CHECK(FabricProps(Spell).Magic > FabricProps(PlainWool).Magic);
	// A warp-faced satin shows its warp colour.
	FYarn Blue = PreparedYarn(Silk);
	FDyeBath Vat;
	Vat.Dye[0] = Indigo; Vat.Amount[0] = 1.f;
	Dye(Blue, Vat);
	FFabric Sat;
	CHECK(Weave(Satin, Blue, Silk1, Standard, -1, 1.f, Sat));
	CHECK(ColourDistance(FabricProps(Sat).Colour, Blue.Colour) < ColourDistance(FabricProps(Sat).Colour, Silk1.Colour));
	CHECK(!Weave(-1, Wool1, Wool1, Standard, -1, 1.f, P));
}

static void TestSewingAndValue()
{
	const FYarn Wool1 = PreparedYarn(Wool);
	FFabric Cloth;
	CHECK(Weave(Twill, Wool1, Wool1, Standard, -1, 1.f, Cloth));
	Cloth.Metres = 10.f;
	float Params[MaxParams];
	DefaultParams(TravelRobe, Params);
	FGarment Robe;
	float Left = 0.f;
	CHECK(Sew(TravelRobe, Params, Cloth, 1.f, Robe, &Left));
	CHECK(std::fabs(Left - (10.f - MetresNeeded(TravelRobe, Params))) < 1e-4f);
	// Too little cloth: refused.
	FFabric Scrap = Cloth;
	Scrap.Metres = 1.f;
	FGarment No;
	CHECK(!Sew(TravelRobe, Params, Scrap, 1.f, No));
	// A longer, fuller robe needs more cloth.
	float Long[MaxParams];
	DefaultParams(TravelRobe, Long);
	Long[0] = 1.f;
	CHECK(MetresNeeded(TravelRobe, Long) > MetresNeeded(TravelRobe, Params));
	// Embroidery, trim and enchantment raise value and beauty; wear lowers value; mending restores it.
	const FGarmentProps Plain = GarmentProps(Robe);
	FGarment Fine = Robe;
	FEmbroidery E;
	E.Thread = GoldThread;
	Fine.Embroidery.push_back(E);
	Fine.Trim = 3;
	const FGarmentProps Rich = GarmentProps(Fine);
	CHECK(Rich.Value > Plain.Value && Rich.Beauty > Plain.Beauty);
	FGarment Worn = Robe;
	Worn.Wear = 0.8f;
	CHECK(GarmentProps(Worn).Value < Plain.Value);
	Mend(Worn, 1.f);
	CHECK(Worn.Wear < 0.8f);
	CHECK(Plain.Warmth > 0.f && Plain.Weight > 0.f);
	// Enchantments need cloth that will hold them.
	CHECK(!EnchantBlocker(Robe, Featherlight).empty());
	const FYarn Star = PreparedYarn(Starsilk);
	FFabric Spell;
	CHECK(Weave(Spellweave, Star, Star, Standard, MotifRunes, 1.f, Spell));
	Spell.Metres = 10.f;
	FGarment Magic;
	CHECK(Sew(TravelRobe, Params, Spell, 1.f, Magic));
	CHECK(EnchantBlocker(Magic, Featherlight).empty());
	CHECK(!EnchantBlocker(Magic, WardingRunes).empty());
	FEmbroidery Ward;
	Ward.Motif = MotifRunes;
	Ward.bWarding = true;
	Magic.Embroidery.push_back(Ward);
	CHECK(EnchantBlocker(Magic, WardingRunes).empty());
	Magic.Enchantments = Featherlight | WardingRunes;
	FGarment Heavy = Magic;
	Heavy.Enchantments = 0;
	CHECK(GarmentProps(Magic).Weight < GarmentProps(Heavy).Weight);
	CHECK(GarmentProps(Magic).Protection > GarmentProps(Heavy).Protection);
	// Leather goods do not need woven cloth.
	float BeltParams[MaxParams];
	DefaultParams(Belt, BeltParams);
	FGarment B;
	CHECK(Sew(Belt, BeltParams, Scrap, 1.f, B));
}

static void TestShop()
{
	FShop Shop;
	Shop.Taste.Hue = 220.f;
	const FYarn Wool1 = PreparedYarn(Wool);
	FFabric Cloth;
	Weave(Twill, Wool1, Wool1, Standard, -1, 1.f, Cloth);
	Cloth.Metres = 10.f;
	float Params[MaxParams];
	DefaultParams(Cloak, Params);
	FGarment G;
	CHECK(Sew(Cloak, Params, Cloth, 1.f, G));
	Shop.Lines.push_back(MakeGarmentLine(G, 2, 3));
	const int64_t Start = Shop.Money;
	int64_t Purse = 100000;
	const int64_t Total = Start + Purse;
	int32_t Paid = 0;
	CHECK(Buy(Shop, 0, Purse, &Paid));
	CHECK(Paid > 0 && Shop.Money + Purse == Total);
	CHECK(Buy(Shop, 0, Purse));
	CHECK(!Buy(Shop, 0, Purse));       // sold out
	int64_t Poor = 1;
	Shop.Lines[0].Stock = 1;
	CHECK(!Buy(Shop, 0, Poor) && Poor == 1);
	// Scarcity raises the price.
	FShopLine L = Shop.Lines[0];
	L.Stock = 0;
	const float Scarce = AskingPrice(L);
	L.Stock = 10;
	CHECK(AskingPrice(L) < Scarce);
	// Selling: the shop pays less than it asks and stops wanting more when overstocked.
	FGarment Mine = G;
	Mine.Maker = "Player";
	Mine.Design = "My cloak";
	int64_t Wallet = 0;
	const int64_t Before = Shop.Money + Wallet;
	const int32_t Got = SellGarment(Shop, Mine, Wallet);
	CHECK(Got > 0 && Wallet == Got && Shop.Money + Wallet == Before);
	CHECK(Shop.Lines.back().bPlayerMade);
	for (int32_t I = 0; I < 10; ++I) { SellGarment(Shop, Mine, Wallet); }
	CHECK(SellGarment(Shop, Mine, Wallet) == 0);
	// No shop buys a named wizard's own clothes.
	{
		FShop Fresh;
		int64_t Coins = 0;
		const FGarment His = ReadyMade(AshroadRobes, Cloth, "Ashroad's mantle and robes", "Ashroad");
		CHECK(SellGarment(Fresh, His, Coins) == 0 && Coins == 0 && Fresh.Lines.empty());
	}
	// Days pass: customers buy, tailors restock, money stays accounted for (money leaves only to suppliers).
	for (int32_t D = 0; D < 30; ++D)
	{
		const int64_t M0 = Shop.Money, E0 = Shop.Earned, S0 = Shop.Spent;
		StepShopDay(Shop);
		CHECK(Shop.Money - M0 == (Shop.Earned - E0) - (Shop.Spent - S0));
		for (const FShopLine& Line : Shop.Lines) { CHECK(Line.Stock >= 0); }
	}
	CHECK(Shop.Earned > 0);
}

/** Every craft rule names knowledge that exists in the grimoire's catalogue. */
static void TestKnowledgeLinks()
{
	auto Known = [](const char* Id) { return WWKnowledge::FindTopic(WWKnowledge::GTopics, WWKnowledge::GNumTopics, Id) >= 0; };
	for (int32_t F = 0; F < FibreCount; ++F) { CHECK(Known(GFibres[F].Knowledge)); }
	for (int32_t D = 0; D < DyeCount; ++D) { CHECK(Known(GDyes[D].Knowledge)); }
	for (int32_t W = 0; W < WeaveCount; ++W) { CHECK(Known(GWeaves[W].Knowledge)); }
	for (int32_t P = 0; P < PatternCount; ++P)
	{
		CHECK(Known(GPatterns[P].Knowledge));
		// Everyday clothes are understood from the start; nothing else is.
		const int32_t T = WWKnowledge::FindTopic(WWKnowledge::GTopics, WWKnowledge::GNumTopics, GPatterns[P].Knowledge);
		CHECK(T < 0 || WWKnowledge::GTopics[T].bStarting == GPatterns[P].bCommon);
	}
	for (int32_t T = 0; T < TechniqueCount; ++T) { CHECK(Known(TechniqueTopic(T))); }
	for (int32_t E = 0; E < EnchantmentCount; ++E) { CHECK(Known(GEnchantments[E].Knowledge)); }
}

static void TestInventoryFlow()
{
	FInventory Inv;
	Inv.Raw[Wool] = 6;
	Inv.Dyes[Indigo] = 4;
	Inv.Mordants[Alum] = 2;
	CHECK(!StartLot(Inv, Wool, 7));
	CHECK(StartLot(Inv, Wool, 4));
	CHECK(Inv.Raw[Wool] == 2 && Inv.Lots.size() == 1);
	CHECK(!SpinLot(Inv, 0, -1, 0.f, Medium, 1.f));        // not prepared yet
	while (!ReadyToSpin(Inv.Lots[0])) { CHECK(PrepareLot(Inv, 0, 1.f)); }
	CHECK(SpinLot(Inv, 0, -1, 0.f, Medium, 1.f));
	CHECK(Inv.Lots.empty() && Inv.Yarns.size() == 1 && Inv.Yarns[0].Hanks == 4);
	// Dye two of the four hanks blue; the bath needs its dye.
	FDyeBath Blue;
	Blue.Dye[0] = Indigo; Blue.Amount[0] = 1.f;
	CHECK(!DyeBlocker(Inv, Blue, 5).empty());
	CHECK(DyeHanks(Inv, 0, 2, Blue));
	CHECK(Inv.Dyes[Indigo] == 2 && Inv.Yarns.size() == 2);
	int32_t BlueYarn = Inv.Yarns[0].Hanks == 2 && Hue(Inv.Yarns[0].Colour) > 150.f ? 0 : 1;
	const int32_t Plain = 1 - BlueYarn;
	CHECK(Inv.Yarns[Plain].Hanks == 2 && Inv.Yarns[BlueYarn].Hanks == 2);
	// Blue warp, natural weft: a two-hank bolt.
	CHECK(WeaveBolt(Inv, BlueYarn, Plain, 2, Twill, Standard, -1, FColour{}, 1.f));
	CHECK(Inv.Yarns.empty() && Inv.Fabrics.size() == 1 && Inv.Fabrics[0].Metres > 3.f);
	// Sew a cloak, the rest of the bolt is kept.
	FGarment Design;
	Design.Pattern = Cloak;
	DefaultParams(Cloak, Design.Params);
	Design.Name = "Blue cloak";
	Design.Maker = "Me";
	const float Before = Inv.Fabrics[0].Metres;
	const bool bSewn = SewFromInventory(Inv, Design, 0, -1, 1.f);
	CHECK(bSewn == (Before >= MetresNeeded(Cloak, Design.Params)));
	if (bSewn) { CHECK(Inv.Garments.size() == 1 && Inv.Garments[0].Name == "Blue cloak"); }
	// Leather needs hides.
	FGarment BeltDesign;
	BeltDesign.Pattern = Belt;
	DefaultParams(Belt, BeltDesign.Params);
	CHECK(!SewFromInventory(Inv, BeltDesign, -1, -1, 1.f));
	Inv.Hides = 3;
	CHECK(SewFromInventory(Inv, BeltDesign, -1, -1, 1.f));
	CHECK(Inv.Hides < 3);
	// A named wizard's own pieces cannot be cut at the table.
	FGarment HisBoots;
	HisBoots.Pattern = AshroadBoots;
	DefaultParams(AshroadBoots, HisBoots.Params);
	const size_t Owned = Inv.Garments.size();
	Inv.Hides = 9;
	CHECK(!SewFromInventory(Inv, HisBoots, -1, -1, 1.f) && Inv.Garments.size() == Owned && Inv.Hides == 9);
}

static void TestText()
{
	FInventory Inv;
	Inv.Coins = 123456789012LL;
	Inv.Raw[Silk] = 3;
	Inv.Dyes[Madder] = 7;
	Inv.Mordants[Iron] = 2;
	Inv.Hides = 4;
	FFibreLot L; L.Fibre = Flax; L.StepsDone = 2; L.Quality = 0.8f; L.Hanks = 3;
	Inv.Lots.push_back(L);
	Inv.Yarns.push_back(PreparedYarn(Alpaca));
	Inv.Fabrics.push_back(PlainCloth(Wool, Twill, FColour{ 0.1f, 0.2f, 0.5f }, 3.5f));
	FGarment G = ReadyMade(TravelRobe, PlainCloth(Wool, Twill, FColour{ 0.3f, 0.3f, 0.3f }, 5.f), "Grey travelling robe", "Mistress Weft");
	FEmbroidery E; E.Motif = MotifVines; E.Placement = AtCuffs; E.Thread = SilverThread;
	G.Embroidery.push_back(E);
	G.Enchantments = Waterproof;
	Inv.Garments.push_back(G);
	const std::string Text = InventoryToText(Inv);
	FInventory Back;
	CHECK(InventoryFromText(Text, Back));
	CHECK(Back.Coins == Inv.Coins && Back.Raw[Silk] == 3 && Back.Dyes[Madder] == 7 && Back.Mordants[Iron] == 2 && Back.Hides == 4);
	CHECK(Back.Lots.size() == 1 && Back.Lots[0].StepsDone == 2 && Back.Lots[0].Hanks == 3);
	CHECK(Back.Yarns.size() == 1 && Back.Yarns[0].Fibre == Alpaca);
	CHECK(Back.Fabrics.size() == 1 && std::fabs(Back.Fabrics[0].Metres - 3.5f) < 1e-3f);
	CHECK(Back.Garments.size() == 1 && Back.Garments[0].Name == "Grey travelling robe" && Back.Garments[0].Maker == "Mistress Weft");
	CHECK(Back.Garments[0].Embroidery.size() == 1 && Back.Garments[0].Embroidery[0].Thread == SilverThread && Back.Garments[0].Enchantments == Waterproof);
	CHECK(InventoryToText(Back) == Text);
	CHECK(!InventoryFromText("nonsense", Back));
	CHECK(!InventoryFromText(Text.substr(0, Text.size() / 2), Back));
	FMotif M = BuiltinMotif(MotifOwl);
	M.Name = "My owl";
	FMotif MB;
	CHECK(MotifFromText(MotifToText(M), MB) && MB.Name == "My owl" && MB.Count() == M.Count());
	FShop Shop;
	Shop.Lines.push_back(MakeGarmentLine(G, 2, 3));
	FShop SB;
	CHECK(ShopFromText(ShopToText(Shop), SB) && SB.Lines.size() == 1 && SB.Lines[0].Item.Name == G.Name && SB.Money == Shop.Money);
}

int main()
{
	TestInventoryFlow();
	TestText();
	TestKnowledgeLinks();
	TestTables();
	TestPreparation();
	TestDyeing();
	TestMotifs();
	TestWeaving();
	TestSewingAndValue();
	TestShop();
	if (GFailures == 0) { std::printf("textiles: all tests passed\n"); }
	return GFailures == 0 ? 0 : 1;
}

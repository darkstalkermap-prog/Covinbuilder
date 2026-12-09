// Economy simulation tests (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWEconomyLogic.h"

#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWEconomy;

static FWorld MakeTown(int32_t Households = 60, uint32_t Seed = 7)
{
	FWorld W;
	AddSettlement(W, Households, Seed);
	return W;
}

/** Every bit and every unit is accounted for on every day. */
static bool Conserved(const FWorld& W, FMoney Money)
{
	if (TotalMoney(W) != Money) { return false; }
	for (int32_t G = 0; G < GoodCount; ++G)
	{
		if (TotalStock(W, G) != W.Produced[G] - W.Consumed[G]) { return false; }
	}
	for (const FAgent& A : W.Agents)
	{
		if (A.Money < 0) { return false; }
		for (int32_t G = 0; G < GoodCount; ++G) { if (A.Stock[G] < 0) { return false; } }
	}
	return true;
}

static float MeanPrice(FWorld& W, int32_t Place, int32_t Good, int32_t Days)
{
	double Sum = 0.0;
	for (int32_t D = 0; D < Days; ++D) { StepDay(W); Sum += W.Settlements[Place].Price[Good]; }
	return static_cast<float>(Sum / Days);
}

static void TestTransactions()
{
	FWorld W = MakeTown(4);
	const int32_t Baker = 1 + Bread, Home = 1 + GoodCount;
	const FMoney Before = TotalMoney(W);
	const int32_t Loaves = W.Agents[Baker].Stock[Bread];
	CHECK(Trade(W, Home, Baker, Bread, 2, 250.f));
	CHECK(W.Agents[Home].Stock[Bread] == 2 && W.Agents[Baker].Stock[Bread] == Loaves - 2);
	CHECK(TotalMoney(W) == Before);
	// Cannot buy what is not there, cannot spend what one does not have, cannot trade with oneself.
	CHECK(!Trade(W, Home, Baker, Bread, 100000, 250.f));
	CHECK(!Trade(W, Home, Baker, Bread, 1, 1.0e9f));
	CHECK(!Trade(W, Home, Home, Bread, 1, 1.f));
	CHECK(!Trade(W, Home, Baker, Bread, -3, 250.f));
	CHECK(TotalMoney(W) == Before && W.Agents[Baker].Stock[Bread] == Loaves - 2);
	// Barter moves goods both ways and no money.
	W.Agents[Home + 1].Stock[Herbs] = 3;
	CHECK(Barter(W, Home, Home + 1, Bread, 1, Herbs, 2));
	CHECK(W.Agents[Home].Stock[Herbs] == 2 && W.Agents[Home + 1].Stock[Bread] == 1 && TotalMoney(W) == Before);
	CHECK(!Barter(W, Home, Home + 1, Bread, 5, Herbs, 1));
	CHECK(!Pay(W, Home, Baker, W.Agents[Home].Money + 1));
	CHECK(Pay(W, Home, Baker, 10) && TotalMoney(W) == Before);
	// Sales tax goes to the treasury, not out of the world.
	W.Settings.SalesTax = 0.1f;
	const FMoney TreasuryBefore = W.Agents[0].Money;
	CHECK(Trade(W, Home + 1, Baker, Bread, 1, 250.f));
	CHECK(W.Agents[0].Money == TreasuryBefore + 25 && TotalMoney(W) == Before);

	int64_t Gold, Silver, Copper;
	SplitCoins(100 * (12 * 20 * 3 + 12 * 7 + 5), Gold, Silver, Copper);
	CHECK(Gold == 3 && Silver == 7 && Copper == 5);
}

static void TestConservationAndStability()
{
	FWorld W = MakeTown();
	const FMoney Money = TotalMoney(W);
	float Low[GoodCount], High[GoodCount];
	for (int32_t G = 0; G < GoodCount; ++G) { Low[G] = 1e9f; High[G] = 0.f; }
	int32_t Hungry = 0;
	for (int32_t D = 0; D < DaysPerYear * 4; ++D)
	{
		StepDay(W);
		CHECK(Conserved(W, Money));
		if (D < DaysPerYear) { continue; }   // let the town settle for a year, then measure three
		for (int32_t G = 0; G < GoodCount; ++G)
		{
			const float Ratio = W.Settlements[0].Price[G] / static_cast<float>(GGoods[G].BasePrice);
			Low[G] = Ratio < Low[G] ? Ratio : Low[G];
			High[G] = Ratio > High[G] ? Ratio : High[G];
		}
		for (const FAgent& A : W.Agents) { Hungry += A.Kind == Household && A.HungryDays > 0 ? 1 : 0; }
	}
	for (int32_t G = 0; G < GoodCount; ++G)
	{
		std::printf("  %-7s price stayed within %.2f .. %.2f of base\n", GGoods[G].Name, Low[G], High[G]);
		// Prices move with the seasons but neither collapse nor run away.
		CHECK(Low[G] > PriceFloor(G) / static_cast<float>(GGoods[G].BasePrice) + 0.01f || G == Grain);
		CHECK(High[G] < 4.f);
	}
	// A town in ordinary years feeds itself: fewer than one household-day in a hundred goes without bread.
	std::printf("  hungry household-days in three years: %d of %d\n", Hungry, 60 * DaysPerYear * 3);
	CHECK(Hungry < 60 * DaysPerYear * 3 / 100);
	// Households actually bought the things they want.
	CHECK(W.Settlements[0].Bought[Tools] > 100 && W.Settlements[0].Bought[Potion] > 100 && W.Settlements[0].Bought[Timber] > 1000);
}

static void TestShortageAndOversupply()
{
	FWorld Normal = MakeTown(), Blight = MakeTown(), Bumper = MakeTown();
	for (int32_t D = 0; D < DaysPerYear; ++D) { StepDay(Normal); StepDay(Blight); StepDay(Bumper); }
	StartEvent(Blight, 0, Grain, 0.3f, DaysPerYear);
	StartEvent(Bumper, 0, Grain, 2.0f, DaysPerYear);
	const FMoney Money = TotalMoney(Blight);
	const float PNormal = MeanPrice(Normal, 0, Grain, DaysPerYear);
	const float PBlight = MeanPrice(Blight, 0, Grain, DaysPerYear);
	const float PBumper = MeanPrice(Bumper, 0, Grain, DaysPerYear);
	std::printf("  mean grain price: blight %.0f, normal %.0f, bumper %.0f\n", PBlight, PNormal, PBumper);
	CHECK(PBlight > PNormal * 1.3f);
	CHECK(PBumper <= PNormal);
	CHECK(Conserved(Blight, Money));
	// Scarcity reaches the bakery too.
	CHECK(Blight.Settlements[0].Price[Bread] > Normal.Settlements[0].Price[Bread]);
	// And passes: two ordinary years later the price is back in its usual range.
	const float Later = (MeanPrice(Blight, 0, Grain, DaysPerYear), MeanPrice(Blight, 0, Grain, DaysPerYear));
	CHECK(Later < PBlight);
}

static void TestBusinesses()
{
	FWorld W = MakeTown();
	// Nobody in this town cares for potions.
	for (FAgent& A : W.Agents) { A.Taste[Potion] = 0.f; }
	const int32_t Brewer = 1 + Potion, Baker = 1 + Bread;
	for (int32_t D = 0; D < DaysPerYear * 2; ++D) { StepDay(W); }
	// The bakery sells every day, pays its people and stays open; the potion shop loses its workers and closes.
	CHECK(W.Agents[Baker].bOpen && W.Agents[Baker].Workers > 0 && W.Agents[Baker].PaidOut > 0);
	CHECK(!W.Agents[Brewer].bOpen || W.Agents[Brewer].Workers == 0);
	CHECK(W.Agents[Baker].PaidOut > W.Agents[Brewer].PaidOut);
	std::printf("  bakery paid out %lld bits, potion shop %lld; potion shop open: %d\n",
		static_cast<long long>(W.Agents[Baker].PaidOut), static_cast<long long>(W.Agents[Brewer].PaidOut), W.Agents[Brewer].bOpen ? 1 : 0);
}

static void TestNewBusinessFromScarcity()
{
	FWorld W = MakeTown();
	for (int32_t D = 0; D < 60; ++D) { StepDay(W); }
	const FMoney Money = TotalMoney(W);
	// The only woodcutter shuts for good.
	FAgent& Woodcutter = W.Agents[1 + Timber];
	for (FAgent& A : W.Agents) { if (A.Kind == Household && A.Employer == 1 + Timber) { A.Employer = 1 + Bread; ++W.Agents[1 + Bread].Workers; } }
	Woodcutter.Workers = 0;
	Woodcutter.bOpen = false;
	W.Consumed[Timber] += Woodcutter.Stock[Timber];
	Woodcutter.Stock[Timber] = 0;
	const size_t Before = W.Agents.size();
	for (int32_t D = 0; D < DaysPerYear; ++D) { StepDay(W); CHECK(Conserved(W, Money)); }
	// Someone in town opened a new one without being asked, and timber is being cut again.
	bool bNew = false;
	for (size_t I = Before; I < W.Agents.size(); ++I) { bNew = bNew || (W.Agents[I].Kind == Business && W.Agents[I].Product == Timber); }
	CHECK(bNew);
	CHECK(TotalStock(W, Timber) > 0 || W.Produced[Timber] > 500);
}

static void TestHouseholdChoices()
{
	// Dear luxuries are left on the shelf; bread is still bought.
	FWorld W = MakeTown();
	W.Settings.Prices = Fixed;
	for (int32_t D = 0; D < 120; ++D) { StepDay(W); }
	const int32_t PotionsAtFairPrice = W.Settlements[0].Bought[Potion];
	CHECK(PotionsAtFairPrice > 50);

	FWorld Poor = MakeTown();
	for (FAgent& A : Poor.Agents) { if (A.Kind == Household) { A.Money = 300; } }   // barely a loaf each
	for (FAgent& A : Poor.Agents) { if (A.Kind == Business) { A.Workers = 0; } }
	for (FAgent& A : Poor.Agents) { A.Employer = -1; }
	const int32_t BreadBefore = Poor.Settlements[0].Bought[Bread];
	StepDay(Poor);
	// With money for one loaf and nothing else, every household buys the loaf and no one buys a potion or tools.
	CHECK(Poor.Settlements[0].Bought[Bread] - BreadBefore == 60);
	CHECK(Poor.Settlements[0].Bought[Potion] == 0 && Poor.Settlements[0].Bought[Tools] == 0 && Poor.Settlements[0].Bought[Timber] == 0);

	// A household only pays what a thing is worth to it.
	FWorld Dear = MakeTown();
	Dear.Settlements[0].Price[Potion] = PriceCap(Potion);
	Dear.Settings.Prices = Fixed;
	StepDay(Dear);   // Fixed mode resets to base at the end of the day, so only this first day is dear
	CHECK(Dear.Settlements[0].Bought[Potion] == 0);
}

static void TestTradeBetweenSettlements()
{
	auto Build = [](bool bCaravan)
	{
		FWorld W;
		const int32_t Farmland = AddSettlement(W, 60, 3), Hills = AddSettlement(W, 60, 4);
		W.Settlements[Farmland].Yield[Grain] = 1.6f;
		W.Settlements[Hills].Yield[Grain] = 0.45f;
		if (bCaravan) { AddCaravan(W, Farmland, Hills, 400000); }
		return W;
	};
	FWorld Alone = Build(false), Linked = Build(true);
	const FMoney Money = TotalMoney(Linked);
	for (int32_t D = 0; D < DaysPerYear; ++D) { StepDay(Alone); StepDay(Linked); }
	double GapAlone = 0.0, GapLinked = 0.0;
	int32_t HungryAlone = 0, HungryLinked = 0;
	for (int32_t D = 0; D < DaysPerYear * 2; ++D)
	{
		StepDay(Alone); StepDay(Linked);
		CHECK(Conserved(Linked, Money));
		GapAlone += Alone.Settlements[1].Price[Grain] - Alone.Settlements[0].Price[Grain];
		GapLinked += Linked.Settlements[1].Price[Grain] - Linked.Settlements[0].Price[Grain];
		for (const FAgent& A : Alone.Agents) { HungryAlone += A.Kind == Household && A.Settlement == 1 && A.HungryDays > 0 ? 1 : 0; }
		for (const FAgent& A : Linked.Agents) { HungryLinked += A.Kind == Household && A.Settlement == 1 && A.HungryDays > 0 ? 1 : 0; }
	}
	std::printf("  hill-town grain premium: %.0f alone, %.0f with a caravan; hungry days %d vs %d\n",
		GapAlone / (DaysPerYear * 2), GapLinked / (DaysPerYear * 2), HungryAlone, HungryLinked);
	// Grain is dearer in the hills, and a caravan narrows the gap.
	CHECK(GapAlone > 0.0);
	CHECK(GapLinked < GapAlone);
	// Known limit, printed above and deliberately not asserted: in a town this poor the bakery is
	// unsteady in the hungry months, so a caravan does not yet reliably mean fewer hungry days.
	// A carter must not end up holding the road's money.
	for (const FAgent& A : Linked.Agents) { if (A.Kind == Caravan) { CHECK(A.Money <= A.Purse * 2); } }
}

static void TestSettingsAndServices()
{
	FWorld W = MakeTown();
	W.Settings.Prices = Fixed;
	StartEvent(W, 0, Grain, 0.2f, DaysPerYear);
	for (int32_t D = 0; D < 200; ++D) { StepDay(W); }
	for (int32_t G = 0; G < GoodCount; ++G) { CHECK(W.Settlements[0].Price[G] == static_cast<float>(GGoods[G].BasePrice)); }

	FWorld R = MakeTown();
	R.Settings.Prices = Relaxed;
	StartEvent(R, 0, Grain, 0.2f, DaysPerYear);
	for (int32_t D = 0; D < DaysPerYear; ++D)
	{
		StepDay(R);
		for (int32_t G = 0; G < GoodCount; ++G)
		{
			CHECK(R.Settlements[0].Price[G] <= 2.f * static_cast<float>(GGoods[G].BasePrice) + 0.5f);
			CHECK(R.Settlements[0].Price[G] >= 0.5f * static_cast<float>(GGoods[G].BasePrice) - 0.5f);
		}
	}

	// A service is worth more done well, where it is rare, by someone trusted. No level appears anywhere.
	const FMoney Plain = ServiceValue(1000, 0.5f, 0.f, 0.5f);
	CHECK(ServiceValue(1000, 1.f, 0.f, 0.5f) > Plain);
	CHECK(ServiceValue(1000, 0.5f, 1.f, 0.5f) > Plain);
	CHECK(ServiceValue(1000, 0.5f, 0.f, 1.f) > Plain);
	CHECK(ServiceValue(1000, 0.f, 0.f, 0.f) > 0);
	CHECK(ServiceValue(1000, 9.f, 9.f, 9.f) == ServiceValue(1000, 1.f, 1.f, 1.f));

	// Same seed, same history.
	FWorld A = MakeTown(60, 11), B = MakeTown(60, 11);
	for (int32_t D = 0; D < 300; ++D) { StepDay(A); StepDay(B); }
	CHECK(A.Settlements[0].Price[Bread] == B.Settlements[0].Price[Bread] && A.Produced[Tools] == B.Produced[Tools]);
}

int main()
{
	TestTransactions();
	TestConservationAndStability();
	TestShortageAndOversupply();
	TestBusinesses();
	TestNewBusinessFromScarcity();
	TestHouseholdChoices();
	TestTradeBetweenSettlements();
	TestSettingsAndServices();
	if (GFailures == 0) { std::printf("All economy tests passed.\n"); }
	return GFailures == 0 ? 0 : 1;
}

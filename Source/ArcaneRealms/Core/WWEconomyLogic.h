// Arcane Realms: The Worldweaver
// Engine-independent economy simulation. Goods exist only because someone made
// them; money only moves between accounts. Unit tested without Unreal Engine
// (see Tests/Core/test_economy.cpp).
//
// This is the background model: each household and business is one account with
// simple daily rules. It is cheap enough to run for every settlement in the
// world, and is what distant settlements will always use. Individually simulated
// NPCs (phase 6) will act through the same accounts and the same Trade function.
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace WWEconomy
{
	// ------------------------------------------------------------------- Money

	/** All money is whole "bits": 100 bits = 1 copper, 12 copper = 1 silver, 20 silver = 1 gold. */
	typedef int64_t FMoney;
	const FMoney BitsPerCopper = 100;
	const FMoney CopperPerSilver = 12;
	const FMoney SilverPerGold = 20;

	inline void SplitCoins(FMoney Bits, int64_t& Gold, int64_t& Silver, int64_t& Copper)
	{
		const int64_t TotalCopper = Bits / BitsPerCopper;
		Gold = TotalCopper / (CopperPerSilver * SilverPerGold);
		Silver = (TotalCopper / CopperPerSilver) % SilverPerGold;
		Copper = TotalCopper % CopperPerSilver;
	}

	// ------------------------------------------------------------------- Goods

	enum EGood : int32_t { Grain, Bread, Timber, Ore, Tools, Herbs, Potion, GoodCount };

	/** How a good is made and what households want of it. Adding a good is adding a row. */
	struct FGoodDef
	{
		const char* Name;
		FMoney BasePrice;        // bits; where prices start and what "cheap" and "dear" are measured against
		float PerWorkerDay;      // units one worker makes in a day
		int32_t Input[2];        // goods consumed per unit made (-1 = none)
		int32_t InputQty[2];
		bool bSeasonal;          // grown: output follows the seasons
		int32_t HouseholdDays;   // a household wants one every this many days (0 = households do not buy it)
		bool bNecessity;         // bought before anything else, at any price the household can pay
	};

	const FGoodDef GGoods[GoodCount] =
	{
		{ "Grain",  100,  4.0f, { -1, -1 },        { 0, 0 }, true,  0,  false },
		{ "Bread",  250,  10.f, { Grain, -1 },     { 1, 0 }, false, 1,  true  },
		{ "Timber", 150,  4.0f, { -1, -1 },        { 0, 0 }, false, 5,  false },
		{ "Ore",    200,  3.0f, { -1, -1 },        { 0, 0 }, false, 0,  false },
		{ "Tools",  2500, 0.4f, { Ore, Timber },   { 2, 1 }, false, 30, false },
		{ "Herbs",  150,  4.0f, { -1, -1 },        { 0, 0 }, false, 10, false },
		{ "Potion", 1500, 1.0f, { Herbs, -1 },     { 2, 0 }, false, 15, false },
	};

	const int32_t DaysPerYear = 360;

	/** How much of a day's full growth the land gives: sparse in spring, rich in autumn, nothing in winter. Averages 1. */
	inline float SeasonFactor(int32_t Day)
	{
		const int32_t D = ((Day % DaysPerYear) + DaysPerYear) % DaysPerYear;
		return D < 90 ? 0.4f : (D < 180 ? 1.2f : (D < 270 ? 2.4f : 0.f));
	}

	/** Days of a grown good a settlement should hold on this day to reach the next harvest. */
	inline float SeasonalReserveDays(int32_t Day)
	{
		const int32_t D = ((Day % DaysPerYear) + DaysPerYear) % DaysPerYear;
		// Builds through summer and autumn (days 90..270), is eaten down through winter and spring.
		const float T = D >= 90 && D < 270 ? static_cast<float>(D - 90) / 180.f : 1.f - static_cast<float>((D + 90) % DaysPerYear) / 180.f;
		return 30.f + 110.f * T;
	}

	// ---------------------------------------------------------------- Accounts

	enum EAgentKind : int32_t { Household, Business, Caravan, Treasury };

	/** Anything that can own money and goods: a household, a business, a caravan, a town treasury, the player. */
	struct FAgent
	{
		EAgentKind Kind = Household;
		int32_t Settlement = 0;
		FMoney Money = 0;
		int32_t Stock[GoodCount] = {};
		bool bOpen = true;

		// Household
		int32_t Employer = -1;            // business index, or -1
		float Taste[GoodCount] = {};      // how much this household values each good; 1 = pays up to 1.5x base
		float Income = 0.f;               // smoothed daily income, bits
		int32_t HungryDays = 0;           // days it could not get its necessities

		// Business
		int32_t Product = Grain;
		int32_t Owner = -1;               // household that takes the profit
		int32_t Workers = 0;
		float Progress = 0.f;             // part-made units carried to the next day
		float Sales = 0.f;                // smoothed units sold per day
		float PayPerWorker = 0.f;         // smoothed, bits per day
		FMoney PaidOut = 0;               // total wages and profit ever paid
		int32_t IdleDays = 0;

		// Caravan
		int32_t Home = 0, Away = 0, DaysHere = 0;
		FMoney Purse = 0;         // working money a caravan keeps; takings above it are spent on the road
	};

	enum EPriceMode : int32_t { Simulated, Relaxed, Fixed };

	struct FSettings
	{
		EPriceMode Prices = Simulated;
		/** Multiplies everything the land and mines give. Below 1 is a harder world. */
		float Abundance = 1.f;
		/** Share of each sale that goes to the settlement's treasury. 0 = no taxes. */
		float SalesTax = 0.f;
	};

	struct FSettlement
	{
		float Price[GoodCount] = {};
		float Demand[GoodCount] = {};        // smoothed units wanted per day
		float Yield[GoodCount] = {};         // local multiplier on what one worker makes (fertile land, rich seams)
		float Event[GoodCount] = {};         // temporary multiplier from events (harvest, blight, discovery)
		int32_t EventDays[GoodCount] = {};
		int32_t DearDays[GoodCount] = {};    // consecutive days a good has been scarce and dear
		int32_t Treasury = -1;
		int32_t Unmet[GoodCount] = {};       // units wanted but not obtained, in total
		int32_t Bought[GoodCount] = {};      // units households bought, in total
	};

	struct FWorld
	{
		std::vector<FAgent> Agents;
		std::vector<FSettlement> Settlements;
		FSettings Settings;
		int32_t Day = 90;                    // worlds begin at the start of summer
		uint32_t RngState = 1;
		int64_t Produced[GoodCount] = {};
		int64_t Consumed[GoodCount] = {};

		uint32_t Next()
		{
			RngState ^= RngState << 13; RngState ^= RngState >> 17; RngState ^= RngState << 5;
			return RngState;
		}
		float Frand() { return static_cast<float>(Next() % 100000u) / 100000.f; }
	};

	inline FMoney TotalMoney(const FWorld& W)
	{
		FMoney Sum = 0;
		for (const FAgent& A : W.Agents) { Sum += A.Money; }
		return Sum;
	}

	inline int64_t TotalStock(const FWorld& W, int32_t Good)
	{
		int64_t Sum = 0;
		for (const FAgent& A : W.Agents) { Sum += A.Stock[Good]; }
		return Sum;
	}

	// ------------------------------------------------------------ Transactions

	inline FMoney PriceOf(float UnitPrice, int32_t Quantity)
	{
		const FMoney Cost = static_cast<FMoney>(std::llround(static_cast<double>(UnitPrice) * Quantity));
		return Cost < 1 ? 1 : Cost;
	}

	/**
	 * Moves goods one way and money the other, or does nothing. It never creates
	 * or destroys either. A share of the price goes to the treasury if there is
	 * a sales tax. Returns false if the seller lacks the goods or the buyer the money.
	 */
	inline bool Trade(FWorld& W, int32_t Buyer, int32_t Seller, int32_t Good, int32_t Quantity, float UnitPrice)
	{
		if (Buyer == Seller || Quantity <= 0 || Good < 0 || Good >= GoodCount) { return false; }
		FAgent& B = W.Agents[Buyer];
		FAgent& S = W.Agents[Seller];
		const FMoney Cost = PriceOf(UnitPrice, Quantity);
		if (S.Stock[Good] < Quantity || B.Money < Cost) { return false; }
		FMoney Tax = 0;
		const int32_t Treasury = W.Settlements[S.Settlement].Treasury;
		if (W.Settings.SalesTax > 0.f && Treasury >= 0 && Treasury != Seller)
		{
			Tax = static_cast<FMoney>(static_cast<double>(Cost) * W.Settings.SalesTax);
		}
		S.Stock[Good] -= Quantity;
		B.Stock[Good] += Quantity;
		B.Money -= Cost;
		S.Money += Cost - Tax;
		if (Tax > 0) { W.Agents[Treasury].Money += Tax; }
		return true;
	}

	/** Goods for goods with no money involved. All or nothing. */
	inline bool Barter(FWorld& W, int32_t A, int32_t B, int32_t GoodFromA, int32_t QtyFromA, int32_t GoodFromB, int32_t QtyFromB)
	{
		if (A == B || QtyFromA <= 0 || QtyFromB <= 0) { return false; }
		FAgent& X = W.Agents[A];
		FAgent& Y = W.Agents[B];
		if (X.Stock[GoodFromA] < QtyFromA || Y.Stock[GoodFromB] < QtyFromB) { return false; }
		X.Stock[GoodFromA] -= QtyFromA; Y.Stock[GoodFromA] += QtyFromA;
		Y.Stock[GoodFromB] -= QtyFromB; X.Stock[GoodFromB] += QtyFromB;
		return true;
	}

	/** A gift, a wage, a fee, a tax: money from one account to another. Never more than the payer has. */
	inline bool Pay(FWorld& W, int32_t From, int32_t To, FMoney Amount)
	{
		if (From == To || Amount <= 0 || W.Agents[From].Money < Amount) { return false; }
		W.Agents[From].Money -= Amount;
		W.Agents[To].Money += Amount;
		return true;
	}

	/**
	 * What a service is worth: what it usually fetches, scaled by how well it is
	 * done (0..1), how few others offer it (0 = everyone, 1 = no one else), and
	 * the provider's standing (0..1). Nothing here depends on a character level.
	 */
	inline FMoney ServiceValue(FMoney Usual, float Quality, float Scarcity, float Reputation)
	{
		auto Unit = [](float V) { return V < 0.f ? 0.f : (V > 1.f ? 1.f : V); };
		const double Factor = (0.5 + Unit(Quality)) * (1.0 + Unit(Scarcity)) * (0.6 + 0.8 * Unit(Reputation));
		return static_cast<FMoney>(std::llround(static_cast<double>(Usual) * Factor));
	}

	// -------------------------------------------------------------- Simulation

	/** Units of Good a buyer obtains from whoever in the settlement has it to sell, up to Wanted. */
	inline int32_t BuyLocally(FWorld& W, int32_t Buyer, int32_t Good, int32_t Wanted, float MaxUnitPrice)
	{
		const int32_t Place = W.Agents[Buyer].Settlement;
		const float Price = W.Settlements[Place].Price[Good];
		if (Wanted <= 0 || Price > MaxUnitPrice) { return 0; }
		int32_t Got = 0;
		const int32_t Num = static_cast<int32_t>(W.Agents.size());
		const int32_t Start = static_cast<int32_t>(W.Next() % static_cast<uint32_t>(Num));   // no seller is always first
		for (int32_t Step = 0; Step < Num && Got < Wanted; ++Step)
		{
			const int32_t Index = (Start + Step) % Num;
			FAgent& Seller = W.Agents[Index];
			const bool bSells = Seller.bOpen && Seller.Settlement == Place && Index != Buyer
				&& ((Seller.Kind == Business && Seller.Product == Good) || Seller.Kind == Caravan);
			if (!bSells || Seller.Stock[Good] <= 0) { continue; }
			int32_t Take = Wanted - Got < Seller.Stock[Good] ? Wanted - Got : Seller.Stock[Good];
			// Buy as many as can be afforded.
			while (Take > 0 && !Trade(W, Buyer, Index, Good, Take, Price)) { --Take; }
			if (Take > 0)
			{
				Seller.Sales += static_cast<float>(Take);   // smoothed at the end of the day
				Got += Take;
			}
		}
		return Got;
	}

	/** How many pairs of hands a business can usefully employ for what its town buys. */
	inline int32_t JobsAt(const FWorld& W, const FAgent& Biz)
	{
		const FSettlement& Place = W.Settlements[Biz.Settlement];
		const FGoodDef& Def = GGoods[Biz.Product];
		const float PerWorker = Def.PerWorkerDay * (Place.Yield[Biz.Product] > 0.f ? Place.Yield[Biz.Product] : 1.f)
			* (Def.Input[0] < 0 ? W.Settings.Abundance : 1.f);
		int32_t Sellers = 0;
		for (const FAgent& Other : W.Agents) { Sellers += Other.Kind == Business && Other.bOpen && Other.Settlement == Biz.Settlement && Other.Product == Biz.Product ? 1 : 0; }
		const float Needed = Place.Demand[Biz.Product] * 1.3f / (PerWorker > 0.01f ? PerWorker : 0.01f) / static_cast<float>(Sellers > 0 ? Sellers : 1);
		return 1 + static_cast<int32_t>(Needed);
	}

	inline float PriceFloor(int32_t Good) { return 0.25f * static_cast<float>(GGoods[Good].BasePrice); }
	inline float PriceCap(int32_t Good) { return 8.f * static_cast<float>(GGoods[Good].BasePrice); }

	/** Runs one day for every settlement. */
	inline void StepDay(FWorld& W)
	{
		const int32_t NumAgents = static_cast<int32_t>(W.Agents.size());
		const int32_t NumPlaces = static_cast<int32_t>(W.Settlements.size());
		std::vector<float> Wanted(static_cast<size_t>(NumPlaces) * GoodCount, 0.f);
		std::vector<float> Offered(static_cast<size_t>(NumPlaces) * GoodCount, 0.f);
		std::vector<float> Declined(static_cast<size_t>(NumPlaces) * GoodCount, 0.f);   // wanted, but not at this price
		std::vector<float> SoldToday(static_cast<size_t>(NumAgents), 0.f);
		std::vector<FMoney> MoneyAtDawn(static_cast<size_t>(NumAgents), 0);
		for (int32_t I = 0; I < NumAgents; ++I)
		{
			SoldToday[I] = W.Agents[I].Sales;
			W.Agents[I].Sales = 0.f;           // counts today's units while the market runs
			MoneyAtDawn[I] = W.Agents[I].Money;
		}

		// 1. Work. Businesses buy what they need, make what they can sell, and put it on the shelf.
		for (int32_t I = 0; I < NumAgents; ++I)
		{
			FAgent& Biz = W.Agents[I];
			if (Biz.Kind != Business || !Biz.bOpen) { continue; }
			FSettlement& Place = W.Settlements[Biz.Settlement];
			const FGoodDef& Def = GGoods[Biz.Product];
			const float Local = (Place.Yield[Biz.Product] > 0.f ? Place.Yield[Biz.Product] : 1.f)
				* (Place.EventDays[Biz.Product] > 0 ? Place.Event[Biz.Product] : 1.f)
				* (Def.Input[0] < 0 ? W.Settings.Abundance : 1.f)
				* (Def.bSeasonal ? SeasonFactor(W.Day) : 1.f);
			const float Capacity = static_cast<float>(Biz.Workers) * Def.PerWorkerDay * Local;

			// Do not make more than can be sold: a few days of sales, or the seasonal reserve for crops.
			const float Demand = Place.Demand[Biz.Product] > 0.5f ? Place.Demand[Biz.Product] : 0.5f;
			const float KeepDays = Def.bSeasonal ? SeasonalReserveDays(W.Day) * 1.1f : 3.f;
			float Make = Demand * KeepDays - static_cast<float>(Biz.Stock[Biz.Product]);
			Make = Make < 0.f ? 0.f : (Make > Capacity ? Capacity : Make);

			int32_t Units = static_cast<int32_t>(Biz.Progress + Make);
			for (int32_t K = 0; K < 2 && Units > 0; ++K)
			{
				if (Def.Input[K] < 0) { continue; }
				const int32_t Need = Units * Def.InputQty[K] - Biz.Stock[Def.Input[K]];
				Wanted[static_cast<size_t>(Biz.Settlement) * GoodCount + Def.Input[K]] += static_cast<float>(Units * Def.InputQty[K]);
				if (Need > 0) { BuyLocally(W, I, Def.Input[K], Need, PriceCap(Def.Input[K])); }
				const int32_t Possible = Biz.Stock[Def.Input[K]] / Def.InputQty[K];
				Units = Units < Possible ? Units : Possible;
			}
			if (Units > 0)
			{
				for (int32_t K = 0; K < 2; ++K)
				{
					if (Def.Input[K] >= 0)
					{
						Biz.Stock[Def.Input[K]] -= Units * Def.InputQty[K];
						W.Consumed[Def.Input[K]] += Units * Def.InputQty[K];
					}
				}
				Biz.Stock[Biz.Product] += Units;
				W.Produced[Biz.Product] += Units;
			}
			// What this business has on the shelf this morning, before other workshops buy from it.
			Offered[static_cast<size_t>(Biz.Settlement) * GoodCount + Biz.Product] += static_cast<float>(Biz.Stock[Biz.Product]);
			Biz.Progress = Biz.Progress + Make - static_cast<float>(static_cast<int32_t>(Biz.Progress + Make));
			Biz.IdleDays = Make <= 0.f && Capacity > 0.f ? Biz.IdleDays + 1 : 0;
		}

		// What is on offer this morning.
		for (const FAgent& A : W.Agents)
		{
			if (!A.bOpen) { continue; }
			if (A.Kind == Caravan)
			{
				for (int32_t G = 0; G < GoodCount; ++G) { Offered[static_cast<size_t>(A.Settlement) * GoodCount + G] += static_cast<float>(A.Stock[G]); }
			}
		}

		// 2. Households. Necessities first, then what they fancy and can afford. Then they use what they bought.
		for (int32_t I = 0; I < NumAgents; ++I)
		{
			FAgent& Home = W.Agents[I];
			if (Home.Kind != Household) { continue; }
			FSettlement& Place = W.Settlements[Home.Settlement];
			bool bFed = true;
			for (int32_t Pass = 0; Pass < 2; ++Pass)
			{
				for (int32_t G = 0; G < GoodCount; ++G)
				{
					const FGoodDef& Def = GGoods[G];
					if (Def.HouseholdDays <= 0 || Def.bNecessity != (Pass == 0)) { continue; }
					// Staggered so the whole town does not shop for tools on the same day.
					if ((W.Day + I) % Def.HouseholdDays != 0 || Home.Stock[G] > 0) { continue; }
					float Limit = PriceCap(G);
					if (!Def.bNecessity)
					{
						// Worth it only up to what this household thinks it is worth, and never with the bread money.
						Limit = Home.Taste[G] * 1.5f * static_cast<float>(Def.BasePrice);
						const FMoney Reserve = PriceOf(Place.Price[Bread], 5);
						if (Home.Taste[G] <= 0.f) { continue; }
						if (Place.Price[G] > Limit || Home.Money - PriceOf(Place.Price[G], 1) < Reserve)
						{
							Declined[static_cast<size_t>(Home.Settlement) * GoodCount + G] += 1.f;
							continue;
						}
					}
					Wanted[static_cast<size_t>(Home.Settlement) * GoodCount + G] += 1.f;
					if (BuyLocally(W, I, G, 1, Limit) > 0)
					{
						++Place.Bought[G];
					}
					else
					{
						++Place.Unmet[G];
						bFed = bFed && !Def.bNecessity;
					}
				}
			}
			for (int32_t G = 0; G < GoodCount; ++G)
			{
				if (GGoods[G].HouseholdDays > 0 && Home.Stock[G] > 0)
				{
					W.Consumed[G] += Home.Stock[G];
					Home.Stock[G] = 0;
				}
			}
			Home.HungryDays = bFed ? 0 : Home.HungryDays + 1;
		}

		// 3. Pay. A business keeps enough to buy tomorrow's materials and pays the rest to its workers and owner.
		std::vector<FMoney> Earned(static_cast<size_t>(NumAgents), 0);
		for (int32_t I = 0; I < NumAgents; ++I)
		{
			FAgent& Biz = W.Agents[I];
			if (Biz.Kind != Business || !Biz.bOpen) { continue; }
			const FGoodDef& Def = GGoods[Biz.Product];
			const FSettlement& Place = W.Settlements[Biz.Settlement];
			FMoney Keep = 0;
			for (int32_t K = 0; K < 2; ++K)
			{
				if (Def.Input[K] >= 0)
				{
					Keep += PriceOf(Place.Price[Def.Input[K]], static_cast<int32_t>(std::ceil(static_cast<float>(Biz.Workers) * Def.PerWorkerDay * 3.f)) * Def.InputQty[K]);
				}
			}
			// A workshop that buys materials never runs its purse below the price of ten of what it makes.
			if (Def.Input[0] >= 0 && Keep < Def.BasePrice * 10) { Keep = Def.BasePrice * 10; }
			const FMoney Spare = Biz.Money - Keep;
			FMoney Paid = 0;
			if (Spare > 0 && Biz.Workers > 0)
			{
				const FMoney Wage = (Spare * 8 / 10) / Biz.Workers;
				for (int32_t H = 0; H < NumAgents && Wage > 0; ++H)
				{
					if (W.Agents[H].Kind == Household && W.Agents[H].Employer == I && Pay(W, I, H, Wage))
					{
						Earned[H] += Wage;
						Paid += Wage;
					}
				}
				const FMoney Profit = Biz.Money - Keep;
				if (Biz.Owner >= 0 && Profit > 0 && Pay(W, I, Biz.Owner, Profit))
				{
					Earned[Biz.Owner] += Profit;
					Paid += Profit;
				}
			}
			Biz.PaidOut += Paid;
			const float Each = Biz.Workers > 0 ? static_cast<float>(Paid) / static_cast<float>(Biz.Workers) : 0.f;
			Biz.PayPerWorker += (Each - Biz.PayPerWorker) * 0.1f;
		}

		// The comfortably off spend on the town around them: servants, repairs, alms, feasts. Three parts in a
		// hundred of anything beyond two months' bread goes round again each day, through the treasury.
		for (int32_t H = 0; H < NumAgents; ++H)
		{
			FAgent& Home = W.Agents[H];
			const int32_t Treasury = Home.Kind == Household ? W.Settlements[Home.Settlement].Treasury : -1;
			if (Treasury < 0) { continue; }
			const FMoney Comfort = PriceOf(W.Settlements[Home.Settlement].Price[Bread], 60);
			if (Home.Money > Comfort) { Pay(W, H, Treasury, (Home.Money - Comfort) * 3 / 100); }
		}

		// A treasury spends what it collects on the town: shared equally among its households.
		for (int32_t P = 0; P < NumPlaces; ++P)
		{
			const int32_t Treasury = W.Settlements[P].Treasury;
			if (Treasury < 0 || W.Agents[Treasury].Money <= 0) { continue; }
			int32_t Homes = 0;
			for (const FAgent& A : W.Agents) { Homes += A.Kind == Household && A.Settlement == P ? 1 : 0; }
			const FMoney Share = Homes > 0 ? W.Agents[Treasury].Money / Homes : 0;
			for (int32_t H = 0; H < NumAgents && Share > 0; ++H)
			{
				if (W.Agents[H].Kind == Household && W.Agents[H].Settlement == P && Pay(W, Treasury, H, Share)) { Earned[H] += Share; }
			}
		}

		// 4. Prices follow how full the shelves are compared with what the town uses.
		for (int32_t P = 0; P < NumPlaces; ++P)
		{
			FSettlement& Place = W.Settlements[P];
			for (int32_t G = 0; G < GoodCount; ++G)
			{
				const size_t Slot = static_cast<size_t>(P) * GoodCount + G;
				Place.Demand[G] += (Wanted[Slot] - Place.Demand[G]) * 0.1f;
				if (Place.EventDays[G] > 0) { --Place.EventDays[G]; }
				const float Base = static_cast<float>(GGoods[G].BasePrice);
				if (W.Settings.Prices == Fixed)
				{
					Place.Price[G] = Base;
					continue;
				}
				const float KeepDays = GGoods[G].bSeasonal ? SeasonalReserveDays(W.Day) : 3.f;
				const float Target = (Place.Demand[G] > 0.2f ? Place.Demand[G] : 0.2f) * KeepDays;
				const float Fullness = Offered[Slot] / Target;
				const bool bRelaxed = W.Settings.Prices == Relaxed;
				// Half-empty shelves push the price up and overfull ones push it down. Between the two it drifts
				// back toward the usual price. If more people walk away than buy, sellers come down to meet them.
				float Change = 1.f;
				if (Declined[Slot] > Wanted[Slot]) { Change = 0.97f; }
				else if (Fullness < (GGoods[G].bSeasonal ? 0.5f : 0.8f) || Fullness > (GGoods[G].bSeasonal ? 2.f : 1.25f))
				{
					Change = 1.f + (bRelaxed ? 0.02f : 0.05f) * (1.f - Fullness);
					Change = Change < 0.97f ? 0.97f : (Change > 1.05f ? 1.05f : Change);
				}
				float Price = Place.Price[G] * Change;
				if (Change == 1.f) { Price += (Base - Price) * 0.03f; }
				const float Low = bRelaxed ? Base * 0.5f : PriceFloor(G), High = bRelaxed ? Base * 2.f : PriceCap(G);
				Place.Price[G] = Price < Low ? Low : (Price > High ? High : Price);
				// Wanted here, and next to none to be had.
				Place.DearDays[G] = Fullness < 0.3f && Wanted[Slot] + Declined[Slot] > 0.f ? Place.DearDays[G] + 1 : 0;
			}
		}

		// 5. People move toward better pay; businesses nobody works for close; scarcity invites new ones.
		for (int32_t I = 0; I < NumAgents; ++I)
		{
			FAgent& A = W.Agents[I];
			if (A.Kind == Business || A.Kind == Caravan)
			{
				A.Sales = SoldToday[I] + (A.Sales - SoldToday[I]) * 0.1f;
			}
			if (A.Kind != Household) { continue; }
			A.Income += (static_cast<float>(Earned[I]) - A.Income) * 0.1f;
			if ((W.Day + I) % 10 != 0 || W.Next() % 3u != 0u) { continue; }
			int32_t Best = -1;
			// Nobody keeps turning up to work that pays next to nothing.
			if (A.Employer >= 0 && W.Agents[A.Employer].PayPerWorker < 0.2f * static_cast<float>(W.Settlements[A.Settlement].Price[Bread]))
			{
				--W.Agents[A.Employer].Workers;
				A.Employer = -1;
			}
			// Someone with a place that needs them stays unless another pays a quarter more; a spare hand looks at once.
			const bool bNeeded = A.Employer >= 0 && W.Agents[A.Employer].bOpen && W.Agents[A.Employer].Workers <= JobsAt(W, W.Agents[A.Employer]);
			if (A.Employer >= 0 && !W.Agents[A.Employer].bOpen) { A.Employer = -1; }
			float BestPay = bNeeded ? W.Agents[A.Employer].PayPerWorker * 1.25f : 0.2f * W.Settlements[A.Settlement].Price[Bread];
			for (int32_t B = 0; B < NumAgents; ++B)
			{
				const FAgent& Biz = W.Agents[B];
				if (Biz.Kind == Business && Biz.bOpen && Biz.Settlement == A.Settlement && B != A.Employer && Biz.PayPerWorker > BestPay
					&& Biz.Workers < JobsAt(W, Biz))
				{
					Best = B;
					BestPay = Biz.PayPerWorker;
				}
			}
			if (Best >= 0)
			{
				if (A.Employer >= 0) { --W.Agents[A.Employer].Workers; }
				A.Employer = Best;
				++W.Agents[Best].Workers;
			}
		}
		for (int32_t I = 0; I < NumAgents; ++I)
		{
			FAgent& Biz = W.Agents[I];
			if (Biz.Kind == Business && Biz.bOpen && Biz.Workers <= 0)
			{
				Biz.bOpen = false;
				// What is left in the till goes home with the owner.
				if (Biz.Owner >= 0 && Biz.Money > 0) { Pay(W, I, Biz.Owner, Biz.Money); }
			}
		}
		for (int32_t P = 0; P < NumPlaces; ++P)
		{
			for (int32_t G = 0; G < GoodCount; ++G)
			{
				if (W.Settlements[P].DearDays[G] < 20) { continue; }
				// The best-off household in town that does not already own a business sees the opening and takes it.
				int32_t Founder = -1;
				for (int32_t H = 0; H < NumAgents; ++H)
				{
					const FAgent& A = W.Agents[H];
					bool bOwns = false;
					for (const FAgent& Other : W.Agents) { bOwns = bOwns || (Other.Kind == Business && Other.bOpen && Other.Owner == H); }
					if (A.Kind == Household && A.Settlement == P && !bOwns && (Founder < 0 || A.Money > W.Agents[Founder].Money)) { Founder = H; }
				}
				const FMoney Capital = static_cast<FMoney>(GGoods[G].BasePrice) * 12;
				if (Founder < 0 || W.Agents[Founder].Money < Capital) { continue; }
				FAgent Shop;
				Shop.Kind = Business;
				Shop.Settlement = P;
				Shop.Product = G;
				Shop.Owner = Founder;
				W.Agents.push_back(Shop);
				const int32_t ShopIndex = static_cast<int32_t>(W.Agents.size()) - 1;
				Pay(W, Founder, ShopIndex, Capital);
				// The founder works there first; others follow if it pays.
				if (W.Agents[Founder].Employer >= 0) { --W.Agents[W.Agents[Founder].Employer].Workers; }
				W.Agents[Founder].Employer = ShopIndex;
				W.Agents[ShopIndex].Workers = 1;
				W.Agents[ShopIndex].PayPerWorker = static_cast<float>(GGoods[G].BasePrice) * GGoods[G].PerWorkerDay;
				W.Settlements[P].DearDays[G] = 0;
			}
		}

		// 6. Caravans carry what is cheap here to where it is dear, if the difference covers the road.
		for (int32_t I = 0; I < static_cast<int32_t>(W.Agents.size()); ++I)
		{
			FAgent& Van = W.Agents[I];
			if (Van.Kind != Caravan || ++Van.DaysHere < 4) { continue; }
			const int32_t Here = Van.Settlement, There = Here == Van.Home ? Van.Away : Van.Home;
			int32_t BestGood = -1;
			float BestGain = 0.f;
			for (int32_t G = 0; G < GoodCount; ++G)
			{
				const float Road = 0.15f * static_cast<float>(GGoods[G].BasePrice);
				const float Gain = (W.Settlements[There].Price[G] - W.Settlements[Here].Price[G] - Road) / static_cast<float>(GGoods[G].BasePrice);
				// Nobody loads a cart with what is already short where they stand.
				if (Gain > BestGain && W.Settlements[Here].Price[G] <= static_cast<float>(GGoods[G].BasePrice) * 1.05f) { BestGain = Gain; BestGood = G; }
			}
			if (BestGood >= 0)
			{
				const int32_t Room = 500 - Van.Stock[BestGood];
				const int32_t Got = BuyLocally(W, I, BestGood, Room > 0 ? Room : 0, PriceCap(BestGood));
				W.Settlements[Here].Demand[BestGood] += static_cast<float>(Got) * 0.02f;
			}
			// A carter keeps a working purse and spends the rest where the cart stands: tolls, stabling,
			// fodder, lodging. Without this a caravan would slowly hoard every coin on its road.
			if (Van.Money > Van.Purse)
			{
				Pay(W, I, W.Settlements[Here].Treasury, Van.Money - Van.Purse);
			}
			Van.Settlement = There;
			Van.DaysHere = 0;
		}

		++W.Day;
	}

	// -------------------------------------------------------------------- Setup

	/** Starts an event: for Days, what Good yields in a settlement is multiplied by Factor (0.3 = blight, 2 = bumper harvest). */
	inline void StartEvent(FWorld& W, int32_t Settlement, int32_t Good, float Factor, int32_t Days)
	{
		W.Settlements[Settlement].Event[Good] = Factor;
		W.Settlements[Settlement].EventDays[Good] = Days;
	}

	/** Adds a settlement of working households with one business per good, staffed roughly in proportion to need. */
	inline int32_t AddSettlement(FWorld& W, int32_t Households, uint32_t Seed)
	{
		W.RngState = W.RngState * 31u + Seed * 2654435761u + 1u;
		const int32_t P = static_cast<int32_t>(W.Settlements.size());
		FSettlement Place;
		for (int32_t G = 0; G < GoodCount; ++G)
		{
			Place.Price[G] = static_cast<float>(GGoods[G].BasePrice);
			Place.Yield[G] = 1.f;
			Place.Event[G] = 1.f;
		}
		W.Settlements.push_back(Place);

		FAgent Treasury;
		Treasury.Kind = EAgentKind::Treasury;
		Treasury.Settlement = P;
		W.Agents.push_back(Treasury);
		W.Settlements[P].Treasury = static_cast<int32_t>(W.Agents.size()) - 1;

		const int32_t FirstBusiness = static_cast<int32_t>(W.Agents.size());
		for (int32_t G = 0; G < GoodCount; ++G)
		{
			FAgent Biz;
			Biz.Kind = Business;
			Biz.Settlement = P;
			Biz.Product = G;
			Biz.Money = GGoods[G].BasePrice * 40;
			W.Agents.push_back(Biz);
		}
		// Shares of the workforce: farming is the largest, as it was.
		const float Share[GoodCount] = { 0.40f, 0.12f, 0.10f, 0.07f, 0.11f, 0.10f, 0.10f };
		float Cumulative[GoodCount];
		float Sum = 0.f;
		for (int32_t G = 0; G < GoodCount; ++G) { Sum += Share[G]; Cumulative[G] = Sum; }
		for (int32_t H = 0; H < Households; ++H)
		{
			FAgent Home;
			Home.Kind = Household;
			Home.Settlement = P;
			Home.Money = 250 * BitsPerCopper / 10 * 10;
			for (int32_t G = 0; G < GoodCount; ++G) { Home.Taste[G] = 0.6f + W.Frand() * 0.9f; }
			const float Spot = (static_cast<float>(H) + 0.5f) / static_cast<float>(Households) * Sum;
			int32_t Job = 0;
			while (Job < GoodCount - 1 && Spot > Cumulative[Job]) { ++Job; }
			Home.Employer = FirstBusiness + Job;
			W.Agents.push_back(Home);
			const int32_t Index = static_cast<int32_t>(W.Agents.size()) - 1;
			++W.Agents[FirstBusiness + Job].Workers;
			if (W.Agents[FirstBusiness + Job].Owner < 0) { W.Agents[FirstBusiness + Job].Owner = Index; }
		}
		// A granary and a few shelves to start with.
		W.Agents[FirstBusiness + Grain].Stock[Grain] = Households * 40;
		W.Produced[Grain] += Households * 40;
		W.Agents[FirstBusiness + Bread].Stock[Bread] = Households * 2;
		W.Produced[Bread] += Households * 2;
		for (int32_t G = 0; G < GoodCount; ++G) { W.Settlements[P].Demand[G] = GGoods[G].HouseholdDays > 0 ? static_cast<float>(Households) / static_cast<float>(GGoods[G].HouseholdDays) : 1.f; }
		W.Settlements[P].Demand[Grain] = static_cast<float>(Households);
		return P;
	}

	inline int32_t AddCaravan(FWorld& W, int32_t Home, int32_t Away, FMoney Money)
	{
		FAgent Van;
		Van.Kind = Caravan;
		Van.Settlement = Home;
		Van.Home = Home;
		Van.Away = Away;
		Van.Money = Money;
		Van.Purse = Money;
		W.Agents.push_back(Van);
		return static_cast<int32_t>(W.Agents.size()) - 1;
	}
}

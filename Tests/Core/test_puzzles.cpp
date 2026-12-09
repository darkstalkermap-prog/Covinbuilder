// Tests for the engine-independent puzzle generators (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWPuzzleLogic.h"

#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWPuzzle;

static void TestRuneRules()
{
	int32_t Next = 0;
	const int32_t Arith[] = { 3, 7, 11, 15 };
	CHECK(FitRule(Arith, 4, Arithmetic, Next) && Next == 19);
	const int32_t Geo[] = { 2, 6, 18, 54 };
	CHECK(FitRule(Geo, 4, Geometric, Next) && Next == 162);
	const int32_t Add[] = { 2, 5, 7, 12, 19 };
	CHECK(FitRule(Add, 5, Additive, Next) && Next == 31);
	const int32_t Sq[] = { 9, 16, 25, 36 };
	CHECK(FitRule(Sq, 4, Squares, Next) && Next == 49);
	const int32_t Alt[] = { 1, 4, 5, 8, 9 };
	CHECK(FitRule(Alt, 5, Alternating, Next) && Next == 12);
	const int32_t Pr[] = { 7, 11, 13, 17 };
	CHECK(FitRule(Pr, 4, Primes, Next) && Next == 19);
	CHECK(!FitRule(Arith, 4, Geometric, Next));
	// 1 2 3 5 is both "add the last two" (8) and consecutive primes? No: 1 is not prime. Only one answer.
	const int32_t Amb[] = { 2, 3, 5, 8 };
	CHECK(CountRuneAnswers(Amb, 4) == 1);
	// 3 5 7 is odd numbers (9) and primes (11): two answers, so it must be rejected.
	const int32_t Two[] = { 3, 5, 7 };
	CHECK(CountRuneAnswers(Two, 3) == 2);
}

static void TestRuneGeneration()
{
	int RuleSeen[RuleCount] = {};
	for (int32_t Difficulty = 0; Difficulty < 4; ++Difficulty)
	{
		for (uint32_t Seed = 0; Seed < 3000; ++Seed)
		{
			const FRuneSequence S = MakeRuneSequence(Seed, Difficulty);
			CHECK(ValidateRuneSequence(S));
			CHECK(S.Dials == (Difficulty >= 2 ? 3 : 2));
			RuleSeen[S.Rule]++;
			const FRuneSequence Again = MakeRuneSequence(Seed, Difficulty);
			CHECK(Again.Answer == S.Answer && Again.Terms[0] == S.Terms[0]);
		}
	}
	for (int Rule = 0; Rule < RuleCount; ++Rule) { CHECK(RuleSeen[Rule] > 0); }
}

static void TestLightTrace()
{
	FLightGrid G;
	G.Width = G.Height = 4;
	G.EmitterX = 0; G.EmitterY = 0; G.EmitterDir = 0;
	G.At(2, 0) = MirrorRising;            // +X turns to +Y
	G.ReceiverX = 2; G.ReceiverY = 3;
	int32_t Px[MaxLightPath], Py[MaxLightPath], Len = 0;
	CHECK(TraceLight(G, Px, Py, &Len));
	CHECK(Len == 3 && Px[1] == 2 && Py[1] == 0 && Px[2] == 2 && Py[2] == 3);
	G.At(2, 0) = MirrorFalling;           // now turns to -Y and leaves the grid
	CHECK(!TraceLight(G, Px, Py, &Len));
	CHECK(CountLightSolutions(G) == 1);
	CHECK(MinLightFlips(G) == 1);
	// A closed loop of mirrors must terminate.
	FLightGrid Loop;
	Loop.Width = Loop.Height = 4;
	Loop.EmitterX = 1; Loop.EmitterY = 0; Loop.EmitterDir = 0;
	Loop.At(3, 0) = MirrorRising; Loop.At(3, 2) = MirrorFalling; Loop.At(0, 2) = MirrorRising; Loop.At(0, 0) = MirrorFalling;
	Loop.ReceiverX = 2; Loop.ReceiverY = 3;
	CHECK(!TraceLight(Loop));
}

static void TestLightGeneration()
{
	for (int32_t Difficulty = 0; Difficulty < 4; ++Difficulty)
	{
		int Mirrors = 0;
		for (uint32_t Seed = 0; Seed < 1500; ++Seed)
		{
			const FLightGrid G = MakeLightGrid(Seed, Difficulty);
			CHECK(!TraceLight(G));                 // starts unsolved
			CHECK(CountLightSolutions(G) >= 1);    // and can be solved
			CHECK(MinLightFlips(G) >= 1);
			CHECK(G.Width == 4 + Difficulty);
			int Count = 0;
			for (int I = 0; I < MaxLightSize * MaxLightSize; ++I) { Count += G.Cells[I] != Empty ? 1 : 0; }
			CHECK(Count >= 2 + Difficulty && Count <= 2 + 2 * Difficulty);
			CHECK(G.At(G.EmitterX, G.EmitterY) == Empty && G.At(G.ReceiverX, G.ReceiverY) == Empty);
			Mirrors += Count;
		}
		CHECK(Mirrors > 0);
	}
}

static void TestElementOrder()
{
	for (int32_t Difficulty = 0; Difficulty < 4; ++Difficulty)
	{
		for (uint32_t Seed = 0; Seed < 2000; ++Seed)
		{
			const FElementOrder O = MakeElementOrder(Seed, Difficulty, 5);
			CHECK(O.Count == 3 + Difficulty);
			CHECK(ValidateElementOrder(O, 5));
		}
	}
	FElementOrder Bad = MakeElementOrder(1, 0, 5);
	Bad.Sequence[0] = Bad.Sequence[1];
	CHECK(!ValidateElementOrder(Bad, 5));
}

int main()
{
	TestRuneRules();
	TestRuneGeneration();
	TestLightTrace();
	TestLightGeneration();
	TestElementOrder();
	if (GFailures == 0) { std::printf("All puzzle tests passed.\n"); }
	return GFailures == 0 ? 0 : 1;
}

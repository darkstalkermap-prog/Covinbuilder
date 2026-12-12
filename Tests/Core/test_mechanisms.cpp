// Tests for the rules of player-made puzzles (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWMechanisms.h"

#include <cmath>
#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWMechanisms;
using FOn = std::vector<bool>;

static void TestAnyAll()
{
	FRule Rule;
	FState S;
	// Nothing tied: never opens.
	CHECK(!Step(Rule, S, {}, 0.0));
	CHECK(!Step(Rule, S, FOn{ false, false }, 0.1));
	CHECK(Step(Rule, S, FOn{ false, true }, 0.2));
	CHECK(!Step(Rule, S, FOn{ false, false }, 0.3));   // Seconds 0: closes at once

	Rule.When = All;
	FState T;
	CHECK(!Step(Rule, T, FOn{ true, false }, 0.0));
	CHECK(Step(Rule, T, FOn{ true, true }, 0.1));
	CHECK(!Step(Rule, T, FOn{ false, true }, 0.2));
	// All of nothing is not met.
	FState U;
	CHECK(!Step(Rule, U, {}, 0.0));
}

static void TestStaysAndSeconds()
{
	FRule Rule;
	Rule.bStays = true;
	FState S;
	CHECK(!Step(Rule, S, FOn{ false }, 0.0));
	CHECK(Step(Rule, S, FOn{ true }, 1.0));
	CHECK(Step(Rule, S, FOn{ false }, 2.0));
	CHECK(Step(Rule, S, FOn{ false }, 999.0));

	FRule Timed;
	Timed.Seconds = 3.f;
	FState T;
	CHECK(Step(Timed, T, FOn{ true }, 10.0));
	CHECK(Step(Timed, T, FOn{ false }, 11.0));    // let go at 11
	CHECK(Step(Timed, T, FOn{ false }, 13.9));
	CHECK(!Step(Timed, T, FOn{ false }, 14.0));
	// Stepping on again while still open restarts the grace time.
	CHECK(Step(Timed, T, FOn{ true }, 20.0));
	CHECK(Step(Timed, T, FOn{ false }, 21.0));
	CHECK(Step(Timed, T, FOn{ true }, 23.0));
	CHECK(Step(Timed, T, FOn{ false }, 24.0));
	CHECK(Step(Timed, T, FOn{ false }, 26.5));    // 2.5 s after the second let-go
	CHECK(!Step(Timed, T, FOn{ false }, 27.0));

	// Seconds are clamped; a bad value closes at once.
	CHECK(ClampSeconds(-4.f) == 0.f);
	CHECK(ClampSeconds(1e9f) == MaxSeconds);
	CHECK(ClampSeconds(std::nanf("")) == 0.f);
}

static void TestReversed()
{
	FRule Rule;
	Rule.bReversed = true;
	FState S;
	CHECK(Step(Rule, S, FOn{ false }, 0.0));      // open until set off
	CHECK(!Step(Rule, S, FOn{ true }, 0.1));
	CHECK(Step(Rule, S, FOn{ false }, 0.2));
	CHECK(Step(Rule, S, {}, 0.3));                // nothing tied: a reversed thing stands open
}

static void TestInOrder()
{
	FRule Rule;
	Rule.When = InOrder;

	// Levers that stay pulled: 0, 1, 2 in turn.
	{
		FState S;
		CHECK(!Step(Rule, S, FOn{ true, false, false }, 0.0));
		CHECK(!Step(Rule, S, FOn{ true, true, false }, 0.1));
		CHECK(Step(Rule, S, FOn{ true, true, true }, 0.2));
		// Pushing one back does not close it; pulling one again out of turn does.
		CHECK(Step(Rule, S, FOn{ true, false, true }, 0.3));
		CHECK(!Step(Rule, S, FOn{ true, true, true }, 0.4));
	}
	// Wrong order: 1 before 0 starts the count again.
	{
		FState S;
		CHECK(!Step(Rule, S, FOn{ false, true, false }, 0.0));
		CHECK(S.Progress == 0);
		CHECK(!Step(Rule, S, FOn{ true, true, false }, 0.1));
		CHECK(S.Progress == 1);
		CHECK(!Step(Rule, S, FOn{ true, true, true }, 0.2));   // 2 came out of turn (1 was set off too early)
		CHECK(S.Progress == 0);
	}
	// Pressure plates that spring back: stepping on 0, 1, 2 in turn opens it.
	{
		FState S;
		const FOn Off{ false, false, false };
		CHECK(!Step(Rule, S, FOn{ true, false, false }, 0.0));
		CHECK(!Step(Rule, S, Off, 0.5));
		CHECK(!Step(Rule, S, FOn{ false, true, false }, 1.0));
		CHECK(!Step(Rule, S, Off, 1.5));
		CHECK(Step(Rule, S, FOn{ false, false, true }, 2.0));
		CHECK(Step(Rule, S, Off, 2.5));                     // a finished sequence holds...
		CHECK(!Step(Rule, S, FOn{ false, true, false }, 3.0)); // ...until a plate is pressed again
		// Starting over from the first plate counts it at once.
		CHECK(!Step(Rule, S, FOn{ true, false, false }, 3.5));
		CHECK(S.Progress == 1);
	}
	// Tying another thread starts the sequence again.
	{
		FState S;
		CHECK(Step(Rule, S, FOn{ true }, 0.0));             // one trigger, set off: complete
		CHECK(!Step(Rule, S, FOn{ true, false }, 0.1));
		CHECK(Step(Rule, S, FOn{ true, true }, 0.2));
	}
}

static void TestWords()
{
	CHECK(SameWord("Ember", "ember"));
	CHECK(SameWord("  the  old   mill ", "The old mill"));
	CHECK(!SameWord("embers", "ember"));
	CHECK(!SameWord("", ""));          // a lectern without a word opens to nothing
	CHECK(!SameWord("anything", "   "));
	CHECK(NormalWord("\tA  b\n") == "a b");
}

static void TestDial()
{
	CHECK(NextFace(0) == 1);
	CHECK(NextFace(9) == 0);
	CHECK(NextFace(-1) == 0);
	CHECK(NextFace(23) == 4);
	const FNumeral Zero = Numeral(0);
	CHECK(Zero.bZero && Zero.Bars == 0 && Zero.Dots == 0);
	const FNumeral Seven = Numeral(7);
	CHECK(!Seven.bZero && Seven.Bars == 1 && Seven.Dots == 2);
	const FNumeral Five = Numeral(5);
	CHECK(Five.Bars == 1 && Five.Dots == 0 && !Five.bZero);
	CHECK(Numeral(14).Bars == 0 && Numeral(14).Dots == 4);
}

static void TestThreads()
{
	std::vector<int32_t> T;
	CHECK(Tie(T, 5));
	CHECK(!Tie(T, 5));      // no doubles
	CHECK(!Tie(T, 0));      // not a real id
	CHECK(!Tie(T, -3));
	for (int32_t Id = 10; Id < 30; ++Id) { Tie(T, Id); }
	CHECK(static_cast<int32_t>(T.size()) == MaxThreads);
	CHECK(T.front() == 5);

	std::vector<int32_t> U{ 1, 2, 3 };
	CHECK(MoveThread(U, 3, -1) && (U == std::vector<int32_t>{ 1, 3, 2 }));
	CHECK(!MoveThread(U, 1, -1));
	CHECK(!MoveThread(U, 2, 1));
	CHECK(!MoveThread(U, 9, 1));
	CHECK(!MoveThread(U, 1, 2));
	CHECK(Untie(U, 3) && (U == std::vector<int32_t>{ 1, 2 }));
	CHECK(!Untie(U, 3));

	std::vector<int32_t> V{ 1, 2, 3, 4 };
	CHECK(Prune(V, [](int32_t Id) { return Id % 2 == 0; }) == 2);
	CHECK((V == std::vector<int32_t>{ 2, 4 }));

	CHECK(CanTie(Lever, Door) && CanTie(Dial, Chest) && CanTie(Plate, Circle));
	CHECK(!CanTie(NoTrigger, Door) && !CanTie(Lever, NoOpens) && !CanTie(TriggerCount, Door));
	CHECK(std::string(TriggerName(Lectern)) == "password lectern");
	CHECK(std::string(TriggerName(99)).empty());
}

void TestTraps()
{
	// Vents and snares can be tied like any opening, and sleep or wake like circles.
	CHECK(CanTie(Plate, Vent) && CanTie(Lever, Snare) && CanTie(Lectern, Vent));
	CHECK(Wakes(Circle) && Wakes(Vent) && Wakes(Snare));
	CHECK(!Wakes(Door) && !Wakes(Wall) && !Wakes(Chest) && !Wakes(Trapdoor) && !Wakes(NoOpens));

	CHECK(HoldSeconds(0) == DefaultHold && HoldSeconds(-4) == DefaultHold);
	CHECK(HoldSeconds(1) == 1 && HoldSeconds(7) == 7 && HoldSeconds(500) == MaxHold);

	// Stronger vents throw further and higher; unset is the middle strength; out of range is clamped.
	const FGust Soft = Gust(1), Mid = Gust(2), Hard = Gust(3);
	CHECK(Soft.Along < Mid.Along && Mid.Along < Hard.Along);
	CHECK(Soft.Up < Mid.Up && Mid.Up < Hard.Up);
	CHECK(Gust(0).Along == Mid.Along && Gust(0).Up == Mid.Up);
	CHECK(Gust(9).Along == Hard.Along && Gust(-1).Up == Mid.Up);
	// The throw lands where the settings screen says (3, 5, 7 m) and never rises above 3 m (walls are 4 m).
	for (const FGust& G : { Soft, Mid, Hard })
	{
		const float Flight = 2.f * G.Up / 980.f;
		CHECK(std::fabs(G.Along * Flight - G.Metres * 100.f) < 1.f);
		CHECK(G.Up * G.Up / (2.f * 980.f) < 300.f);
	}
	CHECK(Soft.Metres == 3.f && Mid.Metres == 5.f && Hard.Metres == 7.f);

	// A snare tied to a lever "the other way round" is awake until the lever is pulled (a disarm lever).
	FRule R;
	R.bReversed = true;
	FState S;
	CHECK(Step(R, S, { false }, 0.0));
	CHECK(!Step(R, S, { true }, 1.0));
	CHECK(Step(R, S, { false }, 2.0));
}

int main()
{
	TestAnyAll();
	TestStaysAndSeconds();
	TestReversed();
	TestInOrder();
	TestWords();
	TestDial();
	TestThreads();
	TestTraps();
	if (GFailures == 0)
	{
		std::printf("mechanisms: all tests passed\n");
		return 0;
	}
	std::printf("mechanisms: %d FAILED\n", GFailures);
	return 1;
}

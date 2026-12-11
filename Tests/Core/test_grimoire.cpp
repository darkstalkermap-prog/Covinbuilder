// Tests for the grimoire's own rules: chapter order, drawings, starting knowledge (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWGrimoire.h"

#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWGrimoire;
using FList = std::vector<std::string>;

static void TestArrange()
{
	// Nothing arranged yet: the natural order.
	CHECK((Arrange({ "a", "b", "c" }, {}) == FList{ "a", "b", "c" }));
	// The wizard's order is kept.
	CHECK((Arrange({ "a", "b", "c" }, { "c", "a", "b" }) == FList{ "c", "a", "b" }));
	// Chapters that no longer exist are dropped; repeats are ignored.
	CHECK((Arrange({ "a", "c" }, { "c", "x", "a", "c" }) == FList{ "c", "a" }));
	// A new chapter goes after its natural predecessor, not to the end.
	CHECK((Arrange({ "a", "b", "c", "own:1" }, { "own:1", "a", "c" }) == FList{ "own:1", "a", "b", "c" }));
	// A new first chapter goes first.
	CHECK((Arrange({ "z", "a", "b" }, { "b", "a" }) == FList{ "z", "b", "a" }));
	// Every present chapter appears exactly once.
	const FList Present{ "d1", "d2", "q", "x", "k", "r", "own:3", "own:7" };
	const FList Out = Arrange(Present, { "own:7", "k", "gone", "d1" });
	CHECK(Out.size() == Present.size());
	for (const std::string& Key : Present) { CHECK(std::count(Out.begin(), Out.end(), Key) == 1); }
	CHECK(Out.front() == "own:7");
}

static void TestMove()
{
	FList Order{ "a", "b", "c" };
	CHECK(Move(Order, "b", -1) && (Order == FList{ "b", "a", "c" }));
	CHECK(!Move(Order, "b", -1) && (Order == FList{ "b", "a", "c" }));
	CHECK(Move(Order, "a", 1) && (Order == FList{ "b", "c", "a" }));
	CHECK(!Move(Order, "a", 1));
	CHECK(!Move(Order, "nope", 1));
	CHECK(!Move(Order, "c", 0));
}

static void TestDrawings()
{
	CHECK(!KeepPoint(0.5f, 0.5f, 0.5f + MinStep * 0.5f, 0.5f));
	CHECK(KeepPoint(0.5f, 0.5f, 0.5f + MinStep * 1.01f, 0.5f));
	CHECK(Quantize(0.f) == 0 && Quantize(1.f) == 65535 && Quantize(-3.f) == 0 && Quantize(7.f) == 65535);
	for (float S = 0.f; S <= 1.f; S += 0.0371f) { CHECK(std::fabs(Unquantize(Quantize(S)) - S) < 1e-4f); }
	CHECK(StrokeFits(0, 0, 2) && !StrokeFits(0, 0, 1));
	CHECK(!StrokeFits(MaxStrokes, 0, 10));
	CHECK(!StrokeFits(1, MaxPointsPerChapter - 5, 10));
	CHECK(!StrokeFits(0, 0, MaxPointsPerStroke + 1));
	CHECK(Clip("abcdef", 3) == "abc" && Clip("ab", 3) == "ab");
}

static void TestStartingKnowledge()
{
	// The usual start and everything are both whole (no idea without its groundwork).
	CHECK(IsClosed(UsualStart()) && !UsualStart().empty());
	CHECK(IsClosed(Everything()) && static_cast<int32_t>(Everything().size()) == WWKnowledge::GNumTopics);
	CHECK(IsClosed(FChoice{}));
	// Choosing an idea chooses what it rests on, all the way down; unchoosing groundwork unchooses what rests on it.
	for (int32_t I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		const std::string Id = WWKnowledge::GTopics[I].Id;
		FChoice C;
		Select(C, Id);
		CHECK(C.count(Id) && IsClosed(C));
		for (const std::string& Under : RestsOn(Id))
		{
			CHECK(C.count(Under));
			FChoice D = C;
			Deselect(D, Under);
			CHECK(!D.count(Id) && !D.count(Under) && IsClosed(D));
		}
		// Unchoosing an idea leaves its groundwork.
		FChoice E = C;
		Deselect(E, Id);
		CHECK(!E.count(Id) && IsClosed(E));
		for (const std::string& Under : RestsOn(Id)) { CHECK(E.count(Under)); }
	}
	// From everything, any single unchoosing stays whole.
	for (int32_t I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		FChoice All = Everything();
		Deselect(All, WWKnowledge::GTopics[I].Id);
		CHECK(IsClosed(All) && !All.count(WWKnowledge::GTopics[I].Id));
	}
	// Unknown ids change nothing.
	FChoice C = UsualStart();
	Select(C, "No.Such.Idea");
	Deselect(C, "No.Such.Idea");
	CHECK(C == UsualStart());
	// At least one idea in the catalogue rests on another, or the menu's rule is never exercised.
	bool bAnyPrereq = false;
	for (int32_t I = 0; I < WWKnowledge::GNumTopics; ++I) { bAnyPrereq = bAnyPrereq || !RestsOn(WWKnowledge::GTopics[I].Id).empty(); }
	CHECK(bAnyPrereq);
}

int main()
{
	TestArrange();
	TestMove();
	TestDrawings();
	TestStartingKnowledge();
	if (GFailures == 0) { std::printf("grimoire: all tests passed\n"); }
	return GFailures == 0 ? 0 : 1;
}

// Tests for the knowledge rules and the real catalogue (no Unreal Engine required).
#include "../../Source/ArcaneRealms/Core/WWKnowledgeData.h"

#include <cstdio>

static int GFailures = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #Cond); ++GFailures; } } while (0)

using namespace WWKnowledge;

static void TestCatalogue()
{
	int32_t Topic = -1;
	const EIssue Issue = ValidateCatalogue(GTopics, GNumTopics, &Topic);
	if (Issue != Ok) { std::printf("Catalogue issue %d at topic %s\n", Issue, Topic >= 0 ? GTopics[Topic].Id : "?"); }
	CHECK(Issue == Ok);
	// Every topic belongs to a listed discipline.
	for (int32_t I = 0; I < GNumTopics; ++I)
	{
		bool bFound = false;
		for (int32_t D = 0; D < GNumDisciplines; ++D) { bFound = bFound || std::strcmp(GDisciplines[D], GTopics[I].Discipline) == 0; }
		CHECK(bFound);
	}
	CHECK(GNumDisciplines == 20);
}

static void TestValidationCatchesMistakes()
{
	const FTopic Single[] = { { "A", "D", "T", "X", {}, Book, false } };
	CHECK(ValidateCatalogue(Single, 1) == SinglePath);
	const FTopic Starting[] = { { "A", "D", "T", "X", {}, Book, true } };
	CHECK(ValidateCatalogue(Starting, 1) == Ok);
	const FTopic Loop[] = { { "A", "D", "T", "X", { "B" }, Book | Puzzle, false }, { "B", "D", "T", "X", { "A" }, Book | Puzzle, false } };
	CHECK(ValidateCatalogue(Loop, 2) == CircularPrereq);
	const FTopic Unknown[] = { { "A", "D", "T", "X", { "Nope" }, Book | Puzzle, false } };
	CHECK(ValidateCatalogue(Unknown, 1) == UnknownPrereq);
	const FTopic Twice[] = { { "A", "D", "T", "X", {}, Book | Puzzle, false }, { "A", "D", "T", "X", {}, Book | Puzzle, false } };
	CHECK(ValidateCatalogue(Twice, 2) == DuplicateId);
}

static void TestPrerequisites()
{
	bool Known[64] = {};
	const int32_t Vaults = FindTopic(GTopics, GNumTopics, "Lore.Vaults");
	const int32_t Numerals = FindTopic(GTopics, GNumTopics, "Rune.Numerals");
	CHECK(Vaults >= 0 && Numerals >= 0);
	CHECK(MissingPrereq(GTopics, GNumTopics, Known, Vaults) == Numerals);
	Known[Numerals] = true;
	CHECK(MissingPrereq(GTopics, GNumTopics, Known, Vaults) == -1);
	CHECK(MissingPrereq(GTopics, GNumTopics, Known, FindTopic(GTopics, GNumTopics, "Element.Fire")) == -1);
}

static void TestMastery()
{
	// Grinding a technique with no wider understanding stalls well short of mastery.
	float Mastery = 0.f;
	for (int I = 0; I < 5000; ++I) { Mastery = Practise(Mastery, 0); }
	CHECK(Mastery <= MasteryCeiling(0) + 1e-4f && Mastery > 0.29f && Mastery < 0.31f);
	// Understanding more raises what practice can reach.
	float Wiser = Mastery;
	for (int I = 0; I < 200; ++I) { Wiser = Practise(Wiser, 3); }
	CHECK(Wiser > Mastery + 0.3f && Wiser <= MasteryCeiling(3) + 1e-4f);
	CHECK(MasteryCeiling(100) == 1.f);
	// Practice never lowers mastery, even if understanding is somehow lost.
	CHECK(Practise(0.9f, 0) == 0.9f);
	CHECK(EffortFactor(0.f) == 1.f && EffortFactor(1.f) == 0.5f && EffortFactor(5.f) == 0.5f);
}

static void TestReactions()
{
	// Order does not matter and the result is always the same.
	const FReaction* A = FindReaction(GReactions, GNumReactions, "Element.Fire", "Element.Air");
	const FReaction* B = FindReaction(GReactions, GNumReactions, "Element.Air", "Element.Fire");
	CHECK(A && A == B && std::strcmp(A->Result, "Element.Lightning") == 0);
	CHECK(FindReaction(GReactions, GNumReactions, "Element.Fire", "Element.Fire") == nullptr);
	for (int32_t I = 0; I < GNumReactions; ++I)
	{
		CHECK(FindTopic(GTopics, GNumTopics, GReactions[I].A) >= 0 && FindTopic(GTopics, GNumTopics, GReactions[I].B) >= 0);
		CHECK(GReactions[I].Observation && GReactions[I].Observation[0]);
		if (GReactions[I].Result)
		{
			const int32_t Result = FindTopic(GTopics, GNumTopics, GReactions[I].Result);
			CHECK(Result >= 0 && (GTopics[Result].Paths & Experiment) != 0);
		}
		// No pair is listed twice with different outcomes.
		CHECK(FindReaction(GReactions, GNumReactions, GReactions[I].A, GReactions[I].B) == &GReactions[I]);
	}
	// Everything marked as discoverable by experiment has an experiment that yields it.
	for (int32_t I = 0; I < GNumTopics; ++I)
	{
		if ((GTopics[I].Paths & Experiment) == 0) { continue; }
		bool bReachable = false;
		for (int32_t R = 0; R < GNumReactions; ++R) { bReachable = bReachable || (GReactions[R].Result && std::strcmp(GReactions[R].Result, GTopics[I].Id) == 0); }
		CHECK(bReachable);
	}
}

int main()
{
	TestCatalogue();
	TestValidationCatchesMistakes();
	TestPrerequisites();
	TestMastery();
	TestReactions();
	if (GFailures == 0) { std::printf("All knowledge tests passed.\n"); }
	return GFailures == 0 ? 0 : 1;
}

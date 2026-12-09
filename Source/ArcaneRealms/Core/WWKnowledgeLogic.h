// Arcane Realms: The Worldweaver
// Engine-independent rules of the knowledge system: what can be learned, by
// which routes, how practice turns into mastery, and how experiments resolve.
// There are no levels or experience points anywhere in the game; this file is
// what replaces them. Unit tested without Unreal Engine (see Tests/Core).
#pragma once

#include <cstdint>
#include <cstring>

namespace WWKnowledge
{
	/** The ways something can be learned. A topic lists every route that teaches it. */
	enum EPath : uint32_t
	{
		Book = 1, Observation = 2, Experiment = 4, Instruction = 8, Puzzle = 16, Practice = 32, Translation = 64,
	};

	const int32_t MaxPrereqs = 3;

	/** One thing that can be understood. Plain data so the catalogue can be validated by the tests. */
	struct FTopic
	{
		const char* Id;
		const char* Discipline;
		const char* Title;
		const char* Text;
		/** Topics that must be understood first. Used only where one idea truly rests on another. */
		const char* Prereqs[MaxPrereqs];
		uint32_t Paths;
		/** Known to a new wizard under the default starting knowledge. */
		bool bStarting;
	};

	inline int32_t CountPaths(uint32_t Paths)
	{
		int32_t Count = 0;
		for (; Paths != 0; Paths &= Paths - 1) { ++Count; }
		return Count;
	}

	inline int32_t FindTopic(const FTopic* Topics, int32_t Num, const char* Id)
	{
		for (int32_t I = 0; Id && I < Num; ++I)
		{
			if (std::strcmp(Topics[I].Id, Id) == 0) { return I; }
		}
		return -1;
	}

	enum EIssue { Ok, DuplicateId, UnknownPrereq, CircularPrereq, SinglePath, MissingText };

	/**
	 * Checks the design rules on a catalogue: ids are unique, prerequisites exist
	 * and do not form a loop, and nothing that has to be learned can be learned in
	 * only one way.
	 */
	inline EIssue ValidateCatalogue(const FTopic* Topics, int32_t Num, int32_t* OutTopic = nullptr)
	{
		auto Fail = [&](EIssue Issue, int32_t Topic) { if (OutTopic) { *OutTopic = Topic; } return Issue; };
		for (int32_t I = 0; I < Num; ++I)
		{
			if (FindTopic(Topics, Num, Topics[I].Id) != I) { return Fail(DuplicateId, I); }
			if (!Topics[I].Title || !Topics[I].Text || !Topics[I].Discipline || !Topics[I].Title[0] || !Topics[I].Text[0]) { return Fail(MissingText, I); }
			if (!Topics[I].bStarting && CountPaths(Topics[I].Paths) < 2) { return Fail(SinglePath, I); }
			for (const char* Prereq : Topics[I].Prereqs)
			{
				if (Prereq && FindTopic(Topics, Num, Prereq) < 0) { return Fail(UnknownPrereq, I); }
			}
		}
		// Every topic must become learnable by learning others first (no loops).
		bool Reached[512] = {};
		if (Num > 512) { return Fail(CircularPrereq, 0); }
		for (bool bProgress = true; bProgress;)
		{
			bProgress = false;
			for (int32_t I = 0; I < Num; ++I)
			{
				if (Reached[I]) { continue; }
				bool bReady = true;
				for (const char* Prereq : Topics[I].Prereqs)
				{
					bReady = bReady && (!Prereq || Reached[FindTopic(Topics, Num, Prereq)]);
				}
				if (bReady) { Reached[I] = true; bProgress = true; }
			}
		}
		for (int32_t I = 0; I < Num; ++I)
		{
			if (!Reached[I]) { return Fail(CircularPrereq, I); }
		}
		return Ok;
	}

	/** Index of the first prerequisite of Topic not in Known, or -1 if it can be learned now. */
	inline int32_t MissingPrereq(const FTopic* Topics, int32_t Num, const bool* Known, int32_t Topic)
	{
		for (const char* Prereq : Topics[Topic].Prereqs)
		{
			const int32_t Index = FindTopic(Topics, Num, Prereq);
			if (Prereq && Index >= 0 && !Known[Index]) { return Index; }
		}
		return -1;
	}

	// ------------------------------------------------------------------ Mastery

	/**
	 * How far practice alone can take a technique, from 0 to 1. Practice refines
	 * what is understood; it cannot stand in for understanding. Each related
	 * principle the wizard knows raises the ceiling.
	 */
	inline float MasteryCeiling(int32_t RelatedPrinciplesKnown)
	{
		const float Ceiling = 0.3f + 0.14f * static_cast<float>(RelatedPrinciplesKnown < 0 ? 0 : RelatedPrinciplesKnown);
		return Ceiling > 1.f ? 1.f : Ceiling;
	}

	/**
	 * Mastery after one meaningful use (something actually achieved with the
	 * technique). Approaches the ceiling and never passes it, so repeating a
	 * basic spell a thousand times does not teach advanced magic.
	 */
	inline float Practise(float Mastery, int32_t RelatedPrinciplesKnown)
	{
		const float Ceiling = MasteryCeiling(RelatedPrinciplesKnown);
		return Mastery >= Ceiling ? Mastery : Mastery + (Ceiling - Mastery) * 0.12f;
	}

	/** Mastery makes magic cheaper to work, never stronger in raw numbers: 1.0 down to 0.5 of the cost. */
	inline float EffortFactor(float Mastery)
	{
		const float M = Mastery < 0.f ? 0.f : (Mastery > 1.f ? 1.f : Mastery);
		return 1.f - 0.5f * M;
	}

	// -------------------------------------------------------------- Experiments

	/** What weaving two things together gives. The same pair always gives the same result, in either order. */
	struct FReaction
	{
		const char* A;
		const char* B;
		/** Topic the wizard comes to understand, or null if the pair simply does not bind. */
		const char* Result;
		const char* Observation;
	};

	inline const FReaction* FindReaction(const FReaction* Reactions, int32_t Num, const char* A, const char* B)
	{
		for (int32_t I = 0; A && B && I < Num; ++I)
		{
			const bool bForward = std::strcmp(Reactions[I].A, A) == 0 && std::strcmp(Reactions[I].B, B) == 0;
			const bool bBackward = std::strcmp(Reactions[I].A, B) == 0 && std::strcmp(Reactions[I].B, A) == 0;
			if (bForward || bBackward) { return &Reactions[I]; }
		}
		return nullptr;
	}
}

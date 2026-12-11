// Arcane Realms: The Worldweaver
// The grimoire's own rules: the order of its chapters, the wizard's drawings, and choosing what a new wizard
// already knows. Engine-independent (tested in Tests/Core/test_grimoire.cpp).
#pragma once

#include "WWKnowledgeData.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace WWGrimoire
{
	// ------------------------------------------------------------------ limits
	// They keep a save small and every page readable.
	constexpr int32_t MaxOwnChapters = 40;
	constexpr int32_t MaxTitleChars = 60;
	constexpr int32_t MaxNoteChars = 2000;
	constexpr int32_t MaxTextChars = 8000;
	constexpr int32_t MaxStrokes = 400;
	constexpr int32_t MaxPointsPerStroke = 1500;
	constexpr int32_t MaxPointsPerChapter = 12000;
	/** Share of the drawing's width a pen must travel before another point is kept. */
	constexpr float MinStep = 0.0035f;
	/** Ink, red ochre, woad blue. */
	constexpr int32_t NumInks = 3;

	/** Cuts text to a limit (in characters, as the game counts them). */
	inline std::string Clip(const std::string& Text, int32_t Limit)
	{
		return static_cast<int32_t>(Text.size()) <= Limit ? Text : Text.substr(0, static_cast<size_t>(Limit));
	}

	// ----------------------------------------------------------- chapter order

	/**
	 * The chapters in the order the wizard arranged them. Present: the chapters that exist now, in their natural
	 * order. Saved: the order the wizard last left them in (may name chapters that no longer exist, or miss new
	 * ones). A chapter the wizard has never placed goes right after its natural predecessor, so a newly opened
	 * chapter appears beside its neighbours rather than at the end.
	 */
	inline std::vector<std::string> Arrange(const std::vector<std::string>& Present, const std::vector<std::string>& Saved)
	{
		auto Has = [](const std::vector<std::string>& List, const std::string& Key) { return std::find(List.begin(), List.end(), Key) != List.end(); };
		std::vector<std::string> Out;
		for (const std::string& Key : Saved)
		{
			if (Has(Present, Key) && !Has(Out, Key)) { Out.push_back(Key); }
		}
		for (size_t I = 0; I < Present.size(); ++I)
		{
			if (Has(Out, Present[I])) { continue; }
			// After the nearest earlier chapter (in natural order) that is already placed; first if there is none.
			size_t Where = 0;
			for (size_t J = I; J-- > 0;)
			{
				const auto Found = std::find(Out.begin(), Out.end(), Present[J]);
				if (Found != Out.end()) { Where = static_cast<size_t>(Found - Out.begin()) + 1; break; }
			}
			Out.insert(Out.begin() + static_cast<std::ptrdiff_t>(Where), Present[I]);
		}
		return Out;
	}

	/** Moves a chapter one place up (Direction < 0) or down. False if it is already at that end or not listed. */
	inline bool Move(std::vector<std::string>& Order, const std::string& Key, int32_t Direction)
	{
		const auto Found = std::find(Order.begin(), Order.end(), Key);
		if (Found == Order.end() || Direction == 0) { return false; }
		const std::ptrdiff_t I = Found - Order.begin();
		const std::ptrdiff_t J = I + (Direction < 0 ? -1 : 1);
		if (J < 0 || J >= static_cast<std::ptrdiff_t>(Order.size())) { return false; }
		std::swap(Order[static_cast<size_t>(I)], Order[static_cast<size_t>(J)]);
		return true;
	}

	// ---------------------------------------------------------------- drawings

	/** Whether a pen at (X, Y) has moved far enough from the last kept point to keep another (shares of the pad). */
	inline bool KeepPoint(float LastX, float LastY, float X, float Y)
	{
		return std::hypot(X - LastX, Y - LastY) >= MinStep;
	}

	/** A share of the pad (0..1) as stored in a save. */
	inline uint16_t Quantize(float Share)
	{
		const float S = Share < 0.f ? 0.f : (Share > 1.f ? 1.f : Share);
		return static_cast<uint16_t>(std::lround(S * 65535.f));
	}

	inline float Unquantize(uint16_t Stored)
	{
		return static_cast<float>(Stored) / 65535.f;
	}

	/** Whether one more stroke of this many points still fits in a chapter already holding Strokes strokes and Points points. */
	inline bool StrokeFits(int32_t Strokes, int32_t Points, int32_t NewPoints)
	{
		return NewPoints >= 2 && NewPoints <= MaxPointsPerStroke && Strokes < MaxStrokes && Points + NewPoints <= MaxPointsPerChapter;
	}

	// ----------------------------------------------------- starting knowledge

	/** The ideas a new wizard begins with, by topic id. */
	using FChoice = std::set<std::string>;

	inline const WWKnowledge::FTopic* Topic(const std::string& Id)
	{
		const int32_t I = WWKnowledge::FindTopic(WWKnowledge::GTopics, WWKnowledge::GNumTopics, Id.c_str());
		return I >= 0 ? &WWKnowledge::GTopics[I] : nullptr;
	}

	/** Chooses an idea and, since an idea cannot be held without its groundwork, everything it rests on. */
	inline void Select(FChoice& Choice, const std::string& Id)
	{
		const WWKnowledge::FTopic* T = Topic(Id);
		if (!T || Choice.count(Id)) { return; }
		Choice.insert(Id);
		for (const char* Prereq : T->Prereqs)
		{
			if (Prereq) { Select(Choice, Prereq); }
		}
	}

	/** Unchooses an idea and everything that rests on it. */
	inline void Deselect(FChoice& Choice, const std::string& Id)
	{
		if (!Choice.erase(Id)) { return; }
		for (int32_t I = 0; I < WWKnowledge::GNumTopics; ++I)
		{
			for (const char* Prereq : WWKnowledge::GTopics[I].Prereqs)
			{
				if (Prereq && Id == Prereq) { Deselect(Choice, WWKnowledge::GTopics[I].Id); }
			}
		}
	}

	/** Every chosen idea is a real topic and its groundwork is chosen too. */
	inline bool IsClosed(const FChoice& Choice)
	{
		for (const std::string& Id : Choice)
		{
			const WWKnowledge::FTopic* T = Topic(Id);
			if (!T) { return false; }
			for (const char* Prereq : T->Prereqs)
			{
				if (Prereq && !Choice.count(Prereq)) { return false; }
			}
		}
		return true;
	}

	/** What a new wizard knows under the default starting knowledge. */
	inline FChoice UsualStart()
	{
		FChoice Out;
		for (int32_t I = 0; I < WWKnowledge::GNumTopics; ++I)
		{
			if (WWKnowledge::GTopics[I].bStarting) { Out.insert(WWKnowledge::GTopics[I].Id); }
		}
		return Out;
	}

	inline FChoice Everything()
	{
		FChoice Out;
		for (int32_t I = 0; I < WWKnowledge::GNumTopics; ++I) { Out.insert(WWKnowledge::GTopics[I].Id); }
		return Out;
	}

	/** The ideas another idea rests on directly, for the menu's "rests on" line. */
	inline std::vector<std::string> RestsOn(const std::string& Id)
	{
		std::vector<std::string> Out;
		if (const WWKnowledge::FTopic* T = Topic(Id))
		{
			for (const char* Prereq : T->Prereqs) { if (Prereq) { Out.push_back(Prereq); } }
		}
		return Out;
	}
}

// Arcane Realms: The Worldweaver
// The rules of player-made puzzles: triggers (lever, pressure plate, password lectern, offering bowl, rune dial)
// are tied by enchanted threads to things that open (doors, sinking walls, rising stairs, trapdoors, chests,
// teleport circles), and to harmless traps that wake (gust vents, snare runes). Each opening thing has a plain rule: which of its triggers it waits for, and whether it stays
// open. Engine-independent (tested in Tests/Core/test_mechanisms.cpp).
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace WWMechanisms
{
	// ------------------------------------------------------------------ limits
	/** Triggers one opening thing can listen to. */
	constexpr int32_t MaxThreads = 8;
	constexpr int32_t MaxWordChars = 40;
	/** "Closes again after N seconds": up to ten minutes. */
	constexpr float MaxSeconds = 600.f;
	/** A rune dial shows the builders' numerals 0 to 9. */
	constexpr int32_t DialFaces = 10;

	// ------------------------------------------------------------------ kinds
	enum ETrigger : int32_t { Lever, Plate, Lectern, Bowl, Dial, TriggerCount, NoTrigger = -1 };
	enum EOpens : int32_t { Door, Wall, Stair, Trapdoor, Chest, Circle, Vent, Snare, OpensCount, NoOpens = -1 };

	/**
	 * Kinds that are awake or asleep rather than open or shut: a teleport circle, a gust vent, a snare rune. Untied
	 * they are always awake (a circle also needs its partner); tied, their rule wakes them.
	 */
	inline bool Wakes(int32_t Opens)
	{
		return Opens == Circle || Opens == Vent || Opens == Snare;
	}

	/** A snare rune holds whoever steps on it for Number seconds: 3 when unset, at most 20. */
	constexpr int32_t DefaultHold = 3;
	constexpr int32_t MaxHold = 20;
	inline int32_t HoldSeconds(int32_t Number)
	{
		return Number <= 0 ? DefaultHold : std::min(Number, MaxHold);
	}

	/**
	 * A gust vent's push, in its own frame: Along is toward the vent's front (the way its arrow points), Up is
	 * straight up (cm/s). Strength 1 to 3 (0: unset, 2) throws the wizard back 3, 5 or 7 metres on level ground,
	 * no higher than about 3 m at the top of the throw (under a portcullis' lintel, under a castle wall's top), so
	 * a vent sends whoever trips it back down the corridor and never over the walls. Gravity in cm/s/s.
	 */
	struct FGust
	{
		float Along = 0.f;
		float Up = 0.f;
		float Metres = 0.f;
	};
	inline FGust Gust(int32_t Strength, float Gravity = 980.f)
	{
		const int32_t S = Strength <= 0 ? 2 : std::min(Strength, 3);
		FGust G;
		G.Metres = 1.f + 2.f * static_cast<float>(S);
		G.Up = 600.f + 50.f * static_cast<float>(S);
		// In the air for 2 Up / g; the push along covers the distance in that time.
		G.Along = G.Metres * 100.f * Gravity / (2.f * G.Up);
		return G;
	}

	inline const char* TriggerName(int32_t Kind)
	{
		static const char* Names[TriggerCount] = { "lever", "pressure plate", "password lectern", "offering bowl", "rune dial" };
		return Kind >= 0 && Kind < TriggerCount ? Names[Kind] : "";
	}

	/** What an opening thing waits for. */
	enum EWhen : int32_t { Any, All, InOrder, WhenCount };

	/** The rule of one opening thing, as the builder set it. */
	struct FRule
	{
		EWhen When = Any;
		/** Once open, it never closes again (a vault, a reward chest). */
		bool bStays = false;
		/** Otherwise: how long it stays open after its triggers let go (0: closes at once). */
		float Seconds = 0.f;
		/** The other way round: open until the triggers are set off (a trapdoor under a pressure plate). */
		bool bReversed = false;
	};

	/** What an opening thing remembers between moments. */
	struct FState
	{
		/** Before bReversed is applied: the rule is met (or its grace time has not run out). */
		bool bActive = false;
		bool bLatched = false;
		double LetGoAt = -1.0;
		/** InOrder: how many triggers have been set off in the right order so far. */
		int32_t Progress = 0;
		/** Each trigger's state at the last step, to see which have just been set off. */
		std::vector<bool> Was;
	};

	inline float ClampSeconds(float Seconds)
	{
		return Seconds != Seconds ? 0.f : std::min(std::max(Seconds, 0.f), MaxSeconds);
	}

	/**
	 * One moment. Active: each tied trigger's state now, in the order the threads were tied (the order InOrder
	 * means). Now: seconds on any steady clock. Returns whether the thing should stand open.
	 *
	 * InOrder counts triggers as they are SET OFF (become active), so it works with levers that stay pulled and
	 * with pressure plates that spring back alike: the sequence is complete when the last one is set off in turn.
	 * A trigger set off out of turn starts the count again (from one if it is the first of the list), so the
	 * builder's order has to be found, not stumbled on. A finished sequence holds until any trigger is set off again.
	 */
	inline bool Step(const FRule& Rule, FState& S, const std::vector<bool>& Active, double Now)
	{
		const int32_t N = static_cast<int32_t>(Active.size());
		if (static_cast<int32_t>(S.Was.size()) != N)
		{
			// Threads were tied or cut: the sequence starts again, and nothing counts as just set off
			// unless it is active now and was not counted before.
			S.Was.assign(static_cast<size_t>(N), false);
			S.Progress = 0;
		}

		bool bMet = false;
		if (N > 0)
		{
			switch (Rule.When)
			{
			case Any:
				bMet = std::find(Active.begin(), Active.end(), true) != Active.end();
				break;
			case All:
				bMet = std::find(Active.begin(), Active.end(), false) == Active.end();
				break;
			default:
				for (int32_t I = 0; I < N; ++I)
				{
					if (!Active[static_cast<size_t>(I)] || S.Was[static_cast<size_t>(I)])
					{
						continue;
					}
					// Just set off.
					if (I == S.Progress) { ++S.Progress; }
					else { S.Progress = I == 0 ? 1 : 0; }
				}
				bMet = S.Progress >= N;
				break;
			}
		}
		S.Was = Active;

		if (Rule.bStays)
		{
			S.bLatched = S.bLatched || bMet;
			S.bActive = S.bLatched;
		}
		else if (bMet)
		{
			S.bActive = true;
			S.LetGoAt = -1.0;
		}
		else if (S.bActive)
		{
			if (S.LetGoAt < 0.0) { S.LetGoAt = Now; }
			if (Now - S.LetGoAt >= ClampSeconds(Rule.Seconds))
			{
				S.bActive = false;
				S.LetGoAt = -1.0;
			}
		}
		return S.bActive != Rule.bReversed;
	}

	// ------------------------------------------------------------------ triggers

	/** A password is said aloud: spaces at either end, doubled spaces and letter case do not matter. */
	inline std::string NormalWord(const std::string& Word)
	{
		std::string Out;
		bool bSpace = false;
		for (const char C : Word)
		{
			const unsigned char U = static_cast<unsigned char>(C);
			if (std::isspace(U))
			{
				bSpace = !Out.empty();
				continue;
			}
			if (bSpace) { Out.push_back(' '); bSpace = false; }
			Out.push_back(static_cast<char>(U < 128 ? std::tolower(U) : U));
		}
		return Out;
	}

	/** True when Said opens a lectern whose word is Word. A lectern without a word opens to nothing. */
	inline bool SameWord(const std::string& Said, const std::string& Word)
	{
		const std::string W = NormalWord(Word);
		return !W.empty() && NormalWord(Said) == W;
	}

	inline int32_t NextFace(int32_t Value)
	{
		return ((Value % DialFaces) + DialFaces + 1) % DialFaces;
	}

	/** Builders' numerals for a dial face: bars of five and dots of one; zero is a single upright stroke. */
	struct FNumeral
	{
		int32_t Bars = 0;
		int32_t Dots = 0;
		bool bZero = false;
	};

	inline FNumeral Numeral(int32_t Value)
	{
		const int32_t V = ((Value % DialFaces) + DialFaces) % DialFaces;
		return { V / 5, V % 5, V == 0 };
	}

	// ------------------------------------------------------------------ threads

	/** Which triggers can be tied to which openings. Every trigger can open every kind; circles also pair. */
	inline bool CanTie(int32_t Trigger, int32_t Opens)
	{
		return Trigger >= 0 && Trigger < TriggerCount && Opens >= 0 && Opens < OpensCount;
	}

	/**
	 * Ties trigger Id to an opening's list. Refused when it is already tied, the id is not a real one (ids start at
	 * 1) or the list is full. Returns true when the list changed.
	 */
	inline bool Tie(std::vector<int32_t>& Threads, int32_t Id)
	{
		if (Id <= 0 || static_cast<int32_t>(Threads.size()) >= MaxThreads
			|| std::find(Threads.begin(), Threads.end(), Id) != Threads.end())
		{
			return false;
		}
		Threads.push_back(Id);
		return true;
	}

	inline bool Untie(std::vector<int32_t>& Threads, int32_t Id)
	{
		const auto It = std::find(Threads.begin(), Threads.end(), Id);
		if (It == Threads.end()) { return false; }
		Threads.erase(It);
		return true;
	}

	/** Moves a thread one place earlier (Dir -1) or later (+1) in the order InOrder follows. */
	inline bool MoveThread(std::vector<int32_t>& Threads, int32_t Id, int32_t Dir)
	{
		const auto It = std::find(Threads.begin(), Threads.end(), Id);
		if (It == Threads.end() || (Dir != -1 && Dir != 1)) { return false; }
		const std::ptrdiff_t I = It - Threads.begin();
		const std::ptrdiff_t J = I + Dir;
		if (J < 0 || J >= static_cast<std::ptrdiff_t>(Threads.size())) { return false; }
		std::swap(Threads[static_cast<size_t>(I)], Threads[static_cast<size_t>(J)]);
		return true;
	}

	/** Drops threads to triggers that no longer exist (Exists says whether an id is still in the world). */
	template <typename FExists>
	inline int32_t Prune(std::vector<int32_t>& Threads, FExists&& Exists)
	{
		const size_t Before = Threads.size();
		Threads.erase(std::remove_if(Threads.begin(), Threads.end(), [&](int32_t Id) { return !Exists(Id); }), Threads.end());
		return static_cast<int32_t>(Before - Threads.size());
	}
}

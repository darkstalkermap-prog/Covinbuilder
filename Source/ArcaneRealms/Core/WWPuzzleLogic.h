// Arcane Realms: The Worldweaver
// Engine-independent puzzle generation and validation. Everything a generated
// puzzle needs to be provably solvable lives here so it can be unit tested
// without Unreal Engine (see Tests/Core).
#pragma once

#include <cstdint>

namespace WWPuzzle
{
	/** Small deterministic generator so a seed always produces the same puzzle. */
	struct FRng
	{
		uint32_t State;
		explicit FRng(uint32_t Seed) : State(Seed * 2654435761u + 0x9E3779B9u) {}
		uint32_t Next()
		{
			State ^= State << 13;
			State ^= State >> 17;
			State ^= State << 5;
			return State;
		}
		/** Uniform integer in [Min, Max]. */
		int32_t Range(int32_t Min, int32_t Max)
		{
			return Max <= Min ? Min : Min + static_cast<int32_t>(Next() % static_cast<uint32_t>(Max - Min + 1));
		}
	};

	/** 0 = beginner, 1 = intermediate, 2 = advanced, 3 = legendary. */
	inline int32_t ClampDifficulty(int32_t Difficulty)
	{
		return Difficulty < 0 ? 0 : (Difficulty > 3 ? 3 : Difficulty);
	}

	// ---------------------------------------------------------------- Rune doors

	enum ERuneRule : int32_t { Arithmetic, Geometric, Additive, Squares, Alternating, Primes, RuleCount };

	const int32_t MaxRuneTerms = 6;

	/** A number sequence carved beside a door; the wizard dials in the next term. */
	struct FRuneSequence
	{
		int32_t Terms[MaxRuneTerms] = {};
		int32_t Count = 0;
		int32_t Answer = 0;
		int32_t Rule = Arithmetic;
		int32_t Dials = 2;
	};

	inline bool IsPrime(int32_t N)
	{
		if (N < 2) { return false; }
		for (int32_t D = 2; D * D <= N; ++D)
		{
			if (N % D == 0) { return false; }
		}
		return true;
	}

	inline int32_t NextPrime(int32_t N)
	{
		do { ++N; } while (!IsPrime(N));
		return N;
	}

	/** If the terms follow Rule, writes the term that would come next and returns true. */
	inline bool FitRule(const int32_t* T, int32_t Count, int32_t Rule, int32_t& OutNext)
	{
		if (Count < 3) { return false; }
		switch (Rule)
		{
		case Arithmetic:
		{
			const int32_t D = T[1] - T[0];
			for (int32_t I = 2; I < Count; ++I) { if (T[I] - T[I - 1] != D) { return false; } }
			OutNext = T[Count - 1] + D;
			return true;
		}
		case Geometric:
		{
			if (T[0] == 0 || T[1] % T[0] != 0) { return false; }
			const int32_t R = T[1] / T[0];
			if (R < 2) { return false; }
			for (int32_t I = 2; I < Count; ++I) { if (T[I] != T[I - 1] * R) { return false; } }
			OutNext = T[Count - 1] * R;
			return true;
		}
		case Additive:
		{
			for (int32_t I = 2; I < Count; ++I) { if (T[I] != T[I - 1] + T[I - 2]) { return false; } }
			OutNext = T[Count - 1] + T[Count - 2];
			return true;
		}
		case Squares:
		{
			for (int32_t S = 0; S <= 40; ++S)
			{
				bool bAll = true;
				for (int32_t I = 0; I < Count && bAll; ++I) { bAll = T[I] == (S + I) * (S + I); }
				if (bAll)
				{
					OutNext = (S + Count) * (S + Count);
					return true;
				}
			}
			return false;
		}
		case Alternating:
		{
			if (Count < 4) { return false; }
			const int32_t D0 = T[1] - T[0];
			const int32_t D1 = T[2] - T[1];
			for (int32_t I = 3; I < Count; ++I) { if (T[I] - T[I - 1] != ((I - 1) % 2 == 0 ? D0 : D1)) { return false; } }
			OutNext = T[Count - 1] + ((Count - 1) % 2 == 0 ? D0 : D1);
			return true;
		}
		case Primes:
		{
			if (!IsPrime(T[0])) { return false; }
			for (int32_t I = 1; I < Count; ++I) { if (T[I] != NextPrime(T[I - 1])) { return false; } }
			OutNext = NextPrime(T[Count - 1]);
			return true;
		}
		default:
			return false;
		}
	}

	/** How many different next terms the known rules allow. A fair puzzle has exactly one. */
	inline int32_t CountRuneAnswers(const int32_t* T, int32_t Count, int32_t* OutAnswer = nullptr)
	{
		int32_t Found[RuleCount];
		int32_t Num = 0;
		for (int32_t Rule = 0; Rule < RuleCount; ++Rule)
		{
			int32_t Next = 0;
			if (!FitRule(T, Count, Rule, Next)) { continue; }
			bool bSeen = false;
			for (int32_t I = 0; I < Num; ++I) { bSeen = bSeen || Found[I] == Next; }
			if (!bSeen) { Found[Num++] = Next; }
		}
		if (Num > 0 && OutAnswer) { *OutAnswer = Found[0]; }
		return Num;
	}

	inline int32_t MaxForDials(int32_t Dials)
	{
		int32_t Max = 1;
		for (int32_t I = 0; I < Dials; ++I) { Max *= 10; }
		return Max - 1;
	}

	/** True when the sequence has exactly one answer, it is the stored one, and it fits on the dials. */
	inline bool ValidateRuneSequence(const FRuneSequence& S)
	{
		int32_t Answer = 0;
		if (S.Count < 4 || S.Count > MaxRuneTerms || CountRuneAnswers(S.Terms, S.Count, &Answer) != 1) { return false; }
		if (Answer != S.Answer || Answer < 0 || Answer > MaxForDials(S.Dials)) { return false; }
		for (int32_t I = 0; I < S.Count; ++I) { if (S.Terms[I] < 0 || S.Terms[I] > 999) { return false; } }
		return true;
	}

	/** Generates a validated sequence. Tries successive variations of the seed until one is fair. */
	inline FRuneSequence MakeRuneSequence(uint32_t Seed, int32_t Difficulty)
	{
		Difficulty = ClampDifficulty(Difficulty);
		for (uint32_t Attempt = 0; Attempt < 500; ++Attempt)
		{
			FRng Rng(Seed + Attempt * 7919u);
			FRuneSequence S;
			S.Dials = Difficulty >= 2 ? 3 : 2;
			S.Count = Difficulty == 0 ? 4 : 5;
			// Harder doors draw on more rules.
			const int32_t RuleMax = Difficulty == 0 ? Geometric : (Difficulty == 1 ? Squares : Primes);
			S.Rule = Rng.Range(Arithmetic, RuleMax);
			switch (S.Rule)
			{
			case Arithmetic:
			{
				const int32_t A = Rng.Range(1, 9 + Difficulty * 20), D = Rng.Range(2, 4 + Difficulty * 6);
				for (int32_t I = 0; I < S.Count; ++I) { S.Terms[I] = A + I * D; }
				break;
			}
			case Geometric:
			{
				const int32_t A = Rng.Range(1, 2 + Difficulty), R = Rng.Range(2, Difficulty >= 2 ? 3 : 2);
				int32_t V = A;
				for (int32_t I = 0; I < S.Count; ++I) { S.Terms[I] = V; V *= R; }
				break;
			}
			case Additive:
			{
				S.Terms[0] = Rng.Range(1, 4 + Difficulty * 3);
				S.Terms[1] = Rng.Range(S.Terms[0] + 1, 8 + Difficulty * 5);
				for (int32_t I = 2; I < S.Count; ++I) { S.Terms[I] = S.Terms[I - 1] + S.Terms[I - 2]; }
				break;
			}
			case Squares:
			{
				const int32_t Start = Rng.Range(1, 3 + Difficulty * 5);
				for (int32_t I = 0; I < S.Count; ++I) { S.Terms[I] = (Start + I) * (Start + I); }
				break;
			}
			case Alternating:
			{
				const int32_t A = Rng.Range(1, 30), D0 = Rng.Range(2, 12);
				int32_t D1 = Rng.Range(1, 9);
				if (D1 == D0) { ++D1; }
				S.Terms[0] = A;
				for (int32_t I = 1; I < S.Count; ++I) { S.Terms[I] = S.Terms[I - 1] + ((I - 1) % 2 == 0 ? D0 : D1); }
				break;
			}
			default:
			{
				int32_t P = NextPrime(Rng.Range(1, 60));
				for (int32_t I = 0; I < S.Count; ++I) { S.Terms[I] = P; P = NextPrime(P); }
				break;
			}
			}
			int32_t Next = 0;
			if (FitRule(S.Terms, S.Count, S.Rule, Next))
			{
				S.Answer = Next;
				if (ValidateRuneSequence(S)) { return S; }
			}
		}
		// Unreachable in practice (covered by tests); a simple fair fallback.
		FRuneSequence S;
		S.Count = 4;
		S.Terms[0] = 3; S.Terms[1] = 6; S.Terms[2] = 9; S.Terms[3] = 12;
		S.Answer = 15;
		return S;
	}

	// ---------------------------------------------------------- Light reflection

	const int32_t MaxLightSize = 8;
	const int32_t MaxLightPath = 96;

	enum ELightCell : uint8_t { Empty = 0, MirrorRising = 1, MirrorFalling = 2 };

	/**
	 * A grid of mirrors seen from above. Directions: 0 = +X, 1 = +Y, 2 = -X, 3 = -Y.
	 * A "rising" mirror lies along the +X+Y diagonal, a "falling" one along +X-Y.
	 */
	struct FLightGrid
	{
		int32_t Width = 5, Height = 5;
		uint8_t Cells[MaxLightSize * MaxLightSize] = {};
		int32_t EmitterX = 0, EmitterY = 0, EmitterDir = 0;
		int32_t ReceiverX = 0, ReceiverY = 0;

		uint8_t& At(int32_t X, int32_t Y) { return Cells[Y * MaxLightSize + X]; }
		uint8_t At(int32_t X, int32_t Y) const { return Cells[Y * MaxLightSize + X]; }
		bool InBounds(int32_t X, int32_t Y) const { return X >= 0 && Y >= 0 && X < Width && Y < Height; }
	};

	inline int32_t DirX(int32_t Dir) { return Dir == 0 ? 1 : (Dir == 2 ? -1 : 0); }
	inline int32_t DirY(int32_t Dir) { return Dir == 1 ? 1 : (Dir == 3 ? -1 : 0); }

	inline int32_t Reflect(int32_t Dir, uint8_t Mirror)
	{
		static const int32_t Rising[4] = { 1, 0, 3, 2 };   // +X<->+Y, -X<->-Y
		static const int32_t Falling[4] = { 3, 2, 1, 0 };  // +X<->-Y, -X<->+Y
		return Mirror == MirrorRising ? Rising[Dir] : (Mirror == MirrorFalling ? Falling[Dir] : Dir);
	}

	/**
	 * Follows the beam from the emitter. Writes each cell where the beam starts,
	 * turns or ends to PathX/PathY and returns whether it reaches the receiver.
	 */
	inline bool TraceLight(const FLightGrid& G, int32_t* PathX = nullptr, int32_t* PathY = nullptr, int32_t* OutPathLen = nullptr)
	{
		int32_t X = G.EmitterX, Y = G.EmitterY, Dir = G.EmitterDir, Len = 0;
		auto Mark = [&](int32_t Px, int32_t Py)
		{
			if (PathX && PathY && Len < MaxLightPath) { PathX[Len] = Px; PathY[Len] = Py; }
			if (Len < MaxLightPath) { ++Len; }
		};
		Mark(X, Y);
		bool bHit = false;
		// A beam cannot make more steps than this without repeating a state.
		for (int32_t Step = 0; Step < MaxLightSize * MaxLightSize * 4; ++Step)
		{
			X += DirX(Dir);
			Y += DirY(Dir);
			if (!G.InBounds(X, Y))
			{
				Mark(X, Y);
				break;
			}
			if (X == G.ReceiverX && Y == G.ReceiverY)
			{
				Mark(X, Y);
				bHit = true;
				break;
			}
			const uint8_t Cell = G.At(X, Y);
			if (Cell != Empty)
			{
				Mark(X, Y);
				Dir = Reflect(Dir, Cell);
			}
		}
		if (OutPathLen) { *OutPathLen = Len; }
		return bHit;
	}

	/** Exhaustive search over mirror orientations. Returns the number of solving arrangements. */
	inline int32_t CountLightSolutions(const FLightGrid& G)
	{
		int32_t Index[MaxLightSize * MaxLightSize];
		int32_t Num = 0;
		for (int32_t I = 0; I < MaxLightSize * MaxLightSize; ++I)
		{
			if (G.Cells[I] != Empty) { Index[Num++] = I; }
		}
		if (Num > 16) { return -1; }
		int32_t Solutions = 0;
		for (uint32_t Mask = 0; Mask < (1u << Num); ++Mask)
		{
			FLightGrid Copy = G;
			for (int32_t I = 0; I < Num; ++I)
			{
				Copy.Cells[Index[I]] = (Mask >> I) & 1u ? MirrorRising : MirrorFalling;
			}
			Solutions += TraceLight(Copy) ? 1 : 0;
		}
		return Solutions;
	}

	/** Fewest mirrors that must be turned for the beam to arrive; -1 if it cannot. Used for hints. */
	inline int32_t MinLightFlips(const FLightGrid& G)
	{
		int32_t Index[MaxLightSize * MaxLightSize];
		int32_t Num = 0;
		for (int32_t I = 0; I < MaxLightSize * MaxLightSize; ++I)
		{
			if (G.Cells[I] != Empty) { Index[Num++] = I; }
		}
		if (Num > 16) { return -1; }
		int32_t Best = -1;
		for (uint32_t Mask = 0; Mask < (1u << Num); ++Mask)
		{
			FLightGrid Copy = G;
			int32_t Flips = 0;
			for (int32_t I = 0; I < Num; ++I)
			{
				if ((Mask >> I) & 1u)
				{
					Copy.Cells[Index[I]] = Copy.Cells[Index[I]] == MirrorRising ? MirrorFalling : MirrorRising;
					++Flips;
				}
			}
			if ((Best < 0 || Flips < Best) && TraceLight(Copy)) { Best = Flips; }
		}
		return Best;
	}

	/**
	 * Lays out a beam path with the wanted number of turns, places a mirror at
	 * each turn plus decoys, then turns some mirrors the wrong way. The result is
	 * unsolved as generated and is checked to have at least one solution.
	 */
	inline FLightGrid MakeLightGrid(uint32_t Seed, int32_t Difficulty)
	{
		Difficulty = ClampDifficulty(Difficulty);
		const int32_t Size = 4 + Difficulty;          // 4..7
		const int32_t Turns = 2 + Difficulty;         // 2..5
		const int32_t Decoys = Difficulty;            // 0..3
		for (uint32_t Attempt = 0; Attempt < 2000; ++Attempt)
		{
			FRng Rng(Seed + Attempt * 104729u);
			FLightGrid G;
			G.Width = G.Height = Size;
			bool Used[MaxLightSize * MaxLightSize] = {};
			int32_t X = 0, Y = Rng.Range(0, Size - 1), Dir = 0;
			G.EmitterX = X; G.EmitterY = Y; G.EmitterDir = Dir;
			Used[Y * MaxLightSize + X] = true;
			bool bOk = true;
			for (int32_t Turn = 0; Turn <= Turns && bOk; ++Turn)
			{
				// Walk 1..3 free cells, then turn (or finish on the last leg).
				int32_t Steps = Rng.Range(1, 3);
				int32_t Walked = 0;
				while (Walked < Steps)
				{
					const int32_t Nx = X + DirX(Dir), Ny = Y + DirY(Dir);
					if (!G.InBounds(Nx, Ny) || Used[Ny * MaxLightSize + Nx]) { break; }
					X = Nx; Y = Ny;
					Used[Y * MaxLightSize + X] = true;
					++Walked;
				}
				if (Walked == 0) { bOk = false; break; }
				if (Turn == Turns)
				{
					G.ReceiverX = X; G.ReceiverY = Y;
				}
				else
				{
					const uint8_t Mirror = Rng.Range(0, 1) ? MirrorRising : MirrorFalling;
					G.At(X, Y) = Mirror;
					Dir = Reflect(Dir, Mirror);
				}
			}
			if (!bOk || !TraceLight(G)) { continue; }

			for (int32_t D = 0; D < Decoys; ++D)
			{
				const int32_t Dx = Rng.Range(0, Size - 1), Dy = Rng.Range(0, Size - 1);
				if (!Used[Dy * MaxLightSize + Dx])
				{
					Used[Dy * MaxLightSize + Dx] = true;
					G.At(Dx, Dy) = Rng.Range(0, 1) ? MirrorRising : MirrorFalling;
				}
			}
			if (!TraceLight(G)) { continue; }   // a decoy must not block the intended path

			// Scramble until the beam misses.
			FLightGrid Scrambled = G;
			for (int32_t Try = 0; Try < 16 && TraceLight(Scrambled); ++Try)
			{
				Scrambled = G;
				for (int32_t I = 0; I < MaxLightSize * MaxLightSize; ++I)
				{
					if (Scrambled.Cells[I] != Empty && Rng.Range(0, 1))
					{
						Scrambled.Cells[I] = Scrambled.Cells[I] == MirrorRising ? MirrorFalling : MirrorRising;
					}
				}
			}
			if (!TraceLight(Scrambled) && CountLightSolutions(Scrambled) >= 1) { return Scrambled; }
		}
		// Unreachable in practice (covered by tests): one mirror, turned the wrong way.
		FLightGrid G;
		G.Width = G.Height = 4;
		G.EmitterX = 0; G.EmitterY = 0; G.EmitterDir = 0;
		G.At(2, 0) = MirrorFalling;
		G.ReceiverX = 2; G.ReceiverY = 3;
		return G;
	}

	// ------------------------------------------------------- Ordered activation

	const int32_t MaxOrderSteps = 8;

	/** Pedestals to be woken in ascending order of the number each shows, each with its own element. */
	struct FElementOrder
	{
		int32_t Count = 3;
		int32_t Numbers[MaxOrderSteps] = {};    // shown on pedestal i; all different
		int32_t Elements[MaxOrderSteps] = {};   // element pedestal i answers to (0..NumElements-1)
		int32_t Sequence[MaxOrderSteps] = {};   // pedestal indices in the order they must be woken
	};

	inline FElementOrder MakeElementOrder(uint32_t Seed, int32_t Difficulty, int32_t NumElements)
	{
		Difficulty = ClampDifficulty(Difficulty);
		FRng Rng(Seed);
		FElementOrder O;
		O.Count = 3 + Difficulty;
		// Beginner pedestals are simply numbered 1..N; harder ones use scattered values.
		int32_t Value = 0;
		for (int32_t I = 0; I < O.Count; ++I)
		{
			Value += Difficulty == 0 ? 1 : Rng.Range(1, 3 + Difficulty);
			O.Numbers[I] = Value;
			O.Elements[I] = Rng.Range(0, NumElements - 1);
			O.Sequence[I] = I;
		}
		// Shuffle which pedestal carries which number, keeping Sequence in ascending-number order.
		for (int32_t I = O.Count - 1; I > 0; --I)
		{
			const int32_t J = Rng.Range(0, I);
			const int32_t T = O.Numbers[I]; O.Numbers[I] = O.Numbers[J]; O.Numbers[J] = T;
		}
		for (int32_t I = 0; I < O.Count; ++I)
		{
			for (int32_t J = I + 1; J < O.Count; ++J)
			{
				if (O.Numbers[O.Sequence[J]] < O.Numbers[O.Sequence[I]])
				{
					const int32_t T = O.Sequence[I]; O.Sequence[I] = O.Sequence[J]; O.Sequence[J] = T;
				}
			}
		}
		return O;
	}

	/** True when every number is distinct and Sequence visits every pedestal once in ascending order. */
	inline bool ValidateElementOrder(const FElementOrder& O, int32_t NumElements)
	{
		if (O.Count < 2 || O.Count > MaxOrderSteps) { return false; }
		bool Seen[MaxOrderSteps] = {};
		for (int32_t I = 0; I < O.Count; ++I)
		{
			const int32_t P = O.Sequence[I];
			if (P < 0 || P >= O.Count || Seen[P]) { return false; }
			Seen[P] = true;
			if (O.Elements[P] < 0 || O.Elements[P] >= NumElements) { return false; }
			if (I > 0 && O.Numbers[P] <= O.Numbers[O.Sequence[I - 1]]) { return false; }
		}
		return true;
	}
}

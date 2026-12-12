// Arcane Realms: The Worldweaver
// Underground rooms (phase 4): a chamber delved under the land, reached by a straight stair from an opening in the
// ground. Plain C++ so the rules are unit tested outside the engine (Tests/Core/test_delve.cpp).
//
// A room's frame: its origin is the entrance (the back edge of the top step, in the middle), +X runs down the stair
// (the direction Yaw, in degrees, 0 = world +X), +Y to the stair's left; heights are world heights (cm). The stair
// drops StepRise a step from the entrance height Top to the chamber's floor; the chamber, Side x Side inside, starts
// where the stair ends. Only the stair's first steps are open to the sky (until the tunnel's ceiling passes under the
// ground): the ground is cut away over those (HoleCells) and nowhere else.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace WWDelve
{
	constexpr float StairWidth = 240.f;     // between the stairwell's walls
	constexpr float StepRise = 20.f;
	constexpr float StepRun = 32.f;
	constexpr float TunnelHeight = 300.f;   // from a step to the tunnel's ceiling
	constexpr float RoomHeight = 360.f;     // the chamber's floor to its ceiling
	constexpr float CeilingThick = 50.f;
	constexpr float WallThick = 60.f;
	constexpr float Cover = 120.f;          // the least earth left over any ceiling
	constexpr float MinDepth = 400.f;       // the entrance to the floor
	constexpr float MaxDepth = 1600.f;
	constexpr float FloodMargin = 40.f;     // the floor stays this far above the water table
	constexpr int32_t SizeCount = 3;
	constexpr float Pi = 3.14159265358979f;

	/** Inside width (and length) of a chamber: small 6 m, middling 9 m, large 12 m. */
	inline float Side(int32_t Size)
	{
		return Size <= 0 ? 600.f : (Size == 1 ? 900.f : 1200.f);
	}
	inline const char* SizeName(int32_t Size)
	{
		return Size <= 0 ? "small" : (Size == 1 ? "middling" : "large");
	}

	struct FRoom
	{
		float X = 0.f;
		float Y = 0.f;
		float Yaw = 0.f;
		float Top = 0.f;
		float Floor = 0.f;
		int32_t Size = 1;
	};

	inline int32_t StepsFor(float Depth)
	{
		return std::max(1, static_cast<int32_t>(std::ceil(Depth / StepRise - 1e-3f)));
	}
	inline int32_t Steps(const FRoom& R) { return StepsFor(R.Top - R.Floor); }
	/** The stair's length along the ground. */
	inline float Run(const FRoom& R) { return Steps(R) * StepRun; }
	/** How far down the stair the opening runs: the steps whose tunnel ceiling would still stand above the ground. */
	inline float OpenLength(const FRoom& R)
	{
		const int32_t Open = std::min(Steps(R), static_cast<int32_t>(std::ceil(TunnelHeight / StepRise - 1e-3f)));
		return Open * StepRun;
	}
	/** The top of the tread under a point Lx along the stair (Floor past its end, Top before it). */
	inline float TreadAt(const FRoom& R, float Lx)
	{
		if (Lx < 0.f) { return R.Top; }
		const int32_t N = Steps(R);
		const int32_t I = std::min(N, static_cast<int32_t>(std::floor(Lx / StepRun)) + 1);
		return R.Top - I * StepRise;
	}

	inline void ToLocal(const FRoom& R, float Wx, float Wy, float& Lx, float& Ly)
	{
		const float A = R.Yaw * Pi / 180.f, C = std::cos(A), S = std::sin(A);
		const float Dx = Wx - R.X, Dy = Wy - R.Y;
		Lx = Dx * C + Dy * S;
		Ly = -Dx * S + Dy * C;
	}
	inline void ToWorld(const FRoom& R, float Lx, float Ly, float& Wx, float& Wy)
	{
		const float A = R.Yaw * Pi / 180.f, C = std::cos(A), S = std::sin(A);
		Wx = R.X + Lx * C - Ly * S;
		Wy = R.Y + Lx * S + Ly * C;
	}
	/** The middle of the chamber's floor (world X, Y). */
	inline void Centre(const FRoom& R, float& Wx, float& Wy)
	{
		ToWorld(R, Run(R) + 0.5f * Side(R.Size), 0.f, Wx, Wy);
	}

	/** Inside the dug-out space (the stair with its tunnel, or the chamber), with Margin cm to spare. */
	inline bool Contains(const FRoom& R, float Wx, float Wy, float Wz, float Margin = 0.f)
	{
		float Lx, Ly;
		ToLocal(R, Wx, Wy, Lx, Ly);
		const float Run_ = Run(R), Half = 0.5f * Side(R.Size);
		if (Lx >= Run_ - Margin && Lx <= Run_ + 2.f * Half + Margin && std::fabs(Ly) <= Half + Margin
			&& Wz >= R.Floor - Margin && Wz <= R.Floor + RoomHeight + Margin)
		{
			return true;
		}
		if (Lx >= -Margin && Lx <= Run_ + Margin && std::fabs(Ly) <= 0.5f * StairWidth + Margin)
		{
			const float Tread = TreadAt(R, Lx);
			const float Ceiling = Lx < OpenLength(R) ? R.Top + 400.f : Tread + TunnelHeight;
			return Wz >= Tread - 40.f - Margin && Wz <= Ceiling + Margin;
		}
		return false;
	}

	/**
	 * The grid cells (column, row) to cut out of the ground: every cell whose square meets the stair's open part
	 * (grown by 5 cm, so no sliver of ground is left over the steps). Cell (I, J) spans world x from
	 * I * CellSize - HalfExtent to (I + 1) * CellSize - HalfExtent, and likewise y; Cells is cells per side.
	 */
	inline void HoleCells(const FRoom& R, float CellSize, float HalfExtent, int32_t Cells, std::vector<std::pair<int32_t, int32_t>>& Out)
	{
		Out.clear();
		const float X0 = -5.f, X1 = OpenLength(R) + 5.f, Y1 = 0.5f * StairWidth + 5.f;
		auto InOpening = [&](float Wx, float Wy)
		{
			float Lx, Ly;
			ToLocal(R, Wx, Wy, Lx, Ly);
			return Lx >= X0 && Lx <= X1 && std::fabs(Ly) <= Y1;
		};
		// The opening's corners, for its bounding box and for openings smaller than a cell.
		float Cx[4], Cy[4];
		ToWorld(R, X0, -Y1, Cx[0], Cy[0]);
		ToWorld(R, X1, -Y1, Cx[1], Cy[1]);
		ToWorld(R, X1, Y1, Cx[2], Cy[2]);
		ToWorld(R, X0, Y1, Cx[3], Cy[3]);
		const float MinX = std::min(std::min(Cx[0], Cx[1]), std::min(Cx[2], Cx[3]));
		const float MaxX = std::max(std::max(Cx[0], Cx[1]), std::max(Cx[2], Cx[3]));
		const float MinY = std::min(std::min(Cy[0], Cy[1]), std::min(Cy[2], Cy[3]));
		const float MaxY = std::max(std::max(Cy[0], Cy[1]), std::max(Cy[2], Cy[3]));
		const int32_t I0 = std::max(0, static_cast<int32_t>(std::floor((MinX + HalfExtent) / CellSize)));
		const int32_t I1 = std::min(Cells - 1, static_cast<int32_t>(std::floor((MaxX + HalfExtent) / CellSize)));
		const int32_t J0 = std::max(0, static_cast<int32_t>(std::floor((MinY + HalfExtent) / CellSize)));
		const int32_t J1 = std::min(Cells - 1, static_cast<int32_t>(std::floor((MaxY + HalfExtent) / CellSize)));
		for (int32_t J = J0; J <= J1; ++J)
		{
			for (int32_t I = I0; I <= I1; ++I)
			{
				const float Ax = I * CellSize - HalfExtent, Ay = J * CellSize - HalfExtent;
				bool bHit = false;
				// The cell sampled on a 5 x 5 lattice (corners included) ...
				for (int32_t V = 0; V <= 4 && !bHit; ++V)
				{
					for (int32_t U = 0; U <= 4 && !bHit; ++U)
					{
						bHit = InOpening(Ax + CellSize * U / 4.f, Ay + CellSize * V / 4.f);
					}
				}
				// ... or an opening corner inside the cell.
				for (int32_t K = 0; K < 4 && !bHit; ++K)
				{
					bHit = Cx[K] >= Ax && Cx[K] <= Ax + CellSize && Cy[K] >= Ay && Cy[K] <= Ay + CellSize;
				}
				if (bHit)
				{
					Out.emplace_back(I, J);
				}
			}
		}
	}

	/** Points (world X, Y), every Spacing cm, over what must stay covered by earth: the chamber and the tunnel past the opening. */
	inline void CoverPoints(const FRoom& R, float Spacing, std::vector<std::pair<float, float>>& Out)
	{
		Out.clear();
		const float Run_ = Run(R), Half = 0.5f * Side(R.Size) + WallThick;
		auto Area = [&](float X0, float X1, float Y1)
		{
			for (float Lx = X0; Lx <= X1 + 1e-3f; Lx += Spacing)
			{
				for (float Ly = -Y1; Ly <= Y1 + 1e-3f; Ly += Spacing)
				{
					float Wx, Wy;
					ToWorld(R, std::min(Lx, X1), std::min(Ly, Y1), Wx, Wy);
					Out.emplace_back(Wx, Wy);
				}
			}
		};
		Area(Run_ - WallThick, Run_ + 2.f * Half - WallThick, Half);
		if (Run_ > OpenLength(R))
		{
			Area(OpenLength(R), Run_, 0.5f * StairWidth + WallThick);
		}
	}

	enum class EPlan : int32_t { Ok, Flooded, TooDeep };

	/**
	 * Chooses the floor of a room whose entrance (X, Y, Yaw, Top, Size) is set: at least MinDepth under the entrance and
	 * deep enough to leave Cover cm of earth over its ceiling everywhere, the floor a whole number of steps under the
	 * entrance. Ground(x, y) gives the land's height. Refused when the floor would come within FloodMargin of the water
	 * table, or lie more than MaxDepth down. The stair's length depends on the depth and the chamber's place on the
	 * stair's length, so it is worked out again until it settles.
	 */
	template <typename FGround>
	EPlan PlanFloor(FRoom& R, float WaterLevel, FGround&& Ground)
	{
		R.Floor = R.Top - MinDepth;
		std::vector<std::pair<float, float>> Points;
		for (int32_t Pass = 0; Pass < 16; ++Pass)
		{
			CoverPoints(R, 100.f, Points);
			float Lowest = R.Top;
			for (const std::pair<float, float>& P : Points)
			{
				Lowest = std::min(Lowest, static_cast<float>(Ground(P.first, P.second)));
			}
			const float Want = std::min(R.Top - MinDepth, Lowest - Cover - CeilingThick - RoomHeight);
			const float Floor = R.Top - StepsFor(R.Top - Want) * StepRise;
			if (R.Top - Floor > MaxDepth)
			{
				return EPlan::TooDeep;
			}
			const bool bSettled = Floor >= R.Floor - 0.5f;
			R.Floor = std::min(R.Floor, Floor);
			if (bSettled)
			{
				break;
			}
		}
		return R.Floor < WaterLevel + FloodMargin ? EPlan::Flooded : EPlan::Ok;
	}

	/** An oriented rectangle on the ground: centre, half sizes, direction (radians). */
	struct FRect
	{
		float Cx, Cy, Hx, Hy, Angle;
	};
	/** The two rectangles a room takes up on the ground, walls included: the stairwell and the chamber. */
	inline void Footprint(const FRoom& R, FRect Out[2])
	{
		const float Run_ = Run(R), Half = 0.5f * Side(R.Size);
		const float A = R.Yaw * Pi / 180.f;
		float Wx, Wy;
		ToWorld(R, 0.5f * Run_, 0.f, Wx, Wy);
		Out[0] = { Wx, Wy, 0.5f * Run_ + WallThick, 0.5f * StairWidth + WallThick, A };
		ToWorld(R, Run_ + Half, 0.f, Wx, Wy);
		Out[1] = { Wx, Wy, Half + WallThick, Half + WallThick, A };
	}
	/** Separating-axis test for two oriented rectangles, with Gap cm kept between them. */
	inline bool RectsOverlap(const FRect& A, const FRect& B, float Gap)
	{
		const FRect* Rs[2] = { &A, &B };
		for (const FRect* Axis : Rs)
		{
			for (int32_t K = 0; K < 2; ++K)
			{
				const float Ax = K == 0 ? std::cos(Axis->Angle) : -std::sin(Axis->Angle);
				const float Ay = K == 0 ? std::sin(Axis->Angle) : std::cos(Axis->Angle);
				auto Extent = [&](const FRect& R)
				{
					const float C = std::cos(R.Angle), S = std::sin(R.Angle);
					return R.Hx * std::fabs(C * Ax + S * Ay) + R.Hy * std::fabs(-S * Ax + C * Ay);
				};
				const float Dist = std::fabs((B.Cx - A.Cx) * Ax + (B.Cy - A.Cy) * Ay);
				if (Dist > Extent(A) + Extent(B) + Gap)
				{
					return false;
				}
			}
		}
		return true;
	}
	/** Two rooms would break into each other (Gap cm of rock kept between them). */
	/** Whether a circle on the ground (a land brush) reaches a room's footprint, walls included. */
	inline bool CircleMeets(const FRoom& R, float Cx, float Cy, float Radius)
	{
		FRect F[2];
		Footprint(R, F);
		for (const FRect& Rect : F)
		{
			const float C = std::cos(Rect.Angle), S = std::sin(Rect.Angle);
			const float Dx = Cx - Rect.Cx, Dy = Cy - Rect.Cy;
			const float Lx = C * Dx + S * Dy, Ly = -S * Dx + C * Dy;
			const float Ex = std::fmax(0.f, std::fabs(Lx) - Rect.Hx), Ey = std::fmax(0.f, std::fabs(Ly) - Rect.Hy);
			if (Ex * Ex + Ey * Ey <= Radius * Radius)
			{
				return true;
			}
		}
		return false;
	}

	inline bool Overlaps(const FRoom& A, const FRoom& B, float Gap = 100.f)
	{
		FRect Fa[2], Fb[2];
		Footprint(A, Fa);
		Footprint(B, Fb);
		for (const FRect& Ra : Fa)
		{
			for (const FRect& Rb : Fb)
			{
				if (RectsOverlap(Ra, Rb, Gap))
				{
					return true;
				}
			}
		}
		return false;
	}
}

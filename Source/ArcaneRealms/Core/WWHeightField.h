// Arcane Realms: The Worldweaver
// Engine-independent editable heightfield: procedural generation + sculpt brushes.
// Units are Unreal units (cm). The field is centred on the world origin.
// Plain C++ only so it can be unit tested outside the engine (see Tests/Core).
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "WWNoise.h"
#include "WWTerrainGen.h"

namespace WWCore
{
	enum class EBrush : uint8_t { Raise, Lower, Flatten, Smooth };

	/** Inclusive rectangle of grid vertices touched by an edit. */
	struct FDirtyRect
	{
		int32_t MinX = 0, MinY = 0, MaxX = -1, MaxY = -1;
		bool IsValid() const { return MaxX >= MinX && MaxY >= MinY; }
	};

	struct FWorldGenParams
	{
		uint32_t Seed = 1337;
		int32_t Resolution = 513;   // vertices per side: 1024 m at 2 m spacing
		float CellSize = 200.f;     // cm between vertices
		bool bErode = true;
		float WaterLevel = 0.f;     // cm
	};

	class FHeightField
	{
	public:
		static constexpr float MinHeight = -6000.f;
		static constexpr float MaxHeight = 60000.f;

		void Init(int32_t InResolution, float InCellSize, float InWaterLevel)
		{
			Resolution = InResolution < 2 ? 2 : InResolution;
			CellSize = InCellSize;
			WaterLevel = InWaterLevel;
			Heights.assign(static_cast<size_t>(Resolution) * Resolution, 0.f);
			ClearHoles();
		}

		void Generate(const FWorldGenParams& P)
		{
			Init(P.Resolution, P.CellSize, P.WaterLevel);
			GenerateTerrainCm(Heights, Resolution, CellSize, P.Seed, P.bErode);
		}

		int32_t GetResolution() const { return Resolution; }
		float GetCellSize() const { return CellSize; }
		float GetWaterLevel() const { return WaterLevel; }
		float GetHalfExtent() const { return 0.5f * (Resolution - 1) * CellSize; }
		float GridToWorld(int32_t I) const { return I * CellSize - GetHalfExtent(); }
		float WorldToGrid(float W) const { return (W + GetHalfExtent()) / CellSize; }

		std::vector<float>& Data() { return Heights; }
		const std::vector<float>& Data() const { return Heights; }

		/** Height at a grid vertex; coordinates are clamped to the field. */
		float At(int32_t Ix, int32_t Iy) const
		{
			Ix = Ix < 0 ? 0 : (Ix >= Resolution ? Resolution - 1 : Ix);
			Iy = Iy < 0 ? 0 : (Iy >= Resolution ? Resolution - 1 : Iy);
			return Heights[Index(Ix, Iy)];
		}

		/** Bilinear height at a world position (clamped to the field). */
		float Sample(float Wx, float Wy) const
		{
			const float Max = static_cast<float>(Resolution - 1);
			const float Gx = Clamp(WorldToGrid(Wx), 0.f, Max), Gy = Clamp(WorldToGrid(Wy), 0.f, Max);
			const int32_t Ix = static_cast<int32_t>(Gx), Iy = static_cast<int32_t>(Gy);
			const float Tx = Gx - Ix, Ty = Gy - Iy;
			return Lerp(Lerp(At(Ix, Iy), At(Ix + 1, Iy), Tx), Lerp(At(Ix, Iy + 1), At(Ix + 1, Iy + 1), Tx), Ty);
		}

		void NormalAtGrid(int32_t Ix, int32_t Iy, float& Nx, float& Ny, float& Nz) const
		{
			const float Dx = (At(Ix + 1, Iy) - At(Ix - 1, Iy)) / (2.f * CellSize);
			const float Dy = (At(Ix, Iy + 1) - At(Ix, Iy - 1)) / (2.f * CellSize);
			const float Inv = 1.f / std::sqrt(Dx * Dx + Dy * Dy + 1.f);
			Nx = -Dx * Inv; Ny = -Dy * Inv; Nz = Inv;
		}

		void NormalAt(float Wx, float Wy, float& Nx, float& Ny, float& Nz) const
		{
			NormalAtGrid(static_cast<int32_t>(std::lround(WorldToGrid(Wx))), static_cast<int32_t>(std::lround(WorldToGrid(Wy))), Nx, Ny, Nz);
		}

		/**
		 * Applies a radial brush with smooth falloff.
		 * Raise/Lower: Strength is the height change (cm) at the brush centre.
		 * Flatten/Smooth: Strength is a 0..1 blend factor at the brush centre.
		 */
		FDirtyRect ApplyBrush(EBrush Brush, float Wx, float Wy, float Radius, float Strength, float Target)
		{
			FDirtyRect Rect;
			if (Radius <= 0.f || Heights.empty()) { return Rect; }

			const float Gx = WorldToGrid(Wx), Gy = WorldToGrid(Wy), Gr = Radius / CellSize;
			int32_t X0 = static_cast<int32_t>(std::floor(Gx - Gr)), X1 = static_cast<int32_t>(std::ceil(Gx + Gr));
			int32_t Y0 = static_cast<int32_t>(std::floor(Gy - Gr)), Y1 = static_cast<int32_t>(std::ceil(Gy + Gr));
			if (X0 < 0) { X0 = 0; }
			if (Y0 < 0) { Y0 = 0; }
			if (X1 > Resolution - 1) { X1 = Resolution - 1; }
			if (Y1 > Resolution - 1) { Y1 = Resolution - 1; }
			if (X0 > X1 || Y0 > Y1) { return Rect; }

			const int32_t W = X1 - X0 + 1;
			std::vector<float> Average;
			if (Brush == EBrush::Smooth)
			{
				Average.resize(static_cast<size_t>(W) * (Y1 - Y0 + 1));
				for (int32_t Iy = Y0; Iy <= Y1; ++Iy)
				{
					for (int32_t Ix = X0; Ix <= X1; ++Ix)
					{
						Average[static_cast<size_t>(Iy - Y0) * W + (Ix - X0)] =
							0.25f * (At(Ix - 1, Iy) + At(Ix + 1, Iy) + At(Ix, Iy - 1) + At(Ix, Iy + 1));
					}
				}
			}

			for (int32_t Iy = Y0; Iy <= Y1; ++Iy)
			{
				for (int32_t Ix = X0; Ix <= X1; ++Ix)
				{
					const float Dx = (Ix - Gx) / Gr, Dy = (Iy - Gy) / Gr;
					const float D2 = Dx * Dx + Dy * Dy;
					if (D2 >= 1.f) { continue; }
					const float Falloff = (1.f - D2) * (1.f - D2);
					float& H = Heights[Index(Ix, Iy)];
					switch (Brush)
					{
					case EBrush::Raise:   H += Strength * Falloff; break;
					case EBrush::Lower:   H -= Strength * Falloff; break;
					case EBrush::Flatten: H += (Target - H) * Clamp(Strength * Falloff, 0.f, 1.f); break;
					case EBrush::Smooth:  H += (Average[static_cast<size_t>(Iy - Y0) * W + (Ix - X0)] - H) * Clamp(Strength * Falloff, 0.f, 1.f); break;
					}
					H = Clamp(H, MinHeight, MaxHeight);
				}
			}

			Rect.MinX = X0; Rect.MinY = Y0; Rect.MaxX = X1; Rect.MaxY = Y1;
			return Rect;
		}

		// ------------------------------------------------------------- holes (underground rooms' openings)
		/** Cells per side: a cell is the square between four neighbouring grid vertices. */
		int32_t Cells() const { return Resolution - 1; }

		/** Cuts a cell out of the ground (the land is neither drawn nor solid there) or fills it in again. */
		void SetHole(int32_t Cx, int32_t Cy, bool bHole)
		{
			if (Cx < 0 || Cy < 0 || Cx >= Cells() || Cy >= Cells()) { return; }
			if (Holes.empty())
			{
				if (!bHole) { return; }
				Holes.assign(static_cast<size_t>(Cells()) * Cells(), 0);
			}
			uint8_t& H = Holes[static_cast<size_t>(Cy) * Cells() + Cx];
			HoleTotal += (bHole ? 1 : 0) - (H ? 1 : 0);
			H = bHole ? 1 : 0;
		}
		bool IsHole(int32_t Cx, int32_t Cy) const
		{
			if (Holes.empty() || Cx < 0 || Cy < 0 || Cx >= Cells() || Cy >= Cells()) { return false; }
			return Holes[static_cast<size_t>(Cy) * Cells() + Cx] != 0;
		}
		/** Whether the cell under a world position is cut out. */
		bool IsHoleAt(float Wx, float Wy) const
		{
			if (Holes.empty()) { return false; }
			const float Gx = WorldToGrid(Wx), Gy = WorldToGrid(Wy);
			if (Gx < 0.f || Gy < 0.f) { return false; }
			return IsHole(static_cast<int32_t>(Gx), static_cast<int32_t>(Gy));
		}
		void ClearHoles() { Holes.clear(); HoleTotal = 0; }
		int32_t HoleCount() const { return HoleTotal; }

	private:
		size_t Index(int32_t Ix, int32_t Iy) const { return static_cast<size_t>(Iy) * Resolution + Ix; }

		int32_t Resolution = 0;
		float CellSize = 100.f;
		float WaterLevel = 0.f;
		std::vector<float> Heights;
		/** One byte per cell, empty until the first hole is cut. */
		std::vector<uint8_t> Holes;
		int32_t HoleTotal = 0;
	};
}

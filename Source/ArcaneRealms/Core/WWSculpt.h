// Arcane Realms: The Worldweaver
// Sculpted blocks (phase 4): a block of stone the wizard carves, adds to and smooths with Shape the Land's Sculpt
// mode. Plain C++ so the rules are unit tested outside the engine (Tests/Core/test_sculpt.cpp).
//
// A block is a density field on a Res x Res x Res lattice of samples covering a cube of Size cm: x and y from -Size/2
// to Size/2, z from 0 (the ground) to Size. A sample's value is 0..255; above 127 is stone. The outermost layer of
// samples is always empty, so the surface is always closed. Its surface is meshed with surface nets: a vertex in each
// lattice cell the surface passes through (the average of where it crosses the cell's edges) and a quad across each
// lattice edge it crosses. Triangles wind counter-clockwise seen from outside ((B - A) x (C - A) points out).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace WWSculpt
{
	constexpr int32_t Res = 33;
	constexpr float DefaultSize = 240.f;
	constexpr uint8_t Empty = 0;

	enum class EBrush : int32_t { Carve, Add, Smooth };

	struct FBlock
	{
		float Size = DefaultSize;
		std::vector<uint8_t> D;

		float Voxel() const { return Size / (Res - 1); }
		static int32_t Index(int32_t I, int32_t J, int32_t K) { return (K * Res + J) * Res + I; }
		/** A sample's position (cm, the block's own frame). */
		void At(int32_t I, int32_t J, int32_t K, float& X, float& Y, float& Z) const
		{
			X = I * Voxel() - 0.5f * Size;
			Y = J * Voxel() - 0.5f * Size;
			Z = K * Voxel();
		}
		static bool Edge(int32_t I, int32_t J, int32_t K)
		{
			return I <= 0 || J <= 0 || K <= 0 || I >= Res - 1 || J >= Res - 1 || K >= Res - 1;
		}
		float Value(int32_t I, int32_t J, int32_t K) const { return D[Index(I, J, K)] / 255.f; }
		bool Solid(int32_t I, int32_t J, int32_t K) const { return D[Index(I, J, K)] > 127; }

		/** A rough-hewn block HalfX x HalfY wide (half sizes) and Height tall, standing on the ground in the middle. */
		void InitBlock(float HalfX, float HalfY, float Height)
		{
			D.assign(static_cast<size_t>(Res) * Res * Res, Empty);
			for (int32_t K = 0; K < Res; ++K)
			{
				for (int32_t J = 0; J < Res; ++J)
				{
					for (int32_t I = 0; I < Res; ++I)
					{
						if (Edge(I, J, K)) { continue; }
						float X, Y, Z;
						At(I, J, K, X, Y, Z);
						// Signed distance to the box (negative inside), softened to a ramp a voxel each way.
						const float Dx = std::fabs(X) - HalfX, Dy = std::fabs(Y) - HalfY;
						const float Dz = std::max(-Z, Z - Height);
						const float Out = std::sqrt(std::max(Dx, 0.f) * std::max(Dx, 0.f) + std::max(Dy, 0.f) * std::max(Dy, 0.f) + std::max(Dz, 0.f) * std::max(Dz, 0.f));
						const float In = std::min(std::max(Dx, std::max(Dy, Dz)), 0.f);
						Set(I, J, K, 0.5f - (Out + In) / (2.f * Voxel()));
					}
				}
			}
		}

		void Set(int32_t I, int32_t J, int32_t K, float V)
		{
			D[Index(I, J, K)] = Edge(I, J, K) ? Empty : static_cast<uint8_t>(std::lround(std::min(1.f, std::max(0.f, V)) * 255.f));
		}

		/** Stone's volume, cm^3 (samples' share of stone, counted smoothly). */
		float Volume() const
		{
			double Sum = 0.0;
			for (const uint8_t V : D) { Sum += std::min(1.0, std::max(0.0, (V / 255.0 - 0.25) * 2.0)); }
			return static_cast<float>(Sum * Voxel() * Voxel() * Voxel());
		}
		int32_t SolidCount() const
		{
			int32_t N = 0;
			for (const uint8_t V : D) { N += V > 127 ? 1 : 0; }
			return N;
		}
		/** Whether the point (block frame) lies in stone, by trilinear interpolation. */
		float Sample(float X, float Y, float Z) const
		{
			const float Gx = (X + 0.5f * Size) / Voxel(), Gy = (Y + 0.5f * Size) / Voxel(), Gz = Z / Voxel();
			if (Gx < 0.f || Gy < 0.f || Gz < 0.f || Gx > Res - 1 || Gy > Res - 1 || Gz > Res - 1) { return 0.f; }
			const int32_t I = std::min(static_cast<int32_t>(Gx), Res - 2), J = std::min(static_cast<int32_t>(Gy), Res - 2), K = std::min(static_cast<int32_t>(Gz), Res - 2);
			const float Fx = Gx - I, Fy = Gy - J, Fz = Gz - K;
			auto L = [](float A, float B, float T) { return A + (B - A) * T; };
			const float C00 = L(Value(I, J, K), Value(I + 1, J, K), Fx), C10 = L(Value(I, J + 1, K), Value(I + 1, J + 1, K), Fx);
			const float C01 = L(Value(I, J, K + 1), Value(I + 1, J, K + 1), Fx), C11 = L(Value(I, J + 1, K + 1), Value(I + 1, J + 1, K + 1), Fx);
			return L(L(C00, C10, Fy), L(C01, C11, Fy), Fz);
		}
		/** A simple checksum of the samples (saves are compared with it). */
		uint32_t Hash() const
		{
			uint32_t H = 2166136261u;
			for (const uint8_t V : D) { H = (H ^ V) * 16777619u; }
			return H;
		}

		/**
		 * One stroke of a brush: a ball of Radius cm round (Cx, Cy, Cz) in the block's frame. Carve takes stone out of
		 * the ball, Add fills it, Smooth evens the surface inside it; Strength (0..1) is how far each sample goes toward
		 * the brush's aim in this stroke. Returns how many samples changed.
		 */
		int32_t Apply(EBrush Brush, float Cx, float Cy, float Cz, float Radius, float Strength)
		{
			if (D.size() != static_cast<size_t>(Res) * Res * Res || Radius <= 0.f) { return 0; }
			const float V = Voxel(), Reach = Radius + 2.f * V;
			const int32_t I0 = std::max(1, static_cast<int32_t>(std::floor((Cx - Reach + 0.5f * Size) / V)));
			const int32_t I1 = std::min(Res - 2, static_cast<int32_t>(std::ceil((Cx + Reach + 0.5f * Size) / V)));
			const int32_t J0 = std::max(1, static_cast<int32_t>(std::floor((Cy - Reach + 0.5f * Size) / V)));
			const int32_t J1 = std::min(Res - 2, static_cast<int32_t>(std::ceil((Cy + Reach + 0.5f * Size) / V)));
			const int32_t K0 = std::max(1, static_cast<int32_t>(std::floor((Cz - Reach) / V)));
			const int32_t K1 = std::min(Res - 2, static_cast<int32_t>(std::ceil((Cz + Reach) / V)));
			if (I0 > I1 || J0 > J1 || K0 > K1) { return 0; }
			const std::vector<uint8_t> Before = D;
			auto Old = [&](int32_t I, int32_t J, int32_t K) { return Before[Index(I, J, K)] / 255.f; };
			int32_t Changed = 0;
			for (int32_t K = K0; K <= K1; ++K)
			{
				for (int32_t J = J0; J <= J1; ++J)
				{
					for (int32_t I = I0; I <= I1; ++I)
					{
						float X, Y, Z;
						At(I, J, K, X, Y, Z);
						const float Dist = std::sqrt((X - Cx) * (X - Cx) + (Y - Cy) * (Y - Cy) + (Z - Cz) * (Z - Cz));
						const float Here = Old(I, J, K);
						float Aim = Here;
						if (Brush == EBrush::Carve)
						{
							Aim = std::min(Here, std::min(1.f, std::max(0.f, 0.5f + (Dist - Radius) / (2.f * V))));
						}
						else if (Brush == EBrush::Add)
						{
							Aim = std::max(Here, std::min(1.f, std::max(0.f, 0.5f - (Dist - Radius) / (2.f * V))));
						}
						else
						{
							if (Dist > Radius) { continue; }
							float Sum = 0.f;
							for (int32_t Dk = -1; Dk <= 1; ++Dk)
								for (int32_t Dj = -1; Dj <= 1; ++Dj)
									for (int32_t Di = -1; Di <= 1; ++Di)
										Sum += Old(I + Di, J + Dj, K + Dk);
							// Fades out toward the brush's rim.
							const float Fade = 1.f - std::max(0.f, (Dist - 0.6f * Radius) / (0.4f * Radius));
							Aim = Here + (Sum / 27.f - Here) * Fade;
						}
						const uint8_t Was = D[Index(I, J, K)];
						Set(I, J, K, Here + (Aim - Here) * Strength);
						Changed += D[Index(I, J, K)] != Was ? 1 : 0;
					}
				}
			}
			return Changed;
		}

		/**
		 * The surface as triangles. Positions and normals (x, y, z each, cm, the block's frame) per vertex; Tri holds
		 * three vertex indices a triangle, wound counter-clockwise seen from outside.
		 */
		void Mesh(std::vector<float>& Pos, std::vector<float>& Nrm, std::vector<int32_t>& Tri) const
		{
			Pos.clear();
			Nrm.clear();
			Tri.clear();
			if (D.size() != static_cast<size_t>(Res) * Res * Res) { return; }
			const int32_t C = Res - 1;   // cells per side
			std::vector<int32_t> Vert(static_cast<size_t>(C) * C * C, -1);
			auto CellIndex = [C](int32_t I, int32_t J, int32_t K) { return (K * C + J) * C + I; };
			const float V = Voxel(), T = 127.5f / 255.f;
			static const int32_t Corner[8][3] = { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 }, { 0, 0, 1 }, { 1, 0, 1 }, { 0, 1, 1 }, { 1, 1, 1 } };
			static const int32_t Edges[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
			for (int32_t K = 0; K < C; ++K)
			{
				for (int32_t J = 0; J < C; ++J)
				{
					for (int32_t I = 0; I < C; ++I)
					{
						float Val[8];
						int32_t Inside = 0;
						for (int32_t N = 0; N < 8; ++N)
						{
							Val[N] = Value(I + Corner[N][0], J + Corner[N][1], K + Corner[N][2]);
							Inside += Val[N] > T ? 1 : 0;
						}
						if (Inside == 0 || Inside == 8) { continue; }
						float Sx = 0.f, Sy = 0.f, Sz = 0.f;
						int32_t Count = 0;
						for (const auto& E : Edges)
						{
							const float A = Val[E[0]], B = Val[E[1]];
							if ((A > T) == (B > T)) { continue; }
							const float F = (T - A) / (B - A);
							Sx += Corner[E[0]][0] + (Corner[E[1]][0] - Corner[E[0]][0]) * F;
							Sy += Corner[E[0]][1] + (Corner[E[1]][1] - Corner[E[0]][1]) * F;
							Sz += Corner[E[0]][2] + (Corner[E[1]][2] - Corner[E[0]][2]) * F;
							++Count;
						}
						const float Gx = I + Sx / Count, Gy = J + Sy / Count, Gz = K + Sz / Count;
						Vert[CellIndex(I, J, K)] = static_cast<int32_t>(Pos.size() / 3);
						Pos.push_back(Gx * V - 0.5f * Size);
						Pos.push_back(Gy * V - 0.5f * Size);
						Pos.push_back(Gz * V);
						// The normal: down the density's slope (out of the stone), from the lattice's differences.
						const int32_t Ni = std::min(std::max(static_cast<int32_t>(std::lround(Gx)), 1), Res - 2);
						const int32_t Nj = std::min(std::max(static_cast<int32_t>(std::lround(Gy)), 1), Res - 2);
						const int32_t Nk = std::min(std::max(static_cast<int32_t>(std::lround(Gz)), 1), Res - 2);
						float Nx = Value(Ni - 1, Nj, Nk) - Value(Ni + 1, Nj, Nk);
						float Ny = Value(Ni, Nj - 1, Nk) - Value(Ni, Nj + 1, Nk);
						float Nz = Value(Ni, Nj, Nk - 1) - Value(Ni, Nj, Nk + 1);
						// Blend in the cell's own slope (steadier on thin parts).
						Nx += (Val[0] + Val[2] + Val[4] + Val[6]) - (Val[1] + Val[3] + Val[5] + Val[7]);
						Ny += (Val[0] + Val[1] + Val[4] + Val[5]) - (Val[2] + Val[3] + Val[6] + Val[7]);
						Nz += (Val[0] + Val[1] + Val[2] + Val[3]) - (Val[4] + Val[5] + Val[6] + Val[7]);
						const float L = std::sqrt(Nx * Nx + Ny * Ny + Nz * Nz);
						Nrm.push_back(L > 1e-6f ? Nx / L : 0.f);
						Nrm.push_back(L > 1e-6f ? Ny / L : 0.f);
						Nrm.push_back(L > 1e-6f ? Nz / L : 1.f);
					}
				}
			}
			// A quad across each lattice edge the surface crosses, joining the four cells round it.
			for (int32_t K = 0; K < Res; ++K)
			{
				for (int32_t J = 0; J < Res; ++J)
				{
					for (int32_t I = 0; I < Res; ++I)
					{
						const bool Here = Value(I, J, K) > T;
						for (int32_t Axis = 0; Axis < 3; ++Axis)
						{
							const int32_t Ei = I + (Axis == 0), Ej = J + (Axis == 1), Ek = K + (Axis == 2);
							if (Ei >= Res || Ej >= Res || Ek >= Res) { continue; }
							const bool There = Value(Ei, Ej, Ek) > T;
							if (Here == There) { continue; }
							// The four cells sharing the edge from (I, J, K) along Axis, in order round it.
							int32_t Q[4];
							bool bAll = true;
							for (int32_t N = 0; N < 4; ++N)
							{
								const int32_t A = (N == 1 || N == 2) ? 1 : 0, B = (N >= 2) ? 1 : 0;
								int32_t Ci = I, Cj = J, Ck = K;
								if (Axis == 0) { Cj -= A; Ck -= B; }
								else if (Axis == 1) { Ck -= A; Ci -= B; }
								else { Ci -= A; Cj -= B; }
								Q[N] = (Ci >= 0 && Cj >= 0 && Ck >= 0 && Ci < C && Cj < C && Ck < C) ? Vert[CellIndex(Ci, Cj, Ck)] : -1;
								bAll = bAll && Q[N] >= 0;
							}
							if (!bAll) { continue; }
							// Round the axis the cells go the right-handed way; flip when the stone is at the edge's far end.
							if (Here)
							{
								Tri.insert(Tri.end(), { Q[0], Q[1], Q[2], Q[0], Q[2], Q[3] });
							}
							else
							{
								Tri.insert(Tri.end(), { Q[0], Q[2], Q[1], Q[0], Q[3], Q[2] });
							}
						}
					}
				}
			}
		}
	};
}

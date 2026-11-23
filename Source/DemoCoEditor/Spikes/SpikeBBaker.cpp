// Copyright Epic Games, Inc. All Rights Reserved.

#include "SpikeBBaker.h"
#include "HAL/PlatformTime.h"
#include "Math/RandomStream.h"

namespace DemoCoBake
{
	namespace
	{
		double SignedArea(const TArray<FVector2D>& P)
		{
			double A = 0.0;
			for (int32 i = 0; i < P.Num(); ++i)
			{
				const FVector2D& a = P[i];
				const FVector2D& b = P[(i + 1) % P.Num()];
				A += a.X * b.Y - b.X * a.Y;
			}
			return 0.5 * A;
		}

		FVector2D PolyCentroid(const TArray<FVector2D>& P)
		{
			double A = 0.0, Cx = 0.0, Cy = 0.0;
			for (int32 i = 0; i < P.Num(); ++i)
			{
				const FVector2D& a = P[i];
				const FVector2D& b = P[(i + 1) % P.Num()];
				const double Cr = a.X * b.Y - b.X * a.Y;
				A += Cr;
				Cx += (a.X + b.X) * Cr;
				Cy += (a.Y + b.Y) * Cr;
			}
			A *= 0.5;
			if (FMath::Abs(A) < 1e-12)
			{
				return P.Num() > 0 ? P[0] : FVector2D::ZeroVector;
			}
			return FVector2D(Cx / (6.0 * A), Cy / (6.0 * A));
		}

		void RemoveDuplicates(TArray<FVector2D>& P)
		{
			for (int32 i = P.Num() - 1; i >= 0; --i)
			{
				if (P.Num() < 2)
				{
					break;
				}
				const int32 Prev = (i + P.Num() - 1) % P.Num();
				if ((P[i] - P[Prev]).SizeSquared() < 1e-18)
				{
					P.RemoveAt(i);
				}
			}
		}

		// Keeps the part of Poly where Dot(N, p) <= C.
		TArray<FVector2D> ClipHalfPlane(const TArray<FVector2D>& Poly, const FVector2D& N, double C)
		{
			TArray<FVector2D> Out;
			const int32 n = Poly.Num();
			for (int32 i = 0; i < n; ++i)
			{
				const FVector2D& A = Poly[i];
				const FVector2D& B = Poly[(i + 1) % n];
				const double da = FVector2D::DotProduct(N, A) - C;
				const double db = FVector2D::DotProduct(N, B) - C;
				const bool bAIn = da <= 0.0;
				const bool bBIn = db <= 0.0;
				if (bAIn)
				{
					Out.Add(A);
				}
				if (bAIn != bBIn)
				{
					const double t = da / (da - db);
					Out.Add(A + (B - A) * t);
				}
			}
			RemoveDuplicates(Out);
			return Out;
		}

		TArray<TArray<FVector2D>> VoronoiInRegion(const TArray<FVector2D>& Region, const TArray<FVector2D>& Sites)
		{
			TArray<TArray<FVector2D>> Cells;
			Cells.SetNum(Sites.Num());
			for (int32 i = 0; i < Sites.Num(); ++i)
			{
				TArray<FVector2D> P = Region;
				for (int32 j = 0; j < Sites.Num(); ++j)
				{
					if (i == j)
					{
						continue;
					}
					const FVector2D N = Sites[j] - Sites[i];
					const double C = 0.5 * (Sites[j].SizeSquared() - Sites[i].SizeSquared());
					P = ClipHalfPlane(P, N, C);
					if (P.Num() < 3)
					{
						break;
					}
				}
				Cells[i] = MoveTemp(P);
			}
			return Cells;
		}

		bool PointInConvex(const TArray<FVector2D>& P, const FVector2D& Pt, double Tol)
		{
			for (int32 i = 0; i < P.Num(); ++i)
			{
				const FVector2D& a = P[i];
				const FVector2D& b = P[(i + 1) % P.Num()];
				if (FVector2D::CrossProduct(b - a, Pt - a) < -Tol)
				{
					return false;
				}
			}
			return true;
		}

		// Blue-noise-ish seeds by dart throwing; relaxes the minimum distance if the region is too tight.
		TArray<FVector2D> ThrowSeeds(const TArray<FVector2D>& Region, int32 Count, double MinDist, FRandomStream& Stream)
		{
			FVector2D Lo(DBL_MAX, DBL_MAX), Hi(-DBL_MAX, -DBL_MAX);
			for (const FVector2D& v : Region)
			{
				Lo.X = FMath::Min(Lo.X, v.X);
				Lo.Y = FMath::Min(Lo.Y, v.Y);
				Hi.X = FMath::Max(Hi.X, v.X);
				Hi.Y = FMath::Max(Hi.Y, v.Y);
			}

			TArray<FVector2D> Pts;
			double Md = MinDist;
			int32 Fails = 0;
			int32 Guard = 0;
			while (Pts.Num() < Count && Guard++ < 200000)
			{
				const FVector2D Cand(Stream.FRandRange(Lo.X, Hi.X), Stream.FRandRange(Lo.Y, Hi.Y));
				bool bOk = PointInConvex(Region, Cand, 0.0);
				if (bOk)
				{
					for (const FVector2D& Q : Pts)
					{
						if ((Q - Cand).SizeSquared() < Md * Md)
						{
							bOk = false;
							break;
						}
					}
				}
				if (bOk)
				{
					Pts.Add(Cand);
					Fails = 0;
				}
				else if (++Fails > 60)
				{
					Md *= 0.9;
					Fails = 0;
				}
			}
			return Pts;
		}

		TArray<FVector2D> RectPoly(double X0, double Y0, double X1, double Y1)
		{
			return { FVector2D(X0, Y0), FVector2D(X1, Y0), FVector2D(X1, Y1), FVector2D(X0, Y1) };
		}

		int32 AddCell(FBakeResult& R, const TArray<FVector2D>& Poly, int32 Parent, int32 Level)
		{
			FCell C;
			C.Poly = Poly;
			C.Area = SignedArea(Poly);
			C.Centroid = PolyCentroid(Poly);
			C.Parent = Parent;
			C.Level = Level;
			return R.Cells.Add(MoveTemp(C));
		}

		// Overlap length of collinear edges of P with edges of Q.
		double SharedLength(const TArray<FVector2D>& P, const TArray<FVector2D>& Q)
		{
			double Total = 0.0;
			for (int32 e = 0; e < P.Num(); ++e)
			{
				const FVector2D& a = P[e];
				const FVector2D& b = P[(e + 1) % P.Num()];
				const FVector2D d = b - a;
				const double Len = d.Size();
				if (Len < 1e-9)
				{
					continue;
				}
				const FVector2D Dir = d / Len;
				for (int32 f = 0; f < Q.Num(); ++f)
				{
					const FVector2D& c = Q[f];
					const FVector2D& dd = Q[(f + 1) % Q.Num()];
					if (FMath::Abs(FVector2D::CrossProduct(Dir, c - a)) > 1e-6 || FMath::Abs(FVector2D::CrossProduct(Dir, dd - a)) > 1e-6)
					{
						continue;
					}
					const double t0 = FVector2D::DotProduct(Dir, c - a);
					const double t1 = FVector2D::DotProduct(Dir, dd - a);
					const double Lo = FMath::Max(0.0, FMath::Min(t0, t1));
					const double Hi = FMath::Min(Len, FMath::Max(t0, t1));
					if (Hi > Lo)
					{
						Total += Hi - Lo;
					}
				}
			}
			return Total;
		}

		void ComputeAdjacency(FBakeResult& R)
		{
			constexpr double MinShared = 0.05; // ignore point contacts and tiny slivers
			R.LeafEdges.Reset();
			R.bAdjSymmetric = true;
			for (int32 i = 0; i < R.Leaves.Num(); ++i)
			{
				for (int32 j = i + 1; j < R.Leaves.Num(); ++j)
				{
					const FCell& A = R.Cells[R.Leaves[i]];
					const FCell& B = R.Cells[R.Leaves[j]];
					const double AB = SharedLength(A.Poly, B.Poly);
					const double BA = SharedLength(B.Poly, A.Poly);
					if (FMath::Abs(AB - BA) > 1e-6)
					{
						R.bAdjSymmetric = false;
					}
					if (AB >= MinShared)
					{
						R.LeafEdges.Add({ R.Leaves[i], R.Leaves[j], AB });
					}
				}
			}
		}
	}

	FBakeResult BakeIrregular(const FBakeParams& Params)
	{
		const double T0 = FPlatformTime::Seconds();
		FBakeResult R;
		AddCell(R, RectPoly(0.0, 0.0, Params.Width, Params.Height), INDEX_NONE, 0);

		TArray<int32> Current = { 0 };
		for (int32 L = 0; L < Params.LevelSizes.Num(); ++L)
		{
			const double S = Params.LevelSizes[L];
			TArray<int32> Next;
			for (const int32 ParentIdx : Current)
			{
				const TArray<FVector2D> Region = R.Cells[ParentIdx].Poly;
				const double ParentArea = R.Cells[ParentIdx].Area;
				const int32 Count = FMath::Max(1, FMath::RoundToInt(ParentArea / (S * S)));

				FRandomStream Stream(Params.Seed * 100003 + ParentIdx * 7919 + L);
				TArray<FVector2D> Sites = ThrowSeeds(Region, Count, 0.7 * S, Stream);
				for (int32 It = 0; It < Params.LloydIterations; ++It)
				{
					const TArray<TArray<FVector2D>> Cells = VoronoiInRegion(Region, Sites);
					for (int32 i = 0; i < Sites.Num(); ++i)
					{
						if (Cells[i].Num() >= 3)
						{
							Sites[i] = PolyCentroid(Cells[i]);
						}
					}
				}

				const TArray<TArray<FVector2D>> Cells = VoronoiInRegion(Region, Sites);
				for (const TArray<FVector2D>& Poly : Cells)
				{
					if (Poly.Num() >= 3 && SignedArea(Poly) > 1e-6)
					{
						Next.Add(AddCell(R, Poly, ParentIdx, L + 1));
					}
				}
			}
			Current = MoveTemp(Next);
		}

		R.Leaves = Current;
		ComputeAdjacency(R);
		R.BakeMs = (FPlatformTime::Seconds() - T0) * 1000.0;
		return R;
	}

	FBakeResult BakeLattice(const FBakeParams& Params)
	{
		const double T0 = FPlatformTime::Seconds();
		FBakeResult R;
		AddCell(R, RectPoly(0.0, 0.0, Params.Width, Params.Height), INDEX_NONE, 0);

		const int32 Nx = FMath::Max(1, FMath::RoundToInt(Params.Width));
		const int32 Ny = FMath::Max(1, FMath::RoundToInt(Params.Height));
		FRandomStream Stream(Params.Seed * 100003 + 17);

		TArray<FVector2D> V;
		V.SetNum((Nx + 1) * (Ny + 1));
		for (int32 j = 0; j <= Ny; ++j)
		{
			for (int32 i = 0; i <= Nx; ++i)
			{
				FVector2D P(Params.Width * i / Nx, Params.Height * j / Ny);
				if (i > 0 && i < Nx && j > 0 && j < Ny)
				{
					P.X += Stream.FRandRange(-Params.LatticeJitter, Params.LatticeJitter);
					P.Y += Stream.FRandRange(-Params.LatticeJitter, Params.LatticeJitter);
				}
				V[j * (Nx + 1) + i] = P;
			}
		}

		for (int32 j = 0; j < Ny; ++j)
		{
			for (int32 i = 0; i < Nx; ++i)
			{
				const TArray<FVector2D> Quad = {
					V[j * (Nx + 1) + i], V[j * (Nx + 1) + i + 1],
					V[(j + 1) * (Nx + 1) + i + 1], V[(j + 1) * (Nx + 1) + i] };
				R.Leaves.Add(AddCell(R, Quad, 0, 1));
			}
		}

		ComputeAdjacency(R);
		R.BakeMs = (FPlatformTime::Seconds() - T0) * 1000.0;
		return R;
	}

	FMetrics Measure(const FBakeResult& R, const FBakeParams& Params, double LeafMin, double LeafMax, int32 AimSamples)
	{
		FMetrics M;
		M.LeafCount = R.Leaves.Num();
		M.EdgeCount = R.LeafEdges.Num();
		M.BakeMs = R.BakeMs;
		M.bAdjSymmetric = R.bAdjSymmetric;
		if (R.Leaves.Num() == 0)
		{
			return M;
		}

		// Leaf sizes and area sum.
		double AreaSum = 0.0;
		double SizeSum = 0.0;
		int32 InRange = 0;
		M.MinSize = DBL_MAX;
		M.MaxSize = 0.0;
		M.bConvexOk = true;
		for (const int32 Idx : R.Leaves)
		{
			const FCell& C = R.Cells[Idx];
			const double Size = FMath::Sqrt(FMath::Max(0.0, C.Area));
			AreaSum += C.Area;
			SizeSum += Size;
			M.MinSize = FMath::Min(M.MinSize, Size);
			M.MaxSize = FMath::Max(M.MaxSize, Size);
			if (Size >= LeafMin && Size <= LeafMax)
			{
				++InRange;
			}
			for (int32 i = 0; i < C.Poly.Num(); ++i)
			{
				const FVector2D& a = C.Poly[i];
				const FVector2D& b = C.Poly[(i + 1) % C.Poly.Num()];
				const FVector2D& c = C.Poly[(i + 2) % C.Poly.Num()];
				if (FVector2D::CrossProduct(b - a, c - b) < -1e-9)
				{
					M.bConvexOk = false;
				}
			}
		}
		M.MeanSize = SizeSum / R.Leaves.Num();
		M.FracInRange = static_cast<double>(InRange) / R.Leaves.Num();
		const double WallArea = Params.Width * Params.Height;
		M.bAreaOk = FMath::Abs(AreaSum - WallArea) <= 1e-4 * WallArea;

		// Containment: children inside parent, child areas add up to the parent area.
		M.bContainOk = true;
		TArray<double> ChildAreaSum;
		ChildAreaSum.Init(0.0, R.Cells.Num());
		for (int32 i = 0; i < R.Cells.Num(); ++i)
		{
			const FCell& C = R.Cells[i];
			if (C.Parent == INDEX_NONE)
			{
				continue;
			}
			ChildAreaSum[C.Parent] += C.Area;
			for (const FVector2D& v : C.Poly)
			{
				if (!PointInConvex(R.Cells[C.Parent].Poly, v, 1e-6))
				{
					M.bContainOk = false;
				}
			}
		}
		for (int32 i = 0; i < R.Cells.Num(); ++i)
		{
			if (ChildAreaSum[i] > 0.0 && FMath::Abs(ChildAreaSum[i] - R.Cells[i].Area) > 1e-4 * R.Cells[i].Area)
			{
				M.bContainOk = false;
			}
		}

		// Connectivity of the leaf graph (BFS).
		TArray<int32> Ordinal;
		Ordinal.Init(INDEX_NONE, R.Cells.Num());
		for (int32 i = 0; i < R.Leaves.Num(); ++i)
		{
			Ordinal[R.Leaves[i]] = i;
		}
		TArray<TArray<int32>> Adj;
		Adj.SetNum(R.Leaves.Num());
		for (const FEdge& E : R.LeafEdges)
		{
			Adj[Ordinal[E.A]].Add(Ordinal[E.B]);
			Adj[Ordinal[E.B]].Add(Ordinal[E.A]);
		}
		TArray<bool> Seen;
		Seen.Init(false, R.Leaves.Num());
		TArray<int32> Stack = { 0 };
		Seen[0] = true;
		int32 Reached = 0;
		while (Stack.Num() > 0)
		{
			const int32 Cur = Stack.Pop();
			++Reached;
			for (const int32 N : Adj[Cur])
			{
				if (!Seen[N])
				{
					Seen[N] = true;
					Stack.Add(N);
				}
			}
		}
		M.bConnected = (Reached == R.Leaves.Num());

		// Aim offset: random point -> centroid of the leaf containing it.
		FRandomStream Stream(Params.Seed * 31 + 5);
		TArray<double> Offsets;
		for (int32 s = 0; s < AimSamples; ++s)
		{
			const FVector2D Pt(Stream.FRandRange(0.0, Params.Width), Stream.FRandRange(0.0, Params.Height));
			for (const int32 Idx : R.Leaves)
			{
				if (PointInConvex(R.Cells[Idx].Poly, Pt, 0.0))
				{
					Offsets.Add((Pt - R.Cells[Idx].Centroid).Size());
					break;
				}
			}
		}
		if (Offsets.Num() > 0)
		{
			Offsets.Sort();
			M.AimP50 = Offsets[Offsets.Num() / 2];
			M.AimP95 = Offsets[FMath::Min(Offsets.Num() - 1, static_cast<int32>(Offsets.Num() * 0.95))];
			M.AimMax = Offsets.Last();
		}
		return M;
	}
}

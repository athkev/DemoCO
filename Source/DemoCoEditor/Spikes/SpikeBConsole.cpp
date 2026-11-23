// Copyright Epic Games, Inc. All Rights Reserved.
// Spike B console commands. Throwaway.
//   DemoCo.SpikeB.Run [Seed [X Y Z]]  bake irregular + lattice wall, log metrics, draw both with debug lines
//   DemoCo.SpikeB.Clear               remove the debug lines
// Report is also written to Saved/SpikeB/report.txt.

#include "SpikeBBaker.h"
#include "Editor.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpikeB, Log, All);

namespace
{
	using namespace DemoCoBake;

	FString Describe(const TCHAR* Name, const FMetrics& M)
	{
		return FString::Printf(
			TEXT("%s: leaves=%d edges=%d size[min/mean/max]=%.2f/%.2f/%.2f inRange(0.7-1.4)=%.0f%% aim[p50/p95/max]=%.2f/%.2f/%.2f bake=%.1fms | area=%d convex=%d contain=%d adjSym=%d connected=%d"),
			Name, M.LeafCount, M.EdgeCount, M.MinSize, M.MeanSize, M.MaxSize, M.FracInRange * 100.0,
			M.AimP50, M.AimP95, M.AimMax, M.BakeMs,
			M.bAreaOk, M.bConvexOk, M.bContainOk, M.bAdjSymmetric, M.bConnected);
	}

	void DrawResult(UWorld* World, const FBakeResult& R, const FVector& Origin)
	{
		TArray<bool> bLeaf;
		bLeaf.Init(false, R.Cells.Num());
		for (const int32 Idx : R.Leaves)
		{
			bLeaf[Idx] = true;
		}

		auto To3 = [&Origin](const FVector2D& P)
		{
			return Origin + FVector(P.X * 100.0, 0.0, P.Y * 100.0);
		};

		auto DrawPoly = [&](const FCell& C, const FColor& Color, float Thickness)
		{
			for (int32 i = 0; i < C.Poly.Num(); ++i)
			{
				DrawDebugLine(World, To3(C.Poly[i]), To3(C.Poly[(i + 1) % C.Poly.Num()]), Color, true, -1.f, 0, Thickness);
			}
		};

		// Inner levels first, leaves on top.
		for (const FCell& C : R.Cells)
		{
			if (C.Level == 0)
			{
				DrawPoly(C, FColor::Blue, 8.f);
			}
		}
		for (int32 i = 0; i < R.Cells.Num(); ++i)
		{
			const FCell& C = R.Cells[i];
			if (C.Level > 0 && !bLeaf[i])
			{
				const FColor Color = (C.Level == 1) ? FColor::Red : (C.Level == 2) ? FColor::Orange : FColor::Yellow;
				DrawPoly(C, Color, 5.f - C.Level);
			}
		}
		for (const int32 Idx : R.Leaves)
		{
			DrawPoly(R.Cells[Idx], FColor::White, 1.5f);
		}
	}

	void RunSpikeB(const TArray<FString>& Args)
	{
		FBakeParams Params;
		Params.Seed = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
		FVector Origin(0.0, 0.0, 1000.0);
		if (Args.Num() >= 4)
		{
			Origin = FVector(FCString::Atod(*Args[1]), FCString::Atod(*Args[2]), FCString::Atod(*Args[3]));
		}

		const FBakeResult Irregular = BakeIrregular(Params);
		const FBakeResult Lattice = BakeLattice(Params);
		const FMetrics MI = Measure(Irregular, Params);
		const FMetrics ML = Measure(Lattice, Params);

		// Sweep: robustness of the irregular bake over seeds.
		constexpr int32 SweepSeeds = 20;
		int32 InvariantPass = 0;
		double MinFrac = 1.0, SumFrac = 0.0, MaxBake = 0.0, WorstAimP95 = 0.0, WorstMin = DBL_MAX;
		for (int32 s = 1; s <= SweepSeeds; ++s)
		{
			FBakeParams P = Params;
			P.Seed = s;
			const FMetrics M = Measure(BakeIrregular(P), P);
			InvariantPass += M.InvariantsOk() ? 1 : 0;
			MinFrac = FMath::Min(MinFrac, M.FracInRange);
			SumFrac += M.FracInRange;
			MaxBake = FMath::Max(MaxBake, M.BakeMs);
			WorstAimP95 = FMath::Max(WorstAimP95, M.AimP95);
			WorstMin = FMath::Min(WorstMin, M.MinSize);
		}

		FString Report;
		Report += FString::Printf(TEXT("Wall %.1f x %.1f m, seed %d\n"), Params.Width, Params.Height, Params.Seed);
		Report += Describe(TEXT("Irregular"), MI) + TEXT("\n");
		Report += Describe(TEXT("Lattice  "), ML) + TEXT("\n");
		Report += FString::Printf(TEXT("Sweep irregular, %d seeds: invariantsOk=%d/%d inRange min/mean=%.0f%%/%.0f%% worstLeafMin=%.2f worstAimP95=%.2f maxBake=%.1fms\n"),
			SweepSeeds, InvariantPass, SweepSeeds, MinFrac * 100.0, SumFrac / SweepSeeds * 100.0, WorstMin, WorstAimP95, MaxBake);

		UE_LOG(LogSpikeB, Display, TEXT("\n%s"), *Report);
		FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectSavedDir() / TEXT("SpikeB/report.txt")));

		UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
		if (World)
		{
			FlushPersistentDebugLines(World);
			DrawResult(World, Irregular, Origin);
			DrawResult(World, Lattice, Origin - FVector(0.0, 0.0, 450.0));
			UE_LOG(LogSpikeB, Display, TEXT("Drawn: irregular at %s, lattice 4.5 m below."), *Origin.ToString());
		}
		else
		{
			UE_LOG(LogSpikeB, Warning, TEXT("No editor world; metrics only."));
		}
	}

	void ClearSpikeB(const TArray<FString>&)
	{
		if (UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr)
		{
			FlushPersistentDebugLines(World);
		}
	}

	FAutoConsoleCommand GSpikeBRun(TEXT("DemoCo.SpikeB.Run"), TEXT("Spike B: bake irregular + lattice wall, log metrics, draw. Args: [Seed [X Y Z]]"),
		FConsoleCommandWithArgsDelegate::CreateStatic(&RunSpikeB));
	FAutoConsoleCommand GSpikeBClear(TEXT("DemoCo.SpikeB.Clear"), TEXT("Spike B: remove debug lines"),
		FConsoleCommandWithArgsDelegate::CreateStatic(&ClearSpikeB));
}

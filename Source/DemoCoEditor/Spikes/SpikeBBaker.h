// Copyright Epic Games, Inc. All Rights Reserved.
// Spike B: pure 2D baker for a wall slab. No UObject. Throwaway until the real baker (M6).
// Coordinates are metres in the wall plane: x along the wall, y up.

#pragma once

#include "CoreMinimal.h"

namespace DemoCoBake
{
	struct FCell
	{
		TArray<FVector2D> Poly; // convex, counter-clockwise
		FVector2D Centroid = FVector2D::ZeroVector;
		double Area = 0.0;
		int32 Parent = INDEX_NONE;
		int32 Level = 0;
	};

	struct FEdge
	{
		int32 A = 0; // cell index
		int32 B = 0; // cell index
		double Length = 0.0;
	};

	struct FBakeParams
	{
		double Width = 10.0;
		double Height = 3.0;
		TArray<double> LevelSizes = { 8.0, 4.0, 2.0, 1.0 }; // nominal cell size per level below the root
		int32 Seed = 1;
		int32 LloydIterations = 2;
		double LatticeJitter = 0.15;
	};

	struct FBakeResult
	{
		TArray<FCell> Cells;     // index 0 is the root
		TArray<int32> Leaves;    // indices into Cells
		TArray<FEdge> LeafEdges; // neighbours among leaves, with shared edge length
		bool bAdjSymmetric = true;
		double BakeMs = 0.0;
	};

	struct FMetrics
	{
		int32 LeafCount = 0;
		int32 EdgeCount = 0;
		double MinSize = 0.0;
		double MeanSize = 0.0;
		double MaxSize = 0.0;
		double FracInRange = 0.0;
		double AimP50 = 0.0;
		double AimP95 = 0.0;
		double AimMax = 0.0;
		double BakeMs = 0.0;
		bool bAreaOk = false;
		bool bConvexOk = false;
		bool bContainOk = false;
		bool bAdjSymmetric = false;
		bool bConnected = false;

		bool InvariantsOk() const
		{
			return bAreaOk && bConvexOk && bContainOk && bAdjSymmetric && bConnected;
		}
	};

	FBakeResult BakeIrregular(const FBakeParams& Params);
	FBakeResult BakeLattice(const FBakeParams& Params);

	// Leaf size is sqrt(area). Aim offset is the distance from a random point on the wall
	// to the centroid of the leaf that contains it.
	FMetrics Measure(const FBakeResult& Result, const FBakeParams& Params, double LeafMin = 0.7, double LeafMax = 1.4, int32 AimSamples = 5000);
}

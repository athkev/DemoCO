// Copyright Epic Games, Inc. All Rights Reserved.
// Spike B invariant tests. Size-range results are reported by DemoCo.SpikeB.Run, not asserted here.

#include "Misc/AutomationTest.h"
#include "SpikeBBaker.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	void CheckInvariants(FAutomationTestBase& Test, const TCHAR* Name, int32 Seed, const DemoCoBake::FMetrics& M)
	{
		const FString Tag = FString::Printf(TEXT("%s seed %d"), Name, Seed);
		Test.TestTrue(Tag + TEXT(": has leaves"), M.LeafCount > 0);
		Test.TestTrue(Tag + TEXT(": leaf areas sum to wall area"), M.bAreaOk);
		Test.TestTrue(Tag + TEXT(": leaves are convex"), M.bConvexOk);
		Test.TestTrue(Tag + TEXT(": children inside parent, areas add up"), M.bContainOk);
		Test.TestTrue(Tag + TEXT(": adjacency symmetric"), M.bAdjSymmetric);
		Test.TestTrue(Tag + TEXT(": leaf graph connected"), M.bConnected);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpikeBIrregularTest, "DemoCo.Destruction.SpikeB.Irregular",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpikeBIrregularTest::RunTest(const FString& Parameters)
{
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		DemoCoBake::FBakeParams P;
		P.Seed = Seed;
		CheckInvariants(*this, TEXT("Irregular"), Seed, DemoCoBake::Measure(DemoCoBake::BakeIrregular(P), P));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpikeBLatticeTest, "DemoCo.Destruction.SpikeB.Lattice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpikeBLatticeTest::RunTest(const FString& Parameters)
{
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		DemoCoBake::FBakeParams P;
		P.Seed = Seed;
		CheckInvariants(*this, TEXT("Lattice"), Seed, DemoCoBake::Measure(DemoCoBake::BakeLattice(P), P));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

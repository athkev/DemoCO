// Spike A step 1: headless tests for the wall model (host/client hash match, replay, detach).

#include "Misc/AutomationTest.h"
#include "Destruction/Solver/SpikeAWallModel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SA = Destruction::SpikeA;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpikeAWallLayoutTest, "DemoCo.Destruction.SpikeA.Layout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpikeAWallLayoutTest::RunTest(const FString& Parameters)
{
	SA::FWallModel A, B;
	A.Generate(1000.f, 30.f, 300.f);
	B.Generate(1000.f, 30.f, 300.f);
	TestTrue(TEXT("has leaves, edges, anchors"), A.NumLeaves() > 0 && A.Edges.Num() > 0 && A.Anchors.Num() > 0);
	TestEqual(TEXT("same node count"), A.Nodes.Num(), B.Nodes.Num());
	TestEqual(TEXT("same edge count"), A.Edges.Num(), B.Edges.Num());
	TestEqual(TEXT("same initial hash"), A.Hash(), B.Hash());
	for (const SA::FNode& N : A.Nodes)
	{
		if (!N.IsLeaf()) { continue; }
		const FVector S = N.Bounds.GetSize();
		TestTrue(TEXT("leaf in-plane size at most 160"), FMath::Max(S.X, S.Z) <= 160.f + KINDA_SMALL_NUMBER);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpikeAWallSyncTest, "DemoCo.Destruction.SpikeA.HostClientSync",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpikeAWallSyncTest::RunTest(const FString& Parameters)
{
	SA::FWallModel Host, Client;
	Host.Generate(1000.f, 30.f, 300.f);
	Client.Generate(1000.f, 30.f, 300.f);
	const uint32 Initial = Host.Hash();

	struct FHit { FVector C; float R; float Dmg; };
	const FHit Hits[] = {
		{ FVector(500, 15, 100), 50.f, 60.f },    // sledgehammer, several needed
		{ FVector(500, 15, 100), 50.f, 60.f },
		{ FVector(500, 15, 100), 50.f, 60.f },
		{ FVector(300, 15, 150), 150.f, 5000.f }, // big hit, cascades
		{ FVector(750, 15, 0), 100.f, 10000.f },  // low hit near anchors
		{ FVector(750, 15, 0), 100.f, 10000.f },  // repeat on already broken area
	};

	TArray<SA::FBreakEvent> Log;
	for (const FHit& H : Hits)
	{
		const SA::FBreakEvent E = Host.ApplyHit(H.C, H.R, H.Dmg);
		if (!E.IsEmpty())
		{
			Log.Add(E);
			Client.Apply(E);
		}
		TestEqual(TEXT("host and client hash match after each hit"), Client.Hash(), Host.Hash());
		TestEqual(TEXT("host and client seq match"), Client.GetSeq(), Host.GetSeq());
	}
	TestTrue(TEXT("hits changed the wall"), Host.Hash() != Initial && Log.Num() > 0);

	// Late join: a fresh model replaying the whole log ends in the same state.
	SA::FWallModel Late;
	Late.Generate(1000.f, 30.f, 300.f);
	for (const SA::FBreakEvent& E : Log) { Late.Apply(E); }
	TestEqual(TEXT("late join replay hash"), Late.Hash(), Host.Hash());
	TestEqual(TEXT("late join replay seq"), Late.GetSeq(), Host.GetSeq());

	// Late join by snapshot.
	SA::FWallModel Snap;
	Snap.Generate(1000.f, 30.f, 300.f);
	Snap.Import(Host.Export());
	TestEqual(TEXT("snapshot hash"), Snap.Hash(), Host.Hash());
	TestEqual(TEXT("snapshot seq"), Snap.GetSeq(), Host.GetSeq());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpikeAWallDetachTest, "DemoCo.Destruction.SpikeA.Detach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSpikeAWallDetachTest::RunTest(const FString& Parameters)
{
	// 250 x 300 wall = 4 leaves (2 x 2). Destroying the bottom row leaves the top row without an anchor.
	SA::FWallModel Host, Client;
	Host.Generate(250.f, 30.f, 300.f);
	Client.Generate(250.f, 30.f, 300.f);
	TestEqual(TEXT("4 leaves"), Host.NumLeaves(), 4);

	const SA::FBreakEvent E = Host.ApplyHit(FVector(125, 15, 0), 100.f, 10000.f);
	TestEqual(TEXT("two bottom leaves destroyed"), E.DestroyedNodes.Num(), 2);
	if (TestEqual(TEXT("one group detached"), E.NewGroups.Num(), 1))
	{
		TestEqual(TEXT("group holds the top piece"), E.NewGroups[0].Nodes.Num(), 1);
		TestFalse(TEXT("detached piece is no longer alive in the static wall"), Host.IsAlive(E.NewGroups[0].Nodes[0]));
	}
	Client.Apply(E);
	TestEqual(TEXT("client hash matches"), Client.Hash(), Host.Hash());
	TestEqual(TEXT("group count"), Host.NumGroups(), 1);

	// A hit on the already detached piece does not produce another event.
	const SA::FBreakEvent Again = Host.ApplyHit(FVector(125, 15, 250), 100.f, 10000.f);
	TestTrue(TEXT("detached piece ignored by the static wall"), Again.IsEmpty());
	return true;
}

#endif

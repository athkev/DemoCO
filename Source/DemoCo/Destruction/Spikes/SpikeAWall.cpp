// Spike A step 2: replicated wall. See header.

#include "Destruction/Spikes/SpikeAWall.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"
#include "Serialization/MemoryWriter.h"
#include "Kismet/GameplayStatics.h"
#include "Destruction/Spikes/SpikeAGroup.h"
#include "UObject/ConstructorHelpers.h"
#include "DemoCo.h"

namespace SA = Destruction::SpikeA;

namespace
{
	// Spike A measurement: binary size of a net struct, without bunch or packet headers.
	template <typename T>
	int32 BinarySize(const T& Value)
	{
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		T::StaticStruct()->SerializeBin(Writer, const_cast<T*>(&Value));
		return Bytes.Num();
	}

	FSpikeABreakEventNet ToNet(const SA::FBreakEvent& E)
	{
		FSpikeABreakEventNet N;
		N.Seq = E.Seq;
		N.Split = E.SplitNodes;
		N.Destroyed = E.DestroyedNodes;
		N.Cut = E.CutEdges;
		for (const SA::FGroupEvent& G : E.NewGroups)
		{
			N.GroupIds.Add(G.GroupId);
			N.GroupCounts.Add(G.Nodes.Num());
			N.GroupNodes.Append(G.Nodes);
		}
		return N;
	}

	SA::FBreakEvent FromNet(const FSpikeABreakEventNet& N)
	{
		SA::FBreakEvent E;
		E.Seq = N.Seq;
		E.SplitNodes = N.Split;
		E.DestroyedNodes = N.Destroyed;
		E.CutEdges = N.Cut;
		int32 Offset = 0;
		for (int32 g = 0; g < N.GroupIds.Num() && g < N.GroupCounts.Num(); ++g)
		{
			SA::FGroupEvent G;
			G.GroupId = N.GroupIds[g];
			for (int32 i = 0; i < N.GroupCounts[g] && Offset < N.GroupNodes.Num(); ++i) { G.Nodes.Add(N.GroupNodes[Offset++]); }
			E.NewGroups.Add(MoveTemp(G));
		}
		return E;
	}

	FSpikeASnapshotNet SnapshotToNet(const SA::FSnapshot& S)
	{
		FSpikeASnapshotNet N;
		N.Seq = S.Seq;
		N.NextGroupId = S.NextGroupId;
		N.State = S.State;
		N.GroupId = S.GroupId;
		N.CutBytes = S.CutBytes;
		return N;
	}

	SA::FSnapshot SnapshotFromNet(const FSpikeASnapshotNet& N)
	{
		SA::FSnapshot S;
		S.Seq = N.Seq;
		S.NextGroupId = N.NextGroupId;
		S.State = N.State;
		S.GroupId = N.GroupId;
		S.CutBytes = N.CutBytes;
		return S;
	}
}

ASpikeAWall::ASpikeAWall()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true; // spike: one wall, always relevant
	SetReplicateMovement(false);
	SetNetUpdateFrequency(10.f);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Leaves = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Leaves"));
	Leaves->SetupAttachment(Root);
	Leaves->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Leaves->SetStaticMesh(Cube.Object); }
}

void ASpikeAWall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASpikeAWall, WallLength);
	DOREPLIFETIME_CONDITION(ASpikeAWall, Snapshot, COND_InitialOnly);
}

void ASpikeAWall::BeginPlay()
{
	Super::BeginPlay();

	Model.Generate(WallLength, WallThickness, WallHeight);
	for (int32 i = 0; i < Model.Nodes.Num(); ++i)
	{
		if (!Model.Nodes[i].IsLeaf()) { continue; }
		const FBox& B = Model.Nodes[i].Bounds;
		LeafIds.Add(i);
		LeafTransforms.Add(FTransform(FRotator::ZeroRotator, B.GetCenter(), B.GetSize() / 100.0));
	}
	Leaves->AddInstances(LeafTransforms, false, false);
	LeafShown.Init(true, LeafIds.Num());
	bModelReady = true;

	if (HasAuthority())
	{
		Snapshot = SnapshotToNet(Model.Export());
	}
	else if (Snapshot.Seq > 0)
	{
		Model.Import(SnapshotFromNet(Snapshot));
	}
	DrainPending();
	RefreshVisuals();
}

void ASpikeAWall::HostHit(const FVector& LocalCenter, float Radius, float Damage)
{
	if (!HasAuthority() || !bModelReady) { return; }
	const SA::FBreakEvent E = Model.ApplyHit(LocalCenter, Radius, Damage);
	Multicast_Impact(GetActorTransform().TransformPosition(LocalCenter), Radius);
	if (E.IsEmpty()) { return; }
	Snapshot = SnapshotToNet(Model.Export()); // kept current for late joiners (initial-only, so not resent)
	const FSpikeABreakEventNet Net = ToNet(E);
	UE_LOG(LogDemoCo, Warning, TEXT("SpikeA BYTES seq=%u event=%d snapshot=%d (split=%d destroyed=%d cut=%d groups=%d groupNodes=%d)"),
		Net.Seq, BinarySize(Net), BinarySize(Snapshot), Net.Split.Num(), Net.Destroyed.Num(), Net.Cut.Num(), Net.GroupIds.Num(), Net.GroupNodes.Num());
	Multicast_Break(Net);
	for (const SA::FGroupEvent& G : E.NewGroups) { SpawnGroupActor(G); }
	RefreshVisuals();
}

// Host only. One box per group, sized to the union of its pieces, simulated by physics.
void ASpikeAWall::SpawnGroupActor(const SA::FGroupEvent& G)
{
	FBox Bounds(ForceInit);
	for (const int32 Id : G.Nodes) { Bounds += Model.Nodes[Id].Bounds; }
	if (!Bounds.IsValid) { return; }
	const FTransform Xf(GetActorQuat(), GetActorTransform().TransformPosition(Bounds.GetCenter()));
	ASpikeAGroup* Group = GetWorld()->SpawnActorDeferred<ASpikeAGroup>(ASpikeAGroup::StaticClass(), Xf);
	if (!Group) { return; }
	Group->GroupId = G.GroupId;
	Group->Extent = Bounds.GetSize();
	UGameplayStatics::FinishSpawningActor(Group, Xf);
	UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GROUP %d spawned: %d pieces, size %s"), G.GroupId, G.Nodes.Num(), *Bounds.GetSize().ToString());
}

void ASpikeAWall::Multicast_Break_Implementation(const FSpikeABreakEventNet& Event)
{
	if (HasAuthority()) { return; } // the host applied it when it solved
	OnBreakReceived(Event);
}

void ASpikeAWall::Multicast_Impact_Implementation(FVector_NetQuantize Center, float Radius)
{
	DrawDebugSphere(GetWorld(), FVector(Center), Radius, 12, HasAuthority() ? FColor::Green : FColor::Yellow, false, 1.5f);
}

void ASpikeAWall::OnRep_Snapshot()
{
	if (!bModelReady) { return; } // BeginPlay imports it
	if (Snapshot.Seq > Model.GetSeq())
	{
		Model.Import(SnapshotFromNet(Snapshot));
		DrainPending();
		RefreshVisuals();
	}
}

void ASpikeAWall::OnBreakReceived(const FSpikeABreakEventNet& Net)
{
	if (!bModelReady || Net.Seq > Model.GetSeq() + 1)
	{
		Pending.Add(Net.Seq, Net); // gap: wait for the missing events or a snapshot
		return;
	}
	if (Net.Seq <= Model.GetSeq()) { return; } // already covered
	Model.Apply(FromNet(Net));
	DrainPending();
	RefreshVisuals();
}

void ASpikeAWall::DrainPending()
{
	if (!bModelReady) { return; }
	for (auto It = Pending.CreateIterator(); It; ++It)
	{
		if (It.Key() <= Model.GetSeq()) { It.RemoveCurrent(); }
	}
	while (const FSpikeABreakEventNet* Next = Pending.Find(Model.GetSeq() + 1))
	{
		const FSpikeABreakEventNet Copy = *Next;
		Model.Apply(FromNet(Copy));
		Pending.Remove(Copy.Seq);
	}
}

// Step 2: simple diff over 16-ish leaves. Batched hiding is step 4.
void ASpikeAWall::RefreshVisuals()
{
	const FTransform Hidden(FRotator::ZeroRotator, FVector::ZeroVector, FVector::ZeroVector);
	TArray<int32> Changed;
	for (int32 k = 0; k < LeafIds.Num(); ++k)
	{
		const bool bShow = Model.IsLeafStatic(LeafIds[k]);
		if (bShow != LeafShown[k]) { LeafShown[k] = bShow; Changed.Add(k); }
	}
	for (int32 i = 0; i < Changed.Num(); ++i)
	{
		const int32 k = Changed[i];
		Leaves->UpdateInstanceTransform(k, LeafShown[k] ? LeafTransforms[k] : Hidden, false, i == Changed.Num() - 1, true);
	}
}

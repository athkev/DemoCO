// Spike A step 2: replicated wall. Host solves; clients apply sequenced break events.
// Late join: Snapshot (initial-only) plus ignoring events older than the snapshot.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Destruction/Solver/SpikeAWallModel.h"
#include "SpikeAWall.generated.h"

class UInstancedStaticMeshComponent;

USTRUCT()
struct FSpikeABreakEventNet
{
	GENERATED_BODY()

	UPROPERTY() uint32 Seq = 0;
	UPROPERTY() TArray<int32> Split;
	UPROPERTY() TArray<int32> Destroyed;
	UPROPERTY() TArray<int32> Cut;
	UPROPERTY() TArray<int32> GroupIds;    // one per group
	UPROPERTY() TArray<int32> GroupCounts; // node count per group
	UPROPERTY() TArray<int32> GroupNodes;  // all group nodes, concatenated
};

USTRUCT()
struct FSpikeASnapshotNet
{
	GENERATED_BODY()

	UPROPERTY() uint32 Seq = 0;
	UPROPERTY() int32 NextGroupId = 0;
	UPROPERTY() TArray<uint8> State;
	UPROPERTY() TArray<int32> GroupId;
	UPROPERTY() TArray<uint8> CutBytes;
};

UCLASS()
class ASpikeAWall : public AActor
{
	GENERATED_BODY()

public:
	ASpikeAWall();

	// Set before FinishSpawning; replicated so clients build the same layout.
	UPROPERTY(Replicated)
	float WallLength = 1000.f;

	// Host only. Center is in wall-local space (X along the wall, Y thickness, Z up).
	void HostHit(const FVector& LocalCenter, float Radius, float Damage);

	uint32 GetHash() const { return Model.Hash(); }
	uint32 GetSeq() const { return Model.GetSeq(); }
	int32 GetNumGroups() const { return Model.NumGroups(); }
	int32 GetPendingCount() const { return Pending.Num(); }

	static constexpr float WallThickness = 30.f;
	static constexpr float WallHeight = 300.f;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Break(const FSpikeABreakEventNet& Event);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Impact(FVector_NetQuantize Center, float Radius);

	UFUNCTION()
	void OnRep_Snapshot();

private:
	void OnBreakReceived(const FSpikeABreakEventNet& Net);
	void DrainPending();
	void RefreshVisuals();
	void SpawnGroupActor(const Destruction::SpikeA::FGroupEvent& G);

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Leaves;

	UPROPERTY(ReplicatedUsing = OnRep_Snapshot)
	FSpikeASnapshotNet Snapshot;

	Destruction::SpikeA::FWallModel Model;
	TArray<int32> LeafIds;
	TArray<FTransform> LeafTransforms;
	TBitArray<> LeafShown;
	TMap<uint32, FSpikeABreakEventNet> Pending;
	bool bModelReady = false;
};

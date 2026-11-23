// Spike A step 5: a detached group as one simulated box. Throwaway.
// The host spawns it when a break event forms a group and simulates it. The engine's movement
// replication carries the transform (quantized, stops sending when the body sleeps).
// Clients count movement updates and their serialized size so the cost can be reported.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpikeAGroup.generated.h"

class UStaticMeshComponent;

UCLASS()
class ASpikeAGroup : public AActor
{
	GENERATED_BODY()

public:
	ASpikeAGroup();

	// Set before FinishSpawning. Replicated once so clients build the same box.
	UPROPERTY(Replicated)
	int32 GroupId = INDEX_NONE;

	UPROPERTY(Replicated)
	FVector Extent = FVector(100.f); // full size in cm

	bool IsAwake() const;
	int32 GetUpdateCount() const { return UpdateCount; }
	int64 GetUpdateBits() const { return UpdateBits; }
	double GetSpawnTime() const { return SpawnTime; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_ReplicatedMovement() override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Box;

	int32 UpdateCount = 0;
	int64 UpdateBits = 0;
	double SpawnTime = 0.0;
	bool bWasAwake = true;
};

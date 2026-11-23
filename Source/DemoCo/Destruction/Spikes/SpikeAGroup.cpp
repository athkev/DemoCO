// Spike A step 5: see header.

#include "Destruction/Spikes/SpikeAGroup.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Serialization/BitWriter.h"
#include "UObject/ConstructorHelpers.h"
#include "DemoCo.h"

ASpikeAGroup::ASpikeAGroup()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true; // spike: one wall, always relevant
	SetReplicateMovement(true);
	SetNetUpdateFrequency(30.f);

	Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	SetRootComponent(Box);
	Box->SetMobility(EComponentMobility::Movable);
	Box->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { Box->SetStaticMesh(Cube.Object); }
}

void ASpikeAGroup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ASpikeAGroup, GroupId, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ASpikeAGroup, Extent, COND_InitialOnly);
}

void ASpikeAGroup::BeginPlay()
{
	Super::BeginPlay();
	SpawnTime = GetWorld()->GetTimeSeconds();
	Box->SetWorldScale3D(Extent / 100.0);
	Box->SetSimulatePhysics(true);
}

bool ASpikeAGroup::IsAwake() const
{
	const FBodyInstance* Body = Box ? Box->GetBodyInstance() : nullptr;
	return Body && Body->IsInstanceAwake();
}

void ASpikeAGroup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority()) { return; }
	const bool bAwake = IsAwake();
	if (bWasAwake && !bAwake)
	{
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GROUP %d asleep on host after %.2f s"), GroupId, GetWorld()->GetTimeSeconds() - SpawnTime);
	}
	bWasAwake = bAwake;
}

void ASpikeAGroup::OnRep_ReplicatedMovement()
{
	Super::OnRep_ReplicatedMovement();
	++UpdateCount;
	FRepMovement Copy = GetReplicatedMovement();
	FBitWriter Writer(4096, true);
	bool bOk = true;
	Copy.NetSerialize(Writer, nullptr, bOk);
	UpdateBits += Writer.GetNumBits();
}

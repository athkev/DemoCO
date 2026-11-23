// Spike A step 6: Chaos Geometry Collection comparison. Throwaway. Remove with the spike.
// Works on AGeometryCollectionActor(s) already placed in the level (a runtime-spawned one would not
// get its RestCollection on clients). Replication is the component's own bEnableReplication.
//
// DemoCo.SpikeA.GCAnchor [height=60]       anchor every piece lower than height cm above the actor origin, in every PIE world
// DemoCo.SpikeA.GCHit x y z [radius] [strain]  external strain at actor-local cm (host only; radius 100, strain 1000000 by default)
// DemoCo.SpikeA.GCDump                     bounds, root broken, transform count per world, and the largest host/client difference

#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GeometryCollection/GeometryCollectionActor.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "DemoCo.h"

namespace SpikeAChaos
{
	UWorld* GetHostWorld()
	{
		if (!GEngine) { return nullptr; }
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			UWorld* W = Ctx.World();
			if (W && (Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game) && W->GetNetMode() != NM_Client) { return W; }
		}
		return nullptr;
	}

	template <typename F>
	void ForEachCollection(F Fn)
	{
		if (!GEngine) { return; }
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			UWorld* W = Ctx.World();
			if (!W || (Ctx.WorldType != EWorldType::PIE && Ctx.WorldType != EWorldType::Game)) { continue; }
			for (TActorIterator<AGeometryCollectionActor> It(W); It; ++It)
			{
				if (UGeometryCollectionComponent* C = It->GetGeometryCollectionComponent()) { Fn(W, *It, C); }
			}
		}
	}

	void Anchor(const TArray<FString>& Args)
	{
		const float Height = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 60.f;
		ForEachCollection([Height](UWorld* W, AGeometryCollectionActor* A, UGeometryCollectionComponent* C)
		{
			const FBox Box = C->Bounds.GetBox();
			const FBox Low(FVector(Box.Min.X - 10.f, Box.Min.Y - 10.f, Box.Min.Z - 10.f), FVector(Box.Max.X + 10.f, Box.Max.Y + 10.f, Box.Min.Z + Height));
			C->SetAnchoredByBox(Low, true);
			UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GC [%s] anchored below z=%.0f on %s"), W->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Host"), Box.Min.Z + Height, *A->GetName());
		});
	}

	void Hit(const TArray<FString>& Args)
	{
		if (Args.Num() < 3) { UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GC: usage GCHit x y z [radius] [strain]")); return; }
		UWorld* Host = GetHostWorld();
		if (!Host) { return; }
		const FVector Local(FCString::Atof(*Args[0]), FCString::Atof(*Args[1]), FCString::Atof(*Args[2]));
		const float Radius = Args.Num() > 3 ? FCString::Atof(*Args[3]) : 100.f;
		const float Strain = Args.Num() > 4 ? FCString::Atof(*Args[4]) : 1000000.f;
		for (TActorIterator<AGeometryCollectionActor> It(Host); It; ++It)
		{
			if (UGeometryCollectionComponent* C = It->GetGeometryCollectionComponent())
			{
				const FVector World = It->GetActorTransform().TransformPosition(Local);
				C->ApplyExternalStrain(C->GetRootIndex(), World, Radius, 3, 1.f, Strain);
				UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GC: strain %.0f radius %.0f at %s"), Strain, Radius, *World.ToString());
			}
		}
	}

	void Dump()
	{
		struct FRow { bool bHost; FVector Origin; FVector Extent; bool bRootBroken; int32 Num; };
		TArray<FRow> Rows;
		ForEachCollection([&Rows](UWorld* W, AGeometryCollectionActor* A, UGeometryCollectionComponent* C)
		{
			const FRow R{ W->GetNetMode() != NM_Client, C->Bounds.Origin, C->Bounds.BoxExtent, C->IsRootBroken(), C->GetNumElements(FTransformCollection::TransformGroup) };
			Rows.Add(R);
			UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GC [%s] %s origin=%s extent=%s rootBroken=%d transforms=%d replicates=%d"),
				R.bHost ? TEXT("Host") : TEXT("Client"), *A->GetName(), *R.Origin.ToString(), *R.Extent.ToString(), R.bRootBroken ? 1 : 0, R.Num, A->GetIsReplicated() ? 1 : 0);
		});
		double MaxOrigin = 0.0, MaxExtent = 0.0;
		int32 Clients = 0;
		for (const FRow& R : Rows)
		{
			if (R.bHost) { continue; }
			++Clients;
			for (const FRow& H : Rows)
			{
				if (!H.bHost) { continue; }
				MaxOrigin = FMath::Max(MaxOrigin, FVector::Dist(H.Origin, R.Origin));
				MaxExtent = FMath::Max(MaxExtent, FVector::Dist(H.Extent, R.Extent));
			}
		}
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GC RESULT: %d collections, %d client rows, max host-client bounds origin diff=%.1f cm, extent diff=%.1f cm"), Rows.Num(), Clients, MaxOrigin, MaxExtent);
	}

	template <typename F>
	FAutoConsoleCommand* Make(const TCHAR* Name, const TCHAR* Help, F Fn)
	{
		return new FAutoConsoleCommand(Name, Help, FConsoleCommandWithArgsDelegate::CreateLambda(Fn));
	}

	static FAutoConsoleCommand* GCommands[] =
	{
		Make(TEXT("DemoCo.SpikeA.GCAnchor"), TEXT("anchor the low part of the placed Geometry Collection in every PIE world"), [](const TArray<FString>& A) { Anchor(A); }),
		Make(TEXT("DemoCo.SpikeA.GCHit"), TEXT("x y z [radius] [strain] external strain, actor-local cm, host only"), [](const TArray<FString>& A) { Hit(A); }),
		Make(TEXT("DemoCo.SpikeA.GCDump"), TEXT("Geometry Collection bounds and state in every PIE world"), [](const TArray<FString>&) { Dump(); }),
	};
}

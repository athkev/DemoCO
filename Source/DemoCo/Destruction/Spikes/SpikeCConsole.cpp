// Spike C: rendering and cost at scale. Throwaway measurement commands. Remove after DECISIONS.md records the result.
// Commands: Spike.Spawn, Spike.Hide, Spike.Churn, Spike.Proxies, Spike.Kick, Spike.Sample, Spike.Clear

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "RenderCore.h"
#include "RenderingThread.h"
#include "RHI.h"
#include "DemoCo.h"

namespace SpikeC
{
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Chunks;
	TWeakObjectPtr<AActor> IsmActor;
	int32 ChunkSize = 100000;
	TArray<TWeakObjectPtr<AStaticMeshActor>> Proxies;
	int32 NumInstances = 0;
	int64 HideCounter = 0;
	FTSTicker::FDelegateHandle ChurnHandle, KickHandle, SampleHandle;

	UWorld* GetSpikeWorld()
	{
		if (!GEngine) { return nullptr; }
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			if (Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game) { return Ctx.World(); }
		}
		return nullptr;
	}

	UStaticMesh* GetCube()
	{
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}

	FVector GetOrigin(UWorld* World)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				return Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 3000.f;
			}
		}
		return FVector::ZeroVector;
	}

	void HideBatch(int32 Count)
	{
		if (Chunks.Num() == 0 || NumInstances <= 0 || Count <= 0) { return; }
		const FTransform Zero(FRotator::ZeroRotator, FVector::ZeroVector, FVector::ZeroVector);
		TMap<int32, TArray<int32>> Touched;
		for (int32 i = 0; i < Count; ++i)
		{
			const int32 Idx = static_cast<int32>((HideCounter++ * 7919) % NumInstances);
			Touched.FindOrAdd(Idx / ChunkSize).Add(Idx % ChunkSize);
		}
		for (const TPair<int32, TArray<int32>>& Pair : Touched)
		{
			UInstancedStaticMeshComponent* C = Chunks.IsValidIndex(Pair.Key) ? Chunks[Pair.Key].Get() : nullptr;
			if (!C) { continue; }
			for (int32 j = 0; j < Pair.Value.Num(); ++j)
			{
				C->UpdateInstanceTransform(Pair.Value[j], Zero, true, j == Pair.Value.Num() - 1, true);
			}
		}
	}

	void Spawn(const TArray<FString>& Args, UWorld* World)
	{
		const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 100000;
		ChunkSize = Args.Num() > 1 ? FMath::Max(1, FCString::Atoi(*Args[1])) : Count;
		AActor* Actor = World->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("Root"));
		Actor->SetRootComponent(Root);
		Root->RegisterComponent();
		UStaticMesh* Cube = GetCube();

		const FVector Origin = GetOrigin(World);
		constexpr int32 W = 200, D = 10;
		Chunks.Reset();
		for (int32 Start = 0; Start < Count; Start += ChunkSize)
		{
			UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Actor);
			C->SetStaticMesh(Cube);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetMobility(EComponentMobility::Movable);
			C->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
			C->RegisterComponent();
			TArray<FTransform> Xf;
			const int32 End = FMath::Min(Count, Start + ChunkSize);
			Xf.Reserve(End - Start);
			for (int32 i = Start; i < End; ++i)
			{
				const int32 X = i % W, Y = (i / W) % D, Z = i / (W * D);
				Xf.Add(FTransform(Origin + FVector(Y * 100.f, X * 100.f, Z * 100.f)));
			}
			C->AddInstances(Xf, false, true);
			Chunks.Add(C);
		}
		IsmActor = Actor;
		NumInstances = Count;
		HideCounter = 0;
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeC: spawned %d instances in %d chunks of %d"), Count, Chunks.Num(), ChunkSize);
	}

	void Churn(const TArray<FString>& Args)
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ChurnHandle);
		const float Rate = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.f;
		if (Rate <= 0.f) { return; }
		ChurnHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Rate, Acc = 0.f](float Dt) mutable
		{
			Acc += Rate * Dt;
			const int32 N = FMath::FloorToInt(Acc);
			Acc -= N;
			HideBatch(N);
			return true;
		}));
	}

	void SpawnProxies(const TArray<FString>& Args, UWorld* World)
	{
		const int32 K = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 50;
		const FVector Origin = GetOrigin(World) + FVector(0.f, 0.f, 3000.f);
		UStaticMesh* Cube = GetCube();
		for (int32 i = 0; i < K; ++i)
		{
			const FVector Loc = Origin + FVector((i % 10) * 250.f, (i / 10 % 10) * 250.f, (i / 100) * 250.f);
			AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Loc, FRotator::ZeroRotator);
			A->SetMobility(EComponentMobility::Movable);
			UStaticMeshComponent* M = A->GetStaticMeshComponent();
			M->SetStaticMesh(Cube);
			M->SetWorldScale3D(FVector(2.f));
			M->SetSimulatePhysics(true);
			Proxies.Add(A);
		}
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeC: spawned %d proxies"), K);
	}

	void Kick(const TArray<FString>& Args)
	{
		FTSTicker::GetCoreTicker().RemoveTicker(KickHandle);
		if (Args.Num() > 0 && Args[0] == TEXT("off")) { return; }
		KickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			for (const TWeakObjectPtr<AStaticMeshActor>& P : Proxies)
			{
				if (AStaticMeshActor* A = P.Get())
				{
					A->GetStaticMeshComponent()->AddImpulse(FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 1.f) * 20000.f, NAME_None, true);
				}
			}
			return true;
		}), 0.5f);
	}

	void Sample(const TArray<FString>& Args)
	{
		const float Seconds = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 10.f;
		const FString Label = Args.Num() > 1 ? Args[1] : TEXT("unnamed");
		FTSTicker::GetCoreTicker().RemoveTicker(SampleHandle);
		TArray<float> Frames;
		SampleHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Seconds, Label, Frames, Elapsed = 0.f, GameSum = 0.0, RenderSum = 0.0, GpuSum = 0.0](float Dt) mutable
		{
			Elapsed += Dt;
			Frames.Add(Dt * 1000.f);
			GameSum += FPlatformTime::ToMilliseconds(GGameThreadTime);
			RenderSum += FPlatformTime::ToMilliseconds(GRenderThreadTime);
			GpuSum += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
			if (Elapsed < Seconds) { return true; }
			Frames.Sort();
			double Sum = 0;
			for (float F : Frames) { Sum += F; }
			const float Avg = Frames.Num() ? static_cast<float>(Sum / Frames.Num()) : 0.f;
			const float P99 = Frames.Num() ? Frames[FMath::Min(Frames.Num() - 1, static_cast<int32>(Frames.Num() * 0.99f))] : 0.f;
			const float Worst = Frames.Num() ? Frames.Last() : 0.f;
			const double N = FMath::Max(1, Frames.Num());
			UE_LOG(LogDemoCo, Warning, TEXT("SpikeC RESULT [%s] frames=%d avg=%.2fms p99=%.2fms worst=%.2fms game=%.2fms render=%.2fms gpu=%.2fms instances=%d chunks=%d proxies=%d"),
				*Label, Frames.Num(), Avg, P99, Worst, GameSum / N, RenderSum / N, GpuSum / N, NumInstances, Chunks.Num(), Proxies.Num());
			return false;
		}));
	}

	void Clear()
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ChurnHandle);
		FTSTicker::GetCoreTicker().RemoveTicker(KickHandle);
		if (AActor* A = IsmActor.Get()) { A->Destroy(); }
		Chunks.Reset();
		for (const TWeakObjectPtr<AStaticMeshActor>& P : Proxies) { if (AStaticMeshActor* A = P.Get()) { A->Destroy(); } }
		Proxies.Reset();
		NumInstances = 0;
	}

	template <typename F>
	FAutoConsoleCommand* Make(const TCHAR* Name, const TCHAR* Help, F Fn)
	{
		return new FAutoConsoleCommand(Name, Help, FConsoleCommandWithArgsDelegate::CreateLambda(Fn));
	}

	FAutoConsoleCommand* Cmds[] = {
		Make(TEXT("Spike.Spawn"), TEXT("[count=100000] [chunkSize=count] instanced cube wall in front of player"), [](const TArray<FString>& A) { if (UWorld* W = GetSpikeWorld()) { Spawn(A, W); } }),
		Make(TEXT("Spike.Hide"), TEXT("<count> hide instances once"), [](const TArray<FString>& A) { HideBatch(A.Num() ? FCString::Atoi(*A[0]) : 1000); }),
		Make(TEXT("Spike.Churn"), TEXT("<perSecond> keep hiding instances; 0 stops"), [](const TArray<FString>& A) { Churn(A); }),
		Make(TEXT("Spike.Proxies"), TEXT("[count=50] simulating 2m cubes dropped above player"), [](const TArray<FString>& A) { if (UWorld* W = GetSpikeWorld()) { SpawnProxies(A, W); } }),
		Make(TEXT("Spike.Kick"), TEXT("[off] re-impulse proxies every 0.5s so they stay awake"), [](const TArray<FString>& A) { Kick(A); }),
		Make(TEXT("Spike.Sample"), TEXT("[seconds=10] [label] log avg/p99/worst frame ms"), [](const TArray<FString>& A) { Sample(A); }),
		Make(TEXT("Spike.Clear"), TEXT("remove spike actors and tickers"), [](const TArray<FString>&) { Clear(); }),
	};
}

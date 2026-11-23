// Spike A console commands. Throwaway. Remove with the spike.
// Destruction.DumpHash                      hash, seq, groups of every wall in every PIE world, plus MATCH or MISMATCH
// DemoCo.SpikeA.Spawn [length=1000]         spawn the wall in front of the host player (host world only)
// DemoCo.SpikeA.Hit x y z [radius] [damage] hit in wall-local cm (host only)
// DemoCo.SpikeA.Scenario S1|S2|S3           scripted hits in wall-local cm on a 1000 cm wall, then a hash dump
// DemoCo.SpikeA.Clear                       destroy walls (host only)
// DemoCo.SpikeA.Groups                      group boxes in every PIE world: position, awake, movement updates; max host/client distance

#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Destruction/Spikes/SpikeAWall.h"
#include "Destruction/Spikes/SpikeAGroup.h"
#include "DemoCo.h"

namespace SpikeAConsole
{
	const TCHAR* NetModeName(ENetMode M)
	{
		switch (M)
		{
		case NM_Standalone: return TEXT("Standalone");
		case NM_DedicatedServer: return TEXT("DedicatedServer");
		case NM_ListenServer: return TEXT("ListenServer");
		default: return TEXT("Client");
		}
	}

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

	void DumpHash()
	{
		if (!GEngine) { return; }
		TSet<uint32> Hashes;
		TSet<uint32> Seqs;
		int32 Walls = 0;
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			UWorld* W = Ctx.World();
			if (!W || (Ctx.WorldType != EWorldType::PIE && Ctx.WorldType != EWorldType::Game)) { continue; }
			for (TActorIterator<ASpikeAWall> It(W); It; ++It)
			{
				Hashes.Add(It->GetHash());
				Seqs.Add(It->GetSeq());
				++Walls;
				UE_LOG(LogDemoCo, Warning, TEXT("SpikeA HASH [%s] %s hash=%08x seq=%u groups=%d pending=%d"),
					NetModeName(W->GetNetMode()), *W->GetName(), It->GetHash(), It->GetSeq(), It->GetNumGroups(), It->GetPendingCount());
			}
		}
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeA HASH RESULT: %s (%d walls, %d distinct hashes, %d distinct seqs)"),
			(Walls > 1 && Hashes.Num() == 1 && Seqs.Num() == 1) ? TEXT("MATCH") : TEXT("MISMATCH OR TOO FEW"), Walls, Hashes.Num(), Seqs.Num());
	}

	void Clear()
	{
		if (UWorld* W = GetHostWorld())
		{
			for (TActorIterator<ASpikeAWall> It(W); It; ++It) { It->Destroy(); }
			for (TActorIterator<ASpikeAGroup> It(W); It; ++It) { It->Destroy(); }
		}
	}

	void Groups()
	{
		if (!GEngine) { return; }
		struct FRow { bool bHost; int32 Id; FVector Loc; bool bAwake; int32 Updates; int64 Bits; double Age; };
		TArray<FRow> Rows;
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			UWorld* W = Ctx.World();
			if (!W || (Ctx.WorldType != EWorldType::PIE && Ctx.WorldType != EWorldType::Game)) { continue; }
			for (TActorIterator<ASpikeAGroup> It(W); It; ++It)
			{
				const FRow R{ W->GetNetMode() != NM_Client, It->GroupId, It->GetActorLocation(), It->IsAwake(), It->GetUpdateCount(), It->GetUpdateBits(), W->GetTimeSeconds() - It->GetSpawnTime() };
				Rows.Add(R);
				UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GROUPS [%s] id=%d loc=%s awake=%d updates=%d bitsPerUpdate=%.0f age=%.1fs"),
					R.bHost ? TEXT("Host") : TEXT("Client"), R.Id, *R.Loc.ToString(), R.bAwake ? 1 : 0, R.Updates, R.Updates ? double(R.Bits) / R.Updates : 0.0, R.Age);
			}
		}
		int32 HostCount = 0, ClientCount = 0, HostAwake = 0;
		double MaxDelta = 0.0;
		for (const FRow& R : Rows)
		{
			if (R.bHost) { ++HostCount; HostAwake += R.bAwake ? 1 : 0; continue; }
			++ClientCount;
			for (const FRow& H : Rows) { if (H.bHost && H.Id == R.Id) { MaxDelta = FMath::Max(MaxDelta, FVector::Dist(H.Loc, R.Loc)); } }
		}
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeA GROUPS RESULT: host groups=%d (awake %d), client rows=%d, max host-client distance=%.1f cm"), HostCount, HostAwake, ClientCount, MaxDelta);
	}

	void Spawn(const TArray<FString>& Args)
	{
		UWorld* W = GetHostWorld();
		if (!W) { UE_LOG(LogDemoCo, Warning, TEXT("SpikeA: no host world (start PIE)")); return; }
		Clear();
		const float Length = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 1000.f;
		FVector P = FVector::ZeroVector;
		float Yaw = 0.f;
		if (APlayerController* PC = W->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				P = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 600.f;
				P.Z -= Pawn->GetSimpleCollisionHalfHeight();
				Yaw = Pawn->GetActorRotation().Yaw + 90.f;
			}
		}
		const FRotator Rot(0.f, Yaw, 0.f);
		const FVector Loc = P - Rot.RotateVector(FVector(Length * 0.5f, ASpikeAWall::WallThickness * 0.5f, 0.f));
		const FTransform Xf(Rot, Loc);
		ASpikeAWall* Wall = W->SpawnActorDeferred<ASpikeAWall>(ASpikeAWall::StaticClass(), Xf);
		if (!Wall) { return; }
		Wall->WallLength = Length;
		UGameplayStatics::FinishSpawningActor(Wall, Xf);
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeA: spawned wall length=%.0f"), Length);
	}

	void Hit(const FVector& Local, float Radius, float Damage)
	{
		UWorld* W = GetHostWorld();
		if (!W) { return; }
		for (TActorIterator<ASpikeAWall> It(W); It; ++It) { It->HostHit(Local, Radius, Damage); }
	}

	void Scenario(const FString& Name)
	{
		struct FH { float X, Y, Z, R, D; };
		TArray<FH> Hits;
		if (Name == TEXT("S1")) // single hit
		{
			Hits = { { 500, 15, 100, 50, 60 }, { 500, 15, 100, 50, 60 }, { 500, 15, 100, 50, 60 } };
		}
		else if (Name == TEXT("S2")) // big hit, cascades
		{
			Hits = { { 300, 15, 150, 150, 5000 } };
		}
		else if (Name == TEXT("S3")) // cut the middle slab (x 375..625, upper row) free of the anchors
		{
			Hits = { { 312.5f, 15, 75, 50, 10000 }, { 312.5f, 15, 225, 50, 10000 }, { 687.5f, 15, 75, 50, 10000 },
				{ 687.5f, 15, 225, 50, 10000 }, { 437.5f, 15, 75, 50, 10000 }, { 562.5f, 15, 75, 50, 10000 } };
		}
		else
		{
			UE_LOG(LogDemoCo, Warning, TEXT("SpikeA: unknown scenario %s (S1, S2, S3)"), *Name);
			return;
		}
		for (const FH& H : Hits) { Hit(FVector(H.X, H.Y, H.Z), H.R, H.D); }
		UE_LOG(LogDemoCo, Warning, TEXT("SpikeA: scenario %s sent (%d hits). Run Destruction.DumpHash after about a second."), *Name, Hits.Num());
	}

	template <typename F>
	FAutoConsoleCommand* Make(const TCHAR* Name, const TCHAR* Help, F Fn)
	{
		return new FAutoConsoleCommand(Name, Help, FConsoleCommandWithArgsDelegate::CreateLambda(Fn));
	}

	FAutoConsoleCommand* Cmds[] = {
		Make(TEXT("Destruction.DumpHash"), TEXT("hash, seq and groups of every Spike A wall in every PIE world"), [](const TArray<FString>&) { DumpHash(); }),
		Make(TEXT("DemoCo.SpikeA.Spawn"), TEXT("[length=1000] spawn the wall in front of the host player"), [](const TArray<FString>& A) { Spawn(A); }),
		Make(TEXT("DemoCo.SpikeA.Hit"), TEXT("x y z [radius=50] [damage=100] wall-local cm, host only"), [](const TArray<FString>& A)
		{
			if (A.Num() < 3) { UE_LOG(LogDemoCo, Warning, TEXT("SpikeA.Hit needs x y z")); return; }
			Hit(FVector(FCString::Atof(*A[0]), FCString::Atof(*A[1]), FCString::Atof(*A[2])),
				A.Num() > 3 ? FCString::Atof(*A[3]) : 50.f, A.Num() > 4 ? FCString::Atof(*A[4]) : 100.f);
		}),
		Make(TEXT("DemoCo.SpikeA.Scenario"), TEXT("S1|S2|S3 scripted hits on a 1000 cm wall"), [](const TArray<FString>& A) { Scenario(A.Num() ? A[0] : TEXT("")); }),
		Make(TEXT("DemoCo.SpikeA.Clear"), TEXT("destroy walls (host only)"), [](const TArray<FString>&) { Clear(); }),
		Make(TEXT("DemoCo.SpikeA.Groups"), TEXT("group boxes in every PIE world"), [](const TArray<FString>&) { Groups(); }),
	};
}

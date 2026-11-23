// Spike A: minimal wall model for replication tests. No UObject. Throwaway-ish; the real solver is M2.
// Host calls ApplyHit and sends the returned FBreakEvent. Clients call Apply with it. Hash must match.

#pragma once

#include "CoreMinimal.h"

namespace Destruction
{
	namespace SpikeA
	{
		enum class ENodeState : uint8 { Intact = 0, Split = 1, Destroyed = 2 };

		struct FNode
		{
			FBox Bounds;
			int32 Parent = INDEX_NONE;
			int32 Child[2] = { INDEX_NONE, INDEX_NONE };
			int32 Depth = 0;
			bool IsLeaf() const { return Child[0] == INDEX_NONE; }
		};

		// Connection between two touching leaves.
		struct FEdge
		{
			int32 A = INDEX_NONE;
			int32 B = INDEX_NONE;
			FVector Mid = FVector::ZeroVector;
		};

		struct FGroupEvent
		{
			int32 GroupId = INDEX_NONE;
			TArray<int32> Nodes; // alive pieces that left the anchored structure
		};

		// Everything a client needs to reproduce a host change. Node ids index FWallModel::Nodes.
		struct FBreakEvent
		{
			uint32 Seq = 0;
			TArray<int32> SplitNodes;
			TArray<int32> DestroyedNodes;
			TArray<int32> CutEdges;
			TArray<FGroupEvent> NewGroups;
			bool IsEmpty() const { return SplitNodes.Num() == 0 && DestroyedNodes.Num() == 0 && CutEdges.Num() == 0 && NewGroups.Num() == 0; }
		};

		// Full state for late join.
		struct FSnapshot
		{
			uint32 Seq = 0;
			int32 NextGroupId = 0;
			TArray<uint8> State;
			TArray<int32> GroupId;
			TArray<uint8> CutBytes;
		};

		class FWallModel
		{
		public:
			// Deterministic, no RNG: clients regenerate the same layout from the same parameters.
			// Local space: X along the wall, Y thickness, Z up. Anchors are leaves touching Z = 0.
			void Generate(float Length, float Thickness, float Height, float MaxLeaf = 160.f, float HealthPerMeter = 100.f);

			// Host only. Mutates the model and returns the event (Seq 0 and empty if nothing changed).
			FBreakEvent ApplyHit(const FVector& Center, float Radius, float Damage);
			// Client side. Events must arrive in Seq order.
			void Apply(const FBreakEvent& E);

			// FNV-1a over node state, group ids and cut edges.
			uint32 Hash() const;

			FSnapshot Export() const;
			void Import(const FSnapshot& S);

			bool IsAlive(int32 NodeId) const;
			// True while the leaf is part of the static (anchored) wall: drawn by the intact-wall instances.
			bool IsLeafStatic(int32 Leaf) const { return Owner(Leaf) != INDEX_NONE; }
			int32 NumLeaves() const;
			int32 NumGroups() const { return NextGroupId; }
			uint32 GetSeq() const { return Seq; }

			TArray<FNode> Nodes;
			TArray<FEdge> Edges;
			TArray<int32> Anchors; // leaf ids

		private:
			int32 Subdivide(int32 Id, float MaxLeaf);
			int32 Owner(int32 Leaf) const;
			void DamageRec(int32 Id, const FVector& C, float R, float Dmg, FBreakEvent& E);
			void Hit(int32 Id, const FVector& C, float R, float Dmg, FBreakEvent& E);
			void Break(int32 Id, const FVector& C, float R, float Dmg, FBreakEvent& E);
			void Detach(FBreakEvent& E);
			static float Size(const FBox& B);

			TArray<uint8> State;
			TArray<int32> GroupId;
			TArray<float> Health; // host only, -1 = not created yet
			TBitArray<> Cut;
			TArray<float> AvgSizeAtDepth;
			float HealthPerM = 100.f;
			int32 TargetDepth = 0;
			uint32 Seq = 0;
			int32 NextGroupId = 0;
		};
	}
}

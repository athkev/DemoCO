// Spike A: minimal wall model for replication tests. See header.

#include "Destruction/Solver/SpikeAWallModel.h"

namespace Destruction
{
	namespace SpikeA
	{
		float FWallModel::Size(const FBox& B)
		{
			const FVector S = B.GetSize();
			return FMath::Sqrt(S.X * S.Z);
		}

		int32 FWallModel::Subdivide(int32 Id, float MaxLeaf)
		{
			const FBox B = Nodes[Id].Bounds;
			const FVector Ext = B.GetSize();
			if (FMath::Max(Ext.X, Ext.Z) <= MaxLeaf) { return Id; }
			const bool bX = Ext.X >= Ext.Z;
			const FVector Mid = B.GetCenter();
			FBox Halves[2] = { B, B };
			if (bX) { Halves[0].Max.X = Mid.X; Halves[1].Min.X = Mid.X; }
			else { Halves[0].Max.Z = Mid.Z; Halves[1].Min.Z = Mid.Z; }
			for (int32 k = 0; k < 2; ++k)
			{
				FNode N;
				N.Bounds = Halves[k];
				N.Parent = Id;
				N.Depth = Nodes[Id].Depth + 1;
				const int32 ChildId = Nodes.Add(N);
				Nodes[Id].Child[k] = ChildId;
				Subdivide(ChildId, MaxLeaf);
			}
			return Id;
		}

		void FWallModel::Generate(float Length, float Thickness, float Height, float MaxLeaf, float HealthPerMeter)
		{
			*this = FWallModel();
			HealthPerM = HealthPerMeter;
			FNode Root;
			Root.Bounds = FBox(FVector::ZeroVector, FVector(Length, Thickness, Height));
			Nodes.Add(Root);
			Subdivide(0, MaxLeaf);

			State.Init(static_cast<uint8>(ENodeState::Intact), Nodes.Num());
			GroupId.Init(INDEX_NONE, Nodes.Num());
			Health.Init(-1.f, Nodes.Num());

			int32 MaxDepth = 0;
			for (const FNode& N : Nodes) { MaxDepth = FMath::Max(MaxDepth, N.Depth); }
			TArray<double> Sum;
			TArray<int32> Count;
			Sum.Init(0.0, MaxDepth + 1);
			Count.Init(0, MaxDepth + 1);
			TArray<int32> Leaves;
			for (int32 i = 0; i < Nodes.Num(); ++i)
			{
				Sum[Nodes[i].Depth] += Size(Nodes[i].Bounds);
				Count[Nodes[i].Depth]++;
				if (Nodes[i].IsLeaf()) { Leaves.Add(i); }
			}
			for (int32 d = 0; d <= MaxDepth; ++d) { AvgSizeAtDepth.Add(static_cast<float>(Sum[d] / FMath::Max(1, Count[d]))); }

			constexpr float Tol = 0.1f;
			for (int32 i = 0; i < Leaves.Num(); ++i)
			{
				const FBox& A = Nodes[Leaves[i]].Bounds;
				for (int32 j = i + 1; j < Leaves.Num(); ++j)
				{
					const FBox& B = Nodes[Leaves[j]].Bounds;
					const float LoX = FMath::Max(A.Min.X, B.Min.X), HiX = FMath::Min(A.Max.X, B.Max.X);
					const float LoZ = FMath::Max(A.Min.Z, B.Min.Z), HiZ = FMath::Min(A.Max.Z, B.Max.Z);
					const bool bTouchX = FMath::Abs(A.Max.X - B.Min.X) < Tol || FMath::Abs(B.Max.X - A.Min.X) < Tol;
					const bool bTouchZ = FMath::Abs(A.Max.Z - B.Min.Z) < Tol || FMath::Abs(B.Max.Z - A.Min.Z) < Tol;
					if ((bTouchX && HiZ - LoZ > Tol) || (bTouchZ && HiX - LoX > Tol))
					{
						FEdge E;
						E.A = Leaves[i];
						E.B = Leaves[j];
						E.Mid = FVector((LoX + HiX) * 0.5f, A.GetCenter().Y, (LoZ + HiZ) * 0.5f);
						Edges.Add(E);
					}
				}
				if (A.Min.Z < Tol) { Anchors.Add(Leaves[i]); }
			}
			Cut.Init(false, Edges.Num());
		}

		bool FWallModel::IsAlive(int32 Id) const
		{
			const int32 P = Nodes[Id].Parent;
			return State[Id] == static_cast<uint8>(ENodeState::Intact) && GroupId[Id] < 0
				&& (P == INDEX_NONE || State[P] == static_cast<uint8>(ENodeState::Split));
		}

		int32 FWallModel::NumLeaves() const
		{
			int32 N = 0;
			for (const FNode& Node : Nodes) { N += Node.IsLeaf() ? 1 : 0; }
			return N;
		}

		// The alive piece (static, not in a group) that contains this leaf, or NONE.
		int32 FWallModel::Owner(int32 Leaf) const
		{
			int32 P = Leaf;
			while (Nodes[P].Parent != INDEX_NONE && State[Nodes[P].Parent] != static_cast<uint8>(ENodeState::Split))
			{
				P = Nodes[P].Parent;
			}
			return (State[P] == static_cast<uint8>(ENodeState::Intact) && GroupId[P] < 0) ? P : INDEX_NONE;
		}

		FBreakEvent FWallModel::ApplyHit(const FVector& Center, float Radius, float Damage)
		{
			FBreakEvent E;
			// Smallest depth whose average cell size is at most twice the radius; the finest depth if none.
			TargetDepth = AvgSizeAtDepth.Num() - 1;
			for (int32 d = 0; d < AvgSizeAtDepth.Num(); ++d)
			{
				if (AvgSizeAtDepth[d] <= 2.f * Radius) { TargetDepth = d; break; }
			}
			DamageRec(0, Center, Radius, Damage, E);
			if (E.SplitNodes.Num() == 0 && E.DestroyedNodes.Num() == 0) { return E; }

			// Sever connections inside the damage volume between different alive pieces.
			for (int32 e = 0; e < Edges.Num(); ++e)
			{
				if (Cut[e] || FVector::DistSquared(Edges[e].Mid, Center) > Radius * Radius) { continue; }
				const int32 OA = Owner(Edges[e].A), OB = Owner(Edges[e].B);
				if (OA != INDEX_NONE && OB != INDEX_NONE && OA != OB)
				{
					Cut[e] = true;
					E.CutEdges.Add(e);
				}
			}
			Detach(E);
			E.Seq = ++Seq;
			return E;
		}

		void FWallModel::DamageRec(int32 Id, const FVector& C, float R, float Dmg, FBreakEvent& E)
		{
			if (State[Id] == static_cast<uint8>(ENodeState::Destroyed) || GroupId[Id] >= 0) { return; }
			const FNode& N = Nodes[Id];
			if (!FMath::SphereAABBIntersection(C, static_cast<double>(R) * R, N.Bounds)) { return; }
			if (State[Id] == static_cast<uint8>(ENodeState::Split) || (N.Depth < TargetDepth && !N.IsLeaf()))
			{
				DamageRec(N.Child[0], C, R, Dmg, E);
				DamageRec(N.Child[1], C, R, Dmg, E);
				return;
			}
			Hit(Id, C, R, Dmg, E);
		}

		void FWallModel::Hit(int32 Id, const FVector& C, float R, float Dmg, FBreakEvent& E)
		{
			if (Health[Id] < 0.f) { Health[Id] = HealthPerM * Size(Nodes[Id].Bounds) / 100.f; }
			Health[Id] -= Dmg;
			if (Health[Id] <= 0.f) { Break(Id, C, R, Dmg, E); }
		}

		void FWallModel::Break(int32 Id, const FVector& C, float R, float Dmg, FBreakEvent& E)
		{
			// A latent piece broke: split every still-intact ancestor first, outermost first.
			TArray<int32> Path;
			for (int32 P = Nodes[Id].Parent; P != INDEX_NONE && State[P] == static_cast<uint8>(ENodeState::Intact); P = Nodes[P].Parent)
			{
				Path.Add(P);
			}
			for (int32 i = Path.Num() - 1; i >= 0; --i)
			{
				State[Path[i]] = static_cast<uint8>(ENodeState::Split);
				E.SplitNodes.Add(Path[i]);
			}
			if (Nodes[Id].IsLeaf())
			{
				State[Id] = static_cast<uint8>(ENodeState::Destroyed);
				E.DestroyedNodes.Add(Id);
				return;
			}
			State[Id] = static_cast<uint8>(ENodeState::Split);
			E.SplitNodes.Add(Id);
			// Cascade: the same hit continues into the children it overlaps.
			DamageRec(Nodes[Id].Child[0], C, R, Dmg, E);
			DamageRec(Nodes[Id].Child[1], C, R, Dmg, E);
		}

		// Alive pieces that no longer reach an anchor through uncut connections become groups.
		void FWallModel::Detach(FBreakEvent& E)
		{
			const int32 NN = Nodes.Num();
			TArray<int32> Root;
			Root.SetNumUninitialized(NN);
			for (int32 i = 0; i < NN; ++i) { Root[i] = i; }
			auto Find = [&Root](int32 X)
			{
				while (Root[X] != X) { Root[X] = Root[Root[X]]; X = Root[X]; }
				return X;
			};
			TArray<int32> Own;
			Own.Init(INDEX_NONE, NN);
			TArray<uint8> IsOwner;
			IsOwner.Init(0, NN);
			for (int32 i = 0; i < NN; ++i)
			{
				if (!Nodes[i].IsLeaf()) { continue; }
				Own[i] = Owner(i);
				if (Own[i] != INDEX_NONE) { IsOwner[Own[i]] = 1; }
			}
			for (int32 e = 0; e < Edges.Num(); ++e)
			{
				if (Cut[e]) { continue; }
				const int32 OA = Own[Edges[e].A], OB = Own[Edges[e].B];
				if (OA == INDEX_NONE || OB == INDEX_NONE) { continue; }
				const int32 RA = Find(OA), RB = Find(OB);
				if (RA != RB) { Root[FMath::Max(RA, RB)] = FMath::Min(RA, RB); } // lowest id is the root: deterministic
			}
			TArray<uint8> Anchored;
			Anchored.Init(0, NN);
			for (int32 A : Anchors)
			{
				if (Own[A] != INDEX_NONE) { Anchored[Find(Own[A])] = 1; }
			}
			TMap<int32, TArray<int32>> Comp;
			for (int32 i = 0; i < NN; ++i)
			{
				if (IsOwner[i] && !Anchored[Find(i)]) { Comp.FindOrAdd(Find(i)).Add(i); }
			}
			TArray<int32> Keys;
			Comp.GenerateKeyArray(Keys);
			Keys.Sort();
			for (int32 Key : Keys)
			{
				FGroupEvent G;
				G.GroupId = NextGroupId++;
				G.Nodes = Comp[Key];
				for (int32 N : G.Nodes) { GroupId[N] = G.GroupId; }
				E.NewGroups.Add(MoveTemp(G));
			}
		}

		void FWallModel::Apply(const FBreakEvent& E)
		{
			for (int32 N : E.SplitNodes) { State[N] = static_cast<uint8>(ENodeState::Split); }
			for (int32 N : E.DestroyedNodes) { State[N] = static_cast<uint8>(ENodeState::Destroyed); }
			for (int32 C : E.CutEdges) { Cut[C] = true; }
			for (const FGroupEvent& G : E.NewGroups)
			{
				for (int32 N : G.Nodes) { GroupId[N] = G.GroupId; }
				NextGroupId = FMath::Max(NextGroupId, G.GroupId + 1);
			}
			Seq = E.Seq;
		}

		FSnapshot FWallModel::Export() const
		{
			FSnapshot S;
			S.Seq = Seq;
			S.NextGroupId = NextGroupId;
			S.State = State;
			S.GroupId = GroupId;
			S.CutBytes.SetNumZeroed((Cut.Num() + 7) / 8);
			for (int32 e = 0; e < Cut.Num(); ++e)
			{
				if (Cut[e]) { S.CutBytes[e >> 3] |= static_cast<uint8>(1u << (e & 7)); }
			}
			return S;
		}

		void FWallModel::Import(const FSnapshot& S)
		{
			if (S.State.Num() != State.Num() || S.GroupId.Num() != GroupId.Num() || S.CutBytes.Num() != (Cut.Num() + 7) / 8) { return; }
			Seq = S.Seq;
			NextGroupId = S.NextGroupId;
			State = S.State;
			GroupId = S.GroupId;
			for (int32 e = 0; e < Cut.Num(); ++e) { Cut[e] = (S.CutBytes[e >> 3] >> (e & 7)) & 1; }
		}

		uint32 FWallModel::Hash() const
		{
			uint32 H = 2166136261u;
			auto Mix = [&H](uint32 V) { H ^= V; H *= 16777619u; };
			for (uint8 S : State) { Mix(S); }
			for (int32 G : GroupId) { Mix(static_cast<uint32>(G)); }
			for (int32 e = 0; e < Cut.Num(); ++e) { Mix(Cut[e] ? 1u : 0u); }
			return H;
		}
	}
}

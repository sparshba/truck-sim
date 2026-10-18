#include "SimRoadNetwork.h"
#include "SimRoad.h"
#include "Components/SplineComponent.h"
#include "EngineUtils.h"

namespace
{
	// cm/s from km/h
	float ToCmPerSec(float Kmh) { return FMath::Max(Kmh, 5.f) / 0.036f; }

	// fastest possible speed, keeps the A* heuristic admissible
	constexpr float MaxSpeedCmPerSec = 130.f / 0.036f;

	// spacing of points in the route polyline
	constexpr float PointSpacing = 1000.f;
}

void USimRoadNetwork::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Rebuild();
}

void USimRoadNetwork::Rebuild()
{
	Roads.Reset();
	Adjacency.Reset();

	for (TActorIterator<ASimRoad> It(GetWorld()); It; ++It)
	{
		ASimRoad* Road = *It;
		if (!Road->StartNode || !Road->EndNode) { continue; } // unconnected roads are visual only
		Roads.Add(Road);
		Adjacency.FindOrAdd(Road->StartNode).Add({ Road, false });
		if (!Road->bOneWay)
		{
			Adjacency.FindOrAdd(Road->EndNode).Add({ Road, true });
		}
	}
}

void USimRoadNetwork::GetExits(const ASimRoadNode* Node, TArray<TPair<ASimRoad*, bool>>& OutExits) const
{
	if (const TArray<TPair<ASimRoad*, bool>>* Found = Adjacency.Find(Node))
	{
		OutExits = *Found;
	}
	else
	{
		OutExits.Reset();
	}
}

ASimRoad* USimRoadNetwork::FindNearestRoad(const FVector& Location, float& OutDistanceAlong, float& OutGap) const
{
	ASimRoad* Best = nullptr;
	OutGap = TNumericLimits<float>::Max();
	OutDistanceAlong = 0.f;
	for (ASimRoad* Road : Roads)
	{
		const float D = Road->GetDistanceClosestTo(Location);
		const FVector P = Road->GetSpline()->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		const float Gap = FVector::Dist(P, Location);
		if (Gap < OutGap)
		{
			OutGap = Gap;
			OutDistanceAlong = D;
			Best = Road;
		}
	}
	return Best;
}

FSimRoute USimRoadNetwork::FindRoute(const FVector& From, const FVector& To) const
{
	FSimRoute Route;

	float D0, D1, Gap;
	ASimRoad* StartRoad = FindNearestRoad(From, D0, Gap);
	ASimRoad* GoalRoad = FindNearestRoad(To, D1, Gap);
	if (!StartRoad || !GoalRoad) { return Route; }

	auto LegTime = [](const FSimRouteLeg& L)
	{
		return FMath::Abs(L.ToDistance - L.FromDistance) / ToCmPerSec(L.Road->SpeedLimitKmh);
	};

	// legs from the start position onto the graph (spline distance -> travel distance)
	TArray<TPair<const ASimRoadNode*, FSimRouteLeg>> StartLegs;
	{
		const float Len = StartRoad->GetLength();
		StartLegs.Add({ StartRoad->EndNode.Get(), FSimRouteLeg{ StartRoad, false, D0, Len } });
		if (!StartRoad->bOneWay)
		{
			StartLegs.Add({ StartRoad->StartNode.Get(), FSimRouteLeg{ StartRoad, true, Len - D0, Len } });
		}
	}

	// legs from a node onto the goal position
	TMap<const ASimRoadNode*, FSimRouteLeg> GoalLegs;
	{
		const float Len = GoalRoad->GetLength();
		GoalLegs.Add(GoalRoad->StartNode, FSimRouteLeg{ GoalRoad, false, 0.f, D1 });
		if (!GoalRoad->bOneWay)
		{
			GoalLegs.Add(GoalRoad->EndNode, FSimRouteLeg{ GoalRoad, true, 0.f, Len - D1 });
		}
	}

	// candidate: start and goal on the same road, drivable directly
	float BestDirect = TNumericLimits<float>::Max();
	FSimRouteLeg DirectLeg;
	if (StartRoad == GoalRoad)
	{
		const float Len = StartRoad->GetLength();
		if (D1 >= D0) { DirectLeg = { StartRoad, false, D0, D1 }; BestDirect = LegTime(DirectLeg); }
		else if (!StartRoad->bOneWay) { DirectLeg = { StartRoad, true, Len - D0, Len - D1 }; BestDirect = LegTime(DirectLeg); }
	}

	// ---- A* over nodes ----
	struct FOpen { const ASimRoadNode* Node; float F; };
	TArray<FOpen> Open;
	TMap<const ASimRoadNode*, float> G;
	TMap<const ASimRoadNode*, TPair<const ASimRoadNode*, FSimRouteLeg>> CameFrom; // prev node (null = start)
	auto Heur = [&To](const ASimRoadNode* N) { return FVector::Dist(N->GetActorLocation(), To) / MaxSpeedCmPerSec; };
	auto Pred = [](const FOpen& A, const FOpen& B) { return A.F < B.F; };

	for (const auto& SL : StartLegs)
	{
		const float Cost = LegTime(SL.Value);
		float* Existing = G.Find(SL.Key);
		if (!Existing || Cost < *Existing)
		{
			G.Add(SL.Key, Cost);
			CameFrom.Add(SL.Key, { nullptr, SL.Value });
			Open.HeapPush({ SL.Key, Cost + Heur(SL.Key) }, Pred);
		}
	}

	float BestTotal = BestDirect;
	const ASimRoadNode* BestGoalNode = nullptr;

	while (Open.Num() > 0)
	{
		FOpen Cur;
		Open.HeapPop(Cur, Pred);
		if (Cur.F >= BestTotal) { break; } // nothing better left
		const float CurG = G.FindChecked(Cur.Node);

		if (const FSimRouteLeg* GL = GoalLegs.Find(Cur.Node))
		{
			const float Total = CurG + LegTime(*GL);
			if (Total < BestTotal) { BestTotal = Total; BestGoalNode = Cur.Node; }
		}

		if (const TArray<TPair<ASimRoad*, bool>>* Exits = Adjacency.Find(Cur.Node))
		{
			for (const TPair<ASimRoad*, bool>& Exit : *Exits)
			{
				ASimRoad* Road = Exit.Key;
				const FSimRouteLeg Leg{ Road, Exit.Value, 0.f, Road->GetLength() };
				const ASimRoadNode* Next = Exit.Value ? Road->StartNode.Get() : Road->EndNode.Get();
				const float NewG = CurG + LegTime(Leg);
				float* Old = G.Find(Next);
				if (!Old || NewG < *Old)
				{
					G.Add(Next, NewG);
					CameFrom.Add(Next, { Cur.Node, Leg });
					Open.HeapPush({ Next, NewG + Heur(Next) }, Pred);
				}
			}
		}
	}

	// ---- rebuild ----
	if (BestGoalNode)
	{
		Route.Legs.Add(GoalLegs.FindChecked(BestGoalNode));
		const ASimRoadNode* N = BestGoalNode;
		while (N)
		{
			const auto& Step = CameFrom.FindChecked(N);
			Route.Legs.Insert(Step.Value, 0);
			N = Step.Key;
		}
	}
	else if (BestDirect < TNumericLimits<float>::Max())
	{
		Route.Legs.Add(DirectLeg);
	}
	else
	{
		return Route; // unreachable
	}

	Route.EtaSeconds = 0.f;
	for (const FSimRouteLeg& Leg : Route.Legs)
	{
		Route.LengthCm += FMath::Abs(Leg.ToDistance - Leg.FromDistance);
		Route.EtaSeconds += LegTime(Leg);
		AppendLegPoints(Leg, Route.Points);
	}
	return Route;
}

void USimRoadNetwork::AppendLegPoints(const FSimRouteLeg& Leg, TArray<FVector>& OutPoints) const
{
	// GPS line follows the rightmost lane of travel
	const float Len = FMath::Abs(Leg.ToDistance - Leg.FromDistance);
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Len / PointSpacing));
	for (int32 i = 0; i <= Steps; ++i)
	{
		const float D = FMath::Lerp(Leg.FromDistance, Leg.ToDistance, (float)i / Steps);
		OutPoints.Add(Leg.Road->GetLanePoint(0, Leg.bReverse, D));
	}
}

TArray<ASimRoadNode*> USimRoadNetwork::GetCities() const
{
	TArray<ASimRoadNode*> Out;
	for (const auto& Pair : Adjacency)
	{
		ASimRoadNode* Node = const_cast<ASimRoadNode*>(Pair.Key);
		if (Node && !Node->CityName.IsEmpty()) { Out.AddUnique(Node); }
	}
	// dead-end cities on one-way roads only appear as road ends
	for (ASimRoad* Road : Roads)
	{
		if (Road->EndNode && !Road->EndNode->CityName.IsEmpty()) { Out.AddUnique(Road->EndNode); }
	}
	return Out;
}

TArray<FVector> USimRoadNetwork::GetRoadPolyline(ASimRoad* Road, float Spacing) const
{
	TArray<FVector> Out;
	if (!Road) { return Out; }
	const float Len = Road->GetLength();
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Len / FMath::Max(Spacing, 100.f)));
	for (int32 i = 0; i <= Steps; ++i)
	{
		Out.Add(Road->GetSpline()->GetLocationAtDistanceAlongSpline(Len * i / Steps, ESplineCoordinateSpace::World));
	}
	return Out;
}

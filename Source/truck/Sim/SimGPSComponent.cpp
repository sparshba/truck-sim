#include "SimGPSComponent.h"
#include "SimRoad.h"
#include "Engine/World.h"

USimGPSComponent::USimGPSComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

static USimRoadNetwork* GetNet(const UActorComponent* C)
{
	return C->GetWorld() ? C->GetWorld()->GetSubsystem<USimRoadNetwork>() : nullptr;
}

bool USimGPSComponent::SetDestination(const FVector& Location)
{
	USimRoadNetwork* Net = GetNet(this);
	if (!Net) { return false; }

	Destination = Location;
	bHasDestination = true;
	Route = Net->FindRoute(GetOwner()->GetActorLocation(), Destination);
	ClosestPoint = 0;
	UpdateProgress();
	return Route.IsValid();
}

void USimGPSComponent::ClearDestination()
{
	bHasDestination = false;
	Route = FSimRoute();
	NextTurn = ESimTurn::None;
	RemainingCm = 0.f;
}

float USimGPSComponent::GetEtaMinutes() const
{
	if (!Route.IsValid() || Route.LengthCm <= 0.f) { return 0.f; }
	return Route.EtaSeconds * (RemainingCm / Route.LengthCm) / 60.f;
}

TArray<FVector> USimGPSComponent::GetRemainingPoints() const
{
	TArray<FVector> Out;
	if (Route.Points.IsValidIndex(ClosestPoint))
	{
		Out.Append(&Route.Points[ClosestPoint], Route.Points.Num() - ClosestPoint);
	}
	return Out;
}

void USimGPSComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Accum += DeltaTime;
	if (Accum < UpdateInterval) { return; }
	Accum = 0.f;

	// speed limit of road under us, even without a destination
	if (USimRoadNetwork* Net = GetNet(this))
	{
		float Along, Gap;
		ASimRoad* Road = Net->FindNearestRoad(GetOwner()->GetActorLocation(), Along, Gap);
		CurrentSpeedLimitKmh = (Road && Gap < 1000.f) ? Road->SpeedLimitKmh : 0.f;
	}

	if (bHasDestination) { UpdateProgress(); }
}

void USimGPSComponent::UpdateProgress()
{
	if (!Route.IsValid() || Route.Points.Num() < 2) { return; }
	const FVector Pos = GetOwner()->GetActorLocation();

	// search forward from last known point only (cheap, and avoids snapping backwards)
	float BestDist = TNumericLimits<float>::Max();
	const int32 SearchEnd = FMath::Min(Route.Points.Num(), ClosestPoint + 40);
	for (int32 i = ClosestPoint; i < SearchEnd; ++i)
	{
		const float D = FVector::DistSquared(Pos, Route.Points[i]);
		if (D < BestDist) { BestDist = D; ClosestPoint = i; }
	}
	BestDist = FMath::Sqrt(BestDist);

	if (FVector::Dist(Pos, Destination) < ArriveDistance || ClosestPoint >= Route.Points.Num() - 1)
	{
		NextTurn = ESimTurn::Arrive;
		bHasDestination = false;
		OnArrived.Broadcast();
		return;
	}

	if (BestDist > OffRouteDistance)
	{
		// driver missed a turn: re-route from here
		if (USimRoadNetwork* Net = GetNet(this))
		{
			Route = Net->FindRoute(Pos, Destination);
			ClosestPoint = 0;
			OnRerouted.Broadcast();
		}
		if (!Route.IsValid()) { return; }
	}

	RemainingCm = 0.f;
	for (int32 i = ClosestPoint; i + 1 < Route.Points.Num(); ++i)
	{
		RemainingCm += FVector::Dist(Route.Points[i], Route.Points[i + 1]);
	}

	ComputeNextTurn();
}

void USimGPSComponent::ComputeNextTurn()
{
	// walk ahead and find the first spot where heading changes noticeably
	const TArray<FVector>& P = Route.Points;
	float Dist = 0.f;
	for (int32 i = ClosestPoint + 1; i + 1 < P.Num(); ++i)
	{
		Dist += FVector::Dist(P[i - 1], P[i]);
		const FVector A = (P[i] - P[i - 1]).GetSafeNormal2D();
		const FVector B = (P[i + 1] - P[i]).GetSafeNormal2D();
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(A, B).Z, FVector::DotProduct(A, B)));
		if (FMath::Abs(Angle) > 150.f) { NextTurn = ESimTurn::UTurn; NextTurnMetres = Dist / 100.f; return; }
		if (Angle > 30.f)  { NextTurn = ESimTurn::Right; NextTurnMetres = Dist / 100.f; return; }
		if (Angle < -30.f) { NextTurn = ESimTurn::Left;  NextTurnMetres = Dist / 100.f; return; }
	}
	NextTurn = ESimTurn::Straight;
	NextTurnMetres = RemainingCm / 100.f;
}

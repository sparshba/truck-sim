#include "SimTrafficLight.h"
#include "SimRoad.h"
#include "SimRoadNetwork.h"
#include "SimPoliceSubsystem.h"
#include "SimTruckPawn.h"
#include "Components/SplineComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float JunctionRadius = 1500.f; // cm, the "box" of the junction
}

ASimTrafficLight::ASimTrafficLight()
{
#if WITH_EDITORONLY_DATA
	// GPS/jobs/traffic need the whole network: never stream this actor out
	bIsSpatiallyLoaded = false;
#endif
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASimTrafficLight::BeginPlay()
{
	Super::BeginPlay();
	Incoming.Reset();
	if (!Junction) { return; }

	// incoming = roads whose travel direction ends at this node
	if (const USimRoadNetwork* Net = GetWorld()->GetSubsystem<USimRoadNetwork>())
	{
		for (ASimRoad* Road : Net->GetRoads())
		{
			const bool bArrivesForward = Road->EndNode == Junction;
			const bool bArrivesReverse = Road->StartNode == Junction && !Road->bOneWay;
			if (bArrivesForward || bArrivesReverse) { Incoming.AddUnique(Road); }
		}
	}
	// stagger so neighbouring junctions are not in sync
	PhaseTime = FMath::FRandRange(0.f, GreenTime);
}

void ASimTrafficLight::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Incoming.Num() < 2) { return; } // nothing to control

	PhaseTime += DeltaTime;
	if (PhaseTime >= GreenTime + AmberTime + ClearTime)
	{
		PhaseTime = 0.f;
		Phase = (Phase + 1) % Incoming.Num();
		OnPhaseChanged(Phase);
	}
	CheckPlayerRedLight();
}

ESimLightState ASimTrafficLight::GetStateFor(const ASimRoad* Road) const
{
	if (Incoming.Num() < 2) { return ESimLightState::Green; }
	const int32 Index = Incoming.IndexOfByKey(Road);
	if (Index != Phase) { return ESimLightState::Red; }
	if (PhaseTime < GreenTime) { return ESimLightState::Green; }
	if (PhaseTime < GreenTime + AmberTime) { return ESimLightState::Amber; }
	return ESimLightState::Red;
}

void ASimTrafficLight::CheckPlayerRedLight()
{
	ASimTruckPawn* Truck = Cast<ASimTruckPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Truck || !Junction) { return; }

	const FVector Node = Junction->GetActorLocation();
	const bool bInside = FVector::Dist2D(Truck->GetActorLocation(), Node) < JunctionRadius;

	// fine on entering the junction box from a road that is red
	if (bInside && !bPlayerInside && FMath::Abs(Truck->GetSpeedKmh()) > 5.f)
	{
		const FVector Back = Truck->GetActorLocation() - Truck->GetVelocity().GetSafeNormal() * JunctionRadius * 1.5f;
		float Along, Gap;
		if (const USimRoadNetwork* Net = GetWorld()->GetSubsystem<USimRoadNetwork>())
		{
			const ASimRoad* From = Net->FindNearestRoad(Back, Along, Gap);
			if (From && Incoming.Contains(From) && GetStateFor(From) == ESimLightState::Red)
			{
				if (USimPoliceSubsystem* Police = USimPoliceSubsystem::Get(this)) { Police->Fine(ESimOffence::RedLight); }
			}
		}
	}
	bPlayerInside = bInside;
}

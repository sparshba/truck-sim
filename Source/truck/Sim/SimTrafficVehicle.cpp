#include "SimTrafficVehicle.h"
#include "SimRoad.h"
#include "SimRoadNetwork.h"
#include "SimTrafficLight.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"

namespace
{
	constexpr float HalfLength = 225.f; // 4.5 m car
	constexpr float RideHeight = 75.f;
}

ASimTrafficVehicle::ASimTrafficVehicle()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	RootComponent = Collision;
	Collision->SetBoxExtent(FVector(HalfLength, 90.f, 75.f));
	Collision->SetCollisionProfileName(TEXT("Vehicle"));
	Collision->SetSimulatePhysics(false);
	Collision->SetMobility(EComponentMobility::Movable);

	// placeholder body: a box the size of a car. Swap the mesh in a Blueprint child.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Collision);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Body->SetStaticMesh(Cube.Object);
		Body->SetRelativeScale3D(FVector(4.5f, 1.8f, 1.5f));
	}
}

void ASimTrafficVehicle::PlaceOnRoad(ASimRoad* Road, bool bInReverse, int32 InLane, float InDistance)
{
	CurrentRoad = Road;
	bReverse = bInReverse;
	Lane = InLane;
	Distance = InDistance;
	SpeedFactor = FMath::FRandRange(SpeedFactorMin, SpeedFactorMax);
	Speed = GetDesiredSpeed() * 0.8f;

	const FVector P = Road->GetLanePoint(Lane, bReverse, Distance) + FVector(0, 0, RideHeight);
	SetActorLocationAndRotation(P, Road->GetLaneDirection(bReverse, Distance).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorTickEnabled(true);
}

void ASimTrafficVehicle::Park()
{
	CurrentRoad = nullptr;
	Speed = 0.f;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
}

float ASimTrafficVehicle::GetDesiredSpeed() const
{
	return CurrentRoad ? CurrentRoad->SpeedLimitKmh / 0.036f * SpeedFactor : 0.f;
}

float ASimTrafficVehicle::DistanceToObstacle() const
{
	// sweep ahead along the current heading for anything (player truck, trailers, cars)
	const float Look = FMath::Max(MinGap * 2.f, Speed * TimeGap * 2.5f);
	const FVector Fwd = GetActorForwardVector();
	const FVector Start = GetActorLocation() + Fwd * (HalfLength + 30.f);
	const FVector End = Start + Fwd * Look;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TrafficLook), false, this);
	const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(10.f, 80.f, 60.f));
	if (GetWorld()->SweepSingleByChannel(Hit, Start, End, GetActorQuat(), ECC_Vehicle, Shape, Params))
	{
		return Hit.Distance;
	}
	return TNumericLimits<float>::Max();
}

float ASimTrafficVehicle::DistanceToStopLine() const
{
	// stop before the junction box if the light for our road is red/amber
	const ASimRoadNode* EndNode = bReverse ? CurrentRoad->StartNode.Get() : CurrentRoad->EndNode.Get();
	for (TActorIterator<ASimTrafficLight> It(GetWorld()); It; ++It)
	{
		if (It->Junction != EndNode) { continue; }
		const ESimLightState State = It->GetStateFor(CurrentRoad);
		const float ToEnd = CurrentRoad->GetLength() - Distance - 1500.f; // junction radius
		if (State == ESimLightState::Red || (State == ESimLightState::Amber && ToEnd > Speed * 2.f))
		{
			return FMath::Max(0.f, ToEnd);
		}
	}
	return TNumericLimits<float>::Max();
}

void ASimTrafficVehicle::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!CurrentRoad) { return; }

	// target speed: cruise, but brake for obstacles and red lights
	const float Desired = GetDesiredSpeed();
	const float Obstacle = FMath::Min(DistanceToObstacle(), DistanceToStopLine());
	const float SafeGap = FMath::Max(MinGap, Speed * TimeGap);

	float Target = Desired;
	if (Obstacle < SafeGap * 2.f)
	{
		// v^2 = 2ad -> speed we can still stop from within the space left
		const float Room = FMath::Max(0.f, Obstacle - MinGap * 0.5f);
		Target = FMath::Min(Desired, FMath::Sqrt(2.f * Deceleration * Room));
	}

	const bool bBraking = Target < Speed - 10.f;
	Speed = bBraking
		? FMath::Max(Target, Speed - Deceleration * 1.5f * DeltaTime)
		: FMath::Min(Target, Speed + Acceleration * DeltaTime);
	if (bBraking != bWasBraking) { bWasBraking = bBraking; OnBraking(bBraking); }

	Distance += Speed * DeltaTime;
	if (Distance >= CurrentRoad->GetLength())
	{
		const float Over = Distance - CurrentRoad->GetLength();
		ChooseNextRoad();
		if (!CurrentRoad) { Park(); return; }
		Distance = Over;
	}

	const FVector P = CurrentRoad->GetLanePoint(Lane, bReverse, Distance) + FVector(0, 0, RideHeight);
	const FRotator R = CurrentRoad->GetLaneDirection(bReverse, Distance).Rotation();
	// smooth the corner snap at junctions
	SetActorLocationAndRotation(P, FMath::RInterpTo(GetActorRotation(), R, DeltaTime, 6.f), false, nullptr, ETeleportType::None);
}

void ASimTrafficVehicle::ChooseNextRoad()
{
	const USimRoadNetwork* Net = GetWorld()->GetSubsystem<USimRoadNetwork>();
	const ASimRoadNode* Node = bReverse ? CurrentRoad->StartNode.Get() : CurrentRoad->EndNode.Get();
	if (!Net || !Node) { CurrentRoad = nullptr; return; }

	TArray<TPair<ASimRoad*, bool>> Exits;
	Net->GetExits(Node, Exits);
	// no U-turns unless it's a dead end
	if (Exits.Num() > 1) { Exits.RemoveAll([this](const TPair<ASimRoad*, bool>& E) { return E.Key == CurrentRoad; }); }
	if (Exits.Num() == 0) { CurrentRoad = nullptr; return; }

	const TPair<ASimRoad*, bool>& Pick = Exits[FMath::RandRange(0, Exits.Num() - 1)];
	CurrentRoad = Pick.Key;
	bReverse = Pick.Value;
	Lane = FMath::Min(Lane, CurrentRoad->LanesPerDirection - 1);
}

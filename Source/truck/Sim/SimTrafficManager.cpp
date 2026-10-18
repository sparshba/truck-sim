#include "SimTrafficManager.h"
#include "SimTrafficVehicle.h"
#include "SimRoad.h"
#include "SimRoadNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "SimUserSettings.h"

ASimTrafficManager::ASimTrafficManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // pool upkeep doesn't need every frame
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	VehicleClasses.Add(ASimTrafficVehicle::StaticClass());
}

void ASimTrafficManager::BeginPlay()
{
	Super::BeginPlay();
	if (const USimUserSettings* S = USimUserSettings::Get()) { SetDensity(S->TrafficDensity); }

	// create the whole pool up front, parked
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < MaxVehicles; ++i)
	{
		TSubclassOf<ASimTrafficVehicle> Cls = VehicleClasses.Num() ? VehicleClasses[FMath::RandRange(0, VehicleClasses.Num() - 1)] : nullptr;
		if (!Cls) { Cls = ASimTrafficVehicle::StaticClass(); }
		ASimTrafficVehicle* Car = GetWorld()->SpawnActor<ASimTrafficVehicle>(Cls, FTransform(FVector(0, 0, -100000.f)), Params);
		if (Car) { Car->Park(); Pool.Add(Car); }
	}
}

void ASimTrafficManager::SetDensity(float Fraction)
{
	Density = FMath::Clamp(Fraction, 0.f, 1.f);
}

void ASimTrafficManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) { return; }
	const FVector PlayerLoc = Player->GetActorLocation();

	int32 Active = 0;
	for (ASimTrafficVehicle* Car : Pool)
	{
		if (!Car) { continue; }
		if (Car->IsActive() && FVector::Dist(Car->GetActorLocation(), PlayerLoc) > DespawnDistance) { Car->Park(); }
		if (Car->IsActive()) { ++Active; }
	}

	// spawn at most a couple per update to avoid hitches
	const int32 Wanted = FMath::RoundToInt(Pool.Num() * Density);
	int32 Budget = 2;
	for (ASimTrafficVehicle* Car : Pool)
	{
		if (Active >= Wanted || Budget <= 0) { break; }
		if (Car && !Car->IsActive() && TrySpawnOne(PlayerLoc, Car)) { ++Active; --Budget; }
	}
}

bool ASimTrafficManager::TrySpawnOne(const FVector& PlayerLoc, ASimTrafficVehicle* Car)
{
	const USimRoadNetwork* Net = GetWorld()->GetSubsystem<USimRoadNetwork>();
	if (!Net || Net->GetRoads().Num() == 0) { return false; }

	// a few random tries: pick a road + spot in the spawn ring, away from other cars
	for (int32 Try = 0; Try < 6; ++Try)
	{
		ASimRoad* Road = Net->GetRoads()[FMath::RandRange(0, Net->GetRoads().Num() - 1)];
		const bool bRev = !Road->bOneWay && FMath::RandBool();
		const int32 Lane = FMath::RandRange(0, Road->LanesPerDirection - 1);
		const float Dist = FMath::FRandRange(0.f, Road->GetLength());
		const FVector P = Road->GetLanePoint(Lane, bRev, Dist);

		const float ToPlayer = FVector::Dist(P, PlayerLoc);
		if (ToPlayer < SpawnMinDistance || ToPlayer > SpawnMaxDistance) { continue; }

		bool bClear = true;
		for (const ASimTrafficVehicle* Other : Pool)
		{
			if (Other && Other->IsActive() && FVector::Dist(Other->GetActorLocation(), P) < SpawnSpacing) { bClear = false; break; }
		}
		if (!bClear) { continue; }

		Car->PlaceOnRoad(Road, bRev, Lane, Dist);
		return true;
	}
	return false;
}

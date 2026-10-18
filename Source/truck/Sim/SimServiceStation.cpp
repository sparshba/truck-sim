#include "SimServiceStation.h"
#include "SimTruckPawn.h"
#include "SimTruckStateComponent.h"
#include "SimTimeSubsystem.h"
#include "SimGameInstance.h"
#include "Components/BoxComponent.h"

ASimServiceStation::ASimServiceStation()
{
#if WITH_EDITORONLY_DATA
	// GPS/jobs/traffic need the whole network: never stream this actor out
	bIsSpatiallyLoaded = false;
#endif
	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	RootComponent = Zone;
	Zone->SetBoxExtent(FVector(1500.f, 800.f, 400.f));
	Zone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Zone->ShapeColor = FColor::Cyan;
}

void ASimServiceStation::BeginPlay()
{
	Super::BeginPlay();
	Zone->OnComponentBeginOverlap.AddDynamic(this, &ASimServiceStation::OnBegin);
	Zone->OnComponentEndOverlap.AddDynamic(this, &ASimServiceStation::OnEnd);
}

static USimTruckStateComponent* StateOf(const ASimTruckPawn* Truck)
{
	return Truck ? Truck->FindComponentByClass<USimTruckStateComponent>() : nullptr;
}

bool ASimServiceStation::IsTruckReady(const ASimTruckPawn* Truck) const
{
	return Truck && Zone->IsOverlappingActor(Truck) && FMath::Abs(Truck->GetSpeedKmh()) < 2.f;
}

int32 ASimServiceStation::GetFuelCost(const ASimTruckPawn* Truck) const
{
	const USimTruckStateComponent* S = StateOf(Truck);
	return S ? FMath::CeilToInt((S->FuelCapacity - S->Fuel) * FuelPricePerLitre) : 0;
}

int32 ASimServiceStation::GetRepairCost(const ASimTruckPawn* Truck) const
{
	const USimTruckStateComponent* S = StateOf(Truck);
	if (!S) { return 0; }
	float Sum = 0.f;
	for (uint8 i = 0; i <= (uint8)ESimTruckPart::Wheels; ++i) { Sum += S->GetDamage((ESimTruckPart)i); }
	return FMath::CeilToInt(Sum * RepairCostPerPart);
}

float ASimServiceStation::Refuel(ASimTruckPawn* Truck)
{
	USimTruckStateComponent* S = StateOf(Truck);
	USimGameInstance* GI = USimGameInstance::Get(this);
	if (!bHasFuel || !S || !GI || !IsTruckReady(Truck)) { return 0.f; }

	const float Affordable = GI->GetMoney() / FuelPricePerLitre;
	const float Litres = FMath::Min(S->FuelCapacity - S->Fuel, Affordable);
	if (Litres <= 0.f) { return 0.f; }
	GI->AddMoney(-FMath::CeilToInt(Litres * FuelPricePerLitre));
	return S->AddFuel(Litres);
}

bool ASimServiceStation::Repair(ASimTruckPawn* Truck)
{
	USimTruckStateComponent* S = StateOf(Truck);
	USimGameInstance* GI = USimGameInstance::Get(this);
	if (!bHasRepair || !S || !GI || !IsTruckReady(Truck)) { return false; }
	if (!GI->AddMoney(-GetRepairCost(Truck))) { return false; }
	S->RepairAll();
	return true;
}

bool ASimServiceStation::Sleep(ASimTruckPawn* Truck)
{
	USimTruckStateComponent* S = StateOf(Truck);
	if (!bHasSleep || !S || !IsTruckReady(Truck)) { return false; }
	if (USimTimeSubsystem* Time = USimTimeSubsystem::Get(this)) { Time->AdvanceMinutes(SleepMinutes); }
	S->Sleep();
	if (USimGameInstance* GI = USimGameInstance::Get(this))
	{
		S->WriteToSave();
		GI->SaveCareer(); // sleeping is a natural save point
	}
	return true;
}

void ASimServiceStation::OnBegin(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (Other && Other->IsA<ASimTruckPawn>()) { OnTruckPresence.Broadcast(this, true); }
}

void ASimServiceStation::OnEnd(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32)
{
	if (Other && Other->IsA<ASimTruckPawn>()) { OnTruckPresence.Broadcast(this, false); }
}

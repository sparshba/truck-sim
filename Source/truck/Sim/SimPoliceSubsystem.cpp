#include "SimPoliceSubsystem.h"
#include "SimTruckPawn.h"
#include "SimTrailer.h"
#include "SimGPSComponent.h"
#include "SimTruckStateComponent.h"
#include "SimTimeSubsystem.h"
#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "WheeledVehiclePawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "SimUserSettings.h"

USimPoliceSubsystem::USimPoliceSubsystem()
{
	FineAmounts.Add(ESimOffence::Speeding, 400);
	FineAmounts.Add(ESimOffence::NoLightsAtNight, 250);
	FineAmounts.Add(ESimOffence::Collision, 600);
	FineAmounts.Add(ESimOffence::RedLight, 500);
	FineAmounts.Add(ESimOffence::DrivingTired, 700);
}

USimPoliceSubsystem* USimPoliceSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USimPoliceSubsystem>() : nullptr;
}

void USimPoliceSubsystem::Fine(ESimOffence Offence)
{
	if (!bEnabled) { return; }
	if (const USimUserSettings* S = USimUserSettings::Get()) { if (!S->bFinesEnabled) { return; } }
	const float Now = GetWorld()->GetTimeSeconds();
	if (const float* Last = LastFineTime.Find(Offence))
	{
		if (Now - *Last < Cooldown) { return; }
	}
	LastFineTime.Add(Offence, Now);

	const int32 Amount = FineAmounts.FindRef(Offence);
	if (USimGameInstance* GI = USimGameInstance::Get(this))
	{
		// fines can't push you below zero (bank loans arrive in M6)
		GI->AddMoney(-FMath::Min<int64>(Amount, GI->GetMoney()));
		if (USimSaveGame* Save = GI->GetSave()) { Save->FinesPaid += Amount; }
	}
	OnFined.Broadcast(Offence, Amount);
}

void USimPoliceSubsystem::Tick(float DeltaTime)
{
	if (!bEnabled || !GetWorld() || !GetWorld()->IsGameWorld()) { return; }

	ASimTruckPawn* Truck = Cast<ASimTruckPawn>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
	if (!Truck) { return; }

	if (BoundTruck.Get() != Truck)
	{
		Truck->GetMesh()->OnComponentHit.AddUniqueDynamic(this, &USimPoliceSubsystem::HandleTruckHit);
		BoundTruck = Truck;
	}

	const float Speed = FMath::Abs(Truck->GetSpeedKmh());

	// speeding
	const USimGPSComponent* GPS = Truck->GetGPS();
	const float Limit = GPS ? GPS->CurrentSpeedLimitKmh : 0.f;
	if (Limit > 0.f && Speed > Limit + SpeedTolerance)
	{
		SpeedingFor += DeltaTime;
		if (SpeedingFor > SpeedingGrace) { Fine(ESimOffence::Speeding); SpeedingFor = 0.f; }
	}
	else
	{
		SpeedingFor = 0.f;
	}

	// driving at night without low/high beam
	const USimTimeSubsystem* Time = USimTimeSubsystem::Get(this);
	if (Time && Time->IsNight() && Speed > 10.f && Truck->Headlights < ESimHeadlights::LowBeam)
	{
		Fine(ESimOffence::NoLightsAtNight);
	}

	// over the hours limit
	const USimTruckStateComponent* State = Truck->FindComponentByClass<USimTruckStateComponent>();
	if (State && State->GetFatigue() > 1.1f && Speed > 10.f)
	{
		Fine(ESimOffence::DrivingTired);
	}
}

void USimPoliceSubsystem::HandleTruckHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// only crashes into other vehicles count (not our own trailer)
	ASimTruckPawn* Truck = BoundTruck.Get();
	if (!Truck || !OtherActor || OtherActor == Truck->GetTrailer() || OtherActor->IsA<ASimTrailer>()) { return; }
	if (OtherActor->IsA<AWheeledVehiclePawn>() && NormalImpulse.Size() > 2.0e6f)
	{
		Fine(ESimOffence::Collision);
	}
}

#include "SimTrailer.h"
#include "SimTruckWheels.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"

ASimTrailer::ASimTrailer()
{
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	AutoPossessAI = EAutoPossessAI::Disabled;

	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetCollisionProfileName(FName("Vehicle"));
	GetMesh()->SetNotifyRigidBodyCollision(true); // needed for NotifyHit

	UChaosWheeledVehicleMovementComponent* Move = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	Move->ChassisHeight = 150.f;
	Move->DragCoefficient = 0.6f;
	Move->bEnableCenterOfMassOverride = true;
	Move->CenterOfMassOverride = FVector(-300.f, 0.f, 120.f);
	Move->bLegacyWheelFrictionPosition = false;
	// no engine power reaches a trailer
	Move->EngineSetup.MaxTorque = 0.f;
	Move->bReverseAsBrake = false;

	static const FName Bones[6] = {
		TEXT("PhysWheel_1L"), TEXT("PhysWheel_1R"),
		TEXT("PhysWheel_2L"), TEXT("PhysWheel_2R"),
		TEXT("PhysWheel_3L"), TEXT("PhysWheel_3R") };

	Move->WheelSetups.SetNum(6);
	for (int32 i = 0; i < 6; ++i)
	{
		Move->WheelSetups[i].WheelClass = USimTrailerWheel::StaticClass();
		Move->WheelSetups[i].BoneName = Bones[i];
	}
}

void ASimTrailer::BeginPlay()
{
	Super::BeginPlay();
	ApplyMass();
	// parked trailers keep their parking brake on
	SetCoupled(false);
}

FVector ASimTrailer::GetKingpinLocation() const
{
	if (GetMesh()->DoesSocketExist(KingpinSocket))
	{
		return GetMesh()->GetSocketLocation(KingpinSocket);
	}
	// fallback when the mesh has no Kingpin socket: guess near the trailer nose
	return GetActorLocation() + GetActorForwardVector() * 550.f + FVector(0, 0, 120.f);
}

void ASimTrailer::SetCoupled(bool bInCoupled, AActor* InTowedBy)
{
	bCoupled = bInCoupled;
	TowedBy = bInCoupled ? InTowedBy : nullptr;
	GetVehicleMovementComponent()->SetHandbrakeInput(!bCoupled);
	OnCoupledChanged(bCoupled);
}

void ASimTrailer::SetBrakeFromTruck(float Brake)
{
	GetVehicleMovementComponent()->SetBrakeInput(Brake);
}

void ASimTrailer::SetCargoMass(float NewCargoMass)
{
	CargoMass = FMath::Max(0.f, NewCargoMass);
	ApplyMass();
}

void ASimTrailer::ApplyMass()
{
	UChaosWheeledVehicleMovementComponent* Move = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	Move->Mass = EmptyMass + CargoMass;
	GetMesh()->SetMassOverrideInKg(NAME_None, EmptyMass + CargoMass, true);
}

void ASimTrailer::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
	FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	// ignore the truck we're hooked to; gentle bumps do nothing
	if (Other && Other == TowedBy.Get()) { return; }
	const float Impulse = NormalImpulse.Size();
	if (Impulse > DamageImpulseThreshold)
	{
		CargoDamage = FMath::Clamp(CargoDamage + (Impulse - DamageImpulseThreshold) * DamagePerImpulse, 0.f, 1.f);
	}
}

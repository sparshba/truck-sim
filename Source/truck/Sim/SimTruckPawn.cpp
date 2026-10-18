#include "SimTruckPawn.h"
#include "SimTrailer.h"
#include "SimTruckWheels.h"
#include "SimGPSComponent.h"
#include "SimTruckStateComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "SimBusinessSubsystem.h"
#include "SimRadioComponent.h"
#include "SimTruckAudioComponent.h"
#include "SimUserSettings.h"
#include "SimWorldSettings.h"

ASimTruckPawn::ASimTruckPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	TopSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Top Spring Arm"));
	TopSpringArm->SetupAttachment(GetMesh());
	TopSpringArm->TargetArmLength = 2200.f;
	TopSpringArm->SetRelativeRotation(FRotator(-80.f, 0.f, 0.f));
	TopSpringArm->bDoCollisionTest = false;
	TopSpringArm->bInheritPitch = false;
	TopSpringArm->bInheritRoll = false;

	TopCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Top Camera"));
	TopCamera->SetupAttachment(TopSpringArm);
	TopCamera->bAutoActivate = false;

	FifthWheelJoint = CreateDefaultSubobject<UPhysicsConstraintComponent>(TEXT("Fifth Wheel Joint"));
	FifthWheelJoint->SetupAttachment(GetMesh());
	// Kingpin: locked position, free yaw, limited pitch/roll like a real fifth wheel
	FifthWheelJoint->SetLinearXLimit(ELinearConstraintMotion::LCM_Locked, 0.f);
	FifthWheelJoint->SetLinearYLimit(ELinearConstraintMotion::LCM_Locked, 0.f);
	FifthWheelJoint->SetLinearZLimit(ELinearConstraintMotion::LCM_Locked, 0.f);
	FifthWheelJoint->SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Limited, 90.f); // yaw (jackknife limit)
	FifthWheelJoint->SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Limited, 12.f); // pitch
	FifthWheelJoint->SetAngularTwistLimit(EAngularConstraintMotion::ACM_Limited, 4.f);   // roll
	FifthWheelJoint->SetDisableCollision(true);

	GPS = CreateDefaultSubobject<USimGPSComponent>(TEXT("GPS"));
	State = CreateDefaultSubobject<USimTruckStateComponent>(TEXT("Truck State"));
	Radio = CreateDefaultSubobject<USimRadioComponent>(TEXT("Radio"));
	Radio->SetupAttachment(GetMesh());
	Audio = CreateDefaultSubobject<USimTruckAudioComponent>(TEXT("Truck Audio"));
	Audio->SetupAttachment(GetMesh());

	// interior camera at driver's head; right-hand drive where traffic keeps left
	const float SeatSide = USimWorldSettings::LeftHandTraffic() ? 60.f : -60.f;
	GetFrontSpringArm()->SetRelativeLocation(FVector(120.f, SeatSide, 260.f));
	GetBackSpringArm()->TargetArmLength = 1600.f;
	GetBackSpringArm()->SocketOffset.Z = 350.f;
	GetBackSpringArm()->SetRelativeLocation(FVector(0.f, 0.f, 200.f));

	UChaosWheeledVehicleMovementComponent* Move = GetChaosVehicleMovement();
	Move->Mass = 8500.f;
	Move->ChassisHeight = 200.f;
	Move->DragCoefficient = 0.6f;
	Move->ChassisWidth = 250.f;
	Move->bEnableCenterOfMassOverride = true;
	Move->CenterOfMassOverride = FVector(50.f, 0.f, 90.f);
	Move->bLegacyWheelFrictionPosition = false;

	// 6x4: steered front axle + two driven rear axles
	struct FW { const TCHAR* Bone; bool bSteer; };
	const FW Wheels[6] = {
		{TEXT("PhysWheel_FL"), true},  {TEXT("PhysWheel_FR"), true},
		{TEXT("PhysWheel_M1L"), false}, {TEXT("PhysWheel_M1R"), false},
		{TEXT("PhysWheel_M2L"), false}, {TEXT("PhysWheel_M2R"), false} };

	Move->WheelSetups.SetNum(6);
	for (int32 i = 0; i < 6; ++i)
	{
		Move->WheelSetups[i].WheelClass = Wheels[i].bSteer
			? TSubclassOf<UChaosVehicleWheel>(USimTruckWheelSteer::StaticClass())
			: TSubclassOf<UChaosVehicleWheel>(USimTruckWheelDrive::StaticClass());
		Move->WheelSetups[i].BoneName = FName(Wheels[i].Bone);
	}

	// ~500 hp / 2500 Nm heavy diesel. Torque curve shape is set in the Blueprint.
	Move->EngineSetup.MaxTorque = 2500.f;
	Move->EngineSetup.MaxRPM = 2200.f;
	Move->EngineSetup.EngineIdleRPM = 600.f;
	Move->EngineSetup.EngineBrakeEffect = 0.25f;
	Move->EngineSetup.EngineRevUpMOI = 12.f;
	Move->EngineSetup.EngineRevDownRate = 400.f;

	Move->DifferentialSetup.DifferentialType = EVehicleDifferential::RearWheelDrive;

	// 12-speed automated manual gearbox
	Move->TransmissionSetup.bUseAutomaticGears = true;
	Move->TransmissionSetup.bUseAutoReverse = true;
	Move->TransmissionSetup.FinalRatio = 3.4f;
	Move->TransmissionSetup.ForwardGearRatios = {
		14.9f, 11.7f, 9.0f, 7.1f, 5.5f, 4.4f, 3.4f, 2.7f, 2.1f, 1.6f, 1.26f, 1.0f };
	Move->TransmissionSetup.ReverseGearRatios = { 14.0f };
	Move->TransmissionSetup.ChangeUpRPM = 1700.f;
	Move->TransmissionSetup.ChangeDownRPM = 1000.f;
	Move->TransmissionSetup.GearChangeTime = 0.4f;
	Move->TransmissionSetup.TransmissionEfficiency = 0.92f;

	Move->SteeringSetup.SteeringType = ESteeringType::AngleRatio;
	Move->SteeringSetup.AngleRatio = 0.8f;
}

void ASimTruckPawn::Tick(float Delta)
{
	Super::Tick(Delta);

	// air brakes build pressure gradually
	CurrentBrake = FMath::FInterpConstantTo(CurrentBrake, TargetBrake, Delta, 1.f / FMath::Max(AirBrakeLag, 0.01f));
	GetChaosVehicleMovement()->SetBrakeInput(CurrentBrake);

	if (Trailer)
	{
		Trailer->SetBrakeFromTruck(CurrentBrake);
	}

	ApplyRetarder(Delta);

	const int32 Gear = GetGear();
	if (Gear != LastGear)
	{
		LastGear = Gear;
		OnGearChanged(Gear);
	}
}

void ASimTruckPawn::DoThrottle(float ThrottleValue)
{
	if (bParkingBrake) { ThrottleValue = 0.f; }
	if (State) { ThrottleValue *= State->GetThrottleScale(); } // empty tank / damaged engine
	GetChaosVehicleMovement()->SetThrottleInput(ThrottleValue);
	if (ThrottleValue > 0.f) { TargetBrake = 0.f; }
}

void ASimTruckPawn::DoBrake(float BrakeValue)
{
	TargetBrake = BrakeValue;
	if (BrakeValue > 0.f) { GetChaosVehicleMovement()->SetThrottleInput(0.f); }
}

void ASimTruckPawn::DoBrakeStop()
{
	BrakeLights(false);
	TargetBrake = 0.f;
}

void ASimTruckPawn::DoToggleCamera()
{
	CamMode = CamMode == ECam::Chase ? ECam::Interior : (CamMode == ECam::Interior ? ECam::Top : ECam::Chase);
	GetFollowCamera()->SetActive(CamMode == ECam::Interior);
	GetBackCamera()->SetActive(CamMode == ECam::Chase);
	TopCamera->SetActive(CamMode == ECam::Top);
}

void ASimTruckPawn::SetAutomatic(bool bAuto)
{
	bAutomatic = bAuto;
	GetChaosVehicleMovement()->SetUseAutomaticGears(bAuto);
}

void ASimTruckPawn::ShiftUp()
{
	if (bAutomatic) { SetAutomatic(false); }
	const int32 Gear = FMath::Min(GetGear() + 1, 12);
	GetChaosVehicleMovement()->SetTargetGear(Gear, false);
}

void ASimTruckPawn::ShiftDown()
{
	if (bAutomatic) { SetAutomatic(false); }
	const int32 Gear = FMath::Max(GetGear() - 1, -1);
	GetChaosVehicleMovement()->SetTargetGear(Gear, false);
}

int32 ASimTruckPawn::GetGear() const
{
	return GetChaosVehicleMovement()->GetCurrentGear();
}

void ASimTruckPawn::SetRetarderLevel(int32 Level)
{
	RetarderLevel = bHasRetarder ? FMath::Clamp(Level, 0, RetarderSteps) : 0;
}

void ASimTruckPawn::ApplyRetarder(float Delta)
{
	if (RetarderLevel <= 0) { return; }
	const FVector Vel = GetMesh()->GetPhysicsLinearVelocity();
	const float Speed = Vel.Size(); // cm/s
	if (Speed < 200.f) { return; } // a retarder does little at walking pace

	// force in N -> UE uses kg*cm/s^2, so x100
	const float Strength = (float)RetarderLevel / RetarderSteps;
	const float SpeedFactor = FMath::Clamp(Speed / 1500.f, 0.f, 1.f);
	const FVector Force = -Vel.GetSafeNormal() * RetarderMaxForce * Strength * SpeedFactor * 100.f;
	GetMesh()->AddForce(Force);
}

void ASimTruckPawn::ToggleParkingBrake()
{
	bParkingBrake = !bParkingBrake;
	GetChaosVehicleMovement()->SetHandbrakeInput(bParkingBrake);
	if (bParkingBrake) { GetChaosVehicleMovement()->SetThrottleInput(0.f); }
	BrakeLights(bParkingBrake);
}

void ASimTruckPawn::SetIndicator(ESimIndicator NewIndicator)
{
	// pressing the active side again turns it off
	Indicator = (Indicator == NewIndicator) ? ESimIndicator::Off : NewIndicator;
	OnLightsChanged();
}

void ASimTruckPawn::CycleHeadlights()
{
	Headlights = static_cast<ESimHeadlights>((static_cast<uint8>(Headlights) + 1) % 4);
	OnLightsChanged();
}

void ASimTruckPawn::ToggleWipers()
{
	bWipers = !bWipers;
	OnLightsChanged();
}

void ASimTruckPawn::Horn(bool bPressed)
{
	if (Audio) { Audio->SetHorn(bPressed); }
	OnHorn(bPressed);
}

FVector ASimTruckPawn::GetFifthWheelLocation() const
{
	if (GetMesh()->DoesSocketExist(FifthWheelSocket))
	{
		return GetMesh()->GetSocketLocation(FifthWheelSocket);
	}
	return GetActorLocation() - GetActorForwardVector() * 150.f + FVector(0, 0, 120.f);
}

ASimTrailer* ASimTruckPawn::FindTrailerInRange() const
{
	const FVector FW = GetFifthWheelLocation();
	ASimTrailer* Best = nullptr;
	float BestDist = CoupleRange;
	for (TActorIterator<ASimTrailer> It(GetWorld()); It; ++It)
	{
		if (It->IsCoupled()) { continue; }
		const float Dist = FVector::Dist(FW, It->GetKingpinLocation());
		// trailer must roughly face the same way as the truck
		const bool bAligned = FVector::DotProduct(GetActorForwardVector(), It->GetActorForwardVector()) > 0.7f;
		if (Dist < BestDist && bAligned)
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	return Best;
}

bool ASimTruckPawn::ToggleCoupling()
{
	if (Trailer)
	{
		FifthWheelJoint->BreakConstraint();
		Trailer->SetCoupled(false);
		Trailer = nullptr;
		OnCouplingChanged.Broadcast(nullptr);
		return true;
	}

	ASimTrailer* Candidate = FindTrailerInRange();
	if (!Candidate) { return false; }

	// put the joint at the kingpin, aligned with the truck, then lock it
	FifthWheelJoint->SetWorldLocationAndRotation(Candidate->GetKingpinLocation(), GetActorRotation());
	FifthWheelJoint->SetConstrainedComponents(GetMesh(), NAME_None, Candidate->GetMesh(), NAME_None);

	Trailer = Candidate;
	Trailer->SetCoupled(true, this);
	OnCouplingChanged.Broadcast(Trailer);
	return true;
}

float ASimTruckPawn::GetSpeedKmh() const
{
	return GetChaosVehicleMovement()->GetForwardSpeed() * 0.036f;
}

float ASimTruckPawn::GetEngineRPM() const
{
	return GetChaosVehicleMovement()->GetEngineRotationSpeed();
}

void ASimTruckPawn::ApplyPaint(FLinearColor Color)
{
	PaintColor = Color;
	OnPaintChanged(Color);
}

void ASimTruckPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	// the player's truck takes the parts/paint of the owned truck they selected
	if (NewController && NewController->IsPlayerController())
	{
		if (const USimUserSettings* S = USimUserSettings::Get()) { SetAutomatic(S->bAutomaticGearbox); }
		if (const USimBusinessSubsystem* Biz = USimBusinessSubsystem::Get(this)) { Biz->ApplyActiveTruck(this); }
	}
}

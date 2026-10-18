#include "SimMobileHUD.h"
#include "GameFramework/PlayerController.h"
#include "SimUserSettings.h"

void USimMobileHUD::NativeConstruct()
{
	Super::NativeConstruct();
	if (const USimUserSettings* S = USimUserSettings::Get())
	{
		SteeringMode = S->SteeringMode;
		// sensitivity < 1 needs more wheel turn / tilt for full lock
		const float Sens = FMath::Clamp(S->SteeringSensitivity, 0.25f, 2.f);
		WheelLockDegrees /= Sens;
		TiltLockDegrees /= Sens;
	}
}

ASimTruckPawn* USimMobileHUD::GetTruck() const
{
	const APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<ASimTruckPawn>(PC->GetPawn()) : nullptr;
}

void USimMobileHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ASimTruckPawn* Truck = GetTruck();
	if (!Truck) { return; }

	switch (SteeringMode)
	{
	case ESimSteeringMode::Tilt:
		if (APlayerController* PC = GetOwningPlayer())
		{
			FVector Tilt, RotRate, Gravity, Accel;
			PC->GetInputMotionState(Tilt, RotRate, Gravity, Accel);
			// Tilt.Y is device roll in radians when held in landscape
			SteerValue = FMath::Clamp(FMath::RadiansToDegrees(Tilt.Y) / TiltLockDegrees, -1.f, 1.f);
		}
		break;

	case ESimSteeringMode::Buttons:
	{
		const float Target = bSteerLeft ? -1.f : (bSteerRight ? 1.f : 0.f);
		SteerValue = FMath::FInterpConstantTo(SteerValue, Target, InDeltaTime, ButtonSteerSpeed);
		break;
	}

	default: // wheel: SteerValue set by SetWheelAngle
		break;
	}

	Truck->DoSteering(SteerValue);
}

void USimMobileHUD::SetWheelAngle(float Degrees)
{
	SteerValue = FMath::Clamp(Degrees / WheelLockDegrees, -1.f, 1.f);
}

void USimMobileHUD::SetSteerButtons(bool bLeft, bool bRight)
{
	bSteerLeft = bLeft;
	bSteerRight = bRight;
}

void USimMobileHUD::SetThrottlePedal(float Amount)
{
	if (ASimTruckPawn* Truck = GetTruck()) { Truck->DoThrottle(FMath::Clamp(Amount, 0.f, 1.f)); }
}

void USimMobileHUD::SetBrakePedal(float Amount)
{
	ASimTruckPawn* Truck = GetTruck();
	if (!Truck) { return; }
	if (Amount > 0.f)
	{
		Truck->DoBrakeStart();
		Truck->DoBrake(FMath::Clamp(Amount, 0.f, 1.f));
	}
	else
	{
		Truck->DoBrakeStop();
	}
}

void USimMobileHUD::PressButton(FName Action)
{
	ASimTruckPawn* Truck = GetTruck();
	if (!Truck) { return; }

	// names used by the widget's buttons
	if      (Action == "ShiftUp")      { Truck->ShiftUp(); }
	else if (Action == "ShiftDown")    { Truck->ShiftDown(); }
	else if (Action == "Auto")         { Truck->SetAutomatic(!Truck->IsAutomatic()); }
	else if (Action == "Camera")       { Truck->DoToggleCamera(); }
	else if (Action == "Couple")       { Truck->ToggleCoupling(); }
	else if (Action == "Parking")      { Truck->ToggleParkingBrake(); }
	else if (Action == "Lights")       { Truck->CycleHeadlights(); }
	else if (Action == "Wipers")       { Truck->ToggleWipers(); }
	else if (Action == "IndLeft")      { Truck->SetIndicator(ESimIndicator::Left); }
	else if (Action == "IndRight")     { Truck->SetIndicator(ESimIndicator::Right); }
	else if (Action == "Hazard")       { Truck->SetIndicator(ESimIndicator::Hazard); }
	else if (Action == "RetarderUp")   { Truck->SetRetarderLevel(Truck->RetarderLevel + 1); }
	else if (Action == "RetarderDown") { Truck->SetRetarderLevel(Truck->RetarderLevel - 1); }
	else if (Action == "Reset")        { Truck->DoResetVehicle(); }
}

FText USimMobileHUD::GetGearText() const
{
	const ASimTruckPawn* Truck = GetTruck();
	if (!Truck) { return FText::GetEmpty(); }
	const int32 Gear = Truck->GetGear();
	FString S = Gear < 0 ? TEXT("R") : (Gear == 0 ? TEXT("N") : FString::FromInt(Gear));
	if (Truck->IsAutomatic()) { S = TEXT("A") + S; }
	return FText::FromString(S);
}

int32 USimMobileHUD::GetSpeedKmhRounded() const
{
	const ASimTruckPawn* Truck = GetTruck();
	return Truck ? FMath::RoundToInt(FMath::Abs(Truck->GetSpeedKmh())) : 0;
}

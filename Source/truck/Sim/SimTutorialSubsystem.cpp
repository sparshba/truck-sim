#include "SimTutorialSubsystem.h"
#include "SimJobSubsystem.h"
#include "SimTruckPawn.h"
#include "SimTruckStateComponent.h"
#include "SimUserSettings.h"
#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "SimTutorial"

void USimTutorialSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// only for brand-new careers, and only if the player wants it
	const USimUserSettings* Settings = USimUserSettings::Get();
	const USimGameInstance* GI = USimGameInstance::Get(&InWorld);
	bActive = (!Settings || Settings->bShowTutorial) && GI && GI->GetSave() && GI->GetSave()->JobsCompleted == 0;
	if (!bActive) { return; }

	if (USimJobSubsystem* Jobs = InWorld.GetSubsystem<USimJobSubsystem>())
	{
		Jobs->OnJobAccepted.AddDynamic(this, &USimTutorialSubsystem::HandleJobAccepted);
		Jobs->OnCargoPickedUp.AddDynamic(this, &USimTutorialSubsystem::HandlePickedUp);
		Jobs->OnJobDelivered.AddDynamic(this, &USimTutorialSubsystem::HandleDelivered);
	}
	OnStepChanged.Broadcast(Step, GetHint());
}

FText USimTutorialSubsystem::GetHint() const
{
	switch (Step)
	{
	case ESimTutorialStep::Drive:   return LOCTEXT("Drive", "Hold the right pedal to drive. Steer with the wheel on the left.");
	case ESimTutorialStep::Brake:   return LOCTEXT("Brake", "Now slow down with the brake pedal. Heavy trucks need room to stop!");
	case ESimTutorialStep::Camera:  return LOCTEXT("Camera", "Tap the camera button to switch between chase, cab and top view.");
	case ESimTutorialStep::TakeJob: return LOCTEXT("Job", "Open the Freight Market and accept your first delivery.");
	case ESimTutorialStep::Couple:  return LOCTEXT("Couple", "Follow the GPS to the trailer. Reverse under it slowly and press Couple.");
	case ESimTutorialStep::Deliver: return LOCTEXT("Deliver", "Drive to the destination. Park the trailer in the green bay and press Couple to drop it.");
	case ESimTutorialStep::Refuel:  return LOCTEXT("Refuel", "Great job! Keep an eye on fuel - stop at a truck stop to refuel, repair and sleep.");
	default: return FText::GetEmpty();
	}
}

void USimTutorialSubsystem::Advance()
{
	Step = static_cast<ESimTutorialStep>(static_cast<uint8>(Step) + 1);
	OnStepChanged.Broadcast(Step, GetHint());
	if (Step == ESimTutorialStep::Done)
	{
		if (USimUserSettings* Settings = USimUserSettings::Get())
		{
			Settings->bShowTutorial = false;
			Settings->SaveSettings();
		}
	}
}

void USimTutorialSubsystem::Skip()
{
	Step = ESimTutorialStep::Refuel; // Advance() moves to Done and saves the flag
	Advance();
}

void USimTutorialSubsystem::Tick(float DeltaTime)
{
	if (!IsActive() || !GetWorld()->IsGameWorld()) { return; }
	const ASimTruckPawn* Truck = Cast<ASimTruckPawn>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
	if (!Truck) { return; }

	const float Speed = FMath::Abs(Truck->GetSpeedKmh());
	switch (Step)
	{
	case ESimTutorialStep::Drive:
		if (Speed > 20.f) { Advance(); }
		break;
	case ESimTutorialStep::Brake:
		if (Speed < 5.f) { Advance(); }
		break;
	case ESimTutorialStep::Camera:
		// any change away from the starting camera counts
		{
			const int32 Cam = Truck->GetFollowCamera()->IsActive() ? 1 : (Truck->GetBackCamera()->IsActive() ? 0 : 2);
			if (StartCam < 0) { StartCam = Cam; }
			else if (Cam != StartCam) { Advance(); }
		}
		break;
	case ESimTutorialStep::Refuel:
		// finishes when fuel goes up (refuelled) or after the hint has been read for a while
		if (const USimTruckStateComponent* State = Truck->GetState())
		{
			if (StartFuel < 0.f) { StartFuel = State->Fuel; }
			else if (State->Fuel > StartFuel + 1.f) { Advance(); }
		}
		break;
	default:
		break; // event-driven steps
	}
}

void USimTutorialSubsystem::HandleJobAccepted(const FSimJob&) { if (Step == ESimTutorialStep::TakeJob) { Advance(); } }
void USimTutorialSubsystem::HandlePickedUp(const FSimJob&) { if (Step == ESimTutorialStep::Couple) { Advance(); } }
void USimTutorialSubsystem::HandleDelivered(const FSimJob&, const FSimDeliveryResult&) { if (Step == ESimTutorialStep::Deliver) { Advance(); } }

#undef LOCTEXT_NAMESPACE

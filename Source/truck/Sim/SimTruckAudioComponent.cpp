#include "SimTruckAudioComponent.h"
#include "SimTruckPawn.h"
#include "SimUserSettings.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

USimTruckAudioComponent::USimTruckAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void USimTruckAudioComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const USimUserSettings* Settings = USimUserSettings::Get()) { MasterVolume = Settings->MasterVolume; }

	if (EngineLoop)
	{
		EngineAudio = UGameplayStatics::SpawnSoundAttached(EngineLoop, this);
		if (EngineAudio) { EngineAudio->SetVolumeMultiplier(MasterVolume); }
	}
	if (ASimTruckPawn* Truck = Cast<ASimTruckPawn>(GetOwner()))
	{
		bLastParking = Truck->bParkingBrake;
	}
}

void USimTruckAudioComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ASimTruckPawn* Truck = Cast<ASimTruckPawn>(GetOwner());
	if (!Truck) { return; }
	UChaosWheeledVehicleMovementComponent* Move = Truck->GetChaosVehicleMovement();

	// ---- engine ----
	if (EngineAudio)
	{
		const float Idle = Move->EngineSetup.EngineIdleRPM;
		const float Max = FMath::Max(Move->EngineSetup.MaxRPM, Idle + 1.f);
		const float Rpm = Truck->GetEngineRPM();
		const float Alpha = FMath::Clamp((Rpm - Idle) / (Max - Idle), 0.f, 1.f);
		const float Load = Move->GetThrottleInput();

		// MetaSound inputs (ignored if the sound has no such parameter)
		EngineAudio->SetFloatParameter(TEXT("RPM"), Rpm);
		EngineAudio->SetFloatParameter(TEXT("Load"), Load);
		// plain-sound fallback
		EngineAudio->SetPitchMultiplier(FMath::Lerp(IdlePitch, MaxPitch, Alpha));
		EngineAudio->SetVolumeMultiplier(MasterVolume * FMath::Lerp(0.5f, 1.f, FMath::Max(Alpha, Load)));
	}

	// ---- air brake release "pssht" after holding the brake while stopped ----
	const float Brake = Move->GetBrakeInput();
	if (Brake > 0.5f && FMath::Abs(Truck->GetSpeedKmh()) < 3.f) { BrakeHeld += DeltaTime; }
	if (Brake < 0.1f && LastBrake >= 0.1f)
	{
		if (BrakeHeld > 1.f) { PlayOneShot(AirBrakeRelease); }
		BrakeHeld = 0.f;
	}
	LastBrake = Brake;

	if (Truck->bParkingBrake != bLastParking)
	{
		bLastParking = Truck->bParkingBrake;
		PlayOneShot(ParkingBrakeHiss);
	}

	// ---- gear change clunk ----
	const int32 Gear = Truck->GetGear();
	if (Gear != LastGear) { LastGear = Gear; PlayOneShot(GearShift, 0.6f); }

	// ---- indicator tick-tock ----
	if (Truck->Indicator != ESimIndicator::Off)
	{
		IndicatorTimer += DeltaTime;
		if (IndicatorTimer > 0.4f)
		{
			IndicatorTimer = 0.f;
			bIndicatorPhase = !bIndicatorPhase;
			PlayOneShot(IndicatorTick, bIndicatorPhase ? 0.8f : 0.6f);
		}
	}
	else
	{
		IndicatorTimer = 0.f;
	}
}

void USimTruckAudioComponent::SetHorn(bool bOn)
{
	if (!HornLoop) { return; }
	if (bOn)
	{
		if (!HornAudio) { HornAudio = UGameplayStatics::SpawnSoundAttached(HornLoop, this, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, MasterVolume, 1.f, 0.f, nullptr, nullptr, false); }
		if (HornAudio) { HornAudio->Play(); }
	}
	else if (HornAudio)
	{
		HornAudio->Stop();
	}
}

void USimTruckAudioComponent::PlayOneShot(USoundBase* Sound, float Volume)
{
	if (Sound) { UGameplayStatics::PlaySoundAtLocation(this, Sound, GetComponentLocation(), Volume * MasterVolume); }
}

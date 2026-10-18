#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "SimTruckAudioComponent.generated.h"

class UAudioComponent;
class USoundBase;

/**
 *  Truck sounds driven by the vehicle state.
 *  EngineLoop: a looping sound. If it is a MetaSound with float inputs "RPM" and
 *  "Load", those are fed every frame; otherwise pitch/volume are scaled instead.
 */
UCLASS(ClassGroup=(Sim), meta=(BlueprintSpawnableComponent))
class USimTruckAudioComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	USimTruckAudioComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> EngineLoop;
	/** played when the brake pedal is released after a firm stop */
	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> AirBrakeRelease;
	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> ParkingBrakeHiss;
	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> IndicatorTick;
	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> HornLoop;
	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> GearShift;
	UPROPERTY(EditAnywhere, Category="Sounds") TObjectPtr<USoundBase> CrashSound;

	/** pitch at idle and at max RPM (fallback when not using a MetaSound) */
	UPROPERTY(EditAnywhere, Category="Engine") float IdlePitch = 0.6f;
	UPROPERTY(EditAnywhere, Category="Engine") float MaxPitch = 1.6f;

	UFUNCTION(BlueprintCallable, Category="Sounds") void SetHorn(bool bOn);
	UFUNCTION(BlueprintCallable, Category="Sounds") void PlayOneShot(USoundBase* Sound, float Volume = 1.f);

private:
	UPROPERTY() TObjectPtr<UAudioComponent> EngineAudio;
	UPROPERTY() TObjectPtr<UAudioComponent> HornAudio;

	float LastBrake = 0.f;
	float BrakeHeld = 0.f;
	bool bLastParking = false;
	int32 LastGear = 0;
	float IndicatorTimer = 0.f;
	bool bIndicatorPhase = false;
	float MasterVolume = 1.f;
};

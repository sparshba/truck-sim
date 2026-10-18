#pragma once

#include "CoreMinimal.h"
#include "truckPawn.h"
#include "SimTruckPawn.generated.h"

class ASimTrailer;
class UPhysicsConstraintComponent;
class UCameraComponent;
class USpringArmComponent;
class USimGPSComponent;
class USimTruckStateComponent;
class USimRadioComponent;
class USimTruckAudioComponent;

UENUM(BlueprintType)
enum class ESimIndicator : uint8
{
	Off, Left, Right, Hazard
};

UENUM(BlueprintType)
enum class ESimHeadlights : uint8
{
	Off, Parking, LowBeam, HighBeam
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSimCouplingChanged, ASimTrailer*, Trailer);

/**
 *  6x4 semi truck (tractor unit).
 *  Skeletal mesh needs bones: PhysWheel_FL/FR, PhysWheel_M1L/M1R, PhysWheel_M2L/M2R
 *  and a socket "FifthWheel" at the coupling plate.
 */
UCLASS(Blueprintable)
class ASimTruckPawn : public AtruckPawn
{
	GENERATED_BODY()

	/** Top-down camera used for reversing to a trailer / parking */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USpringArmComponent* TopSpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UCameraComponent* TopCamera;

	/** Joint between truck and trailer */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UPhysicsConstraintComponent* FifthWheelJoint;

	/** Satnav */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USimGPSComponent* GPS;

	/** Fuel, damage, fatigue */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USimTruckStateComponent* State;

	/** In-cab radio (your own audio files) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USimRadioComponent* Radio;

	/** Engine/brake/indicator sounds */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USimTruckAudioComponent* Audio;

public:
	ASimTruckPawn();

	virtual void Tick(float Delta) override;

	// ---- pedals (overrides add air-brake lag) ----
	virtual void DoThrottle(float ThrottleValue) override;
	virtual void DoBrake(float BrakeValue) override;
	virtual void DoBrakeStop() override;
	/** cycles chase -> interior -> top */
	virtual void DoToggleCamera() override;

	// ---- gearbox ----
	UFUNCTION(BlueprintCallable, Category="Truck|Gearbox")
	void SetAutomatic(bool bAuto);

	UFUNCTION(BlueprintCallable, Category="Truck|Gearbox")
	void ShiftUp();

	UFUNCTION(BlueprintCallable, Category="Truck|Gearbox")
	void ShiftDown();

	/** -1 reverse, 0 neutral, 1..12 forward */
	UFUNCTION(BlueprintPure, Category="Truck|Gearbox")
	int32 GetGear() const;

	UFUNCTION(BlueprintPure, Category="Truck|Gearbox")
	bool IsAutomatic() const { return bAutomatic; }

	// ---- brakes ----
	/** 0 = off, 1..RetarderSteps */
	UFUNCTION(BlueprintCallable, Category="Truck|Brakes")
	void SetRetarderLevel(int32 Level);

	UFUNCTION(BlueprintCallable, Category="Truck|Brakes")
	void ToggleParkingBrake();

	// ---- lights / misc ----
	UFUNCTION(BlueprintCallable, Category="Truck|Lights")
	void SetIndicator(ESimIndicator NewIndicator);

	UFUNCTION(BlueprintCallable, Category="Truck|Lights")
	void CycleHeadlights();

	UFUNCTION(BlueprintCallable, Category="Truck|Lights")
	void ToggleWipers();

	UFUNCTION(BlueprintCallable, Category="Truck")
	void Horn(bool bPressed);

	// ---- trailer ----
	/** Couples the closest trailer in range, or uncouples the current one */
	UFUNCTION(BlueprintCallable, Category="Truck|Trailer")
	bool ToggleCoupling();

	UFUNCTION(BlueprintPure, Category="Truck")
	USimGPSComponent* GetGPS() const { return GPS; }

	UFUNCTION(BlueprintPure, Category="Truck")
	USimTruckStateComponent* GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category="Truck")
	USimRadioComponent* GetRadio() const { return Radio; }

	UFUNCTION(BlueprintPure, Category="Truck|Trailer")
	ASimTrailer* GetTrailer() const { return Trailer; }

	UFUNCTION(BlueprintPure, Category="Truck|Trailer")
	FVector GetFifthWheelLocation() const;

	UPROPERTY(BlueprintAssignable, Category="Truck|Trailer")
	FSimCouplingChanged OnCouplingChanged;

	// ---- dashboard ----
	UFUNCTION(BlueprintPure, Category="Truck|Dashboard")
	float GetSpeedKmh() const;

	UFUNCTION(BlueprintPure, Category="Truck|Dashboard")
	float GetEngineRPM() const;

	UPROPERTY(BlueprintReadOnly, Category="Truck|State")
	ESimIndicator Indicator = ESimIndicator::Off;

	UPROPERTY(BlueprintReadOnly, Category="Truck|State")
	ESimHeadlights Headlights = ESimHeadlights::Off;

	UPROPERTY(BlueprintReadOnly, Category="Truck|State")
	bool bWipers = false;

	UPROPERTY(BlueprintReadOnly, Category="Truck|State")
	bool bParkingBrake = false;

	UPROPERTY(BlueprintReadOnly, Category="Truck|State")
	int32 RetarderLevel = 0;

	/** set from the owned truck's gearbox option */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Truck|Brakes")
	bool bHasRetarder = true;

	UPROPERTY(BlueprintReadOnly, Category="Truck|State")
	FLinearColor PaintColor = FLinearColor::White;

	/** stores the colour and tells the Blueprint to tint the body material */
	UFUNCTION(BlueprintCallable, Category="Truck")
	void ApplyPaint(FLinearColor Color);

	virtual void PossessedBy(AController* NewController) override;

protected:
	/** Max distance between fifth wheel and kingpin to allow coupling */
	UPROPERTY(EditAnywhere, Category="Truck|Trailer", meta=(Units="cm"))
	float CoupleRange = 80.f;

	UPROPERTY(EditAnywhere, Category="Truck|Trailer")
	FName FifthWheelSocket = TEXT("FifthWheel");

	/** Seconds for the air brakes to reach full pressure */
	UPROPERTY(EditAnywhere, Category="Truck|Brakes", meta=(Units="s"))
	float AirBrakeLag = 0.35f;

	UPROPERTY(EditAnywhere, Category="Truck|Brakes")
	int32 RetarderSteps = 5;

	/** Retarder braking force at full level, in Newtons (applied at speed) */
	UPROPERTY(EditAnywhere, Category="Truck|Brakes")
	float RetarderMaxForce = 40000.f;

	// Blueprint hooks so art/audio can react
	UFUNCTION(BlueprintImplementableEvent, Category="Truck|Events")
	void OnLightsChanged();

	UFUNCTION(BlueprintImplementableEvent, Category="Truck|Events")
	void OnHorn(bool bPressed);

	UFUNCTION(BlueprintImplementableEvent, Category="Truck|Events")
	void OnPaintChanged(FLinearColor Color);

	UFUNCTION(BlueprintImplementableEvent, Category="Truck|Events")
	void OnGearChanged(int32 NewGear);

	UPROPERTY(Transient)
	TObjectPtr<ASimTrailer> Trailer;

private:
	void ApplyRetarder(float Delta);
	ASimTrailer* FindTrailerInRange() const;

	bool bAutomatic = true;
	float TargetBrake = 0.f;
	float CurrentBrake = 0.f;
	int32 LastGear = 0;

	enum class ECam : uint8 { Chase, Interior, Top };
	ECam CamMode = ECam::Chase;
};

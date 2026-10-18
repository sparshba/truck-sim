#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SimTruckPawn.h"
#include "SimMobileHUD.generated.h"

UENUM(BlueprintType)
enum class ESimSteeringMode : uint8
{
	WheelDrag,   // on-screen steering wheel
	Tilt,        // device accelerometer
	Buttons      // left / right arrows
};

/**
 *  Base class for the touch driving HUD. Make a Widget Blueprint (WBP_MobileHUD)
 *  that inherits from this, lay out pedals/buttons, and call these functions
 *  from the buttons' Pressed/Released events. Speed/gear/RPM bind to the getters.
 */
UCLASS(abstract)
class USimMobileHUD : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Controls")
	ESimSteeringMode SteeringMode = ESimSteeringMode::WheelDrag;

	/** Degrees of on-screen wheel rotation for full lock */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Controls")
	float WheelLockDegrees = 450.f;

	/** Phone roll angle (degrees) for full lock in tilt mode */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Controls")
	float TiltLockDegrees = 35.f;

	/** How fast arrow-button steering moves toward full lock (per second) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Controls")
	float ButtonSteerSpeed = 1.5f;

	// ---- touch inputs (call from widget events) ----
	UFUNCTION(BlueprintCallable, Category="Controls")
	void SetWheelAngle(float Degrees);

	UFUNCTION(BlueprintCallable, Category="Controls")
	void SetSteerButtons(bool bLeft, bool bRight);

	UFUNCTION(BlueprintCallable, Category="Controls")
	void SetThrottlePedal(float Amount);

	UFUNCTION(BlueprintCallable, Category="Controls")
	void SetBrakePedal(float Amount);

	UFUNCTION(BlueprintCallable, Category="Controls")
	void PressButton(FName Action);

	// ---- dashboard ----
	UFUNCTION(BlueprintPure, Category="Dashboard")
	ASimTruckPawn* GetTruck() const;

	UFUNCTION(BlueprintPure, Category="Dashboard")
	FText GetGearText() const;

	UFUNCTION(BlueprintPure, Category="Dashboard")
	int32 GetSpeedKmhRounded() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	float SteerValue = 0.f;
	bool bSteerLeft = false;
	bool bSteerRight = false;
};

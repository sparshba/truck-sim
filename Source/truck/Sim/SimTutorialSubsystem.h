#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimTypes.h"
#include "SimTutorialSubsystem.generated.h"

class ASimTrailer;

UENUM(BlueprintType)
enum class ESimTutorialStep : uint8
{
	Drive,          // press the throttle
	Brake,          // slow down
	Camera,         // switch camera
	TakeJob,        // open the freight market and accept a job
	Couple,         // reverse under the trailer and couple
	Deliver,        // drive to the destination and park in the bay
	Refuel,         // visit a station
	Done
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimTutorialChanged, ESimTutorialStep, Step, const FText&, Hint);

/**
 *  First-time guide. Watches the truck/job systems and advances when the
 *  player does each thing. The HUD shows GetHint() in a banner.
 */
UCLASS()
class USimTutorialSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USimTutorialSubsystem, STATGROUP_Tickables); }

	UFUNCTION(BlueprintPure, Category="Tutorial") bool IsActive() const { return bActive && Step != ESimTutorialStep::Done; }
	UFUNCTION(BlueprintPure, Category="Tutorial") ESimTutorialStep GetStep() const { return Step; }
	UFUNCTION(BlueprintPure, Category="Tutorial") FText GetHint() const;

	UFUNCTION(BlueprintCallable, Category="Tutorial") void Skip();

	UPROPERTY(BlueprintAssignable) FSimTutorialChanged OnStepChanged;

private:
	void Advance();
	UFUNCTION() void HandleJobAccepted(const FSimJob& Job);
	UFUNCTION() void HandlePickedUp(const FSimJob& Job);
	UFUNCTION() void HandleDelivered(const FSimJob& Job, const FSimDeliveryResult& Result);

	ESimTutorialStep Step = ESimTutorialStep::Drive;
	bool bActive = false;
	bool bReachedSpeed = false;
	int32 StartCam = -1;
	float StartFuel = -1.f;
};

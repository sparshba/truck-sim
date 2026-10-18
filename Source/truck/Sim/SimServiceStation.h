#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimServiceStation.generated.h"

class UBoxComponent;
class ASimTruckPawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimStationPresence, ASimServiceStation*, Station, bool, bInside);

/**
 *  Gas station / garage / rest stop in one actor; toggle what it offers.
 *  When the player truck stops inside the zone, the HUD shows the buttons
 *  (bind to OnTruckPresence) which call Refuel / Repair / Sleep.
 */
UCLASS(Blueprintable)
class ASimServiceStation : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UBoxComponent* Zone;

public:
	ASimServiceStation();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") FText StationName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") bool bHasFuel = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") bool bHasRepair = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") bool bHasSleep = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") float FuelPricePerLitre = 1.6f;
	/** cost to repair 100% damage on one part */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") float RepairCostPerPart = 6000.f;
	/** game minutes one sleep takes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Station") float SleepMinutes = 9.f * 60.f;

	UFUNCTION(BlueprintPure, Category="Station") bool IsTruckReady(const ASimTruckPawn* Truck) const;

	UFUNCTION(BlueprintPure, Category="Station") int32 GetFuelCost(const ASimTruckPawn* Truck) const;
	UFUNCTION(BlueprintPure, Category="Station") int32 GetRepairCost(const ASimTruckPawn* Truck) const;

	/** fills as much as money allows. Returns litres added */
	UFUNCTION(BlueprintCallable, Category="Station") float Refuel(ASimTruckPawn* Truck);
	UFUNCTION(BlueprintCallable, Category="Station") bool Repair(ASimTruckPawn* Truck);
	UFUNCTION(BlueprintCallable, Category="Station") bool Sleep(ASimTruckPawn* Truck);

	UPROPERTY(BlueprintAssignable) FSimStationPresence OnTruckPresence;

protected:
	virtual void BeginPlay() override;

	UFUNCTION() void OnBegin(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Body, bool bSweep, const FHitResult& Hit);
	UFUNCTION() void OnEnd(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 Body);
};

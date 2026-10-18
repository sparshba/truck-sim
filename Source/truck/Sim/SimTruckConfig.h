#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SimTruckConfig.generated.h"

class ASimTruckPawn;

USTRUCT(BlueprintType)
struct FSimEngineOption
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Horsepower = 450;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TorqueNm = 2200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Price = 0;
};

USTRUCT(BlueprintType)
struct FSimGearboxOption
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<float> ForwardRatios;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FinalRatio = 3.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bRetarder = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Price = 0;
};

USTRUCT(BlueprintType)
struct FSimTankOption
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Litres = 800.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Price = 0;
};

/**
 *  One purchasable truck model (original designs only - no real brands).
 *  Create in Content Browser: Miscellaneous > Data Asset > SimTruckConfig.
 */
UCLASS(BlueprintType)
class USimTruckConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Truck") FText ModelName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Truck") FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Truck") int32 BasePrice = 90000;
	/** player level required to buy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Truck") int32 RequiredLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Truck") TSoftClassPtr<ASimTruckPawn> PawnClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Truck") TSoftObjectPtr<UTexture2D> Thumbnail;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options") TArray<FSimEngineOption> Engines;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options") TArray<FSimGearboxOption> Gearboxes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options") TArray<FSimTankOption> Tanks;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Options") TArray<FLinearColor> Paints;

	UFUNCTION(BlueprintPure, Category="Truck")
	int32 GetPrice(int32 Engine, int32 Gearbox, int32 Tank) const;
};

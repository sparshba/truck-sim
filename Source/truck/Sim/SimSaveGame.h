#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "SimTypes.h"
#include "SimTruckConfig.h"
#include "SimSaveGame.generated.h"

/** A truck the player owns (M6) */
USTRUCT(BlueprintType)
struct FSimOwnedTruck
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) TSoftObjectPtr<USimTruckConfig> Config;
	UPROPERTY(BlueprintReadOnly) int32 Engine = 0;
	UPROPERTY(BlueprintReadOnly) int32 Gearbox = 0;
	UPROPERTY(BlueprintReadOnly) int32 Tank = 0;
	UPROPERTY(BlueprintReadOnly) FLinearColor Paint = FLinearColor::White;
	/** index into Garages, -1 = none */
	UPROPERTY(BlueprintReadOnly) int32 Garage = -1;
	UPROPERTY(BlueprintReadOnly) float OdometerKm = 0.f;
};

USTRUCT(BlueprintType)
struct FSimGarage
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FText City;
	/** 1 = small (1 slot), 2 = medium (3), 3 = large (5) */
	UPROPERTY(BlueprintReadOnly) int32 Size = 1;
};

USTRUCT(BlueprintType)
struct FSimDriver
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) int32 Garage = 0;
	/** index into OwnedTrucks, -1 = no truck (idle) */
	UPROPERTY(BlueprintReadOnly) int32 Truck = -1;
	/** 0..1, improves with every day driven */
	UPROPERTY(BlueprintReadOnly) float Skill = 0.1f;
	UPROPERTY(BlueprintReadOnly) int64 LifetimeProfit = 0;
	UPROPERTY(BlueprintReadOnly) int32 LastDayProfit = 0;
};

USTRUCT(BlueprintType)
struct FSimLoan
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int64 Remaining = 0;
	UPROPERTY(BlueprintReadOnly) int32 DailyPayment = 0;
};

/** Everything persistent about the player's career. Later milestones add fields here. */
UCLASS()
class USimSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Version = 1;
	UPROPERTY() int64 Money = 5000;
	UPROPERTY() int32 XP = 0;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() int32 SkillPoints = 0;
	UPROPERTY() TMap<ESimSkill, int32> Skills;

	UPROPERTY() int32 JobsCompleted = 0;
	UPROPERTY() float KmDriven = 0.f;

	/** where the truck was when saved */
	UPROPERTY() FTransform TruckTransform;
	UPROPERTY() bool bHasTruckTransform = false;

	// truck condition (M4)
	UPROPERTY() bool bHasTruckState = false;
	UPROPERTY() float Fuel = 600.f;
	UPROPERTY() float MinutesAwake = 0.f;
	UPROPERTY() TMap<ESimTruckPart, float> TruckDamage;
	UPROPERTY() bool bHasClock = false;
	UPROPERTY() double GameMinutes = 8.0 * 60.0;
	UPROPERTY() int32 FinesPaid = 0;

	// business (M6)
	UPROPERTY() TArray<FSimOwnedTruck> Trucks;
	/** truck the player drives, index into Trucks (-1 = starter/quick-job truck) */
	UPROPERTY() int32 ActiveTruck = -1;
	UPROPERTY() TArray<FSimGarage> Garages;
	UPROPERTY() TArray<FSimDriver> Drivers;
	UPROPERTY() TArray<FSimLoan> Loans;
	UPROPERTY() int32 LastBusinessDay = 1;
};

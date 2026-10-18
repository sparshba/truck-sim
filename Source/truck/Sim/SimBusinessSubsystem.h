#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SimSaveGame.h"
#include "SimBusinessSubsystem.generated.h"

class USimTruckConfig;
class ASimTruckPawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimDailyReport, int32, Day, int32, TotalDriverProfit);

/**
 *  Trucks, garages, hired drivers and bank loans. Driver income is simulated
 *  once per game day (called by USimTimeSubsystem), like ETS "offline" drivers.
 */
UCLASS()
class USimBusinessSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static USimBusinessSubsystem* Get(const UObject* WorldContext);

	// ---- trucks ----
	UFUNCTION(BlueprintCallable, Category="Business|Trucks")
	bool BuyTruck(USimTruckConfig* Config, int32 Engine, int32 Gearbox, int32 Tank, FLinearColor Paint, int32 Garage);

	/** sells for a share of the price that drops with mileage */
	UFUNCTION(BlueprintCallable, Category="Business|Trucks")
	bool SellTruck(int32 TruckIndex);

	UFUNCTION(BlueprintPure, Category="Business|Trucks")
	int32 GetResaleValue(int32 TruckIndex) const;

	/** change parts; you pay the price difference (or get 50% back for cheaper parts) */
	UFUNCTION(BlueprintCallable, Category="Business|Trucks")
	bool UpgradeTruck(int32 TruckIndex, int32 Engine, int32 Gearbox, int32 Tank, FLinearColor Paint);

	/** make this the truck you drive (re-applied when the pawn spawns) */
	UFUNCTION(BlueprintCallable, Category="Business|Trucks")
	bool SetActiveTruck(int32 TruckIndex);

	/** pushes the active truck's parts onto a spawned pawn */
	UFUNCTION(BlueprintCallable, Category="Business|Trucks")
	void ApplyActiveTruck(ASimTruckPawn* Pawn) const;

	// ---- garages ----
	UFUNCTION(BlueprintPure, Category="Business|Garages") int32 GetGaragePrice() const { return GaragePrice; }
	UFUNCTION(BlueprintPure, Category="Business|Garages") int32 GetGarageUpgradePrice(int32 Garage) const;
	UFUNCTION(BlueprintPure, Category="Business|Garages") int32 GetGarageSlots(int32 Garage) const;

	UFUNCTION(BlueprintCallable, Category="Business|Garages") bool BuyGarage(FText City);
	UFUNCTION(BlueprintCallable, Category="Business|Garages") bool UpgradeGarage(int32 Garage);

	// ---- drivers ----
	UFUNCTION(BlueprintCallable, Category="Business|Drivers") bool HireDriver(int32 Garage);
	UFUNCTION(BlueprintCallable, Category="Business|Drivers") bool FireDriver(int32 Driver);
	/** give a driver one of your trucks (-1 to take it away) */
	UFUNCTION(BlueprintCallable, Category="Business|Drivers") bool AssignTruck(int32 Driver, int32 TruckIndex);

	// ---- bank ----
	UFUNCTION(BlueprintPure, Category="Business|Bank") int64 GetMaxLoan() const;
	UFUNCTION(BlueprintPure, Category="Business|Bank") int64 GetTotalDebt() const;
	/** Days = repayment period; interest grows with it */
	UFUNCTION(BlueprintCallable, Category="Business|Bank") bool TakeLoan(int64 Amount, int32 Days);
	UFUNCTION(BlueprintCallable, Category="Business|Bank") bool RepayLoan(int32 Loan, int64 Amount);

	/** run the daily simulation for every day since the last one */
	void OnNewDay(int32 Day);

	UPROPERTY(BlueprintAssignable) FSimDailyReport OnDailyReport;

	// tuning
	UPROPERTY(EditAnywhere, Category="Business") int32 GaragePrice = 180000;
	UPROPERTY(EditAnywhere, Category="Business") int32 HireCost = 8000;
	UPROPERTY(EditAnywhere, Category="Business") int32 DriverDailySalary = 600;
	/** gross a fully skilled driver makes per day before costs */
	UPROPERTY(EditAnywhere, Category="Business") int32 DriverDailyRevenue = 4200;
	UPROPERTY(EditAnywhere, Category="Business") float DailyTruckCost = 450.f;

private:
	USimSaveGame* GetSave() const;
	int32 CountTrucksInGarage(int32 Garage) const;
	bool PayOrFail(int64 Amount) const;
};

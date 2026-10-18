#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimTypes.h"
#include "SimJobSubsystem.generated.h"

class ASimCompanyDepot;
class ASimTruckPawn;
class ASimTrailer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSimJobEvent, const FSimJob&, Job);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimDeliveryEvent, const FSimJob&, Job, const FSimDeliveryResult&, Result);

/**
 *  Freight market + the active job.
 *  Flow: GetMarket(depot) -> AcceptJob -> drive to pickup, couple the spawned trailer
 *        -> drive to destination, park in the drop zone, uncouple -> paid.
 */
UCLASS()
class USimJobSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USimJobSubsystem, STATGROUP_Tickables); }

	/** jobs offered by one depot (regenerated every MarketRefreshMinutes of game time) */
	UFUNCTION(BlueprintCallable, Category="Jobs")
	TArray<FSimJob> GetMarket(ASimCompanyDepot* Depot);

	/** all jobs from every depot, for the freight-market screen */
	UFUNCTION(BlueprintCallable, Category="Jobs")
	TArray<FSimJob> GetAllMarketJobs();

	/** can the player take this job with their current skills? */
	UFUNCTION(BlueprintPure, Category="Jobs")
	bool CanTakeJob(const FSimJob& Job) const;

	UFUNCTION(BlueprintCallable, Category="Jobs")
	bool AcceptJob(int32 JobId);

	/** abandons the job with a fine */
	UFUNCTION(BlueprintCallable, Category="Jobs")
	void CancelJob();

	UFUNCTION(BlueprintPure, Category="Jobs")
	bool HasActiveJob() const { return ActiveJob.State == ESimJobState::ToPickup || ActiveJob.State == ESimJobState::ToDelivery; }

	UFUNCTION(BlueprintPure, Category="Jobs")
	const FSimJob& GetActiveJob() const { return ActiveJob; }

	/** game minutes left before the job is late (negative = late) */
	UFUNCTION(BlueprintPure, Category="Jobs")
	float GetMinutesRemaining() const;

	/** game clock in minutes (from USimTimeSubsystem) */
	UFUNCTION(BlueprintPure, Category="Jobs")
	float GetGameMinutes() const;

	UPROPERTY(BlueprintAssignable) FSimJobEvent OnJobAccepted;
	UPROPERTY(BlueprintAssignable) FSimJobEvent OnCargoPickedUp;
	UPROPERTY(BlueprintAssignable) FSimDeliveryEvent OnJobDelivered;
	UPROPERTY(BlueprintAssignable) FSimJobEvent OnJobCancelled;

	/** fallback clock speed if the time subsystem is missing */
	UPROPERTY(EditAnywhere, Category="Jobs") float TimeScale = 0.25f;
	UPROPERTY(EditAnywhere, Category="Jobs") int32 JobsPerDepot = 5;
	UPROPERTY(EditAnywhere, Category="Jobs") float MarketRefreshMinutes = 6.f * 60.f;
	UPROPERTY(EditAnywhere, Category="Jobs") int32 CancelFine = 1500;

private:
	void RefreshMarket();
	FSimJob MakeJob(ASimCompanyDepot* From, ASimCompanyDepot* To, const FSimCargoType& Cargo);
	FSimDeliveryResult ScoreDelivery() const;
	ASimTruckPawn* GetPlayerTruck() const;
	void PointGPSAt(const FVector& Location) const;

	UFUNCTION() void HandleCoupling(ASimTrailer* Trailer);

	UPROPERTY() TArray<TObjectPtr<ASimCompanyDepot>> Depots;
	TMap<TWeakObjectPtr<ASimCompanyDepot>, TArray<FSimJob>> Market;
	float LastRefresh = -1.f;
	int32 NextJobId = 1;

	FSimJob ActiveJob;
	float AcceptedAtMinutes = 0.f;
	UPROPERTY() TObjectPtr<ASimTrailer> JobTrailer;
	TWeakObjectPtr<ASimTruckPawn> BoundTruck;
	float StoppedInZoneTime = 0.f;
};

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SimRoadNetwork.h"
#include "SimGPSComponent.generated.h"

UENUM(BlueprintType)
enum class ESimTurn : uint8
{
	None, Straight, Left, Right, UTurn, Arrive
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSimGPSEvent);

/**
 *  Satnav for the player truck. Set a destination; it routes over
 *  USimRoadNetwork, re-routes when you leave the route, and exposes
 *  the next instruction and current speed limit for the HUD/minimap.
 */
UCLASS(ClassGroup=(Sim), meta=(BlueprintSpawnableComponent))
class USimGPSComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USimGPSComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category="GPS")
	bool SetDestination(const FVector& Location);

	UFUNCTION(BlueprintCallable, Category="GPS")
	void ClearDestination();

	UFUNCTION(BlueprintPure, Category="GPS")
	bool HasRoute() const { return Route.IsValid(); }

	UFUNCTION(BlueprintPure, Category="GPS")
	const FSimRoute& GetRoute() const { return Route; }

	/** Route points still ahead of the truck (for the minimap line) */
	UFUNCTION(BlueprintPure, Category="GPS")
	TArray<FVector> GetRemainingPoints() const;

	UFUNCTION(BlueprintPure, Category="GPS")
	float GetRemainingKm() const { return RemainingCm / 100000.f; }

	UFUNCTION(BlueprintPure, Category="GPS")
	float GetEtaMinutes() const;

	UPROPERTY(BlueprintReadOnly, Category="GPS")
	ESimTurn NextTurn = ESimTurn::None;

	/** metres to NextTurn */
	UPROPERTY(BlueprintReadOnly, Category="GPS")
	float NextTurnMetres = 0.f;

	/** speed limit of the road under the truck, 0 if off-road */
	UPROPERTY(BlueprintReadOnly, Category="GPS")
	float CurrentSpeedLimitKmh = 0.f;

	UPROPERTY(BlueprintAssignable, Category="GPS")
	FSimGPSEvent OnArrived;

	UPROPERTY(BlueprintAssignable, Category="GPS")
	FSimGPSEvent OnRerouted;

protected:
	/** distance from the route line that counts as "off route" */
	UPROPERTY(EditAnywhere, Category="GPS", meta=(Units="cm"))
	float OffRouteDistance = 2500.f;

	UPROPERTY(EditAnywhere, Category="GPS", meta=(Units="cm"))
	float ArriveDistance = 3000.f;

	/** seconds between progress updates (keep low cost on mobile) */
	UPROPERTY(EditAnywhere, Category="GPS", meta=(Units="s"))
	float UpdateInterval = 0.25f;

private:
	void UpdateProgress();
	void ComputeNextTurn();

	FSimRoute Route;
	FVector Destination = FVector::ZeroVector;
	bool bHasDestination = false;
	int32 ClosestPoint = 0;
	float RemainingCm = 0.f;
	float Accum = 0.f;
};

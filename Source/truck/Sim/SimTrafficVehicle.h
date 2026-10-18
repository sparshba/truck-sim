#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimTrafficVehicle.generated.h"

class ASimRoad;
class UStaticMeshComponent;
class UBoxComponent;

/**
 *  Lightweight AI car. Not physics-simulated (too costly on phones): it's moved
 *  kinematically along road lanes, but has blocking collision so the player
 *  truck can still hit it. Keeps distance with a forward sweep.
 */
UCLASS(Blueprintable)
class ASimTrafficVehicle : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UBoxComponent* Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UStaticMeshComponent* Body;

public:
	ASimTrafficVehicle();

	virtual void Tick(float DeltaTime) override;

	/** put the car on a lane and start driving */
	void PlaceOnRoad(ASimRoad* Road, bool bReverse, int32 Lane, float Distance);

	/** hide and stop ticking (pooled) */
	void Park();

	bool IsActive() const { return CurrentRoad != nullptr; }

	/** this car's personal cruise speed as a fraction of the limit */
	UPROPERTY(EditAnywhere, Category="Traffic") float SpeedFactorMin = 0.85f;
	UPROPERTY(EditAnywhere, Category="Traffic") float SpeedFactorMax = 1.05f;

	/** cm/s^2 */
	UPROPERTY(EditAnywhere, Category="Traffic") float Acceleration = 250.f;
	/** cm/s^2 */
	UPROPERTY(EditAnywhere, Category="Traffic") float Deceleration = 600.f;
	/** gap kept to whatever is in front, in seconds of travel */
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="s")) float TimeGap = 1.8f;
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="cm")) float MinGap = 600.f;

	UFUNCTION(BlueprintPure, Category="Traffic") float GetSpeedKmh() const { return Speed * 0.036f; }

	/** Blueprint hook for brake lights */
	UFUNCTION(BlueprintImplementableEvent, Category="Traffic") void OnBraking(bool bBraking);

private:
	void ChooseNextRoad();
	float GetDesiredSpeed() const;
	float DistanceToObstacle() const;
	float DistanceToStopLine() const;

	UPROPERTY() TObjectPtr<ASimRoad> CurrentRoad;
	bool bReverse = false;
	int32 Lane = 0;
	float Distance = 0.f;
	float Speed = 0.f;
	float SpeedFactor = 1.f;
	bool bWasBraking = false;
};

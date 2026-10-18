#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimTrafficManager.generated.h"

class ASimTrafficVehicle;

/**
 *  Place one per level. Keeps up to MaxVehicles AI cars alive in a ring
 *  around the player, recycling far-away cars (object pool, no spawn spikes).
 */
UCLASS(Blueprintable)
class ASimTrafficManager : public AActor
{
	GENERATED_BODY()

public:
	ASimTrafficManager();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** car Blueprints to pick from at random */
	UPROPERTY(EditAnywhere, Category="Traffic")
	TArray<TSubclassOf<ASimTrafficVehicle>> VehicleClasses;

	/** mobile budget: keep this around 15-25 */
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(ClampMin=0, ClampMax=100))
	int32 MaxVehicles = 20;

	/** cars spawn between these distances from the player (out of sight) */
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="cm")) float SpawnMinDistance = 30000.f;
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="cm")) float SpawnMaxDistance = 120000.f;
	/** cars beyond this are recycled */
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="cm")) float DespawnDistance = 150000.f;

	/** don't place a car closer than this to another one */
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="cm")) float SpawnSpacing = 3000.f;

	UFUNCTION(BlueprintCallable, Category="Traffic") void SetDensity(float Fraction);

private:
	bool TrySpawnOne(const FVector& PlayerLoc, ASimTrafficVehicle* Car);

	UPROPERTY() TArray<TObjectPtr<ASimTrafficVehicle>> Pool;
	float Density = 1.f;
};

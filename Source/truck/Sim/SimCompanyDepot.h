#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimTypes.h"
#include "SimCompanyDepot.generated.h"

class UBoxComponent;
class UArrowComponent;
class ASimTrailer;

/**
 *  A company yard in a city. Ships cargo (pickup) and receives it (drop).
 *  - TrailerSpawn arrow: where a job's trailer appears (arrow = trailer forward)
 *  - DropZone box: park the trailer inside it to deliver
 */
UCLASS(Blueprintable)
class ASimCompanyDepot : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UBoxComponent* DropZone;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	UArrowComponent* TrailerSpawn;

public:
	ASimCompanyDepot();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depot")
	FText CompanyName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depot")
	FText CityName;

	/** cargo this company ships out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depot")
	TArray<FSimCargoType> CargoOffered;

	/** trailer Blueprint spawned for jobs from here */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Depot")
	TSubclassOf<ASimTrailer> TrailerClass;

	UFUNCTION(BlueprintPure, Category="Depot")
	FTransform GetTrailerSpawnTransform() const;

	UFUNCTION(BlueprintPure, Category="Depot")
	FVector GetDropLocation() const;

	/** 0..1, how well a trailer is parked in the drop zone (0 = outside) */
	UFUNCTION(BlueprintPure, Category="Depot")
	float GetParkingScore(const ASimTrailer* Trailer) const;
};

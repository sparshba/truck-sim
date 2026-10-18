#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "SimTrailer.generated.h"

/**
 *  Semi trailer. A driverless 3-axle wheeled vehicle that gets
 *  physically jointed to a truck's fifth wheel by ASimTruckPawn.
 *
 *  Skeletal mesh needs bones: PhysWheel_1L/1R, 2L/2R, 3L/3R
 *  and a socket "Kingpin" at the coupling pin.
 */
UCLASS(Blueprintable)
class ASimTrailer : public AWheeledVehiclePawn
{
	GENERATED_BODY()

public:
	ASimTrailer();

	/** Cargo mass added on top of the empty trailer, in kg */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trailer", meta=(Units="kg"))
	float CargoMass = 0.f;

	/** Empty trailer mass in kg */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trailer", meta=(Units="kg"))
	float EmptyMass = 7000.f;

	/** Socket on the mesh where the kingpin is */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trailer")
	FName KingpinSocket = TEXT("Kingpin");

	/** World location of the kingpin */
	UFUNCTION(BlueprintPure, Category="Trailer")
	FVector GetKingpinLocation() const;

	/** Called by the truck when coupling state changes */
	void SetCoupled(bool bInCoupled, AActor* InTowedBy = nullptr);

	UFUNCTION(BlueprintPure, Category="Trailer")
	bool IsCoupled() const { return bCoupled; }

	/** Mirrors the truck's brake pedal onto the trailer brakes */
	void SetBrakeFromTruck(float Brake);

	UFUNCTION(BlueprintCallable, Category="Trailer")
	void SetCargoMass(float NewCargoMass);

	/** 0..1 */
	UFUNCTION(BlueprintPure, Category="Trailer")
	float GetCargoDamage() const { return CargoDamage; }

	void ResetCargoDamage() { CargoDamage = 0.f; }

	/** impulse (kg*cm/s) below which hits do no damage */
	UPROPERTY(EditAnywhere, Category="Trailer")
	float DamageImpulseThreshold = 3.0e6f;

	/** damage per unit of impulse above the threshold */
	UPROPERTY(EditAnywhere, Category="Trailer")
	float DamagePerImpulse = 2.0e-9f;

	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
		FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, Category="Trailer")
	void OnCoupledChanged(bool bIsCoupled);

	void ApplyMass();

	bool bCoupled = false;
	float CargoDamage = 0.f;
	TWeakObjectPtr<AActor> TowedBy;
};

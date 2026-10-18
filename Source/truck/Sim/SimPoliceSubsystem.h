#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimPoliceSubsystem.generated.h"

class ASimTruckPawn;

UENUM(BlueprintType)
enum class ESimOffence : uint8
{
	Speeding,
	NoLightsAtNight,
	Collision,
	RedLight,       // reported by traffic lights (M5)
	DrivingTired
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimFined, ESimOffence, Offence, int32, Amount);

/**
 *  Watches the player truck and issues fines (ETS-style, always-on enforcement).
 *  Each offence has a cooldown so you're not fined every frame.
 */
UCLASS()
class USimPoliceSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USimPoliceSubsystem, STATGROUP_Tickables); }

	static USimPoliceSubsystem* Get(const UObject* WorldContext);

	/** issue a fine (also used by other systems, e.g. traffic lights) */
	UFUNCTION(BlueprintCallable, Category="Police")
	void Fine(ESimOffence Offence);

	UPROPERTY(BlueprintAssignable) FSimFined OnFined;

	UPROPERTY(EditAnywhere, Category="Police") bool bEnabled = true;
	/** km/h over the limit that is tolerated */
	UPROPERTY(EditAnywhere, Category="Police") float SpeedTolerance = 5.f;
	/** seconds you must be speeding before a fine */
	UPROPERTY(EditAnywhere, Category="Police") float SpeedingGrace = 3.f;
	/** real seconds between two fines of the same type */
	UPROPERTY(EditAnywhere, Category="Police") float Cooldown = 60.f;

	UPROPERTY(EditAnywhere, Category="Police") TMap<ESimOffence, int32> FineAmounts;

	USimPoliceSubsystem();

private:
	UFUNCTION() void HandleTruckHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	TMap<ESimOffence, float> LastFineTime;
	float SpeedingFor = 0.f;
	TWeakObjectPtr<ASimTruckPawn> BoundTruck;
};

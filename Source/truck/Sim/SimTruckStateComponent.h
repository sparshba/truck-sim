#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SimTypes.h"
#include "SimTruckStateComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimDamageEvent, ESimTruckPart, Part, float, NewDamage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSimStateWarning);

/**
 *  Fuel, wear/damage and driver fatigue for the player truck.
 *  ASimTruckPawn asks GetThrottleScale() so empty tanks / wrecked engines lose power.
 */
UCLASS(ClassGroup=(Sim), meta=(BlueprintSpawnableComponent))
class USimTruckStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USimTruckStateComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- fuel ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fuel") // litres
	float FuelCapacity = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fuel") // litres
	float Fuel = 600.f;

	/** litres per 100 km at full load, before eco-driving skill */
	UPROPERTY(EditAnywhere, Category="Fuel")
	float BaseConsumptionPer100Km = 35.f;

	UFUNCTION(BlueprintPure, Category="Fuel") float GetFuelFraction() const { return Fuel / FuelCapacity; }
	/** estimated km left at the current average consumption */
	UFUNCTION(BlueprintPure, Category="Fuel") float GetRangeKm() const;
	/** returns litres actually added */
	UFUNCTION(BlueprintCallable, Category="Fuel") float AddFuel(float Litres);

	// ---- damage ----
	UFUNCTION(BlueprintPure, Category="Damage") float GetDamage(ESimTruckPart Part) const;
	UFUNCTION(BlueprintPure, Category="Damage") float GetTotalDamage() const;
	UFUNCTION(BlueprintCallable, Category="Damage") void AddDamage(ESimTruckPart Part, float Amount);
	UFUNCTION(BlueprintCallable, Category="Damage") void RepairAll();

	/** impulse (kg*cm/s) below which a hit does nothing */
	UPROPERTY(EditAnywhere, Category="Damage") float HitImpulseThreshold = 5.0e6f;
	UPROPERTY(EditAnywhere, Category="Damage") float DamagePerImpulse = 1.5e-9f;
	/** slow wear per game-km (fraction) */
	UPROPERTY(EditAnywhere, Category="Damage") float WearPerKm = 0.00002f;

	// ---- fatigue ----
	/** game minutes driven since last sleep */
	UPROPERTY(BlueprintReadOnly, Category="Fatigue") float MinutesAwake = 0.f;
	/** ETS-like limit: 11 h */
	UPROPERTY(EditAnywhere, Category="Fatigue") float MaxMinutesAwake = 11.f * 60.f;

	UFUNCTION(BlueprintPure, Category="Fatigue") float GetFatigue() const { return FMath::Clamp(MinutesAwake / MaxMinutesAwake, 0.f, 1.5f); }
	UFUNCTION(BlueprintPure, Category="Fatigue") bool NeedsSleep() const { return MinutesAwake >= MaxMinutesAwake; }
	UFUNCTION(BlueprintCallable, Category="Fatigue") void Sleep();

	/** 0..1 multiplier the truck applies to throttle */
	UFUNCTION(BlueprintPure, Category="Truck") float GetThrottleScale() const;

	/** "truck" km driven this session (scaled like job distances) */
	UPROPERTY(BlueprintReadOnly, Category="Truck") float OdometerKm = 0.f;

	UPROPERTY(BlueprintAssignable) FSimDamageEvent OnDamaged;
	UPROPERTY(BlueprintAssignable) FSimStateWarning OnLowFuel;
	UPROPERTY(BlueprintAssignable) FSimStateWarning OnTired;

	/** load/save via the career save */
	void LoadFromSave();
	void WriteToSave() const;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY() TMap<ESimTruckPart, float> Damage;
	float AvgPer100Km = 30.f;
	bool bWarnedFuel = false;
	bool bWarnedTired = false;
};

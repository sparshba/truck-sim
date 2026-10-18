#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimTimeSubsystem.generated.h"

class ADirectionalLight;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSimDayChanged, int32, Day);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSimWeatherChanged, float, RainIntensity);

/**
 *  Game clock (accelerated), day/night sun movement, and simple rain weather.
 *  Clock unit = game minutes since day 1, 00:00.
 */
UCLASS()
class USimTimeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USimTimeSubsystem, STATGROUP_Tickables); }

	static USimTimeSubsystem* Get(const UObject* WorldContext);

	/** total game minutes */
	UFUNCTION(BlueprintPure, Category="Time") double GetGameMinutes() const { return GameMinutes; }
	UFUNCTION(BlueprintPure, Category="Time") int32 GetDay() const { return 1 + (int32)(GameMinutes / 1440.0); }
	UFUNCTION(BlueprintPure, Category="Time") float GetHourOfDay() const { return (float)FMath::Fmod(GameMinutes, 1440.0) / 60.f; }
	UFUNCTION(BlueprintPure, Category="Time") FText GetClockText() const;
	UFUNCTION(BlueprintPure, Category="Time") bool IsNight() const;

	/** skip forward (sleeping). Minutes of game time */
	UFUNCTION(BlueprintCallable, Category="Time") void AdvanceMinutes(float Minutes);
	UFUNCTION(BlueprintCallable, Category="Time") void SetGameMinutes(double Minutes);

	UFUNCTION(BlueprintPure, Category="Weather") float GetRainIntensity() const { return Rain; }
	UFUNCTION(BlueprintCallable, Category="Weather") void SetRainTarget(float Intensity);

	UPROPERTY(BlueprintAssignable) FSimDayChanged OnDayChanged;
	UPROPERTY(BlueprintAssignable) FSimWeatherChanged OnWeatherChanged;

	/** game minutes per real second (ETS default is ~19x => 0.32 min/s) */
	UPROPERTY(EditAnywhere, Category="Time") float MinutesPerSecond = 0.25f;
	UPROPERTY(EditAnywhere, Category="Time") float StartHour = 8.f;
	UPROPERTY(EditAnywhere, Category="Time") float SunriseHour = 6.f;
	UPROPERTY(EditAnywhere, Category="Time") float SunsetHour = 20.f;

	/** chance per game hour that the weather changes */
	UPROPERTY(EditAnywhere, Category="Weather") float WeatherChangeChancePerHour = 0.15f;

private:
	void UpdateSun();
	void RollWeather();

	double GameMinutes = 0.0;
	int32 LastDay = 1;
	double LastWeatherRollHour = 0.0;
	float Rain = 0.f;
	float RainTarget = 0.f;
	float LastBroadcastRain = 0.f;
	TWeakObjectPtr<ADirectionalLight> Sun;
};

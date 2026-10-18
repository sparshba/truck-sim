#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "SimMobileHUD.h"
#include "SimUserSettings.generated.h"

UENUM(BlueprintType)
enum class ESimUnits : uint8 { Metric, Imperial };

/**
 *  Player options, saved to GameUserSettings.ini.
 *  Registered as the engine's GameUserSettings class in DefaultEngine.ini.
 */
UCLASS(config=GameUserSettings, configdonotcheckdefaults)
class USimUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Settings", meta=(DisplayName="Get Sim User Settings"))
	static USimUserSettings* Get();

	UPROPERTY(config, BlueprintReadWrite, Category="Controls") ESimSteeringMode SteeringMode = ESimSteeringMode::WheelDrag;
	UPROPERTY(config, BlueprintReadWrite, Category="Controls") float SteeringSensitivity = 1.f;
	UPROPERTY(config, BlueprintReadWrite, Category="Controls") bool bAutomaticGearbox = true;

	UPROPERTY(config, BlueprintReadWrite, Category="Display") ESimUnits Units = ESimUnits::Metric;
	/** 0 = low .. 3 = epic; applied through scalability */
	UPROPERTY(config, BlueprintReadWrite, Category="Display") int32 GraphicsQuality = 1;
	UPROPERTY(config, BlueprintReadWrite, Category="Display") int32 TargetFPS = 30;

	UPROPERTY(config, BlueprintReadWrite, Category="Gameplay") float TrafficDensity = 1.f;
	UPROPERTY(config, BlueprintReadWrite, Category="Gameplay") bool bFinesEnabled = true;
	UPROPERTY(config, BlueprintReadWrite, Category="Gameplay") bool bShowTutorial = true;

	UPROPERTY(config, BlueprintReadWrite, Category="Audio") float MasterVolume = 1.f;
	UPROPERTY(config, BlueprintReadWrite, Category="Audio") float RadioVolume = 0.7f;

	/** pushes graphics/fps to the engine and saves */
	UFUNCTION(BlueprintCallable, Category="Settings") void ApplySimSettings();

	/** km/h or mph, for HUD text */
	UFUNCTION(BlueprintPure, Category="Settings") float ConvertSpeed(float Kmh) const { return Units == ESimUnits::Metric ? Kmh : Kmh * 0.621371f; }
	UFUNCTION(BlueprintPure, Category="Settings") FText GetSpeedUnitText() const;
};

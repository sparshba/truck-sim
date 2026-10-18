#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SimWorldSettings.generated.h"

/**
 *  Project-wide sim settings (Project Settings > Game > Truck Sim World).
 */
UCLASS(config=Game, defaultconfig, meta=(DisplayName="Truck Sim World"))
class USimWorldSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** India, UK, Japan... drive on the left. Affects lanes, AI and the cab seat side. */
	UPROPERTY(config, EditAnywhere, BlueprintReadOnly, Category="Roads")
	bool bLeftHandTraffic = true;

	static const USimWorldSettings* Get() { return GetDefault<USimWorldSettings>(); }
	static bool LeftHandTraffic() { return Get()->bLeftHandTraffic; }
};

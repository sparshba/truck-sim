#pragma once

#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "SimTruckWheels.generated.h"

/** Steered front axle wheel of the semi truck */
UCLASS()
class USimTruckWheelSteer : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	USimTruckWheelSteer();
};

/** Driven rear (tandem) axle wheel of the semi truck */
UCLASS()
class USimTruckWheelDrive : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	USimTruckWheelDrive();
};

/** Free-rolling trailer wheel */
UCLASS()
class USimTrailerWheel : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	USimTrailerWheel();
};

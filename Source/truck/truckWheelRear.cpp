// Copyright Epic Games, Inc. All Rights Reserved.

#include "truckWheelRear.h"
#include "UObject/ConstructorHelpers.h"

UtruckWheelRear::UtruckWheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
}
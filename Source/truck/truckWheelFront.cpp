// Copyright Epic Games, Inc. All Rights Reserved.

#include "truckWheelFront.h"
#include "UObject/ConstructorHelpers.h"

UtruckWheelFront::UtruckWheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	MaxSteerAngle = 40.f;
}
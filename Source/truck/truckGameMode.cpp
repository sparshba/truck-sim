// Copyright Epic Games, Inc. All Rights Reserved.

#include "truckGameMode.h"
#include "truckPlayerController.h"

AtruckGameMode::AtruckGameMode()
{
	PlayerControllerClass = AtruckPlayerController::StaticClass();
}

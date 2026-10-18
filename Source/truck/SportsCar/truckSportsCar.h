// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "truckPawn.h"
#include "truckSportsCar.generated.h"

/**
 *  Sports car wheeled vehicle implementation
 */
UCLASS(abstract)
class AtruckSportsCar : public AtruckPawn
{
	GENERATED_BODY()
	
public:

	AtruckSportsCar();
};

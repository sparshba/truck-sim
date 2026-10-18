#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimTrafficLight.generated.h"

class ASimRoadNode;
class ASimRoad;

UENUM(BlueprintType)
enum class ESimLightState : uint8 { Green, Amber, Red };

/**
 *  Controls a junction (one ASimRoadNode). Every road arriving at the node gets
 *  its own green phase in turn. Also fines the player for running a red.
 */
UCLASS(Blueprintable)
class ASimTrafficLight : public AActor
{
	GENERATED_BODY()

public:
	ASimTrafficLight();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Traffic")
	TObjectPtr<ASimRoadNode> Junction;

	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="s")) float GreenTime = 15.f;
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="s")) float AmberTime = 3.f;
	/** all-red gap between phases */
	UPROPERTY(EditAnywhere, Category="Traffic", meta=(Units="s")) float ClearTime = 2.f;

	/** light state for traffic arriving on Road */
	UFUNCTION(BlueprintPure, Category="Traffic")
	ESimLightState GetStateFor(const ASimRoad* Road) const;

	/** Blueprint hook to update light meshes */
	UFUNCTION(BlueprintImplementableEvent, Category="Traffic")
	void OnPhaseChanged(int32 PhaseIndex);

	UFUNCTION(BlueprintPure, Category="Traffic")
	const TArray<ASimRoad*>& GetIncomingRoads() const { return Incoming; }

private:
	void CheckPlayerRedLight();

	TArray<ASimRoad*> Incoming;
	int32 Phase = 0;
	float PhaseTime = 0.f;
	bool bPlayerInside = false;
};

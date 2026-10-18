#pragma once

#include "CoreMinimal.h"
#include "Components/AudioComponent.h"
#include "SimRadioComponent.generated.h"

class USoundBase;

USTRUCT(BlueprintType)
struct FSimRadioStation
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	/** only music you have the rights to ship (your own / royalty-free) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<USoundBase>> Tracks;
};

/**
 *  In-cab radio: a list of "stations", each a shuffled playlist of imported audio.
 *  Fill Stations in the truck Blueprint.
 */
UCLASS(ClassGroup=(Sim), meta=(BlueprintSpawnableComponent))
class USimRadioComponent : public UAudioComponent
{
	GENERATED_BODY()

public:
	USimRadioComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Radio")
	TArray<FSimRadioStation> Stations;

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category="Radio") void TogglePower();
	UFUNCTION(BlueprintCallable, Category="Radio") void NextStation();
	UFUNCTION(BlueprintCallable, Category="Radio") void PrevStation();
	UFUNCTION(BlueprintCallable, Category="Radio") void SetVolume(float Volume);

	UFUNCTION(BlueprintPure, Category="Radio") bool IsOn() const { return bOn; }
	UFUNCTION(BlueprintPure, Category="Radio") FText GetStationName() const;

private:
	UFUNCTION() void HandleTrackFinished();
	void PlayRandomTrack();

	int32 Station = 0;
	bool bOn = false;
};

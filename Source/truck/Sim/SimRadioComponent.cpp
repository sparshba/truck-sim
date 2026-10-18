#include "SimRadioComponent.h"
#include "Sound/SoundBase.h"
#include "SimUserSettings.h"

USimRadioComponent::USimRadioComponent()
{
	bAutoActivate = false;
	bAllowSpatialization = false; // plays "inside the cab"
	OnAudioFinished.AddDynamic(this, &USimRadioComponent::HandleTrackFinished);
}

void USimRadioComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const USimUserSettings* S = USimUserSettings::Get()) { SetVolume(S->RadioVolume * S->MasterVolume); }
}

void USimRadioComponent::TogglePower()
{
	bOn = !bOn;
	if (bOn) { PlayRandomTrack(); } else { Stop(); }
}

void USimRadioComponent::NextStation()
{
	if (Stations.Num() == 0) { return; }
	Station = (Station + 1) % Stations.Num();
	if (bOn) { PlayRandomTrack(); }
}

void USimRadioComponent::PrevStation()
{
	if (Stations.Num() == 0) { return; }
	Station = (Station + Stations.Num() - 1) % Stations.Num();
	if (bOn) { PlayRandomTrack(); }
}

void USimRadioComponent::SetVolume(float Volume)
{
	SetVolumeMultiplier(FMath::Clamp(Volume, 0.f, 1.f));
}

FText USimRadioComponent::GetStationName() const
{
	return Stations.IsValidIndex(Station) ? Stations[Station].Name : FText::GetEmpty();
}

void USimRadioComponent::PlayRandomTrack()
{
	if (!Stations.IsValidIndex(Station) || Stations[Station].Tracks.Num() == 0) { Stop(); return; }
	const TArray<TObjectPtr<USoundBase>>& Tracks = Stations[Station].Tracks;
	SetSound(Tracks[FMath::RandRange(0, Tracks.Num() - 1)]);
	Play();
}

void USimRadioComponent::HandleTrackFinished()
{
	if (bOn) { PlayRandomTrack(); }
}

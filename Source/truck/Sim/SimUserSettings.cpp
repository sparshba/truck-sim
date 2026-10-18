#include "SimUserSettings.h"
#include "Engine/Engine.h"

USimUserSettings* USimUserSettings::Get()
{
	return GEngine ? Cast<USimUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void USimUserSettings::ApplySimSettings()
{
	SetOverallScalabilityLevel(FMath::Clamp(GraphicsQuality, 0, 3));
	SetFrameRateLimit((float)FMath::Clamp(TargetFPS, 30, 120));
	ApplySettings(false);
	SaveSettings();
}

FText USimUserSettings::GetSpeedUnitText() const
{
	return FText::FromString(Units == ESimUnits::Metric ? TEXT("km/h") : TEXT("mph"));
}

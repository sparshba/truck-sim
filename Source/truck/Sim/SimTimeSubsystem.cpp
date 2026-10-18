#include "SimTimeSubsystem.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "EngineUtils.h"
#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "SimBusinessSubsystem.h"

USimTimeSubsystem* USimTimeSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<USimTimeSubsystem>() : nullptr;
}

void USimTimeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	GameMinutes = StartHour * 60.0;
	if (const USimGameInstance* GI = USimGameInstance::Get(&InWorld))
	{
		if (GI->GetSave() && GI->GetSave()->bHasClock) { GameMinutes = GI->GetSave()->GameMinutes; }
	}
	LastDay = GetDay();
	LastWeatherRollHour = GameMinutes / 60.0;

	// first directional light in the level is the sun
	TActorIterator<ADirectionalLight> It(&InWorld);
	if (It)
	{
		Sun = *It;
		Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	}
	UpdateSun();
}

void USimTimeSubsystem::Tick(float DeltaTime)
{
	if (!GetWorld() || !GetWorld()->IsGameWorld()) { return; }

	GameMinutes += DeltaTime * MinutesPerSecond;

	if (GetDay() != LastDay)
	{
		LastDay = GetDay();
		if (USimBusinessSubsystem* Biz = USimBusinessSubsystem::Get(this)) { Biz->OnNewDay(LastDay); }
		OnDayChanged.Broadcast(LastDay);
	}

	// weather: roll once per game hour, then fade toward the target
	const double Hour = GameMinutes / 60.0;
	if (Hour - LastWeatherRollHour >= 1.0)
	{
		LastWeatherRollHour = Hour;
		RollWeather();
	}
	Rain = FMath::FInterpConstantTo(Rain, RainTarget, DeltaTime, 0.02f);
	// notify in 5% steps so listeners (rain FX, wipers HUD) aren't spammed
	if (FMath::Abs(Rain - LastBroadcastRain) >= 0.05f || (Rain == RainTarget && Rain != LastBroadcastRain))
	{
		LastBroadcastRain = Rain;
		OnWeatherChanged.Broadcast(Rain);
	}

	UpdateSun();
}

void USimTimeSubsystem::RollWeather()
{
	if (FMath::FRand() < WeatherChangeChancePerHour)
	{
		// mostly dry, sometimes light or heavy rain
		const float R = FMath::FRand();
		RainTarget = R < 0.6f ? 0.f : (R < 0.9f ? 0.4f : 1.f);
	}
}

void USimTimeSubsystem::SetRainTarget(float Intensity)
{
	RainTarget = FMath::Clamp(Intensity, 0.f, 1.f);
}

void USimTimeSubsystem::AdvanceMinutes(float Minutes)
{
	GameMinutes += FMath::Max(0.f, Minutes);
	if (GetDay() != LastDay)
	{
		LastDay = GetDay();
		if (USimBusinessSubsystem* Biz = USimBusinessSubsystem::Get(this)) { Biz->OnNewDay(LastDay); }
		OnDayChanged.Broadcast(LastDay);
	}
	UpdateSun();
}

void USimTimeSubsystem::SetGameMinutes(double Minutes)
{
	GameMinutes = FMath::Max(0.0, Minutes);
	LastDay = GetDay();
	UpdateSun();
}

bool USimTimeSubsystem::IsNight() const
{
	const float H = GetHourOfDay();
	return H < SunriseHour || H >= SunsetHour;
}

FText USimTimeSubsystem::GetClockText() const
{
	const int32 Total = (int32)FMath::Fmod(GameMinutes, 1440.0);
	return FText::FromString(FString::Printf(TEXT("Day %d  %02d:%02d"), GetDay(), Total / 60, Total % 60));
}

void USimTimeSubsystem::UpdateSun()
{
	ADirectionalLight* Light = Sun.Get();
	if (!Light) { return; }

	// map sunrise..sunset to sun elevation 0..180 degrees; below horizon at night
	const float H = GetHourOfDay();
	const float DayLen = SunsetHour - SunriseHour;
	const float T = (H - SunriseHour) / DayLen; // 0 at sunrise, 1 at sunset
	const float Elevation = FMath::Sin(T * PI) * 70.f; // max 70 deg at noon, negative at night
	const float Pitch = -FMath::Clamp(Elevation, -20.f, 90.f);
	const float Yaw = FMath::Lerp(90.f, 270.f, FMath::Clamp(T, 0.f, 1.f)); // east -> west
	Light->SetActorRotation(FRotator(Pitch, Yaw, 0.f));

	// dim at night and under rain clouds
	const float Day = FMath::Clamp(Elevation / 15.f, 0.f, 1.f);
	Light->GetLightComponent()->SetIntensity(FMath::Lerp(0.05f, 10.f, Day) * FMath::Lerp(1.f, 0.35f, Rain));
}

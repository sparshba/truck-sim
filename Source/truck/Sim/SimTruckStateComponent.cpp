#include "SimTruckStateComponent.h"
#include "SimTruckPawn.h"
#include "SimTrailer.h"
#include "SimTimeSubsystem.h"
#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	constexpr float DistanceScale = 19.f; // same scale as job distances
}

USimTruckStateComponent::USimTruckStateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.2f; // cheap on mobile
	for (uint8 i = 0; i <= (uint8)ESimTruckPart::Wheels; ++i) { Damage.Add((ESimTruckPart)i, 0.f); }
}

void USimTruckStateComponent::BeginPlay()
{
	Super::BeginPlay();
	if (ASimTruckPawn* Truck = Cast<ASimTruckPawn>(GetOwner()))
	{
		Truck->GetMesh()->SetNotifyRigidBodyCollision(true);
		Truck->GetMesh()->OnComponentHit.AddDynamic(this, &USimTruckStateComponent::HandleHit);
	}
	LoadFromSave();
}

void USimTruckStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ASimTruckPawn* Truck = Cast<ASimTruckPawn>(GetOwner());
	if (!Truck) { return; }
	UChaosWheeledVehicleMovementComponent* Move = Truck->GetChaosVehicleMovement();

	// ---- distance & fuel ----
	const float SpeedCm = FMath::Abs(Move->GetForwardSpeed());
	const float Km = SpeedCm * DeltaTime / 100000.f * DistanceScale;
	OdometerKm += Km;

	const float Throttle = Move->GetThrottleInput();
	const float TrailerKg = Truck->GetTrailer() ? Truck->GetTrailer()->EmptyMass + Truck->GetTrailer()->CargoMass : 0.f;
	float Eco = 1.f;
	if (const USimGameInstance* GI = USimGameInstance::Get(this)) { Eco -= 0.03f * GI->GetSkillLevel(ESimSkill::EcoDriving); }
	const float Per100 = BaseConsumptionPer100Km * (0.35f + 0.65f * Throttle) * (0.7f + TrailerKg / 40000.f) * Eco;

	// engine idling still burns a little (~2 l/h game time)
	const float IdleLitres = 2.f / 60.f * DeltaTime * (USimTimeSubsystem::Get(this) ? USimTimeSubsystem::Get(this)->MinutesPerSecond : 0.25f);
	Fuel = FMath::Max(0.f, Fuel - Km * Per100 / 100.f - IdleLitres);
	if (Km > 0.f) { AvgPer100Km = FMath::Lerp(AvgPer100Km, Per100, 0.01f); }

	if (GetFuelFraction() < 0.1f && !bWarnedFuel) { bWarnedFuel = true; OnLowFuel.Broadcast(); }
	if (GetFuelFraction() > 0.15f) { bWarnedFuel = false; }

	// ---- wear ----
	if (Km > 0.f)
	{
		Damage[ESimTruckPart::Engine] = FMath::Min(1.f, Damage[ESimTruckPart::Engine] + Km * WearPerKm);
		Damage[ESimTruckPart::Transmission] = FMath::Min(1.f, Damage[ESimTruckPart::Transmission] + Km * WearPerKm);
		Damage[ESimTruckPart::Wheels] = FMath::Min(1.f, Damage[ESimTruckPart::Wheels] + Km * WearPerKm * 1.5f);
	}

	// ---- fatigue (only while moving or engine running) ----
	if (const USimTimeSubsystem* Time = USimTimeSubsystem::Get(this))
	{
		MinutesAwake += DeltaTime * Time->MinutesPerSecond;
	}
	if (NeedsSleep() && !bWarnedTired) { bWarnedTired = true; OnTired.Broadcast(); }
}

float USimTruckStateComponent::GetRangeKm() const
{
	return AvgPer100Km > 0.f ? Fuel / AvgPer100Km * 100.f : 0.f;
}

float USimTruckStateComponent::AddFuel(float Litres)
{
	const float Added = FMath::Clamp(Litres, 0.f, FuelCapacity - Fuel);
	Fuel += Added;
	return Added;
}

float USimTruckStateComponent::GetDamage(ESimTruckPart Part) const
{
	const float* D = Damage.Find(Part);
	return D ? *D : 0.f;
}

float USimTruckStateComponent::GetTotalDamage() const
{
	float Sum = 0.f;
	for (const auto& P : Damage) { Sum += P.Value; }
	return Damage.Num() ? Sum / Damage.Num() : 0.f;
}

void USimTruckStateComponent::AddDamage(ESimTruckPart Part, float Amount)
{
	float& D = Damage.FindOrAdd(Part);
	D = FMath::Clamp(D + Amount, 0.f, 1.f);
	OnDamaged.Broadcast(Part, D);
}

void USimTruckStateComponent::RepairAll()
{
	for (auto& P : Damage) { P.Value = 0.f; }
}

void USimTruckStateComponent::Sleep()
{
	MinutesAwake = 0.f;
	bWarnedTired = false;
}

float USimTruckStateComponent::GetThrottleScale() const
{
	if (Fuel <= 0.f) { return 0.f; }
	// a wrecked engine keeps 40% power so you can limp to a garage
	const float EngineFactor = 1.f - 0.6f * GetDamage(ESimTruckPart::Engine);
	const float GearFactor = 1.f - 0.2f * GetDamage(ESimTruckPart::Transmission);
	return FMath::Clamp(EngineFactor * GearFactor, 0.f, 1.f);
}

void USimTruckStateComponent::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	ASimTruckPawn* Truck = Cast<ASimTruckPawn>(GetOwner());
	if (!Truck || (OtherActor && OtherActor == Truck->GetTrailer())) { return; }

	const float Impulse = NormalImpulse.Size();
	if (Impulse < HitImpulseThreshold) { return; }
	const float Amount = (Impulse - HitImpulseThreshold) * DamagePerImpulse;

	// front hits damage the cab + engine, everything stresses the chassis
	const FVector LocalHit = Truck->GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
	if (LocalHit.X > 100.f)
	{
		AddDamage(ESimTruckPart::Cabin, Amount);
		AddDamage(ESimTruckPart::Engine, Amount * 0.5f);
	}
	AddDamage(ESimTruckPart::Chassis, Amount * 0.6f);
	if (FMath::Abs(LocalHit.Z) < 80.f) { AddDamage(ESimTruckPart::Wheels, Amount * 0.3f); }
}

void USimTruckStateComponent::LoadFromSave()
{
	const USimGameInstance* GI = USimGameInstance::Get(this);
	const USimSaveGame* Save = GI ? GI->GetSave() : nullptr;
	if (!Save || !Save->bHasTruckState) { return; }
	Fuel = Save->Fuel;
	MinutesAwake = Save->MinutesAwake;
	for (const auto& P : Save->TruckDamage) { Damage.Add(P.Key, P.Value); }
}

void USimTruckStateComponent::WriteToSave() const
{
	USimGameInstance* GI = USimGameInstance::Get(this);
	USimSaveGame* Save = GI ? GI->GetSave() : nullptr;
	if (!Save) { return; }
	Save->bHasTruckState = true;
	Save->Fuel = Fuel;
	Save->MinutesAwake = MinutesAwake;
	Save->TruckDamage = Damage;
}

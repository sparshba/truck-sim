#pragma once

#include "CoreMinimal.h"
#include "SimTypes.generated.h"

class ASimCompanyDepot;

/** Player skills (ETS-style). Each has levels 0..MaxSkillLevel */
UENUM(BlueprintType)
enum class ESimSkill : uint8
{
	ADR,          // hazardous cargo classes
	LongDistance, // longer jobs + bonus pay
	HighValue,    // expensive cargo
	Fragile,      // fragile cargo
	Urgent,       // tight deadlines, bonus pay
	EcoDriving    // fuel use (used in M4)
};

/** Damageable truck parts */
UENUM(BlueprintType)
enum class ESimTruckPart : uint8
{
	Engine, Transmission, Chassis, Cabin, Wheels
};

/** Kind of goods a depot ships */
USTRUCT(BlueprintType)
struct FSimCargoType
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Units="kg")) float MinMassKg = 8000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Units="kg")) float MaxMassKg = 22000.f;
	/** base pay per km before bonuses */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float PayPerKm = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bFragile = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bHighValue = false;
	/** 0 = not dangerous, 1..3 needs that ADR skill level */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin=0, ClampMax=3)) int32 ADRClass = 0;
};

UENUM(BlueprintType)
enum class ESimJobState : uint8
{
	Offered,
	ToPickup,    // driving to the source depot to hook the trailer
	ToDelivery,  // trailer coupled, driving to destination
	Completed,
	Failed
};

USTRUCT(BlueprintType)
struct FSimJob
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Id = 0;
	UPROPERTY(BlueprintReadOnly) FSimCargoType Cargo;
	UPROPERTY(BlueprintReadOnly, meta=(Units="kg")) float MassKg = 0.f;
	UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<ASimCompanyDepot> Source;
	UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<ASimCompanyDepot> Destination;
	UPROPERTY(BlueprintReadOnly) float DistanceKm = 0.f;
	UPROPERTY(BlueprintReadOnly) int32 Pay = 0;
	UPROPERTY(BlueprintReadOnly) int32 XP = 0;
	UPROPERTY(BlueprintReadOnly) bool bUrgent = false;
	/** game-clock minutes allowed from accepting */
	UPROPERTY(BlueprintReadOnly) float TimeLimitMinutes = 0.f;
	UPROPERTY(BlueprintReadOnly) ESimJobState State = ESimJobState::Offered;
};

/** Result shown on the delivery screen */
USTRUCT(BlueprintType)
struct FSimDeliveryResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 BasePay = 0;
	UPROPERTY(BlueprintReadOnly) int32 DamagePenalty = 0;
	UPROPERTY(BlueprintReadOnly) int32 LatePenalty = 0;
	UPROPERTY(BlueprintReadOnly) int32 ParkingBonusXP = 0;
	UPROPERTY(BlueprintReadOnly) int32 TotalPay = 0;
	UPROPERTY(BlueprintReadOnly) int32 TotalXP = 0;
	/** 0..1 */
	UPROPERTY(BlueprintReadOnly) float CargoDamage = 0.f;
	UPROPERTY(BlueprintReadOnly) bool bLate = false;
};

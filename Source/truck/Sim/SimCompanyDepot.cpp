#include "SimCompanyDepot.h"
#include "SimTrailer.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"

ASimCompanyDepot::ASimCompanyDepot()
{
#if WITH_EDITORONLY_DATA
	// GPS/jobs/traffic need the whole network: never stream this actor out
	bIsSpatiallyLoaded = false;
#endif
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	DropZone = CreateDefaultSubobject<UBoxComponent>(TEXT("Drop Zone"));
	DropZone->SetupAttachment(RootComponent);
	DropZone->SetBoxExtent(FVector(900.f, 250.f, 300.f)); // one trailer bay
	DropZone->SetRelativeLocation(FVector(0.f, 1500.f, 300.f));
	DropZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DropZone->ShapeColor = FColor::Green;

	TrailerSpawn = CreateDefaultSubobject<UArrowComponent>(TEXT("Trailer Spawn"));
	TrailerSpawn->SetupAttachment(RootComponent);
	TrailerSpawn->SetRelativeLocation(FVector(0.f, -1500.f, 150.f));
	TrailerSpawn->ArrowSize = 5.f;
	TrailerSpawn->ArrowColor = FColor::Orange;

	TrailerClass = ASimTrailer::StaticClass();

	// sensible default market so a placed depot works out of the box
	auto Add = [this](const TCHAR* Name, float PayKm, bool bFragile, bool bValue, int32 ADR)
	{
		FSimCargoType C;
		C.Name = FText::FromString(Name);
		C.PayPerKm = PayKm;
		C.bFragile = bFragile;
		C.bHighValue = bValue;
		C.ADRClass = ADR;
		CargoOffered.Add(C);
	};
	Add(TEXT("Building Materials"), 28.f, false, false, 0);
	Add(TEXT("Canned Food"),        30.f, false, false, 0);
	Add(TEXT("Glassware"),          38.f, true,  false, 0);
	Add(TEXT("Electronics"),        45.f, true,  true,  0);
	Add(TEXT("Diesel"),             42.f, false, false, 2);
}

FTransform ASimCompanyDepot::GetTrailerSpawnTransform() const
{
	return TrailerSpawn->GetComponentTransform();
}

FVector ASimCompanyDepot::GetDropLocation() const
{
	return DropZone->GetComponentLocation();
}

float ASimCompanyDepot::GetParkingScore(const ASimTrailer* Trailer) const
{
	if (!Trailer) { return 0.f; }
	const FTransform Box = DropZone->GetComponentTransform();
	const FVector Local = Box.InverseTransformPosition(Trailer->GetActorLocation());
	const FVector Ext = DropZone->GetUnscaledBoxExtent();
	if (FMath::Abs(Local.X) > Ext.X || FMath::Abs(Local.Y) > Ext.Y) { return 0.f; }

	// score: centred and lined up with the bay (either direction)
	const float Centre = 1.f - FMath::Clamp(FMath::Abs(Local.Y) / Ext.Y, 0.f, 1.f);
	const float Align = FMath::Abs(FVector::DotProduct(Trailer->GetActorForwardVector(), DropZone->GetForwardVector()));
	return FMath::Clamp(Centre * 0.4f + FMath::Pow(Align, 8.f) * 0.6f, 0.f, 1.f);
}

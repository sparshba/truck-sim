#include "SimJobSubsystem.h"
#include "SimCompanyDepot.h"
#include "SimTruckPawn.h"
#include "SimTrailer.h"
#include "SimGPSComponent.h"
#include "SimRoadNetwork.h"
#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "SimTimeSubsystem.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// world is smaller than "real" distances (ETS uses ~1:19); pay as if real size
	constexpr float DistanceScale = 19.f;
}

void USimJobSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Depots.Reset();
	for (TActorIterator<ASimCompanyDepot> It(&InWorld); It; ++It)
	{
		Depots.Add(*It);
	}
	RefreshMarket();
}

float USimJobSubsystem::GetGameMinutes() const
{
	const USimTimeSubsystem* Time = USimTimeSubsystem::Get(this);
	return Time ? (float)Time->GetGameMinutes() : GetWorld()->GetTimeSeconds() * TimeScale;
}

float USimJobSubsystem::GetMinutesRemaining() const
{
	if (!HasActiveJob()) { return 0.f; }
	return ActiveJob.TimeLimitMinutes - (GetGameMinutes() - AcceptedAtMinutes);
}

ASimTruckPawn* USimJobSubsystem::GetPlayerTruck() const
{
	return Cast<ASimTruckPawn>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
}

void USimJobSubsystem::PointGPSAt(const FVector& Location) const
{
	if (ASimTruckPawn* Truck = GetPlayerTruck())
	{
		if (USimGPSComponent* GPS = Truck->GetGPS()) { GPS->SetDestination(Location); }
	}
}

void USimJobSubsystem::Tick(float DeltaTime)
{
	if (!GetWorld() || !GetWorld()->IsGameWorld()) { return; }

	if (GetGameMinutes() - LastRefresh > MarketRefreshMinutes) { RefreshMarket(); }

	// bind to the player truck's coupling events once it exists (pawn may respawn)
	ASimTruckPawn* Truck = GetPlayerTruck();
	if (Truck && BoundTruck.Get() != Truck)
	{
		Truck->OnCouplingChanged.AddUniqueDynamic(this, &USimJobSubsystem::HandleCoupling);
		BoundTruck = Truck;
	}

	// trailer destroyed somehow -> job fails
	if (HasActiveJob() && !IsValid(JobTrailer))
	{
		ActiveJob.State = ESimJobState::Failed;
		OnJobCancelled.Broadcast(ActiveJob);
	}
}

void USimJobSubsystem::RefreshMarket()
{
	LastRefresh = GetGameMinutes();
	Market.Reset();
	if (Depots.Num() < 2) { return; }

	for (ASimCompanyDepot* From : Depots)
	{
		if (!From || From->CargoOffered.Num() == 0) { continue; }
		TArray<FSimJob>& Jobs = Market.Add(From);
		for (int32 i = 0; i < JobsPerDepot; ++i)
		{
			ASimCompanyDepot* To = nullptr;
			do { To = Depots[FMath::RandRange(0, Depots.Num() - 1)]; } while (To == From);
			const FSimCargoType& Cargo = From->CargoOffered[FMath::RandRange(0, From->CargoOffered.Num() - 1)];
			Jobs.Add(MakeJob(From, To, Cargo));
		}
	}
}

FSimJob USimJobSubsystem::MakeJob(ASimCompanyDepot* From, ASimCompanyDepot* To, const FSimCargoType& Cargo)
{
	FSimJob Job;
	Job.Id = NextJobId++;
	Job.Cargo = Cargo;
	Job.MassKg = FMath::RoundToFloat(FMath::FRandRange(Cargo.MinMassKg, Cargo.MaxMassKg) / 100.f) * 100.f;
	Job.Source = From;
	Job.Destination = To;

	float Cm = FVector::Dist(From->GetActorLocation(), To->GetActorLocation()) * 1.3f;
	if (USimRoadNetwork* Net = GetWorld()->GetSubsystem<USimRoadNetwork>())
	{
		const FSimRoute Route = Net->FindRoute(From->GetDropLocation(), To->GetDropLocation());
		if (Route.IsValid()) { Cm = Route.LengthCm; }
	}
	Job.DistanceKm = Cm / 100000.f * DistanceScale;

	Job.bUrgent = FMath::FRand() < 0.25f;
	// ~ 60 km/h average in game time, urgent jobs get 30% less time
	Job.TimeLimitMinutes = FMath::Max(30.f, Job.DistanceKm / 60.f * 60.f * (Job.bUrgent ? 1.0f : 1.4f) + 30.f);

	float Pay = Job.DistanceKm * Cargo.PayPerKm * (0.7f + Job.MassKg / 40000.f);
	if (Job.bUrgent) { Pay *= 1.25f; }
	Job.Pay = FMath::RoundToInt(Pay);
	Job.XP = FMath::RoundToInt(Job.DistanceKm * 4.f * (Cargo.bFragile ? 1.2f : 1.f) * (Cargo.ADRClass > 0 ? 1.3f : 1.f));
	return Job;
}

TArray<FSimJob> USimJobSubsystem::GetMarket(ASimCompanyDepot* Depot)
{
	if (const TArray<FSimJob>* Jobs = Market.Find(Depot)) { return *Jobs; }
	return {};
}

TArray<FSimJob> USimJobSubsystem::GetAllMarketJobs()
{
	TArray<FSimJob> All;
	for (const auto& Pair : Market) { All.Append(Pair.Value); }
	return All;
}

bool USimJobSubsystem::CanTakeJob(const FSimJob& Job) const
{
	const USimGameInstance* GI = USimGameInstance::Get(this);
	if (!GI) { return true; }
	if (Job.Cargo.ADRClass > GI->GetSkillLevel(ESimSkill::ADR)) { return false; }
	if (Job.Cargo.bFragile && GI->GetSkillLevel(ESimSkill::Fragile) < 1) { return false; }
	if (Job.Cargo.bHighValue && GI->GetSkillLevel(ESimSkill::HighValue) < 1) { return false; }
	if (Job.bUrgent && GI->GetSkillLevel(ESimSkill::Urgent) < 1) { return false; }
	// long distance skill: +250 km allowed range per level, base 250
	if (Job.DistanceKm > 250.f * (1 + GI->GetSkillLevel(ESimSkill::LongDistance))) { return false; }
	return true;
}

bool USimJobSubsystem::AcceptJob(int32 JobId)
{
	if (HasActiveJob()) { return false; }

	for (auto& Pair : Market)
	{
		const int32 Index = Pair.Value.IndexOfByPredicate([JobId](const FSimJob& J) { return J.Id == JobId; });
		if (Index == INDEX_NONE) { continue; }

		FSimJob Job = Pair.Value[Index];
		ASimCompanyDepot* From = Job.Source.Get();
		if (!From || !Job.Destination.IsValid() || !CanTakeJob(Job)) { return false; }

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		TSubclassOf<ASimTrailer> Cls = From->TrailerClass ? From->TrailerClass : TSubclassOf<ASimTrailer>(ASimTrailer::StaticClass());
		JobTrailer = GetWorld()->SpawnActor<ASimTrailer>(Cls, From->GetTrailerSpawnTransform(), Params);
		if (!JobTrailer) { return false; }
		JobTrailer->SetCargoMass(Job.MassKg);
		JobTrailer->ResetCargoDamage();

		Pair.Value.RemoveAt(Index);
		Job.State = ESimJobState::ToPickup;
		ActiveJob = Job;
		AcceptedAtMinutes = GetGameMinutes();

		PointGPSAt(JobTrailer->GetActorLocation());
		OnJobAccepted.Broadcast(ActiveJob);
		return true;
	}
	return false;
}

void USimJobSubsystem::CancelJob()
{
	if (!HasActiveJob()) { return; }
	if (USimGameInstance* GI = USimGameInstance::Get(this))
	{
		// fine may push money negative only up to zero
		GI->AddMoney(-FMath::Min<int64>(CancelFine, GI->GetMoney()));
	}
	if (ASimTruckPawn* Truck = GetPlayerTruck())
	{
		if (Truck->GetTrailer() == JobTrailer) { Truck->ToggleCoupling(); }
	}
	if (JobTrailer) { JobTrailer->Destroy(); JobTrailer = nullptr; }
	ActiveJob.State = ESimJobState::Failed;
	OnJobCancelled.Broadcast(ActiveJob);
}

void USimJobSubsystem::HandleCoupling(ASimTrailer* Trailer)
{
	if (!HasActiveJob()) { return; }

	// picked up the job trailer
	if (Trailer && Trailer == JobTrailer && ActiveJob.State == ESimJobState::ToPickup)
	{
		ActiveJob.State = ESimJobState::ToDelivery;
		if (ASimCompanyDepot* To = ActiveJob.Destination.Get()) { PointGPSAt(To->GetDropLocation()); }
		OnCargoPickedUp.Broadcast(ActiveJob);
		return;
	}

	// dropped a trailer: delivered if it's ours and it's in the destination bay
	if (!Trailer && ActiveJob.State == ESimJobState::ToDelivery && JobTrailer)
	{
		ASimCompanyDepot* To = ActiveJob.Destination.Get();
		if (!To || To->GetParkingScore(JobTrailer) <= 0.f) { return; } // dropped elsewhere: can re-hook

		const FSimDeliveryResult Result = ScoreDelivery();
		if (USimGameInstance* GI = USimGameInstance::Get(this))
		{
			GI->AddMoney(Result.TotalPay);
			GI->AddXP(Result.TotalXP);
			if (USimSaveGame* Save = GI->GetSave())
			{
				Save->JobsCompleted++;
				Save->KmDriven += ActiveJob.DistanceKm;
			}
			GI->SaveCareer(); // autosave after each delivery
		}
		ActiveJob.State = ESimJobState::Completed;
		OnJobDelivered.Broadcast(ActiveJob, Result);

		if (ASimTruckPawn* Truck = GetPlayerTruck())
		{
			if (USimGPSComponent* GPS = Truck->GetGPS()) { GPS->ClearDestination(); }
		}
		// the company takes the trailer
		JobTrailer->SetLifeSpan(5.f);
		JobTrailer = nullptr;
	}
}

FSimDeliveryResult USimJobSubsystem::ScoreDelivery() const
{
	FSimDeliveryResult R;
	R.BasePay = ActiveJob.Pay;
	R.CargoDamage = JobTrailer ? JobTrailer->GetCargoDamage() : 0.f;

	// fragile cargo loses value faster
	const float DamageWeight = ActiveJob.Cargo.bFragile ? 1.5f : 1.f;
	R.DamagePenalty = FMath::RoundToInt(R.BasePay * FMath::Clamp(R.CargoDamage * DamageWeight, 0.f, 1.f));

	const float Remaining = GetMinutesRemaining();
	R.bLate = Remaining < 0.f;
	if (R.bLate)
	{
		// lose 10% per late game-hour, up to 60%
		R.LatePenalty = FMath::RoundToInt(R.BasePay * FMath::Min(0.6f, -Remaining / 60.f * 0.1f + 0.1f));
	}

	const ASimCompanyDepot* To = ActiveJob.Destination.Get();
	const float Parking = To && JobTrailer ? To->GetParkingScore(JobTrailer) : 0.f;
	R.ParkingBonusXP = FMath::RoundToInt(Parking * 150.f);

	R.TotalPay = FMath::Max(0, R.BasePay - R.DamagePenalty - R.LatePenalty);
	R.TotalXP = ActiveJob.XP + R.ParkingBonusXP + (R.bLate ? 0 : ActiveJob.XP / 5);
	return R;
}

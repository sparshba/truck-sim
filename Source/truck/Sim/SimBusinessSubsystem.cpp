#include "SimBusinessSubsystem.h"
#include "SimGameInstance.h"
#include "SimTruckConfig.h"
#include "SimTruckPawn.h"
#include "SimTruckStateComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Kismet/GameplayStatics.h"

USimBusinessSubsystem* USimBusinessSubsystem::Get(const UObject* WorldContext)
{
	const UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContext);
	return GI ? GI->GetSubsystem<USimBusinessSubsystem>() : nullptr;
}

USimSaveGame* USimBusinessSubsystem::GetSave() const
{
	const USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	return GI ? GI->GetSave() : nullptr;
}

bool USimBusinessSubsystem::PayOrFail(int64 Amount) const
{
	USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	return GI && GI->AddMoney(-Amount);
}

// ---------------- trucks ----------------

int32 USimBusinessSubsystem::CountTrucksInGarage(int32 Garage) const
{
	const USimSaveGame* S = GetSave();
	if (!S) { return 0; }
	int32 N = 0;
	for (const FSimOwnedTruck& T : S->Trucks) { if (T.Garage == Garage) { ++N; } }
	return N;
}

bool USimBusinessSubsystem::BuyTruck(USimTruckConfig* Config, int32 Engine, int32 Gearbox, int32 Tank, FLinearColor Paint, int32 Garage)
{
	USimSaveGame* S = GetSave();
	const USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	if (!S || !Config || !GI || GI->GetLevel() < Config->RequiredLevel) { return false; }
	// trucks live in a garage once you own one; the very first truck can be "garage-less"
	if (Garage >= 0 && (!S->Garages.IsValidIndex(Garage) || CountTrucksInGarage(Garage) >= GetGarageSlots(Garage))) { return false; }
	if (!PayOrFail(Config->GetPrice(Engine, Gearbox, Tank))) { return false; }

	FSimOwnedTruck T;
	T.Config = Config;
	T.Engine = Engine;
	T.Gearbox = Gearbox;
	T.Tank = Tank;
	T.Paint = Paint;
	T.Garage = Garage;
	S->Trucks.Add(T);
	if (S->ActiveTruck < 0) { S->ActiveTruck = S->Trucks.Num() - 1; }
	return true;
}

int32 USimBusinessSubsystem::GetResaleValue(int32 TruckIndex) const
{
	const USimSaveGame* S = GetSave();
	if (!S || !S->Trucks.IsValidIndex(TruckIndex)) { return 0; }
	const FSimOwnedTruck& T = S->Trucks[TruckIndex];
	const USimTruckConfig* C = T.Config.LoadSynchronous();
	if (!C) { return 0; }
	// 70% when new, falling to 30% at 500 000 km
	const float Factor = FMath::Lerp(0.7f, 0.3f, FMath::Clamp(T.OdometerKm / 500000.f, 0.f, 1.f));
	return FMath::RoundToInt(C->GetPrice(T.Engine, T.Gearbox, T.Tank) * Factor);
}

bool USimBusinessSubsystem::SellTruck(int32 TruckIndex)
{
	USimSaveGame* S = GetSave();
	USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	if (!S || !GI || !S->Trucks.IsValidIndex(TruckIndex) || TruckIndex == S->ActiveTruck) { return false; }

	GI->AddMoney(GetResaleValue(TruckIndex));
	S->Trucks.RemoveAt(TruckIndex);

	// fix indices that pointed past the removed truck
	for (FSimDriver& D : S->Drivers)
	{
		if (D.Truck == TruckIndex) { D.Truck = -1; }
		else if (D.Truck > TruckIndex) { D.Truck--; }
	}
	if (S->ActiveTruck > TruckIndex) { S->ActiveTruck--; }
	return true;
}

bool USimBusinessSubsystem::UpgradeTruck(int32 TruckIndex, int32 Engine, int32 Gearbox, int32 Tank, FLinearColor Paint)
{
	USimSaveGame* S = GetSave();
	USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	if (!S || !GI || !S->Trucks.IsValidIndex(TruckIndex)) { return false; }
	FSimOwnedTruck& T = S->Trucks[TruckIndex];
	const USimTruckConfig* C = T.Config.LoadSynchronous();
	if (!C) { return false; }

	const int32 Old = C->GetPrice(T.Engine, T.Gearbox, T.Tank);
	const int32 New = C->GetPrice(Engine, Gearbox, Tank);
	const int64 Diff = New - Old;
	if (Diff > 0 && !PayOrFail(Diff)) { return false; }
	if (Diff < 0) { GI->AddMoney(-Diff / 2); }
	// repaint costs a flat fee
	if (!Paint.Equals(T.Paint) && !PayOrFail(1500)) { return false; }

	T.Engine = Engine;
	T.Gearbox = Gearbox;
	T.Tank = Tank;
	T.Paint = Paint;
	return true;
}

bool USimBusinessSubsystem::SetActiveTruck(int32 TruckIndex)
{
	USimSaveGame* S = GetSave();
	if (!S || !S->Trucks.IsValidIndex(TruckIndex)) { return false; }
	// can't drive a truck a hired driver is using
	for (FSimDriver& D : S->Drivers) { if (D.Truck == TruckIndex) { return false; } }
	S->ActiveTruck = TruckIndex;
	return true;
}

void USimBusinessSubsystem::ApplyActiveTruck(ASimTruckPawn* Pawn) const
{
	const USimSaveGame* S = GetSave();
	if (!Pawn || !S || !S->Trucks.IsValidIndex(S->ActiveTruck)) { return; }
	const FSimOwnedTruck& T = S->Trucks[S->ActiveTruck];
	const USimTruckConfig* C = T.Config.LoadSynchronous();
	if (!C) { return; }

	UChaosWheeledVehicleMovementComponent* Move = Pawn->GetChaosVehicleMovement();
	if (C->Engines.IsValidIndex(T.Engine))
	{
		Move->EngineSetup.MaxTorque = C->Engines[T.Engine].TorqueNm;
	}
	if (C->Gearboxes.IsValidIndex(T.Gearbox) && C->Gearboxes[T.Gearbox].ForwardRatios.Num() > 0)
	{
		Move->TransmissionSetup.ForwardGearRatios = C->Gearboxes[T.Gearbox].ForwardRatios;
		Move->TransmissionSetup.FinalRatio = C->Gearboxes[T.Gearbox].FinalRatio;
		Pawn->bHasRetarder = C->Gearboxes[T.Gearbox].bRetarder;
	}
	// engine/gearbox data is copied into the physics sim on recreate
	Move->RecreatePhysicsState();

	if (USimTruckStateComponent* State = Pawn->GetState())
	{
		if (C->Tanks.IsValidIndex(T.Tank))
		{
			State->FuelCapacity = C->Tanks[T.Tank].Litres;
			State->Fuel = FMath::Min(State->Fuel, State->FuelCapacity);
		}
	}
	Pawn->ApplyPaint(T.Paint);
}

// ---------------- garages ----------------

int32 USimBusinessSubsystem::GetGarageSlots(int32 Garage) const
{
	const USimSaveGame* S = GetSave();
	if (!S || !S->Garages.IsValidIndex(Garage)) { return 0; }
	static const int32 Slots[] = { 0, 1, 3, 5 };
	return Slots[FMath::Clamp(S->Garages[Garage].Size, 1, 3)];
}

int32 USimBusinessSubsystem::GetGarageUpgradePrice(int32 Garage) const
{
	const USimSaveGame* S = GetSave();
	if (!S || !S->Garages.IsValidIndex(Garage) || S->Garages[Garage].Size >= 3) { return 0; }
	return S->Garages[Garage].Size == 1 ? 120000 : 250000;
}

bool USimBusinessSubsystem::BuyGarage(FText City)
{
	USimSaveGame* S = GetSave();
	if (!S) { return false; }
	for (const FSimGarage& G : S->Garages) { if (G.City.EqualTo(City)) { return false; } } // one per city
	if (!PayOrFail(GaragePrice)) { return false; }
	FSimGarage G;
	G.City = City;
	S->Garages.Add(G);
	return true;
}

bool USimBusinessSubsystem::UpgradeGarage(int32 Garage)
{
	USimSaveGame* S = GetSave();
	const int32 Price = GetGarageUpgradePrice(Garage);
	if (!S || Price <= 0 || !PayOrFail(Price)) { return false; }
	S->Garages[Garage].Size++;
	return true;
}

// ---------------- drivers ----------------

bool USimBusinessSubsystem::HireDriver(int32 Garage)
{
	USimSaveGame* S = GetSave();
	if (!S || !S->Garages.IsValidIndex(Garage)) { return false; }

	int32 InGarage = 0;
	for (const FSimDriver& D : S->Drivers) { if (D.Garage == Garage) { ++InGarage; } }
	if (InGarage >= GetGarageSlots(Garage)) { return false; }
	if (!PayOrFail(HireCost)) { return false; }

	static const TCHAR* First[] = { TEXT("Alex"), TEXT("Sam"), TEXT("Jordan"), TEXT("Robin"), TEXT("Chris"), TEXT("Taylor"), TEXT("Morgan"), TEXT("Casey"), TEXT("Riley"), TEXT("Jamie") };
	static const TCHAR* Last[] = { TEXT("Novak"), TEXT("Berg"), TEXT("Costa"), TEXT("Klein"), TEXT("Moreau"), TEXT("Varga"), TEXT("Lund"), TEXT("Rossi"), TEXT("Weber"), TEXT("Silva") };
	FSimDriver D;
	D.Name = FString::Printf(TEXT("%s %s"), First[FMath::RandRange(0, 9)], Last[FMath::RandRange(0, 9)]);
	D.Garage = Garage;
	D.Skill = FMath::FRandRange(0.05f, 0.25f);
	S->Drivers.Add(D);
	return true;
}

bool USimBusinessSubsystem::FireDriver(int32 Driver)
{
	USimSaveGame* S = GetSave();
	if (!S || !S->Drivers.IsValidIndex(Driver)) { return false; }
	S->Drivers.RemoveAt(Driver);
	return true;
}

bool USimBusinessSubsystem::AssignTruck(int32 Driver, int32 TruckIndex)
{
	USimSaveGame* S = GetSave();
	if (!S || !S->Drivers.IsValidIndex(Driver)) { return false; }
	if (TruckIndex >= 0)
	{
		if (!S->Trucks.IsValidIndex(TruckIndex) || TruckIndex == S->ActiveTruck) { return false; }
		for (const FSimDriver& D : S->Drivers) { if (D.Truck == TruckIndex) { return false; } }
	}
	S->Drivers[Driver].Truck = TruckIndex;
	return true;
}

// ---------------- bank ----------------

int64 USimBusinessSubsystem::GetMaxLoan() const
{
	const USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	return GI ? FMath::Max<int64>(0, 100000LL * GI->GetLevel() - GetTotalDebt()) : 0;
}

int64 USimBusinessSubsystem::GetTotalDebt() const
{
	int64 Sum = 0;
	if (const USimSaveGame* S = GetSave()) { for (const FSimLoan& L : S->Loans) { Sum += L.Remaining; } }
	return Sum;
}

bool USimBusinessSubsystem::TakeLoan(int64 Amount, int32 Days)
{
	USimSaveGame* S = GetSave();
	USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	if (!S || !GI || Amount <= 0 || Amount > GetMaxLoan()) { return false; }
	Days = FMath::Clamp(Days, 10, 120);

	// 4% for a short loan up to ~16% for the longest
	const float Interest = 0.04f + 0.12f * (Days - 10) / 110.f;
	FSimLoan L;
	L.Remaining = FMath::RoundToInt64(Amount * (1.f + Interest));
	L.DailyPayment = FMath::CeilToInt((float)L.Remaining / Days);
	S->Loans.Add(L);
	GI->AddMoney(Amount);
	return true;
}

bool USimBusinessSubsystem::RepayLoan(int32 Loan, int64 Amount)
{
	USimSaveGame* S = GetSave();
	if (!S || !S->Loans.IsValidIndex(Loan) || Amount <= 0) { return false; }
	Amount = FMath::Min(Amount, S->Loans[Loan].Remaining);
	if (!PayOrFail(Amount)) { return false; }
	S->Loans[Loan].Remaining -= Amount;
	if (S->Loans[Loan].Remaining <= 0) { S->Loans.RemoveAt(Loan); }
	return true;
}

// ---------------- daily simulation ----------------

void USimBusinessSubsystem::OnNewDay(int32 Day)
{
	USimSaveGame* S = GetSave();
	USimGameInstance* GI = Cast<USimGameInstance>(GetGameInstance());
	if (!S || !GI) { return; }

	// catch up on any skipped days (e.g. a long sleep), capped so a stale save can't explode
	const int32 Days = FMath::Clamp(Day - S->LastBusinessDay, 0, 30);
	S->LastBusinessDay = Day;

	int32 Total = 0;
	for (int32 d = 0; d < Days; ++d)
	{
		for (FSimDriver& Dr : S->Drivers)
		{
			int32 Profit = -DriverDailySalary; // idle drivers still get paid
			if (S->Trucks.IsValidIndex(Dr.Truck))
			{
				// better drivers earn more; each day has some luck
				const float Gross = DriverDailyRevenue * (0.5f + 0.5f * Dr.Skill) * FMath::FRandRange(0.7f, 1.2f);
				Profit += FMath::RoundToInt(Gross - DailyTruckCost);
				Dr.Skill = FMath::Min(1.f, Dr.Skill + 0.01f);
				S->Trucks[Dr.Truck].OdometerKm += FMath::FRandRange(500.f, 900.f);
			}
			Dr.LastDayProfit = Profit;
			Dr.LifetimeProfit += Profit;
			Total += Profit;
		}

		// loan payments come out automatically
		for (FSimLoan& L : S->Loans)
		{
			const int32 Pay = (int32)FMath::Min<int64>(L.DailyPayment, L.Remaining);
			L.Remaining -= Pay;
			Total -= Pay;
		}
		S->Loans.RemoveAll([](const FSimLoan& L) { return L.Remaining <= 0; });
	}

	if (Days > 0)
	{
		// business results may push money negative (debt) - bank covers it, like ETS
		S->Money += Total;
		GI->OnMoneyChanged.Broadcast(S->Money);
		OnDailyReport.Broadcast(Day, Total);
	}
}

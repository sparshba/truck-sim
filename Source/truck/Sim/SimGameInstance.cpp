#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "SimTimeSubsystem.h"
#include "SimTruckPawn.h"
#include "SimTruckStateComponent.h"

void USimGameInstance::Init()
{
	Super::Init();
	LoadCareer();
}

USimGameInstance* USimGameInstance::Get(const UObject* WorldContext)
{
	return Cast<USimGameInstance>(UGameplayStatics::GetGameInstance(WorldContext));
}

void USimGameInstance::SaveCareer()
{
	if (!Save) { return; }
	if (const USimTimeSubsystem* Time = USimTimeSubsystem::Get(GetWorld()))
	{
		Save->GameMinutes = Time->GetGameMinutes();
		Save->bHasClock = true;
	}
	if (const ASimTruckPawn* Truck = Cast<ASimTruckPawn>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0)))
	{
		if (Truck->GetState()) { Truck->GetState()->WriteToSave(); }
	}
	UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
}

void USimGameInstance::LoadCareer()
{
	Save = Cast<USimSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!Save)
	{
		Save = Cast<USimSaveGame>(UGameplayStatics::CreateSaveGameObject(USimSaveGame::StaticClass()));
	}
}

void USimGameInstance::ResetCareer()
{
	Save = Cast<USimSaveGame>(UGameplayStatics::CreateSaveGameObject(USimSaveGame::StaticClass()));
	SaveCareer();
	OnMoneyChanged.Broadcast(Save->Money);
}

int64 USimGameInstance::GetMoney() const { return Save ? Save->Money : 0; }
int32 USimGameInstance::GetLevel() const { return Save ? Save->Level : 1; }
int32 USimGameInstance::GetXP() const { return Save ? Save->XP : 0; }
int32 USimGameInstance::GetSkillPoints() const { return Save ? Save->SkillPoints : 0; }

int32 USimGameInstance::GetXPForNextLevel() const
{
	// gentle curve: 1500, 3300, 5400, ...
	const int32 L = GetLevel();
	return 1500 * L + 150 * L * (L - 1);
}

int32 USimGameInstance::GetSkillLevel(ESimSkill Skill) const
{
	const int32* V = Save ? Save->Skills.Find(Skill) : nullptr;
	return V ? *V : 0;
}

bool USimGameInstance::AddMoney(int64 Amount)
{
	if (!Save) { return false; }
	if (Amount < 0 && Save->Money + Amount < 0) { return false; }
	Save->Money += Amount;
	OnMoneyChanged.Broadcast(Save->Money);
	return true;
}

void USimGameInstance::AddXP(int32 Amount)
{
	if (!Save || Amount <= 0) { return; }
	Save->XP += Amount;
	while (Save->XP >= GetXPForNextLevel())
	{
		Save->XP -= GetXPForNextLevel();
		Save->Level++;
		Save->SkillPoints++;
		OnLevelUp.Broadcast(Save->Level);
	}
}

bool USimGameInstance::UpgradeSkill(ESimSkill Skill)
{
	if (!Save || Save->SkillPoints <= 0) { return false; }
	int32& Lvl = Save->Skills.FindOrAdd(Skill);
	const int32 Cap = Skill == ESimSkill::ADR ? 3 : MaxSkillLevel;
	if (Lvl >= Cap) { return false; }
	Lvl++;
	Save->SkillPoints--;
	return true;
}

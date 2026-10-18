#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "SimTypes.h"
#include "SimGameInstance.generated.h"

class USimSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSimMoneyChanged, int64, NewMoney);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSimLevelUp, int32, NewLevel);

/**
 *  Owns the career save. Set as the project's Game Instance class
 *  (Project Settings > Maps & Modes).
 */
UCLASS()
class USimGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	static USimGameInstance* Get(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category="Career") void SaveCareer();
	UFUNCTION(BlueprintCallable, Category="Career") void LoadCareer();
	UFUNCTION(BlueprintCallable, Category="Career") void ResetCareer();

	UFUNCTION(BlueprintPure, Category="Career") int64 GetMoney() const;
	UFUNCTION(BlueprintPure, Category="Career") int32 GetLevel() const;
	UFUNCTION(BlueprintPure, Category="Career") int32 GetXP() const;
	UFUNCTION(BlueprintPure, Category="Career") int32 GetXPForNextLevel() const;
	UFUNCTION(BlueprintPure, Category="Career") int32 GetSkillPoints() const;
	UFUNCTION(BlueprintPure, Category="Career") int32 GetSkillLevel(ESimSkill Skill) const;

	/** negative to spend. Returns false if it would go below zero (for spending) */
	UFUNCTION(BlueprintCallable, Category="Career") bool AddMoney(int64 Amount);
	UFUNCTION(BlueprintCallable, Category="Career") void AddXP(int32 Amount);
	UFUNCTION(BlueprintCallable, Category="Career") bool UpgradeSkill(ESimSkill Skill);

	UPROPERTY(BlueprintAssignable) FSimMoneyChanged OnMoneyChanged;
	UPROPERTY(BlueprintAssignable) FSimLevelUp OnLevelUp;

	UPROPERTY(EditDefaultsOnly, Category="Career") int32 MaxSkillLevel = 6;
	UPROPERTY(EditDefaultsOnly, Category="Career") FString SaveSlot = TEXT("Career");

	USimSaveGame* GetSave() const { return Save; }

private:
	UPROPERTY() TObjectPtr<USimSaveGame> Save;
};

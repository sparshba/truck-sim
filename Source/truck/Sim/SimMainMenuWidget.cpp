#include "SimMainMenuWidget.h"
#include "SimGameInstance.h"
#include "SimSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

void USimMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetShowMouseCursor(true);
		PC->SetInputMode(FInputModeUIOnly());
	}
}

bool USimMainMenuWidget::HasSave() const
{
	const USimGameInstance* GI = USimGameInstance::Get(this);
	return GI && UGameplayStatics::DoesSaveGameExist(GI->SaveSlot, 0);
}

FText USimMainMenuWidget::GetSaveSummary() const
{
	const USimGameInstance* GI = USimGameInstance::Get(this);
	const USimSaveGame* S = GI ? GI->GetSave() : nullptr;
	if (!S || !HasSave()) { return FText::GetEmpty(); }
	return FText::FromString(FString::Printf(TEXT("Level %d  -  %lld EUR  -  %d jobs"), S->Level, S->Money, S->JobsCompleted));
}

void USimMainMenuWidget::Continue()
{
	if (USimGameInstance* GI = USimGameInstance::Get(this)) { GI->LoadCareer(); }
	OpenGame();
}

void USimMainMenuWidget::NewCareer()
{
	if (USimGameInstance* GI = USimGameInstance::Get(this)) { GI->ResetCareer(); }
	OpenGame();
}

void USimMainMenuWidget::Quit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void USimMainMenuWidget::OpenGame()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
	if (!GameLevel.IsNull()) { UGameplayStatics::OpenLevelBySoftObjectPtr(this, GameLevel); }
}

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SimMainMenuWidget.generated.h"

/**
 *  Base for the main menu (WBP_MainMenu). Lay out buttons in the Blueprint and
 *  call these. Use on a menu-only level whose GameMode shows this widget.
 */
UCLASS(abstract)
class USimMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** level loaded by Continue / New Career */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TSoftObjectPtr<UWorld> GameLevel;

	UFUNCTION(BlueprintPure, Category="Menu") bool HasSave() const;

	/** short line for the Continue button: "Level 4 · €52 300 · 12 jobs" */
	UFUNCTION(BlueprintPure, Category="Menu") FText GetSaveSummary() const;

	UFUNCTION(BlueprintCallable, Category="Menu") void Continue();
	UFUNCTION(BlueprintCallable, Category="Menu") void NewCareer();
	UFUNCTION(BlueprintCallable, Category="Menu") void Quit();

protected:
	virtual void NativeConstruct() override;

private:
	void OpenGame();
};

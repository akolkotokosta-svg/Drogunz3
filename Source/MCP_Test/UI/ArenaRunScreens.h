// Stage 5 run screens, laid out in UMG (/Game/Arena/UI/Run/WBP_RunOverlay and WBP_RunResults):
//  - the Tab overlay: hold Tab during an Endless run to see both weapons (stats, mastery, variant,
//    giga), the equipped starting upgrades with their growth, the card bonuses and the run status
//  - the results screen shown on death: floor, time, kills, shards, records, milestones, weapons,
//    with RUN AGAIN and MAIN MENU
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArenaRunScreens.generated.h"

class UTextBlock;
class UImage;
class UBorder;
class UButton;

UCLASS(Abstract)
class MCP_TEST_API UArenaRunOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Fills every text from the player's weapons and the progression subsystem. */
	void Refresh();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WeaponANameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WeaponAText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WeaponBNameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WeaponBText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> UpgradesText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CardsText;

	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> WeaponAIcon;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> WeaponBIcon;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> WeaponAFrame;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> WeaponBFrame;

private:
	void FillWeapon(int32 SlotIndex, UTextBlock* Name, UTextBlock* Body, UImage* Icon, UBorder* Frame);
	float RefreshTimer = 0.f;
};

UCLASS(Abstract)
class MCP_TEST_API UArenaRunResultsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ends the run (if still active), then shows the results screen. Called by the player Blueprint on death. */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Progression", meta = (WorldContext = "WorldContext"))
	static UUserWidget* ShowRunResults(UObject* WorldContext, const FString& Title);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drogunz")
	FName EndlessMap = TEXT("Endless_Main");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drogunz")
	FName MenuMap = TEXT("MainMenu");

	UPROPERTY(BlueprintReadWrite, Category = "Drogunz")
	FString Title = TEXT("YOU DIED");

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> FloorText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TimeText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KillsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ShardsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DetailsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RetryButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> MenuButton;

	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RecordsText;

private:
	UFUNCTION() void OnRetry();
	UFUNCTION() void OnMenu();
	FName PendingMap;
	float Age = 0.f;
	int32 ShownShards = 0;
	int32 TargetShards = 0;
};

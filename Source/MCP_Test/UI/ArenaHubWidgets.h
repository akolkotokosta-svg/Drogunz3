// Endless hub (main menu -> ENDLESS): Armory & Loadout, Starting Upgrades, Shard Shop, Run History.
// C++ holds the logic; the look lives in Blueprint widgets made in the UMG editor:
//   /Game/Arena/UI/Hub/WBP_EndlessHub   (parent UArenaHubWidget)
//   /Game/Arena/UI/Hub/WBP_WeaponCard   (parent UArenaWeaponCardWidget; used for every card)
// Widgets marked BindWidget must exist in the Blueprint with exactly that name.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/ArenaWeaponTypes.h"
#include "ArenaHubWidgets.generated.h"

class UButton;
class UTextBlock;
class UBorder;
class UPanelWidget;
class UWidgetSwitcher;
class UArenaHubWidget;
class UArenaProgressionSubsystem;

/** What a hub card shows. */
enum class EArenaHubCardKind : uint8 { Weapon, Upgrade, Boost };

struct FArenaHubCardData
{
	FString Title;
	FString Info;
	FString Status;
	FString Action;          // second button label; empty hides it
	FLinearColor TitleColor = FLinearColor::White;
	FLinearColor StatusColor = FLinearColor::White;
	FLinearColor FrameColor = FLinearColor(0.12f, 0.12f, 0.15f);
	float Opacity = 1.f;
};

/** One card (weapon, starting upgrade or boost). */
UCLASS(Abstract)
class MCP_TEST_API UArenaWeaponCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UArenaHubWidget* InHub, EArenaHubCardKind InKind, int32 InIndex);
	void Refresh();

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CardButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	/** Optional frame whose color shows the state (gold = selected/equipped). */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Frame;
	/** Optional second button (e.g. LEVEL UP on upgrade cards). */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> ActionButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> ActionText;

private:
	UFUNCTION() void OnClicked();
	UFUNCTION() void OnAction();

	TWeakObjectPtr<UArenaHubWidget> Hub;
	EArenaHubCardKind Kind = EArenaHubCardKind::Weapon;
	int32 Index = 0;
};

/** The Endless hub screen. */
UCLASS(Abstract)
class MCP_TEST_API UArenaHubWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Card widget class (WBP_WeaponCard). */
	UPROPERTY(EditDefaultsOnly, Category = "Hub")
	TSubclassOf<UArenaWeaponCardWidget> CardClass;

	/** Map loaded by PLAY. */
	UPROPERTY(EditDefaultsOnly, Category = "Hub")
	FName EndlessMap = TEXT("Endless_Main");

	/** Card display data. */
	FArenaHubCardData GetCardData(EArenaHubCardKind Kind, int32 Index) const;

	/** Called by a card (applied one frame later, see NativeTick). */
	void RequestCardClick(EArenaHubCardKind Kind, int32 Index, bool bAction);

	UFUNCTION(BlueprintCallable, Category = "Hub")
	void RefreshAll();

	UArenaProgressionSubsystem* Progression() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ShardsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PlayButton;
	/** Level picker next to PLAY (2026-12-06): FACILITY / DUNES, or buys DUNES. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> MapButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> MapText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ArmoryTab;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> UpgradesTab;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ShopTab;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> HistoryTab;
	/** Children in this order: 0 Armory, 1 History, 2 Upgrades, 3 Shop. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidgetSwitcher> Pages;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> WeaponGrid;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LoadoutText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> UpgradeGrid;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> UpgradeInfoText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> ShopGrid;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ShopInfoText;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RecordsText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HistoryText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MilestonesText;

private:
	UFUNCTION() void OnPlay();
	UFUNCTION() void OnMapButton();
	void RefreshMap();
	UFUNCTION() void OnBack();
	UFUNCTION() void OnArmoryTab();
	UFUNCTION() void OnUpgradesTab();
	UFUNCTION() void OnShopTab();
	UFUNCTION() void OnHistoryTab();

	void BuildCards(UPanelWidget* Grid, EArenaHubCardKind Kind, int32 Count, int32 Columns);
	void ShowPage(int32 Index);
	void Message(const FString& Text, const FLinearColor& Color);
	void HandleCard(EArenaHubCardKind Kind, int32 Index, bool bAction);
	FString LoadoutSummary() const;

	UPROPERTY()
	TArray<TObjectPtr<UArenaWeaponCardWidget>> Cards;

	// Deferred actions (closing or rebuilding inside a button's OnClicked broke mouse input before).
	enum class EPending : uint8 { None, Card, Play, Back, Page };
	EPending Pending = EPending::None;
	EArenaHubCardKind PendingKind = EArenaHubCardKind::Weapon;
	int32 PendingIndex = 0;
	bool bPendingAction = false;
	int32 PendingPage = 0;
	float MessageTime = 0.f;
};

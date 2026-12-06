// Weapon panel (bottom right) + message lines (upper centre, HUD overhaul 2026-12-06). Built in C++.
// Also drives WBP_HUD's health bar: its width follows max HP (3 px per HP) and it shows "HP / MAX".
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "ArenaWeaponHUD.generated.h"

class UTextBlock;
class UProgressBar;
class UCanvasPanel;
class UBorder;

UCLASS(NotBlueprintable)
class MCP_TEST_API UArenaWeaponHUD : public UUserWidget
{
	GENERATED_BODY()

public:
	void Refresh(const UArenaWeaponComponent::FHudState& State);
	void ShowToast(const FString& Text, const FLinearColor& Color);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UTextBlock* MakeText(float Size, const FLinearColor& Color);

	UPROPERTY() TObjectPtr<UTextBlock> OtherText;
	UPROPERTY() TObjectPtr<UTextBlock> NameText;
	UPROPERTY() TObjectPtr<UTextBlock> LevelText;
	UPROPERTY() TObjectPtr<UTextBlock> GigaText;
	UPROPERTY() TObjectPtr<UTextBlock> VariantText;
	UPROPERTY() TObjectPtr<UTextBlock> AmmoText;
	UPROPERTY() TObjectPtr<UProgressBar> Bar;
	UPROPERTY() TObjectPtr<UTextBlock> BarLabel;
	UPROPERTY() TObjectPtr<UProgressBar> XPBar;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	UPROPERTY() TObjectPtr<UTextBlock> ToastTexts[3];
	UPROPERTY() TObjectPtr<UBorder> ToastBoxes[3];

	float ToastTimes[3] = { 0.f, 0.f, 0.f };

	// HP bar overhaul: WBP_HUD's HealthBar grows with max HP and gets "HP / MAX" on it.
	void UpdateHealthBar(float Dt);
	UPROPERTY() TObjectPtr<UTextBlock> HPText;
	float HPBarWidth = -1.f;
};

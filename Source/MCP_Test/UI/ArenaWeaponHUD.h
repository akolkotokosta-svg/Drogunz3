// Weapon panel (bottom right) + toast lines (bottom centre). Built in C++, no widget asset.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "ArenaWeaponHUD.generated.h"

class UTextBlock;
class UProgressBar;
class UCanvasPanel;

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

	float ToastTimes[3] = { 0.f, 0.f, 0.f };
};

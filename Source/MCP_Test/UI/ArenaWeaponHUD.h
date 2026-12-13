// Weapon panel (bottom right) + message lines (upper centre, HUD overhaul 2026-12-06). Built in C++.
// Also drives WBP_HUD's health bar: its width follows max HP (3 px per HP) and it shows "HP / MAX".
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "ArenaWeaponHUD.generated.h"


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
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FToast { FString Text; FLinearColor Color; float Age; };
	TArray<FToast> Toasts;
	UArenaWeaponComponent::FHudState State;
	const FSlateBrush* GunBrush = nullptr;

	float Clock = 0.f;
	float HP = 100.f, MaxHP = 100.f, HPShown = 1.f, HPTrail = 1.f, HPWidth = -1.f, HurtAge = 9.f;
	FString ShardsText, Wave, Place, Banner, Combo;
	int32 EnemyCount = 0;
	bool bBanner = false, bBoss = false;
	float BannerAlpha = 0.f, BannerAge = 9.f, ComboAge = 9.f;
	float BossShown = 1.f, BossTrail = 1.f, BossHurtAge = 9.f;
	float GigaShown = 0.f;
};

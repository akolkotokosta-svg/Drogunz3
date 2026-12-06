// HUD overhaul (2026-12-06): one full-screen widget that paints, in NativePaint (no widget per item):
//  - WoW-style floating damage numbers: pop in, drift up, fade out in under a second.
//    Crits are bigger and gold; fire orange, frost icy blue, energy cyan, explosions amber,
//    damage over time dark orange (ticks on the same enemy merge so they don't spam).
//  - Weapon meters under the player: reload (with the assault rifle's perfect-reload zone), heat /
//    fuel, charge, minigun spin. They fade in while in use and fade out when not.
// Colours here are drawn directly, so the monochrome UI enforcer doesn't touch them (they're accents).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArenaCombatText.generated.h"

class UArenaWeaponComponent;

enum class EArenaDamageKind : uint8 { Normal, Crit, Fire, Frost, Energy, Explosive, DoT, Execute };

UCLASS(NotBlueprintable)
class MCP_TEST_API UArenaCombatTextWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetWeapons(UArenaWeaponComponent* InWeapons) { Weapons = InWeapons; }
	void AddNumber(AActor* Target, const FVector& Where, float Amount, EArenaDamageKind Kind);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FNumber
	{
		TWeakObjectPtr<AActor> Target;
		FVector World = FVector::ZeroVector;
		FVector2D Jitter = FVector2D::ZeroVector;
		float Amount = 0.f;
		float Age = 0.f;
		float Life = 0.9f;
		EArenaDamageKind Kind = EArenaDamageKind::Normal;
	};
	TArray<FNumber> Numbers;

	TWeakObjectPtr<UArenaWeaponComponent> Weapons;
	float MeterAlpha = 0.f;     // fades the player meter in / out
	float MeterShown = 0.f;     // smoothed fill
	float FlashAge = 99.f;
};

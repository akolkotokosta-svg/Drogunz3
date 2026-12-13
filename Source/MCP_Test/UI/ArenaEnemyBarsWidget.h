// WoW-style enemy health bars (progression stage 2). One full-screen widget draws every bar in
// NativePaint, so 50+ enemies cost almost nothing (no widget per enemy).
//
// Anti-clutter rules:
//  - a bar shows only after an enemy is hurt, and fades out 3 s after the last hit
//  - elites always show their bar while near the player (gold frame + ELITE tag)
//  - at most MaxBars bars, nearest to the player first
//  - the boss has no overhead bar: its top-of-screen bar (WBP_HUD.BossBar) gets the same
//    smooth fill and lagging "damage chunk" instead
// Endless only: draws nothing when there's no BP_EndlessDirector in the level.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArenaEnemyBarsWidget.generated.h"

class UProgressBar;

UCLASS(NotBlueprintable)
class MCP_TEST_API UArenaEnemyBarsWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FBarState
	{
		float LastHealth = -1.f;
		float MaxHealth = 1.f;
		float Shown = 1.f;      // smoothed fill (0..1)
		float Trail = 1.f;      // lagging white chunk (0..1)
		float LastHitTime = -100.f;
		float Alpha = 0.f;
	};

	struct FDrawBar
	{
		FVector2D Pos;          // centre of the bar, widget space
		float Width = 64.f;
		float Fill = 1.f;
		float Trail = 1.f;
		float Alpha = 1.f;
		bool bElite = false;
		FString Status;         // FROZEN, SLOWED, BURNING...
		FLinearColor StatusColor = FLinearColor::White;
	};

	void UpdateBossBar(float Now, float Dt);

	TMap<TWeakObjectPtr<AActor>, FBarState> States;
	TArray<FDrawBar> DrawList;

	UPROPERTY()
	TSubclassOf<AActor> EnemyClass;

	UPROPERTY()
	TSubclassOf<AActor> DirectorClass;

	bool bEndless = false;
	float DirectorCheck = 0.f;

	// Boss bar
	TWeakObjectPtr<AActor> Boss;
	FBarState BossState;
	TWeakObjectPtr<UProgressBar> BossBarWidget;
	bool bBossChunkVisible = false;
	float BossChunkFrom = 1.f;
	float BossChunkTo = 1.f;

	static constexpr int32 MaxBars = 12;
	static constexpr float ShowSeconds = 3.f;
	static constexpr float FadeSeconds = 0.6f;
	static constexpr float EliteRange = 1600.f;
};

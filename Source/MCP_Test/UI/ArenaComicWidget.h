// Story cutscenes (2026-12-06): the four DROGUNZ comic chapters, played panel by panel.
// Layout lives in UMG (/Game/Arena/UI/Story/WBP_ComicPlayer); panels are textures in
// /Game/Arena/UI/Comics/Ch<N>/Ch<N>_P<NN>.
//
// When each chapter plays (once; saved in the profile, StorySeen / StoryPending):
//   1  intro ("Here we go again")      before the very first Endless run
//   2  Charuljax: how upgrades work    after the first death, over the results screen
//   3  Kum: cards and the armory       after the third death
//   4  Karzao: Zone 02, THE DESERT     when THE DUNES unlocks (at once in the hub, otherwise at the
//                                      end of that run), or before the first desert run as a fallback
// Controls: Space / Enter / Right / click = continue, Left / Backspace = back, Esc = skip chapter.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArenaComicWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UProgressBar;
class UTextBlock;
class UTexture2D;

UCLASS(Abstract)
class MCP_TEST_API UArenaComicWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 NumChapters = 4;
	static int32 PanelCount(int32 Chapter);
	static FString ChapterTitle(int32 Chapter);

	/** Plays a chapter now (bForce: even if already seen). ReturnFocus gets the keyboard back afterwards. */
	static bool Play(UObject* WorldContext, int32 Chapter, bool bForce = false, UUserWidget* ReturnFocus = nullptr);
	/** Plays the next queued chapter, if any (the rest follow one after another). */
	static bool PlayPending(UObject* WorldContext, UUserWidget* ReturnFocus = nullptr);
	/** Run start: the intro, or the desert chapter before the first desert run. */
	static void OnRunStarted(UObject* WorldContext);
	/** Results screen: queues death chapters, then plays whatever is pending over the results. */
	static void OnRunEnded(UObject* WorldContext, bool bDied, UUserWidget* ResultsWidget);
	static bool IsPlaying(const UObject* WorldContext);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> PanelFrame;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> PanelImage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NextButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SkipButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> NextLabel;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> ChapterText;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> CounterText;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> ProgressBar;

private:
	UFUNCTION() void OnNext();
	UFUNCTION() void OnBack();
	UFUNCTION() void OnSkip();

	void Go(int32 NewIndex);
	void ShowPanel(int32 Index);
	void Finish();
	void LayoutPanel();

	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Panels;
	UPROPERTY() TWeakObjectPtr<UUserWidget> ReturnTo;

	int32 Chapter = 1;
	int32 Current = 0;
	int32 Target = 0;
	/** 0 shown, 1 leaving, 2 entering, 3 closing. */
	int32 Phase = 2;
	float PhaseTime = 0.f;
	float ShowTime = 0.f;
	float Direction = 1.f;
	float Opening = 0.f;
	bool bPausedGame = false;
	FVector2D ViewSize = FVector2D(1920.f, 1080.f);
};

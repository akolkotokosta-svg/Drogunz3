#include "UI/ArenaComicWidget.h"
#include "MCP_Test.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "Audio/DrogunzAudio.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* PlayerClassPath = TEXT("/Game/Arena/UI/Story/WBP_ComicPlayer.WBP_ComicPlayer_C");

	// Panel counts per chapter (pages split along their gutters, in reading order).
	const int32 GPanelCounts[UArenaComicWidget::NumChapters] = { 21, 14, 12, 11 };

	TWeakObjectPtr<UArenaComicWidget> GActive;

	UArenaProgressionSubsystem* Prog(const UObject* Ctx)
	{
		const UGameInstance* GI = UGameplayStatics::GetGameInstance(Ctx);
		return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
	}

	float EaseOut(float T) { T = FMath::Clamp(T, 0.f, 1.f); return 1.f - FMath::Pow(1.f - T, 3.f); }
	float EaseIn(float T) { T = FMath::Clamp(T, 0.f, 1.f); return T * T * T; }

	constexpr float LeaveTime = 0.16f;
	constexpr float EnterTime = 0.32f;
	constexpr float OpenTime = 0.45f;
	constexpr float CloseTime = 0.35f;
}

int32 UArenaComicWidget::PanelCount(int32 InChapter)
{
	return (InChapter >= 1 && InChapter <= NumChapters) ? GPanelCounts[InChapter - 1] : 0;
}

FString UArenaComicWidget::ChapterTitle(int32 InChapter)
{
	switch (InChapter)
	{
	case 1: return TEXT("CHAPTER 1  -  HERE WE GO AGAIN");
	case 2: return TEXT("CHAPTER 2  -  CHARULJAX");
	case 3: return TEXT("CHAPTER 3  -  GOING DEEPER");
	case 4: return TEXT("CHAPTER 4  -  THE DESERT");
	default: return TEXT("");
	}
}

bool UArenaComicWidget::IsPlaying(const UObject* WorldContext)
{
	return GActive.IsValid() && GActive->IsInViewport();
}

bool UArenaComicWidget::Play(UObject* WorldContext, int32 InChapter, bool bForce, UUserWidget* ReturnFocus)
{
	if (PanelCount(InChapter) == 0 || IsPlaying(WorldContext)) return false;
	UArenaProgressionSubsystem* P = Prog(WorldContext);
	if (!bForce && P && P->IsStorySeen(InChapter)) return false;
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	UClass* Cls = LoadClass<UUserWidget>(nullptr, PlayerClassPath);
	if (!PC || !Cls) return false;
	UArenaComicWidget* W = Cast<UArenaComicWidget>(CreateWidget<UUserWidget>(PC, Cls));
	if (!W) return false;
	W->Chapter = InChapter;
	W->ReturnTo = ReturnFocus;
	for (int32 i = 0; i < PanelCount(InChapter); ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/Arena/UI/Comics/Ch%d/Ch%d_P%02d.Ch%d_P%02d"), InChapter, InChapter, i, InChapter, i);
		if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path)) W->Panels.Add(T);
	}
	if (W->Panels.Num() == 0) return false;
	if (P) P->MarkStorySeen(InChapter); // counts as seen even when skipped

	W->bPausedGame = !UGameplayStatics::IsGamePaused(PC);
	if (W->bPausedGame) UGameplayStatics::SetGamePaused(PC, true);
	W->AddToViewport(200);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(W->TakeWidget());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
	GActive = W;
	UE_LOG(LogArenaWeapons, Log, TEXT("Story: playing chapter %d (%d panels)."), InChapter, W->Panels.Num());
	return true;
}

bool UArenaComicWidget::PlayPending(UObject* WorldContext, UUserWidget* ReturnFocus)
{
	if (IsPlaying(WorldContext)) return false;
	UArenaProgressionSubsystem* P = Prog(WorldContext);
	// Also for DUNES unlocked before the story existed; the story starts with the intro, though.
	if (P && P->IsStorySeen(1) && P->IsLevelUnlocked(UArenaProgressionSubsystem::LevelDunes)) P->QueueStory(4);
	const int32 Next = P ? P->PopStory() : 0;
	return Next > 0 && Play(WorldContext, Next, false, ReturnFocus);
}

void UArenaComicWidget::OnRunStarted(UObject* WorldContext)
{
	UArenaProgressionSubsystem* P = Prog(WorldContext);
	if (!P) return;
	const bool bDesert = UGameplayStatics::GetCurrentLevelName(WorldContext, true) == TEXT("Desert_Main");
	const int32 Chapter = !P->IsStorySeen(1) ? 1 : (bDesert && !P->IsStorySeen(4) ? 4 : 0);
	if (Chapter == 0) return;
	// Let the HUD and the first room come up, then play over them.
	TWeakObjectPtr<UObject> Ctx = WorldContext;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Ctx, Chapter](float)
	{
		if (Ctx.IsValid()) Play(Ctx.Get(), Chapter);
		return false;
	}), 0.6f);
}

void UArenaComicWidget::OnRunEnded(UObject* WorldContext, bool bDied, UUserWidget* ResultsWidget)
{
	UArenaProgressionSubsystem* P = Prog(WorldContext);
	if (!P) return;
	if (bDied)
	{
		// History only keeps runs over 30 s or with kills; this death counts either way.
		const int32 Deaths = FMath::Max(1, P->CountDeaths());
		if (Deaths >= 1) P->QueueStory(2);
		if (Deaths >= 3) P->QueueStory(3);
	}
	PlayPending(WorldContext, ResultsWidget);
}

// ---------------------------------------------------------------------------- widget
void UArenaComicWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	if (NextButton) NextButton->OnClicked.AddUniqueDynamic(this, &UArenaComicWidget::OnNext);
	if (SkipButton) SkipButton->OnClicked.AddUniqueDynamic(this, &UArenaComicWidget::OnSkip);
	if (BackButton) BackButton->OnClicked.AddUniqueDynamic(this, &UArenaComicWidget::OnBack);
	if (ChapterText) ChapterText->SetText(FText::FromString(ChapterTitle(Chapter)));
	SetRenderOpacity(0.f);
	Opening = 0.f;
	Current = Target = 0;
	ShowPanel(0);
	Phase = 2;
	PhaseTime = 0.f;
	Direction = 1.f;
}

void UArenaComicWidget::ShowPanel(int32 Index)
{
	Current = FMath::Clamp(Index, 0, Panels.Num() - 1);
	if (PanelImage && Panels.IsValidIndex(Current)) PanelImage->SetBrushFromTexture(Panels[Current], false);
	if (CounterText) CounterText->SetText(FText::FromString(FString::Printf(TEXT("%02d / %02d"), Current + 1, Panels.Num())));
	if (ProgressBar) ProgressBar->SetPercent(float(Current + 1) / FMath::Max(1, Panels.Num()));
	const bool bLast = Current == Panels.Num() - 1;
	if (NextLabel) NextLabel->SetText(FText::FromString(bLast ? TEXT("CONTINUE") : TEXT("NEXT  >")));
	if (BackButton) BackButton->SetIsEnabled(Current > 0);
	ShowTime = 0.f;
	LayoutPanel();
}

void UArenaComicWidget::LayoutPanel()
{
	UCanvasPanelSlot* CS = PanelFrame ? Cast<UCanvasPanelSlot>(PanelFrame->Slot) : nullptr;
	if (!CS || !Panels.IsValidIndex(Current) || !Panels[Current]) return;
	const float TW = (float)Panels[Current]->GetSizeX();
	const float TH = (float)Panels[Current]->GetSizeY();
	if (TW <= 0.f || TH <= 0.f) return;
	// Biggest fit inside the stage between the header and the footer.
	const float MaxW = ViewSize.X * 0.84f;
	const float MaxH = ViewSize.Y * 0.66f;
	const float S = FMath::Min(MaxW / TW, MaxH / TH);
	const float Pad = 10.f;
	CS->SetAnchors(FAnchors(0.5f, 0.5f));
	CS->SetAlignment(FVector2D(0.5f, 0.5f));
	CS->SetPosition(FVector2D(0.f, -ViewSize.Y * 0.015f));
	CS->SetSize(FVector2D(TW * S + Pad * 2.f, TH * S + Pad * 2.f));
}

void UArenaComicWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2D Size = MyGeometry.GetLocalSize();
	if (Size.X > 10.f && !Size.Equals(ViewSize, 1.f))
	{
		ViewSize = Size;
		LayoutPanel();
	}
	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	PhaseTime += Dt;
	ShowTime += Dt;

	// Whole screen fade in / out.
	if (Phase == 3)
	{
		SetRenderOpacity(1.f - EaseOut(PhaseTime / CloseTime));
		if (PhaseTime >= CloseTime)
		{
			RemoveFromParent();
		}
		return;
	}
	Opening = FMath::Min(1.f, Opening + Dt / OpenTime);
	SetRenderOpacity(EaseOut(Opening));

	if (!PanelFrame) return;
	float Offset = 0.f, Alpha = 1.f, Scale = 1.f;
	const float Slide = ViewSize.X * 0.06f;
	if (Phase == 1) // leaving
	{
		const float T = EaseIn(PhaseTime / LeaveTime);
		Offset = -Direction * Slide * T;
		Alpha = 1.f - T;
		Scale = 1.f - 0.03f * T;
		if (PhaseTime >= LeaveTime)
		{
			ShowPanel(Target);
			Phase = 2;
			PhaseTime = 0.f;
		}
	}
	else if (Phase == 2) // entering
	{
		const float T = EaseOut(PhaseTime / EnterTime);
		Offset = Direction * Slide * (1.f - T);
		Alpha = T;
		Scale = 0.96f + 0.04f * T;
		if (PhaseTime >= EnterTime)
		{
			Phase = 0;
			PhaseTime = 0.f;
		}
	}
	// Slow push-in while the panel is on screen.
	Scale *= 1.f + 0.035f * FMath::Clamp(ShowTime / 8.f, 0.f, 1.f);
	FWidgetTransform X;
	X.Translation = FVector2D(Offset, 0.f);
	X.Scale = FVector2D(Scale, Scale);
	PanelFrame->SetRenderTransform(X);
	PanelFrame->SetRenderOpacity(Alpha);
}

void UArenaComicWidget::Go(int32 NewIndex)
{
	if (Phase == 3) return;
	if (NewIndex >= Panels.Num())
	{
		Finish();
		return;
	}
	if (NewIndex < 0 || NewIndex == Current) return;
	DrogunzAudio::UI(this, TEXT("Page"), 0.6f);
	Direction = NewIndex > Current ? 1.f : -1.f;
	Target = NewIndex;
	Phase = 1;
	PhaseTime = 0.f;
}

void UArenaComicWidget::OnNext()
{
	// A click while a panel is still flying in just lands it.
	if (Phase == 2 && PhaseTime < EnterTime * 0.6f) { PhaseTime = EnterTime * 0.6f; return; }
	Go((Phase == 1 ? Target : Current) + 1);
}

void UArenaComicWidget::OnBack()
{
	Go((Phase == 1 ? Target : Current) - 1);
}

void UArenaComicWidget::OnSkip()
{
	Finish();
}

void UArenaComicWidget::Finish()
{
	if (Phase == 3) return;
	Phase = 3;
	PhaseTime = 0.f;
	if (GActive.Get() == this) GActive.Reset(); // fading out: the next chapter may start
	APlayerController* PC = GetOwningPlayer();
	if (PC)
	{
		if (bPausedGame) UGameplayStatics::SetGamePaused(PC, false);
		if (UUserWidget* Back = ReturnTo.Get())
		{
			FInputModeUIOnly Mode;
			Mode.SetWidgetToFocus(Back->TakeWidget());
			PC->SetInputMode(Mode);
		}
		else
		{
			FInputModeGameAndUI Mode; // what the player Blueprint uses during a run
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
		PC->bShowMouseCursor = true;
	}
	// Chain the next queued chapter (e.g. chapter 2 then 3 after a death) once this one is gone, but
	// only over a menu (results, hub): during a run the fight starts after one chapter.
	if (!ReturnTo.IsValid()) return;
	TWeakObjectPtr<APlayerController> WeakPC = PC;
	TWeakObjectPtr<UUserWidget> Back = ReturnTo;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakPC, Back](float)
	{
		if (WeakPC.IsValid()) PlayPending(WeakPC.Get(), Back.Get());
		return false;
	}), CloseTime + 0.1f);
}

FReply UArenaComicWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::SpaceBar || K == EKeys::Enter || K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_FaceButton_Bottom)
	{
		OnNext();
		return FReply::Handled();
	}
	if (K == EKeys::Left || K == EKeys::A || K == EKeys::BackSpace || K == EKeys::Gamepad_FaceButton_Right)
	{
		OnBack();
		return FReply::Handled();
	}
	if (K == EKeys::Escape || K == EKeys::Gamepad_Special_Right)
	{
		OnSkip();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UArenaComicWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		OnNext();
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		OnBack();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

// ---------------------------------------------------------------------------- test commands
namespace
{
	FAutoConsoleCommandWithWorldAndArgs PlayStoryCmd(TEXT("Drogunz.PlayStory"),
		TEXT("Drogunz.PlayStory <1-4>: play a story chapter now (even if already seen)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (World && Args.Num() > 0) UArenaComicWidget::Play(World, FCString::Atoi(*Args[0]), true);
		}));

	FAutoConsoleCommandWithWorldAndArgs ResetStoryCmd(TEXT("Drogunz.ResetStory"),
		TEXT("Drogunz.ResetStory: forget which story chapters were seen (they play again at their moments)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaProgressionSubsystem* P = Prog(World)) P->ResetStory();
			UE_LOG(LogArenaWeapons, Log, TEXT("Story: reset."));
		}));
}

namespace
{
	// Drogunz.StoryClick <Next|Back|Skip>: presses a button of the cutscene on screen (testing).
	FAutoConsoleCommandWithWorldAndArgs StoryClickCmd(TEXT("Drogunz.StoryClick"),
		TEXT("Drogunz.StoryClick <Next|Back|Skip>: press a button of the story cutscene on screen."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
		{
			UArenaComicWidget* W = GActive.Get();
			const FString Which = Args.Num() > 0 ? Args[0] : TEXT("Next");
			UButton* B = W ? Cast<UButton>(W->GetWidgetFromName(*(Which + TEXT("Button")))) : nullptr;
			if (B) B->OnClicked.Broadcast();
		}));
}

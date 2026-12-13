#include "UI/ArenaRunScreens.h"
#include "UI/DrogunzStyle.h"
#include "UI/ArenaComicWidget.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponData.h"
#include "Weapons/ArenaWeaponVisuals.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "Progression/ArenaProfileSave.h"

#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "Blueprint/WidgetTree.h"
#include "Containers/Ticker.h"
#include "UObject/UObjectIterator.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

namespace
{
	UArenaWeaponComponent* PlayerWeapons(const UUserWidget* W)
	{
		const APlayerController* PC = W ? W->GetOwningPlayer() : nullptr;
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		return Pawn ? Pawn->FindComponentByClass<UArenaWeaponComponent>() : nullptr;
	}

	UArenaProgressionSubsystem* Progression(const UObject* Ctx)
	{
		const UGameInstance* GI = UGameplayStatics::GetGameInstance(Ctx);
		return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
	}

	void SetText(UTextBlock* T, const FString& S)
	{
		if (T) T->SetText(FText::FromString(S));
	}

	FString Clock(float Seconds)
	{
		const int32 S = FMath::Max(0, (int32)Seconds);
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}

	const FLinearColor ActiveFrame = DrogunzStyle::Mono(FLinearColor(0.95f, 0.75f, 0.2f, 0.95f));
	const FLinearColor IdleFrame = DrogunzStyle::Mono(FLinearColor(0.25f, 0.3f, 0.4f, 0.6f));
}

// ============================================================================ Tab overlay
void UArenaRunOverlayWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UArenaRunOverlayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (GetVisibility() == ESlateVisibility::Collapsed) return;
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = 0.25f;
		Refresh();
	}
}

void UArenaRunOverlayWidget::Refresh()
{
	if (const UArenaProgressionSubsystem* Prog = Progression(this))
	{
		SetText(StatusText, Prog->GetRunStatusText());
		SetText(UpgradesText, Prog->GetRunUpgradesText());
	}
	FillWeapon(0, WeaponANameText, WeaponAText, WeaponAIcon, WeaponAFrame);
	FillWeapon(1, WeaponBNameText, WeaponBText, WeaponBIcon, WeaponBFrame);
	if (const UArenaWeaponComponent* W = PlayerWeapons(this))
	{
		SetText(CardsText, W->DescribeCards());
	}
}

void UArenaRunOverlayWidget::FillWeapon(int32 SlotIndex, UTextBlock* Name, UTextBlock* Body, UImage* Icon, UBorder* Frame)
{
	const UArenaWeaponComponent* W = PlayerWeapons(this);
	EArenaWeapon Type = EArenaWeapon::Pistol;
	const bool bHas = W && W->GetSlotWeapon(SlotIndex, Type);
	const bool bActive = bHas && W->GetActiveSlotIndex() == SlotIndex;
	if (!bHas)
	{
		SetText(Name, FString::Printf(TEXT("SLOT %d  -  EMPTY"), SlotIndex + 1));
		SetText(Body, W ? W->DescribeSlotDetails(SlotIndex) : FString());
		if (Icon) Icon->SetVisibility(ESlateVisibility::Collapsed);
		if (Frame) Frame->SetBrushColor(DrogunzStyle::Mono(IdleFrame));
		return;
	}
	const FArenaWeaponStats St = ArenaWeaponData::Compute(Type, FArenaWeaponProgress(), FArenaWeaponMods());
	SetText(Name, FString::Printf(TEXT("%s%s"), *ArenaWeaponData::Get(Type).Name.ToUpper(), bActive ? TEXT("   [IN HAND]") : TEXT("")));
	if (Name) Name->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(St.Color)));
	SetText(Body, W->DescribeSlotDetails(SlotIndex));
	if (Frame) Frame->SetBrushColor(DrogunzStyle::Mono(bActive ? ActiveFrame : IdleFrame));
	if (Icon)
	{
		UTexture2D* Tex = nullptr;
		if (const TCHAR* Path = ArenaWeaponVisuals::Icon(Type))
		{
			Tex = LoadObject<UTexture2D>(nullptr, Path);
		}
		Icon->SetVisibility(Tex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Tex) Icon->SetBrushFromTexture(Tex, false);
	}
}

// ============================================================================ results screen
UUserWidget* UArenaRunResultsWidget::ShowRunResults(UObject* WorldContext, const FString& InTitle)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	if (!PC) return nullptr;
	if (UArenaProgressionSubsystem* Prog = Progression(WorldContext))
	{
		Prog->GetRunSummaryText(); // finishes and saves the run if it is still active
	}
	UClass* Cls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Arena/UI/Run/WBP_RunResults.WBP_RunResults_C"));
	if (!Cls) return nullptr;
	UUserWidget* Widget = CreateWidget<UUserWidget>(PC, Cls);
	if (!Widget) return nullptr;
	if (UArenaRunResultsWidget* R = Cast<UArenaRunResultsWidget>(Widget))
	{
		if (!InTitle.IsEmpty()) R->Title = InTitle;
	}
	Widget->AddToViewport(50);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Widget->TakeWidget());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
	// Story chapters earned by this run (first death, third death, Zone 02) play over the results.
	UArenaComicWidget::OnRunEnded(PC, InTitle == TEXT("YOU DIED"), Widget);
	return Widget;
}

void UArenaRunResultsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetText(TitleText, Title);
	if (RetryButton) RetryButton->OnClicked.AddUniqueDynamic(this, &UArenaRunResultsWidget::OnRetry);
	if (MenuButton) MenuButton->OnClicked.AddUniqueDynamic(this, &UArenaRunResultsWidget::OnMenu);

	const UArenaProgressionSubsystem* Prog = Progression(this);
	FArenaRunRecord R;
	if (!Prog || !Prog->GetLastRun(R))
	{
		SetText(FloorText, TEXT("-"));
		SetText(TimeText, TEXT("-"));
		SetText(KillsText, TEXT("-"));
		SetText(ShardsText, TEXT("+0"));
		SetText(DetailsText, TEXT("Run too short to record."));
		return;
	}
	SetText(FloorText, FString::Printf(TEXT("%d"), R.Floor));
	SetText(TimeText, Clock(R.Seconds));
	SetText(KillsText, FString::Printf(TEXT("%d"), R.Kills));
	TargetShards = R.Shards;
	ShownShards = 0;
	SetText(ShardsText, TEXT("+0"));

	FString Details = FString::Printf(TEXT("Room %d  -  wave %d  -  %d elite  -  %d boss kills\n"), R.Rooms, R.Wave, R.EliteKills, R.BossKills);
	if (R.BonusShards > 0)
	{
		Details += FString::Printf(TEXT("Shards: %d from kills, %d from floors and milestones  -  total %d\n"),
			FMath::Max(0, R.Shards - R.BonusShards), R.BonusShards, Prog->GetShards());
	}
	else
	{
		Details += FString::Printf(TEXT("Total shards: %d\n"), Prog->GetShards());
	}
	if (!R.StartWeapon.IsEmpty()) Details += FString::Printf(TEXT("Started with %s"), *R.StartWeapon);
	if (!R.EndWeapons.IsEmpty()) Details += FString::Printf(TEXT("  -  ended with %s"), *R.EndWeapons);
	if (R.Milestones.Num() > 0) Details += FString::Printf(TEXT("\n%d milestones reached"), R.Milestones.Num());
	SetText(DetailsText, Details);

	if (RecordsText)
	{
		const FArenaRecords Best = Prog->GetRecords();
		RecordsText->SetText(FText::FromString(R.NewRecords.Num() > 0
			? TEXT("NEW RECORD: ") + FString::Join(R.NewRecords, TEXT(", "))
			: FString::Printf(TEXT("Best: floor %d, room %d"), Best.BestFloor, Best.BestRooms)));
		RecordsText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(R.NewRecords.Num() > 0 ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor(0.6f, 0.65f, 0.75f))));
	}
}

void UArenaRunResultsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Age += InDeltaTime;
	// Shards count up over ~1.2 s after a short pause.
	if (ShownShards < TargetShards && Age > 0.5f)
	{
		const float Frac = FMath::Clamp((Age - 0.5f) / 1.2f, 0.f, 1.f);
		ShownShards = FMath::RoundToInt(TargetShards * Frac);
		SetText(ShardsText, FString::Printf(TEXT("+%d"), ShownShards));
	}
	// Level changes happen outside the click handler.
	if (!PendingMap.IsNone())
	{
		const FName Map = PendingMap;
		PendingMap = NAME_None;
		if (APlayerController* PC = GetOwningPlayer())
		{
			PC->SetInputMode(FInputModeGameOnly());
		}
		UGameplayStatics::OpenLevel(this, Map);
	}
}

void UArenaRunResultsWidget::OnRetry()
{
	// Restart the level you died in (FACILITY or DUNES).
	const FString Current = UGameplayStatics::GetCurrentLevelName(this, true);
	PendingMap = Current.IsEmpty() ? EndlessMap : FName(*Current);
}

void UArenaRunResultsWidget::OnMenu()
{
	PendingMap = MenuMap;
}

// ============================================================================ test commands
namespace
{
	APlayerController* PieOrGamePlayer()
	{
		if (!GEngine) return nullptr;
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			if ((Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game) && Ctx.World())
			{
				if (APlayerController* PC = Ctx.World()->GetFirstPlayerController()) return PC;
			}
		}
		return nullptr;
	}

	FAutoConsoleCommand CmdOverlay(TEXT("Drogunz.ShowOverlay"), TEXT("Show (1) or hide (0) the Tab run overlay, for testing."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			APlayerController* PC = PieOrGamePlayer();
			if (!PC) return;
			static TWeakObjectPtr<UUserWidget> Shown;
			const bool bOn = Args.Num() == 0 || Args[0] != TEXT("0");
			if (!bOn)
			{
				if (Shown.IsValid()) Shown->RemoveFromParent();
				return;
			}
			UClass* Cls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Arena/UI/Run/WBP_RunOverlay.WBP_RunOverlay_C"));
			if (UUserWidget* W = Cls ? CreateWidget<UUserWidget>(PC, Cls) : nullptr)
			{
				W->AddToViewport(60);
				Shown = W;
			}
		}));

	FAutoConsoleCommand CmdHub(TEXT("Drogunz.ShowHub"), TEXT("Drogunz.ShowHub [armory|upgrades|shop|history]: open the Endless hub, for testing."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			APlayerController* PC = PieOrGamePlayer();
			UClass* Cls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Arena/UI/Hub/WBP_EndlessHub.WBP_EndlessHub_C"));
			UUserWidget* W = (PC && Cls) ? CreateWidget<UUserWidget>(PC, Cls) : nullptr;
			if (!W) return;
			W->AddToViewport(10);
			if (Args.Num() > 0)
			{
				const FString A = Args[0].ToLower();
				const TCHAR* Fn = A.StartsWith(TEXT("shop")) ? TEXT("OnShopTab") : A.StartsWith(TEXT("up")) ? TEXT("OnUpgradesTab")
					: A.StartsWith(TEXT("hist")) ? TEXT("OnHistoryTab") : TEXT("OnArmoryTab");
				if (UFunction* F = W->FindFunction(Fn)) W->ProcessEvent(F, nullptr);
			}
		}));

	FAutoConsoleCommand CmdResults(TEXT("Drogunz.ShowResults"), TEXT("End the run and show the results screen, for testing."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (APlayerController* PC = PieOrGamePlayer())
			{
				UArenaRunResultsWidget::ShowRunResults(PC, TEXT("YOU DIED"));
			}
		}));
}

// ============================================================================ monochrome UI enforcer
// Blueprint widgets also set colours at runtime (upgrade-card rarity, HUD texts, boss bar). A few times a
// second every visible game widget's colours go through DrogunzStyle::Mono(), so every screen stays
// black and white with blood-red accents, whoever set the colour.
namespace
{
	template <class T>
	bool NearlySame(const T& A, const T& B) { return A.Equals(B, 0.003f); }

	void MonoWidget(UWidget* Wd)
	{
		if (UTextBlock* T = Cast<UTextBlock>(Wd))
		{
			const FSlateColor C = T->GetColorAndOpacity();
			if (C.IsColorSpecified())
			{
				const FLinearColor L = C.GetSpecifiedColor();
				const FLinearColor M = DrogunzStyle::Mono(L);
				if (!NearlySame(L, M)) T->SetColorAndOpacity(FSlateColor(M));
			}
		}
		else if (UBorder* B = Cast<UBorder>(Wd))
		{
			const FLinearColor L = B->GetBrushColor();
			const FLinearColor M = DrogunzStyle::Mono(L);
			if (!NearlySame(L, M)) B->SetBrushColor(M);
		}
		else if (UButton* Bt = Cast<UButton>(Wd))
		{
			const FLinearColor L = Bt->GetBackgroundColor();
			FLinearColor M = DrogunzStyle::Mono(L);
			// Buttons are dark charcoal unless they are the near-white primary action (white labels stay readable).
			if (M.R > 0.25f && M.R < 0.85f) M = FLinearColor(0.2f, 0.2f, 0.2f, M.A);
			if (!NearlySame(L, M)) Bt->SetBackgroundColor(M);
		}
		else if (UProgressBar* P = Cast<UProgressBar>(Wd))
		{
			const FLinearColor L = P->GetFillColorAndOpacity();
			const FLinearColor M = DrogunzStyle::Mono(L);
			if (!NearlySame(L, M)) P->SetFillColorAndOpacity(M);
		}
		else if (UImage* I = Cast<UImage>(Wd))
		{
			const FLinearColor L = I->GetColorAndOpacity();
			const FLinearColor M = DrogunzStyle::Mono(L);
			if (!NearlySame(L, M)) I->SetColorAndOpacity(M);
		}
	}

	bool MonoTick(float)
	{
		for (TObjectIterator<UUserWidget> It; It; ++It)
		{
			UUserWidget* W = *It;
			if (!IsValid(W) || !W->WidgetTree || W->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) continue;
			const UWorld* World = W->GetWorld();
			if (!World || !World->IsGameWorld() || !W->GetCachedWidget().IsValid()) continue; // built on screen (nested cards too)
			W->WidgetTree->ForEachWidget([](UWidget* Child) { MonoWidget(Child); });
		}
		return true;
	}

	struct FMonoUIEnforcer
	{
		FMonoUIEnforcer() { FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&MonoTick), 0.2f); }
	} GMonoUIEnforcer;
}

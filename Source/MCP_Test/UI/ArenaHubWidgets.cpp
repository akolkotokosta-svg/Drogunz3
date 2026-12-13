#include "ArenaHubWidgets.h"
#include "UI/DrogunzStyle.h"
#include "UI/ArenaComicWidget.h"
#include "Audio/DrogunzAudio.h"
#include "Containers/Ticker.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "Weapons/ArenaWeaponData.h"
#include "MCP_Test.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FLinearColor Gold = DrogunzStyle::Mono(FLinearColor(1.f, 0.78f, 0.2f));
	const FLinearColor ShardBlue = DrogunzStyle::Mono(FLinearColor(0.45f, 0.8f, 1.f));
	const FLinearColor Muted = DrogunzStyle::Mono(FLinearColor(0.55f, 0.55f, 0.6f));
	const FLinearColor Good = DrogunzStyle::Mono(FLinearColor(0.45f, 1.f, 0.55f));
	const FLinearColor Bad = DrogunzStyle::Mono(FLinearColor(1.f, 0.4f, 0.3f));
	const FLinearColor Body = DrogunzStyle::Mono(FLinearColor(0.85f, 0.85f, 0.88f));

	FString FormatTime(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::RoundToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}
}

// ============================================================================ card
void UArenaWeaponCardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (CardButton) CardButton->OnClicked.AddUniqueDynamic(this, &UArenaWeaponCardWidget::OnClicked);
	if (ActionButton) ActionButton->OnClicked.AddUniqueDynamic(this, &UArenaWeaponCardWidget::OnAction);
}

void UArenaWeaponCardWidget::Setup(UArenaHubWidget* InHub, EArenaHubCardKind InKind, int32 InIndex)
{
	Hub = InHub;
	Kind = InKind;
	Index = InIndex;
	Refresh();
}

void UArenaWeaponCardWidget::Refresh()
{
	const UArenaHubWidget* H = Hub.Get();
	if (!H) return;
	const FArenaHubCardData D = H->GetCardData(Kind, Index);
	NameText->SetText(FText::FromString(D.Title));
	NameText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(D.TitleColor)));
	InfoText->SetText(FText::FromString(D.Info));
	InfoText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(D.Opacity < 1.f ? Muted : Body)));
	StatusText->SetText(FText::FromString(D.Status));
	StatusText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(D.StatusColor)));
	if (Frame) Frame->SetBrushColor(DrogunzStyle::Mono(D.FrameColor));
	if (ActionButton)
	{
		ActionButton->SetVisibility(D.Action.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		if (ActionText) ActionText->SetText(FText::FromString(D.Action));
	}
	SetRenderOpacity(D.Opacity);
}

void UArenaWeaponCardWidget::OnClicked()
{
	if (UArenaHubWidget* H = Hub.Get()) H->RequestCardClick(Kind, Index, false);
}

void UArenaWeaponCardWidget::OnAction()
{
	if (UArenaHubWidget* H = Hub.Get()) H->RequestCardClick(Kind, Index, true);
}

// ============================================================================ hub
UArenaProgressionSubsystem* UArenaHubWidget::Progression() const
{
	const UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
	return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
}

void UArenaHubWidget::NativeConstruct()
{
	Super::NativeConstruct();
	PlayButton->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnPlay);
	if (MapButton) MapButton->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnMapButton);
	BackButton->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnBack);
	ArmoryTab->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnArmoryTab);
	UpgradesTab->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnUpgradesTab);
	ShopTab->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnShopTab);
	HistoryTab->OnClicked.AddUniqueDynamic(this, &UArenaHubWidget::OnHistoryTab);
	MessageText->SetText(FText::GetEmpty());
	Cards.Reset();
	BuildCards(WeaponGrid, EArenaHubCardKind::Weapon, (int32)EArenaWeapon::Count, 5);
	BuildCards(UpgradeGrid, EArenaHubCardKind::Upgrade, (int32)EArenaStartUpgrade::Count, 3);
	BuildCards(ShopGrid, EArenaHubCardKind::Boost, (int32)EArenaBoost::Count + (int32)EArenaPerk::Count, 6); // boosts, then permanent perks
	ShowPage(0);
	RefreshAll();
	// A story chapter waiting for a calm moment (e.g. Zone 02 after unlocking THE DUNES) plays here,
	// once whoever opened the hub has finished setting focus.
	TWeakObjectPtr<UArenaHubWidget> Self = this;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Self](float)
	{
		if (Self.IsValid() && Self->IsInViewport()) UArenaComicWidget::PlayPending(Self.Get(), Self.Get());
		return false;
	}), 0.35f);
}

void UArenaHubWidget::BuildCards(UPanelWidget* Grid, EArenaHubCardKind Kind, int32 Count, int32 Columns)
{
	if (!Grid) return;
	Grid->ClearChildren();
	UArenaProgressionSubsystem* P = Progression();
	if (!CardClass || !P)
	{
		UE_LOG(LogArenaWeapons, Warning, TEXT("Hub: no cards (card class %s)."), *GetNameSafe(CardClass));
		return;
	}
	// Weapons are listed in unlock order (free, milestone, shop).
	TArray<int32> Indices;
	if (Kind == EArenaHubCardKind::Weapon)
	{
		for (const FArenaWeaponUnlockInfo& I : P->GetWeaponUnlocks()) Indices.Add((int32)I.Weapon);
	}
	else
	{
		for (int32 i = 0; i < Count; ++i) Indices.Add(i);
	}
	for (int32 i = 0; i < Indices.Num(); ++i)
	{
		UArenaWeaponCardWidget* Card = CreateWidget<UArenaWeaponCardWidget>(this, CardClass);
		if (!Card) continue;
		if (UUniformGridSlot* G = Cast<UUniformGridSlot>(Grid->AddChild(Card)))
		{
			G->SetRow(i / Columns);
			G->SetColumn(i % Columns);
			G->SetHorizontalAlignment(HAlign_Fill);
			G->SetVerticalAlignment(VAlign_Fill);
		}
		Card->Setup(this, Kind, Indices[i]);
		Cards.Add(Card);
	}
}

FArenaHubCardData UArenaHubWidget::GetCardData(EArenaHubCardKind Kind, int32 Index) const
{
	FArenaHubCardData D;
	UArenaProgressionSubsystem* P = Progression();
	if (!P) return D;
	const int32 Shards = P->GetShards();
	const FLinearColor ShopFrame = DrogunzStyle::Mono(FLinearColor(0.15f, 0.22f, 0.3f));
	const FLinearColor OwnedFrame = DrogunzStyle::Mono(FLinearColor(0.2f, 0.35f, 0.25f));

	if (Kind == EArenaHubCardKind::Weapon)
	{
		for (const FArenaWeaponUnlockInfo& I : P->GetWeaponUnlocks())
		{
			if ((int32)I.Weapon != Index) continue;
			D.Title = I.Name;
			D.Info = FString::Printf(TEXT("%s\n+ %s\n- %s"), *I.Description, *I.Strength, *I.Weakness);
			D.TitleColor = I.bUnlocked ? ArenaWeaponData::Get(I.Weapon).Base.Color : Muted;
			if (I.bSelected) { D.Status = TEXT("STARTING WEAPON"); D.StatusColor = Gold; D.FrameColor = Gold; }
			else if (I.bUnlocked) { D.Status = TEXT("OWNED - click to equip"); D.StatusColor = Good; D.FrameColor = OwnedFrame; }
			else if (I.Cost > 0) { D.Status = FString::Printf(TEXT("BUY  %d SHARDS"), I.Cost); D.StatusColor = Shards >= I.Cost ? ShardBlue : Bad; D.FrameColor = ShopFrame; }
			else { D.Status = FString::Printf(TEXT("LOCKED: %s"), *I.Requirement); D.StatusColor = Muted; D.Opacity = 0.7f; }
		}
	}
	else if (Kind == EArenaHubCardKind::Upgrade)
	{
		const TArray<FArenaUpgradeInfo> All = P->GetUpgrades();
		if (!All.IsValidIndex(Index)) return D;
		const FArenaUpgradeInfo& I = All[Index];
		D.Title = I.Level > 0 ? FString::Printf(TEXT("%s  LV %d"), *I.Name, I.Level) : I.Name;
		D.Info = FString::Printf(TEXT("%s\n\n%s"), *I.Description, *I.ValueText);
		D.TitleColor = I.Level > 0 ? FLinearColor(0.6f, 1.f, 0.5f) : Muted;
		if (I.Level == 0)
		{
			D.Status = FString::Printf(TEXT("BUY  %d SHARDS"), I.NextCost);
			D.StatusColor = Shards >= I.NextCost ? ShardBlue : Bad;
			D.FrameColor = ShopFrame;
		}
		else
		{
			D.Status = I.bEquipped ? TEXT("EQUIPPED - click to remove") : TEXT("click to equip");
			D.StatusColor = I.bEquipped ? Gold : Good;
			D.FrameColor = I.bEquipped ? Gold : OwnedFrame;
			D.Action = I.Level < I.MaxLevel ? FString::Printf(TEXT("LEVEL UP  %d"), I.NextCost) : FString();
		}
	}
	else if (Index >= (int32)EArenaBoost::Count)
	{
		const TArray<FArenaPerkInfo> All = P->GetPerks();
		const int32 Pi = Index - (int32)EArenaBoost::Count;
		if (!All.IsValidIndex(Pi)) return D;
		const FArenaPerkInfo& I = All[Pi];
		D.Title = I.Name;
		D.Info = I.Description + TEXT("\n\nPERMANENT PERK. Always on in Endless.");
		D.TitleColor = FLinearColor::White;
		if (I.bOwned) { D.Status = TEXT("OWNED - ALWAYS ON"); D.StatusColor = Gold; D.FrameColor = Gold; }
		else { D.Status = FString::Printf(TEXT("BUY  %d SHARDS"), I.Cost); D.StatusColor = Shards >= I.Cost ? ShardBlue : Bad; D.FrameColor = ShopFrame; }
	}
	else
	{
		const TArray<FArenaBoostInfo> All = P->GetBoosts();
		if (!All.IsValidIndex(Index)) return D;
		const FArenaBoostInfo& I = All[Index];
		D.Title = I.Name;
		D.Info = I.Description + TEXT("\n\nOne run only. Used up when your next Endless run starts.");
		D.TitleColor = ShardBlue;
		if (I.bReady) { D.Status = TEXT("READY FOR NEXT RUN"); D.StatusColor = Gold; D.FrameColor = Gold; }
		else { D.Status = FString::Printf(TEXT("BUY  %d SHARDS"), I.Cost); D.StatusColor = Shards >= I.Cost ? ShardBlue : Bad; D.FrameColor = ShopFrame; }
	}
	return D;
}

FString UArenaHubWidget::LoadoutSummary() const
{
	UArenaProgressionSubsystem* P = Progression();
	if (!P) return FString();
	const FArenaWeaponDef& Sel = ArenaWeaponData::Get(P->GetSelectedWeapon());
	FString S = FString::Printf(TEXT("WEAPON:  %s\n%s\n\nSTARTING UPGRADES  (%d slots)\n"), *Sel.Name, *Sel.ReloadDesc, P->SlotCount());
	int32 SlotNum = 0;
	for (const FArenaUpgradeInfo& U : P->GetUpgrades())
	{
		if (!U.bEquipped) continue;
		S += FString::Printf(TEXT("%d.  %s  LV %d\n     %s\n"), ++SlotNum, *U.Name, U.Level, *U.ValueText);
	}
	while (SlotNum < P->SlotCount())
	{
		S += FString::Printf(TEXT("%d.  (empty)\n"), ++SlotNum);
	}
	FString Boosts;
	for (const FArenaBoostInfo& B : P->GetBoosts())
	{
		if (B.bReady) Boosts += TEXT("   ") + B.Name + TEXT("\n");
	}
	S += TEXT("\nBOOSTS FOR NEXT RUN\n") + (Boosts.IsEmpty() ? FString(TEXT("   none (Shard Shop)\n")) : Boosts);
	return S;
}

void UArenaHubWidget::RefreshAll()
{
	UArenaProgressionSubsystem* P = Progression();
	if (!P) return;
	RefreshMap();

	ShardsText->SetText(FText::FromString(FString::Printf(TEXT("%d SHARDS"), P->GetShards())));
	for (UArenaWeaponCardWidget* Card : Cards)
	{
		if (Card) Card->Refresh();
	}
	const FString Loadout = LoadoutSummary();
	LoadoutText->SetText(FText::FromString(Loadout));
	UpgradeInfoText->SetText(FText::FromString(Loadout + TEXT("\nClick a card to equip or remove it. LEVEL UP makes it stronger for good.\nEquipped upgrades grow one step for every floor you clear (max 5).")));
	ShopInfoText->SetText(FText::FromString(TEXT("BOOSTS (first 14): one run each, used up when your next Endless run starts. PERKS (last 7): bought once, always on. Scroll for more.")));

	// Records
	const FArenaRecords R = P->GetRecords();
	FString Rec = FString::Printf(TEXT("DEEPEST RUN   floor %d, room %d\nMOST KILLS   %d\nLONGEST RUN   %s\nMOST SHARDS   %d\n\nRuns %d   -   Kills %d   -   Elites %d   -   Wardens %d\nShards earned %d   -   Time played %s"),
		R.BestFloor, R.BestRooms, R.MostKills, *FormatTime(R.LongestRun), R.MostShards,
		R.TotalRuns, R.TotalKills, R.TotalEliteKills, R.TotalBossKills, R.TotalShardsEarned, *FormatTime(R.TotalSeconds));
	if (R.LegacyBestWave > 0)
	{
		Rec += FString::Printf(TEXT("\nOld records: best wave %d, %d wins"), R.LegacyBestWave, R.LegacyWins);
	}
	RecordsText->SetText(FText::FromString(Rec));

	// History (newest first, last 12)
	const TArray<FArenaRunRecord> H = P->GetRunHistory();
	FString Hist = H.Num() == 0 ? FString(TEXT("No Endless runs yet. Press PLAY and see how deep you get.")) : FString();
	for (int32 i = 0; i < H.Num() && i < 12; ++i)
	{
		const FArenaRunRecord& Run = H[i];
		Hist += FString::Printf(TEXT("%s   Floor %d  room %d   %s   %d kills   +%d shards   %s%s%s\n"),
			*Run.When.ToString(TEXT("%m-%d %H:%M")), Run.Floor, Run.Rooms, *FormatTime(Run.Seconds), Run.Kills, Run.Shards,
			*(Run.EndWeapons.IsEmpty() ? Run.StartWeapon : Run.EndWeapons),
			Run.EndReason == TEXT("Quit") ? TEXT("   (quit)") : TEXT(""),
			Run.NewRecords.Num() > 0 ? TEXT("   NEW RECORD") : TEXT(""));
	}
	HistoryText->SetText(FText::FromString(Hist));

	// Milestones
	FString Ms;
	int32 Claimed = 0;
	const TArray<FArenaMilestoneInfo> M = P->GetMilestones();
	for (const FArenaMilestoneInfo& I : M)
	{
		Claimed += I.bClaimed ? 1 : 0;
		Ms += FString::Printf(TEXT("%s  %s   +%d\n"), I.bClaimed ? TEXT("[x]") : TEXT("[  ]"), *I.Text, I.Shards);
	}
	MilestonesText->SetText(FText::FromString(FString::Printf(TEXT("MILESTONES  %d / %d\n\n%s"), Claimed, M.Num(), *Ms)));
}

void UArenaHubWidget::ShowPage(int32 Index)
{
	// Pages children: 0 Armory, 1 History, 2 Upgrades, 3 Shop.
	Pages->SetActiveWidgetIndex(Index);
	// Minimal monochrome tabs: the open one is a lighter grey (white labels stay readable).
	const FLinearColor Off(0.05f, 0.05f, 0.05f);
	const FLinearColor On(0.25f, 0.25f, 0.25f);
	ArmoryTab->SetBackgroundColor(Index == 0 ? On : Off);
	HistoryTab->SetBackgroundColor(Index == 1 ? On : Off);
	UpgradesTab->SetBackgroundColor(Index == 2 ? On : Off);
	ShopTab->SetBackgroundColor(Index == 3 ? On : Off);
}

void UArenaHubWidget::Message(const FString& Text, const FLinearColor& Color)
{
	MessageText->SetText(FText::FromString(Text));
	MessageText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(Color)));
	MessageTime = 3.f;
}

void UArenaHubWidget::RequestCardClick(EArenaHubCardKind Kind, int32 Index, bool bAction)
{
	Pending = EPending::Card;
	PendingKind = Kind;
	PendingIndex = Index;
	bPendingAction = bAction;
}

void UArenaHubWidget::OnPlay() { Pending = EPending::Play; }
void UArenaHubWidget::OnBack() { Pending = EPending::Back; }
void UArenaHubWidget::OnArmoryTab() { Pending = EPending::Page; PendingPage = 0; }
void UArenaHubWidget::OnHistoryTab() { Pending = EPending::Page; PendingPage = 1; }
void UArenaHubWidget::OnUpgradesTab() { Pending = EPending::Page; PendingPage = 2; }
void UArenaHubWidget::OnShopTab() { Pending = EPending::Page; PendingPage = 3; }

void UArenaHubWidget::HandleCard(EArenaHubCardKind Kind, int32 Index, bool bAction)
{
	UArenaProgressionSubsystem* P = Progression();
	if (!P) return;
	if (Kind == EArenaHubCardKind::Weapon)
	{
		for (const FArenaWeaponUnlockInfo& I : P->GetWeaponUnlocks())
		{
			if ((int32)I.Weapon != Index) continue;
			if (I.bUnlocked)
			{
				P->SelectStartingWeapon(I.Weapon);
				Message(FString::Printf(TEXT("%s equipped as your starting weapon"), *I.Name), Gold);
			}
			else if (I.Cost > 0)
			{
				if (P->TryUnlockWeapon(I.Weapon)) { P->SelectStartingWeapon(I.Weapon); Message(FString::Printf(TEXT("%s unlocked and equipped!"), *I.Name), Good); }
				else Message(FString::Printf(TEXT("Not enough shards: %s costs %d"), *I.Name, I.Cost), Bad);
			}
			else
			{
				Message(FString::Printf(TEXT("%s unlocks when you: %s"), *I.Name, *I.Requirement), Muted);
			}
		}
	}
	else if (Kind == EArenaHubCardKind::Upgrade)
	{
		const TArray<FArenaUpgradeInfo> All = P->GetUpgrades();
		if (!All.IsValidIndex(Index)) return;
		const FArenaUpgradeInfo& I = All[Index];
		if (!I.Locked.IsEmpty()) Message(TEXT("Locked: ") + I.Locked, Muted);
		else if (I.Level == 0 || bAction)
		{
			if (I.Level >= I.MaxLevel) Message(FString::Printf(TEXT("%s is at max level"), *I.Name), Muted);
			else if (P->TryBuyUpgradeLevel(I.Upgrade)) Message(FString::Printf(TEXT("%s is now level %d"), *I.Name, I.Level + 1), Good);
			else Message(FString::Printf(TEXT("Not enough shards: next level costs %d"), I.NextCost), Bad);
		}
		else
		{
			const int32 R = P->ToggleEquipUpgrade(I.Upgrade);
			if (R == 1) Message(FString::Printf(TEXT("%s equipped"), *I.Name), Gold);
			else if (R == 2) Message(FString::Printf(TEXT("%s removed"), *I.Name), Muted);
			else Message(FString::Printf(TEXT("All %d slots are full: remove an upgrade first"), P->SlotCount()), Bad);
		}
	}
	else if (Index >= (int32)EArenaBoost::Count + (int32)EArenaPerk::Count)
	{
		const EArenaLegacy L = (EArenaLegacy)FMath::Clamp(Index - (int32)EArenaBoost::Count - (int32)EArenaPerk::Count, 0, (int32)EArenaLegacy::Count - 1);
		const FArenaLegacyInfo I = P->GetLegacy(L);
		if (P->TryBuyLegacy(L)) Message(FString::Printf(TEXT("%s is now level %d"), *I.Name, I.Level + 1), Good);
		else Message(FString::Printf(TEXT("Not enough shards: the next level costs %d"), I.Cost), Bad);
	}
	else if (Index >= (int32)EArenaBoost::Count)
	{
		const TArray<FArenaPerkInfo> All = P->GetPerks();
		const int32 Pi = Index - (int32)EArenaBoost::Count;
		if (!All.IsValidIndex(Pi)) return;
		const FArenaPerkInfo& I = All[Pi];
		if (I.bOwned) Message(FString::Printf(TEXT("%s is already yours"), *I.Name), Muted);
		else if (!I.Locked.IsEmpty()) Message(TEXT("Locked: ") + I.Locked, Muted);
		else if (P->TryBuyPerk(I.Perk)) Message(FString::Printf(TEXT("%s unlocked forever"), *I.Name), Good);
		else Message(FString::Printf(TEXT("Not enough shards: %s costs %d"), *I.Name, I.Cost), Bad);
	}
	else
	{
		const TArray<FArenaBoostInfo> All = P->GetBoosts();
		if (!All.IsValidIndex(Index)) return;
		const FArenaBoostInfo& I = All[Index];
		if (I.bReady) Message(FString::Printf(TEXT("%s is already ready for your next run"), *I.Name), Muted);
		else if (!I.Locked.IsEmpty()) Message(TEXT("Locked: ") + I.Locked, Muted);
		else if (P->TryBuyBoost(I.Boost)) Message(FString::Printf(TEXT("%s ready for your next run"), *I.Name), Good);
		else Message(FString::Printf(TEXT("Not enough shards: %s costs %d"), *I.Name, I.Cost), Bad);
	}
	RefreshAll();
}

void UArenaHubWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (MessageTime > 0.f)
	{
		MessageTime -= InDeltaTime;
		MessageText->SetRenderOpacity(FMath::Clamp(MessageTime, 0.f, 1.f));
	}

	const EPending Action = Pending;
	Pending = EPending::None;
	switch (Action)
	{
	case EPending::Card:
		HandleCard(PendingKind, PendingIndex, bPendingAction);
		break;
	case EPending::Play:
		{
			const UArenaProgressionSubsystem* Prog = Progression();
			UGameplayStatics::OpenLevel(this, Prog ? UArenaProgressionSubsystem::LevelMap(Prog->GetSelectedLevel()) : EndlessMap);
		}
		break;
	case EPending::Back:
	{
		// Refresh the main menu's shard count underneath (shards may have been spent here).
		if (UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Arena/UI/WBP_MainMenu.WBP_MainMenu_C")))
		{
			TArray<UUserWidget*> Menus;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Menus, MenuClass, false);
			for (UUserWidget* Menu : Menus)
			{
				if (UFunction* Fn = Menu->FindFunction(TEXT("RefreshMeta")))
				{
					if (Fn->ParmsSize == 0) Menu->ProcessEvent(Fn, nullptr);
				}
			}
		}
		RemoveFromParent();
		break;
	}
	case EPending::Page:
		RefreshAll();
		ShowPage(PendingPage);
		break;
	default:
		break;
	}
}

// ============================================================================ level picker (2026-12-06)
void UArenaHubWidget::OnMapButton()
{
	UArenaProgressionSubsystem* P = Progression();
	if (!P) return;
	const FName Dunes = UArenaProgressionSubsystem::LevelDunes;
	const FName Facility = UArenaProgressionSubsystem::LevelFacility;
	if (!UArenaProgressionSubsystem::bDunesOpen) return; // the hub face shows the work in progress pop-up
	if (!P->IsLevelUnlocked(Dunes))
	{
		if (P->TryUnlockLevel(Dunes))
		{
			P->SelectLevel(Dunes);
			Message(TEXT("THE DUNES unlocked"), FLinearColor(1.f, 0.82f, 0.2f));
			DrogunzAudio::UI(this, TEXT("Purchase"));
			UArenaComicWidget::PlayPending(this, this); // Zone 02 comic, right away
		}
		else
		{
			Message(FString::Printf(TEXT("THE DUNES: %d shards, or reach floor 4"), UArenaProgressionSubsystem::DunesCost), FLinearColor(0.9f, 0.3f, 0.25f));
		}
	}
	else
	{
		P->SelectLevel(P->GetSelectedLevel() == Dunes ? Facility : Dunes);
	}
	RefreshMap();
	RefreshAll();
}

void UArenaHubWidget::RefreshMap()
{
	const UArenaProgressionSubsystem* P = Progression();
	if (!MapText || !P) return;
	const FName Dunes = UArenaProgressionSubsystem::LevelDunes;
	const FString Text = !UArenaProgressionSubsystem::bDunesOpen || P->IsLevelUnlocked(Dunes)
		? FString::Printf(TEXT("LEVEL: %s  >"), *UArenaProgressionSubsystem::LevelDisplayName(P->GetSelectedLevel()))
		: FString::Printf(TEXT("THE DUNES  -  UNLOCK %d"), UArenaProgressionSubsystem::DunesCost);
	MapText->SetText(FText::FromString(Text));
}

// Every menu of the game in the Drogunz style (DrogUI.h): main menu, Endless hub, upgrade cards, boss armory,
// Tab run info, pause, end and results screens.
//
// The UMG widgets stay in charge: they open, close, hold the data and run the buttons. While one is on screen it is
// made invisible and its Slate face from this file is shown instead; the face reads the widget's texts and presses
// its buttons. So Blueprints and game flow need no changes.
#include "UI/DrogUI.h"
#include "Progression/ArenaCosmetics.h"
#include "Weapons/ArenaWardrobe.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "UI/ArenaArmoryWidget.h"
#include "UI/ArenaComicWidget.h"
#include "UI/ArenaHubWidgets.h"
#include "UI/ArenaRunScreens.h"
#include "Progression/ArenaProfileSave.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponData.h"
#include "Weapons/ArenaWeaponVisuals.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CoreDelegates.h"
#include "UObject/UObjectIterator.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Widgets/Images/SImage.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace Drog;

namespace
{
	const FLinearColor Gold = Color(ECat::Gold);

	FString TextOf(const TWeakObjectPtr<UUserWidget>& W, const TCHAR* Name)
	{
		const UTextBlock* T = W.IsValid() && W->WidgetTree ? Cast<UTextBlock>(W->WidgetTree->FindWidget(FName(Name))) : nullptr;
		return T ? T->GetText().ToString() : FString();
	}

	void Press(const TWeakObjectPtr<UUserWidget>& W, const TCHAR* Name)
	{
		if (UButton* B = W.IsValid() && W->WidgetTree ? Cast<UButton>(W->WidgetTree->FindWidget(FName(Name))) : nullptr) B->OnClicked.Broadcast();
	}

	void Call(const TWeakObjectPtr<UUserWidget>& W, const TCHAR* Function)
	{
		if (UFunction* F = W.IsValid() ? W->FindFunction(Function) : nullptr) if (F->ParmsSize == 0) W->ProcessEvent(F, nullptr);
	}

	UArenaProgressionSubsystem* Prog(const UObject* Ctx)
	{
		const UGameInstance* GI = UGameplayStatics::GetGameInstance(Ctx);
		return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
	}

	const FSlateBrush* GunIcon(EArenaWeapon Type)
	{
		const TCHAR* Path = ArenaWeaponVisuals::Icon(Type);
		return Path ? ImgPath(Path) : nullptr;
	}

	TSharedRef<SWidget> GunPicture(EArenaWeapon Type, float W, float H, const FLinearColor& C)
	{
		const FSlateBrush* B = GunIcon(Type);
		if (B)
		{
			// The icons are 2:1. Sized here, because a texture still being prepared reports itself as square.
			const float IconH = FMath::Min(H, W * 0.5f);
			return SNew(SBox).WidthOverride(W).HeightOverride(H).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility(EVisibility::HitTestInvisible)
				[ SNew(SBox).WidthOverride(IconH * 2.f).HeightOverride(IconH)[ SNew(SImage).Image(B).ColorAndOpacity(C) ] ];
		}
		return SNew(SBox).WidthOverride(W).HeightOverride(H).Visibility(EVisibility::HitTestInvisible)
			[ SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[ SNew(SImage).Image(Img(TEXT("T_Icon_Skull"))).ColorAndOpacity(C) ] ];
	}

	FLinearColor RarityColor(const FString& R)
	{
		if (R.Contains(TEXT("LEGEND"))) return FLinearColor(1.f, 0.42f, 0.05f);
		if (R.Contains(TEXT("EPIC"))) return FLinearColor(0.46f, 0.16f, 1.f);
		if (R.Contains(TEXT("RARE"))) return FLinearColor(0.08f, 0.36f, 1.f);
		return FLinearColor(0.45f, 0.45f, 0.45f);
	}

	TSharedRef<SWidget> Screen(TSharedRef<SWidget> Content, bool bScene = false, float Veil = 0.86f)
	{
		return SNew(SOverlay) + SOverlay::Slot()[ Backdrop(bScene, Veil) ] + SOverlay::Slot()[ Scaled(Content) ];
	}

	TSharedRef<SWidget> Header(const FString& Title, float Size = 44.f)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Title, Size, White, EFace::Display, 120) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(620.f) ];
	}

	// ============================================================================ main menu
	TSharedRef<SWidget> BuildMainMenu(UUserWidget* W)
	{
		TWeakObjectPtr<UUserWidget> Weak = W;
		FMenuItems Items;
		Items.Emplace(TEXT("START GAME"), [Weak]() { Call(Weak, TEXT("DoEndless")); });
		Items.Emplace(TEXT("TRAINING"), [Weak]() { Call(Weak, TEXT("DoPlay")); });
		Items.Emplace(TEXT("OPTIONS"), []() { DrogGraphics::Open(); });
		Items.Emplace(TEXT("QUIT GAME"), [Weak]() { Call(Weak, TEXT("DoQuit")); });
		FString Best = TEXT("No runs yet");
		int32 Shards = 0;
		if (const UArenaProgressionSubsystem* P = Prog(W))
		{
			Shards = P->GetShards();
			const FArenaRecords R = P->GetRecords();
			if (R.TotalRuns > 0) Best = FString::Printf(TEXT("Deepest floor %d   -   %d kills   -   %d runs"), R.BestFloor, R.TotalKills, R.TotalRuns);
		}
		return Screen(
			SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 52.f, 0.f, 0.f)[ Picture(TEXT("T_UI_Logo"), 1060.f, 452.f) ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 560.f, 0.f, 0.f)[ Menu(Items, 32.f, 5.f) ]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(56.f, 0.f, 0.f, 44.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Picture(TEXT("T_Icon_Shard"), 24.f, 24.f, Color(ECat::Shard)) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)[ Text(FString::FromInt(Shards), 22.f, White, EFace::Semi) ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[ Text(Best, 14.f, Soft) ]
			], true);
	}

	// ============================================================================ upgrade cards
	TSharedRef<SWidget> UpgradeCard(const FString& Title, const FString& Desc, const FString& Rarity, int32 Number, TFunction<void()> OnClick)
	{
		const FLinearColor C = RarityColor(Rarity);
		const ECat Cat = MainCat(Desc);
		return Card(
			SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 30.f, 0.f, 0.f)[ Text(Rarity, 14.f, C, EFace::Semi, 260) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 22.f, 0.f, 18.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Picture(TEXT("T_UI_Glow"), 210.f, 210.f, FLinearColor(Color(Cat).R, Color(Cat).G, Color(Cat).B, 0.28f)) ]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Picture(Icon(Cat), 96.f, 96.f, Color(Cat)) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(20.f, 0.f)[ Text(Title, 30.f, White, EFace::Display, 20, true, ETextJustify::Center) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f)[ Divider(250.f, 0.5f) ]
			+ SVerticalBox::Slot().FillHeight(1.f).Padding(30.f, 6.f)[ Rich(Desc, 21.f, ETextJustify::Center) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 20.f)[ Text(FString::FromInt(Number), 16.f, Faint, EFace::Semi) ],
			350.f, 540.f, C, OnClick, Rarity.Contains(TEXT("LEGEND")) || Rarity.Contains(TEXT("EPIC")));
	}

	int32 DigitOf(const FKey& K)
	{
		const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
		for (int32 i = 0; i < 5; ++i) if (K == Keys[i]) return i;
		return -1;
	}

	FLinearColor SchoolColor(EArenaSchool S)
	{
		switch (S)
		{
		case EArenaSchool::Gunplay: return Color(ECat::Rate);
		case EArenaSchool::Blood:   return Color(ECat::Damage);
		case EArenaSchool::Fire:    return Color(ECat::Fire);
		case EArenaSchool::Frost:   return Color(ECat::Frost);
		case EArenaSchool::Storm:   return Color(ECat::Shard);
		case EArenaSchool::Shadow:  return Color(ECat::Shots);
		case EArenaSchool::Machine: return FLinearColor(0.5f, 0.55f, 0.6f);
		default:                    return Gold;
		}
	}

	ECat SchoolCat(EArenaSchool S)
	{
		static const ECat Cats[] = { ECat::Rate, ECat::Health, ECat::Fire, ECat::Frost, ECat::Shard, ECat::Crit, ECat::Shots, ECat::Gold };
		return Cats[FMath::Clamp((int32)S, 0, 7)];
	}

	/** Endless card: rarity, school, icon, name with tier pips, effect, and how far the school bonus is. */
	TSharedRef<SWidget> EndlessCard(const UArenaWeaponComponent* W, EArenaCard Id, int32 Number, float Width, TFunction<void()> OnClick)
	{
		const FArenaCardDef& D = ArenaCards::Get(Id);
		const int32 Next = W->CardTier(Id) + 1;
		const bool bMythic = D.Rarity == 4;
		const FLinearColor C = bMythic ? FLinearColor(1.f, 0.03f, 0.12f) : RarityColor(ArenaCards::RarityName(D.Rarity));
		const FString& Desc = D.Text(Next);
		ECat Cat = MainCat(Desc);
		if (Cat == ECat::None) Cat = SchoolCat(D.School);
		const FLinearColor SC = SchoolColor(D.School);

		TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
		if (!D.bRepeat && D.Tiers.Num() > 1)
		{
			for (int32 i = 1; i <= D.Tiers.Num(); ++i)
			{
				Pips->AddSlot().AutoWidth().Padding(3.f, 0.f)[ Picture(TEXT("T_Icon_Shard"), 18.f, 18.f, i < Next ? C : i == Next ? FLinearColor::White : FLinearColor(0.1f, 0.1f, 0.1f)) ];
			}
		}
		// School bonus this card works towards.
		const int32 Points = W->SchoolPoints(D.School);
		int32 Step = 0;
		while (Step < ArenaCards::BonusSteps - 1 && Points >= ArenaCards::BonusPoints[Step]) ++Step;
		const bool bDone = Points >= ArenaCards::BonusPoints[ArenaCards::BonusSteps - 1];
		const int32 Goal = ArenaCards::BonusPoints[Step];
		const FString Bonus = bDone ? ArenaCards::SchoolName(D.School) + TEXT(" complete") : FString::Printf(TEXT("%s %d / %d"), *ArenaCards::SchoolName(D.School), FMath::Min(Points + 1, Goal), Goal);

		return Card(
			SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 28.f, 0.f, 0.f)
			[ Text(Next > 1 && !D.bRepeat ? ArenaCards::RarityName(D.Rarity) + TEXT("  -  TIER ") + ArenaCards::Roman(Next) : ArenaCards::RarityName(D.Rarity), 14.f, C, EFace::Semi, 220) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 12.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Picture(TEXT("T_UI_Glow"), 210.f, 210.f, FLinearColor(Color(Cat).R, Color(Cat).G, Color(Cat).B, bMythic ? 0.5f : 0.28f)) ]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ Picture(Icon(Cat), 96.f, 96.f, Color(Cat)) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(16.f, 0.f)[ Text(D.Name, 30.f, White, EFace::Display, 10, true, ETextJustify::Center) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)[ Pips ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(250.f, 0.5f) ]
			+ SVerticalBox::Slot().FillHeight(1.f).Padding(26.f, 4.f)[ Rich(Desc, 21.f, ETextJustify::Center) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(16.f, 0.f)[ Text(Bonus, 14.f, SC, EFace::Semi, 120) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(16.f, 2.f, 16.f, 12.f)[ Text(bDone ? FString(TEXT(" ")) : ArenaCards::SchoolBonus(D.School, Step), 15.f, Soft, EFace::Italic, 0, true, ETextJustify::Center) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 16.f)[ Text(FString::FromInt(Number), 16.f, Faint, EFace::Semi) ],
			Width, 600.f, C, OnClick, D.Rarity >= 2);
	}

	TSharedRef<SWidget> BuildEndlessCards(UUserWidget* Widget, UArenaWeaponComponent* W)
	{
		TWeakObjectPtr<UArenaWeaponComponent> Weak = W;
		const TArray<EArenaCard>& Offer = W->GetCardOffer();
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 i = 0; i < Offer.Num(); ++i)
		{
			Row->AddSlot().AutoWidth().Padding(16.f, 0.f)
			[ EndlessCard(W, Offer[i], i + 1, 360.f, [Weak, i]() { if (Weak.IsValid()) Weak->ChooseCard(i); }) ];
		}
		SetKeys([Weak](const FKey& K)
		{
			if (!Weak.IsValid()) return false;
			const int32 D = DigitOf(K);
			if (D >= 0) { Weak->ChooseCard(D); return true; }
			if (K == EKeys::R) { Weak->RerollCardOffer(); return true; }
			return false;
		});
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 74.f, 0.f, 34.f)[ Header(TextOf(Widget, TEXT("Header"))) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Row ];
		const int32 Price = W->CardRerollPrice();
		const UArenaProgressionSubsystem* Bank = Prog(Widget);
		Box->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 28.f)
		[
			Button(Price == 0 ? FString::Printf(TEXT("REROLL  (%d)"), W->GetCardRerolls()) : FString::Printf(TEXT("REROLL   %d shards"), Price), 18.f,
				[Weak]() { if (Weak.IsValid()) Weak->RerollCardOffer(true); }, Color(ECat::Shard), Price == 0 || (Bank && Bank->GetShards() >= Price))
		];
		return Screen(Box);
	}

	UArenaWeaponComponent* EndlessWeapons(const UUserWidget* W)
	{
		UArenaWeaponComponent* C = W ? UArenaWeaponComponent::OfPlayer(W->GetWorld()) : nullptr;
		return C && C->IsEndless() ? C : nullptr;
	}

	FString CardsKey(UUserWidget* W)
	{
		UArenaWeaponComponent* C = EndlessWeapons(W);
		if (!C) return FString();
		C->PrepareCardOffer(W);
		return FString::FromInt(C->GetOfferSerial());
	}

	TSharedRef<SWidget> BuildCards(UUserWidget* W)
	{
		if (UArenaWeaponComponent* C = EndlessWeapons(W)) return BuildEndlessCards(W, C);
		TWeakObjectPtr<UUserWidget> Weak = W;
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		static const TCHAR* Ids[] = { TEXT("A"), TEXT("B"), TEXT("C") };
		for (int32 i = 0; i < 3; ++i)
		{
			const FString Id = Ids[i];
			Row->AddSlot().AutoWidth().Padding(18.f, 0.f)
			[
				UpgradeCard(TextOf(Weak, *(TEXT("Title") + Id)), TextOf(Weak, *(TEXT("Desc") + Id)), TextOf(Weak, *(TEXT("Rarity") + Id)), i + 1,
					[Weak, Id]() { Press(Weak, *(TEXT("Card") + Id)); })
			];
		}
		SetKeys([Weak](const FKey& K)
		{
			const int32 D = DigitOf(K);
			if (D < 0 || D > 2 || !Weak.IsValid()) return false;
			Press(Weak, *(FString(TEXT("Card")) + Ids[D]));
			return true;
		});
		return Screen(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 110.f, 0.f, 44.f)[ Header(TextOf(Weak, TEXT("Header"))) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Row ]);
	}

	// ============================================================================ boss armory
	TSharedRef<SWidget> BuildArmory(UUserWidget* U)
	{
		UArenaArmoryWidget* A = Cast<UArenaArmoryWidget>(U);
		UArenaWeaponComponent* W = A ? A->GetWeapons() : nullptr;
		if (!W) return SNullWidget::NullWidget;
		TWeakObjectPtr<UArenaArmoryWidget> Weak = A;
		auto Pick = [Weak](int32 Action) { if (Weak.IsValid()) Weak->PickFromScreen(Action); };
		const TArray<FArenaArmoryOffer>& Offers = W->GetOffers();
		const int32 Chosen = A->GetChosenOffer();
		const bool bReplace = Offers.IsValidIndex(Chosen);
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		if (bReplace)
		{
			for (int32 S = 0; S < 2; ++S)
			{
				EArenaWeapon Type = EArenaWeapon::Pistol;
				W->GetSlotWeapon(S, Type);
				Row->AddSlot().AutoWidth().Padding(16.f, 0.f)
				[
					Card(SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 40.f, 0.f, 10.f)[ GunPicture(Type, 220.f, 110.f, White) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(24.f, 8.f)[ Rich(W->SlotLabel(S), 20.f, ETextJustify::Center) ],
						340.f, 320.f, Color(ECat::Damage), [Pick, S]() { Pick(10 + S); })
				];
			}
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(24.f, 0.f)[ Button(TEXT("BACK"), 18.f, [Pick]() { Pick(20); }) ];
		}
		else
		{
			const int32 Shown = FMath::Min(Offers.Num(), 5);
			for (int32 i = 0; i < Shown; ++i)
			{
				const FArenaArmoryOffer& O = Offers[i];
				const bool bNew = O.Kind == FArenaArmoryOffer::EKind::NewWeapon;
				const FLinearColor C = bNew ? FLinearColor(0.62f, 0.62f, 0.6f) : Gold;
				Row->AddSlot().AutoWidth().Padding(Shown > 4 ? 8.f : 14.f, 0.f)
				[
					Card(SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f, 0.f, 0.f)[ Text(O.Status, 13.f, C, EFace::Semi, 200) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 16.f, 0.f, 10.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[ Picture(TEXT("T_UI_Glow"), 260.f, 130.f, FLinearColor(C.R, C.G, C.B, 0.2f)) ]
							+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ GunPicture(O.Type, 200.f, 100.f, White) ]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(18.f, 0.f)[ Text(O.Title, 25.f, White, EFace::Display, 10, true, ETextJustify::Center) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(18.f, 2.f)[ Text(O.Subtitle, 15.f, C, EFace::Italic, 0, true, ETextJustify::Center) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(220.f, 0.5f) ]
						+ SVerticalBox::Slot().FillHeight(1.f).Padding(24.f, 4.f)[ Info(O.Body, 18.f) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 16.f)[ Text(FString::FromInt(i + 1), 15.f, Faint, EFace::Semi) ],
						Shown > 4 ? 320.f : 360.f, 660.f, C, [Pick, i]() { Pick(i); }, !bNew)
				];
			}
		}
		SetKeys([Weak, Pick, bReplace](const FKey& K)
		{
			const int32 D = DigitOf(K);
			if (D < 0 || !Weak.IsValid() || !Weak->GetWeapons()) return false;
			if (bReplace) { if (D <= 1) Pick(10 + D); }
			else if (Weak->GetWeapons()->GetOffers().IsValidIndex(D)) Pick(D);
			return true;
		});
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 50.f, 0.f, 4.f)[ Header(bReplace ? TEXT("WHICH WEAPON MAKES ROOM?") : TEXT("ARMORY")) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)
			[ Text(bReplace ? TEXT("The dropped weapon keeps its mastery and giga for this run.") : TEXT("The Warden dropped its arsenal. Choose one."), 18.f, Soft, EFace::Italic) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Row ];
		if (!bReplace)
		{
			const int32 Price = W->ArmoryRerollPrice();
			const UArenaProgressionSubsystem* Bank = Prog(U);
			TWeakObjectPtr<UArenaWeaponComponent> WeakW = W;
			Box->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f)
			[
				Button(Price == 0 ? FString::Printf(TEXT("REROLL  (%d)"), W->GetArmoryRerolls()) : FString::Printf(TEXT("REROLL   %d shards"), Price), 18.f,
					[WeakW]() { if (WeakW.IsValid()) WeakW->RerollArmory(true); }, Color(ECat::Shard), Price == 0 || (Bank && Bank->GetShards() >= Price))
			];
		}
		return Screen(Box);
	}

	FString ArmoryKey(UUserWidget* U)
	{
		const UArenaArmoryWidget* A = Cast<UArenaArmoryWidget>(U);
		if (!A || !A->GetWeapons()) return FString();
		FString K = FString::Printf(TEXT("%d|%d|%d|"), A->GetChosenOffer(), A->GetWeapons()->GetArmoryRerolls(), A->GetWeapons()->ArmoryRerollPrice());
		for (const FArenaArmoryOffer& O : A->GetWeapons()->GetOffers()) K += O.Title + O.Subtitle;
		return K;
	}

	// ============================================================================ Tab run info
	TSharedRef<SWidget> BuildOverlay(UUserWidget* W)
	{
		TWeakObjectPtr<UUserWidget> Weak = W;
		const APlayerController* PC = W->GetOwningPlayer();
		const UArenaWeaponComponent* Weapons = PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UArenaWeaponComponent>() : nullptr;

		auto Section = [](const FString& Title, const FLinearColor& C, TSharedRef<SWidget> Body)
		{
			return Panel(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Text(Title, 22.f, C, EFace::Display, 100) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 10.f)[ SNew(SBox).HeightOverride(1.f)[ SNew(SImage).ColorAndOpacity(FLinearColor(0.12f, 0.12f, 0.12f)) ] ]
				+ SVerticalBox::Slot().FillHeight(1.f)[ SNew(SScrollBox) + SScrollBox::Slot()[ Body ] ], FMargin(30.f, 24.f));
		};

		TSharedRef<SHorizontalBox> Guns = SNew(SHorizontalBox);
		for (int32 S = 0; S < 2; ++S)
		{
			EArenaWeapon Type = EArenaWeapon::Pistol;
			const bool bHas = Weapons && Weapons->GetSlotWeapon(S, Type);
			const bool bActive = bHas && Weapons->GetActiveSlotIndex() == S;
			TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
			if (bHas)
			{
				Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 12.f)[ GunPicture(Type, 260.f, 96.f, bActive ? White : Soft) ];
				Body->AddSlot().AutoHeight()[ Info(Weapons->DescribeSlotDetails(S), 21.f) ];
			}
			else Body->AddSlot().AutoHeight()[ Rich(TEXT("Empty. Pick a second weapon in the armory after a boss."), 18.f) ];
			Guns->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 18.f, 0.f)
			[ Section(bHas ? ArenaWeaponData::Get(Type).Name.ToUpper() + (bActive ? TEXT("  -  IN HAND") : TEXT("")) : FString(TEXT("EMPTY SLOT")), bActive ? Gold : White, Body) ];
		}
		Guns->AddSlot().FillWidth(0.82f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.3f)[ Section(TEXT("YOUR BUILD"), White, Info(Weapons ? Weapons->DescribeCards() : FString(), 19.f)) ]
			+ SVerticalBox::Slot().FillHeight(1.25f).Padding(0.f, 18.f, 0.f, 0.f)
			[
				Section(TEXT("CARDS"), White, SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ Info(Weapons && !Weapons->DescribeDeck().IsEmpty() ? Weapons->DescribeDeck() : FString(TEXT("No cards yet")), 18.f) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[ Text(TEXT("STARTING UPGRADES"), 13.f, Soft, EFace::Semi, 160) ]
					+ SVerticalBox::Slot().AutoHeight()[ Info(TextOf(Weak, TEXT("UpgradesText")), 17.f) ])
			]
		];

		FString Status = TextOf(Weak, TEXT("StatusText"));
		Status.ReplaceInline(TEXT("\n"), TEXT("   "));
		TArray<FString> Parts;
		Status.ParseIntoArray(Parts, TEXT("   "), true);
		TSharedRef<SHorizontalBox> Stats = SNew(SHorizontalBox);
		for (const FString& P : Parts)
		{
			const ECat Cat = MainCat(P);
			Stats->AddSlot().AutoWidth().Padding(20.f, 0.f)[ Text(P.TrimStartAndEnd(), 20.f, Cat == ECat::None ? White : Color(Cat), EFace::Semi, 30) ];
		}
		return Screen(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 44.f, 0.f, 0.f)[ Header(TEXT("PAUSED"), 40.f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)[ Stats ]
			+ SVerticalBox::Slot().FillHeight(1.f).Padding(90.f, 0.f)[ Guns ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 22.f, 0.f, 30.f)[ Text(TEXT("TAB  -  back to the fight"), 16.f, Soft, EFace::Italic) ], false, 0.9f);
	}

	// ============================================================================ pause, end, results
	TSharedRef<SWidget> BuildPause(UUserWidget* W)
	{
		TWeakObjectPtr<UUserWidget> Weak = W;
		FMenuItems Items;
		Items.Emplace(TEXT("CONTINUE"), [Weak]() { Press(Weak, TEXT("ResumeButton")); });
		Items.Emplace(TEXT("OPTIONS"), []() { DrogGraphics::Open(); });
		Items.Emplace(TEXT("RESTART RUN"), [Weak]() { Press(Weak, TEXT("RestartButton")); });
		Items.Emplace(TEXT("QUIT TO MENU"), [Weak]() { Press(Weak, TEXT("MenuButton")); });
		return Screen(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 34.f)[ Header(TEXT("PAUSED"), 54.f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Menu(Items, 30.f) ]
			+ SVerticalBox::Slot().FillHeight(1.2f));
	}

	TSharedRef<SWidget> BuildEnd(UUserWidget* W)
	{
		TWeakObjectPtr<UUserWidget> Weak = W;
		FMenuItems Items;
		Items.Emplace(TEXT("TRY AGAIN"), [Weak]() { Press(Weak, TEXT("RetryButton")); });
		Items.Emplace(TEXT("QUIT TO MENU"), [Weak]() { Press(Weak, TEXT("MenuButton")); });
		return Screen(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Header(TextOf(Weak, TEXT("Title")), 64.f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 40.f)[ SNew(SBox).WidthOverride(900.f)[ Rich(TextOf(Weak, TEXT("Subtitle")), 24.f, ETextJustify::Center) ] ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Menu(Items, 30.f) ]
			+ SVerticalBox::Slot().FillHeight(1.2f));
	}

	// ============================================================================ Endless hub
	int32 GHubTab = 0;
	int32 GWearTab = 0;
	FAutoConsoleVariableRef CVarWearTab(TEXT("Drogunz.WearTab"), GWearTab, TEXT("Group the wardrobe opens on: 0 hats .. 8 kill effects, 9 guns (testing)."));
	FAutoConsoleVariableRef CVarHubTab(TEXT("Drogunz.HubTab"), GHubTab, TEXT("Page the Endless hub opens on: 0 armory, 1 upgrades, 2 shop, 3 history, 4 milestones, 5 wardrobe (testing)."));

	/** Left: small tiles to look through. Right: one panel that explains the selected tile and holds its buttons. */
	class SDrogHub : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SDrogHub) {}
		SLATE_END_ARGS()

		TWeakObjectPtr<UArenaHubWidget> Hub;
		int32 Page = 0; // 0 armory, 1 upgrades, 2 shop, 3 history, 4 milestones
		bool bWorkInProgress = false; // the pop-up for the closed desert level
		int32 Track = -1;    // milestone track shown in the panel, -1 = the rank ladder
		int32 Category = -1; // -1 = closest to done
		TSharedPtr<SScrollBox> Scroll;
		int32 ScrollPage = -1; // page (and category) the scroll box shows
		int32 Sel[3] = { 0, 0, 0 };
		int32 WearTab = 0;   // wardrobe: the EArenaWear shown, Count = guns
		FName WearSel;
		int32 GunSel = 0;
		TWeakObjectPtr<AArenaDoll> Doll;
		FSlateBrush DollBrush;

		virtual ~SDrogHub() override { DropDoll(); }
		void DropDoll()
		{
			if (Doll.IsValid() && Doll->GetWorld() && !Doll->GetWorld()->bIsTearingDown) Doll->Destroy();
			Doll.Reset();
		}

		void Construct(const FArguments&, UArenaHubWidget* InHub)
		{
			Hub = InHub;
			Page = FMath::Clamp(GHubTab, 0, 5); WearTab = FMath::Clamp(GWearTab, 0, 9);
			if (const UArenaProgressionSubsystem* P = InHub->Progression()) Sel[0] = (int32)P->GetSelectedWeapon();
			Rebuild();
		}

		/** Presses the hub's own logic, then shows the result (the hub applies clicks one frame later). */
		void Act(EArenaHubCardKind Kind, int32 Index, bool bAction)
		{
			if (Hub.IsValid()) Hub->RequestCardClick(Kind, Index, bAction);
			Later();
		}

		void Later()
		{
			RegisterActiveTimer(0.1f, FWidgetActiveTimerDelegate::CreateLambda([this](double, float) { Rebuild(); return EActiveTimerReturnType::Stop; }));
		}

		TSharedRef<SWidget> Tab(const FString& Label, int32 Index)
		{
			const bool bOn = Page == Index;
			return SNew(SButton).ButtonStyle(&InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(0.f))
				.OnClicked_Lambda([this, Index]()
					{
						if (Page == 4 && Index != 4 && Hub.IsValid() && Hub->Progression()) Hub->Progression()->ClearNewMilestones();
						Page = Index;
						Later();
						return FReply::Handled();
					})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Label, 22.f, bOn ? FLinearColor::White : FLinearColor(0.3f, 0.3f, 0.3f), EFace::Regular, 80) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(180.f, bOn ? 1.f : 0.f) ]
				];
		}

		TSharedRef<SWidget> Tile(const FString& Name, const FString& Mark, const FLinearColor& TagColor, TSharedRef<SWidget> Pic, bool bOn, bool bMarked, float Alpha, TFunction<void()> OnClick, float W, float H)
		{
			return Card(
				SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible).RenderOpacity(Alpha)
				+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)[ Pic ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Name, 16.f, bOn ? FLinearColor::White : Drog::White, EFace::Semi) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 1.f, 0.f, 10.f)[ Text(Mark, 13.f, TagColor, EFace::Semi, 40) ],
				W, H, bMarked ? Gold : bOn ? FLinearColor::White : FLinearColor(0.16f, 0.16f, 0.16f), OnClick, bOn || bMarked);
		}

		TSharedRef<SVerticalBox> DetailHead(const FString& Title, const FString& Mark, const FLinearColor& TagColor, TSharedRef<SWidget> Pic)
		{
			return SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 10.f)[ Pic ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Title, 34.f, White, EFace::Display, 40) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Mark, 15.f, TagColor, EFace::Semi, 120) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(360.f, 0.7f) ];
		}

		static void Line(TSharedRef<SVerticalBox> B, const TCHAR* Label, const FLinearColor& C, const FString& Body)
		{
			B->AddSlot().AutoHeight().Padding(0.f, 8.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Text(Label, 13.f, C, EFace::Semi, 180) ]
				+ SVerticalBox::Slot().AutoHeight()[ Rich(Body, 19.f) ]
			];
		}

		TSharedRef<SWidget> Glyph(const FString& Desc, float Size, float Alpha = 1.f)
		{
			const ECat Cat = MainCat(Desc);
			FLinearColor C = Cat == ECat::None ? White : Color(Cat);
			C.A = Alpha;
			return Picture(Icon(Cat), Size, Size, C);
		}

		/** What a locked thing needs, and the way to its milestone. */
		void LockedPart(UArenaProgressionSubsystem* P, TSharedRef<SVerticalBox> D, EArenaUnlock Kind, int32 Index)
		{
			int32 T = 0;
			const FArenaTrackTier* Goal = ArenaMilestones::Find(Kind, Index, &T);
			if (!Goal) return;
			const double V = P->TrackValue(ArenaMilestones::Tracks()[T]);
			D->AddSlot().AutoHeight()[ Text(TEXT("UNLOCKED BY A MILESTONE"), 13.f, Gold, EFace::Semi, 180) ];
			D->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)[ Text(Goal->Text, 21.f, White, EFace::Regular, 0, true) ];
			D->AddSlot().AutoHeight()[ Bar(V / Goal->Value, 8.f, Gold) ];
			D->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 16.f)[ Text(Count(V) + TEXT(" / ") + Count(Goal->Value), 16.f, Soft) ];
			D->AddSlot().AutoHeight()[ Button(TEXT("SHOW MILESTONE"), 20.f, [this, T]() { Page = 4; Track = T; Category = ArenaMilestones::Tracks()[T].Category; Later(); }, Gold) ];
		}

		static FString Count(double V) { return FString::FormatAsNumber((int32)FMath::Min(V + 0.001, 2.0e9)); }

		static TSharedRef<SWidget> Bar(double Fraction, float Height, const FLinearColor& C)
		{
			static const FSlateRoundedBoxBrush White2(FLinearColor::White, 2.f);
			const float F = FMath::Clamp((float)Fraction, 0.f, 1.f);
			TSharedRef<SHorizontalBox> Fill = SNew(SHorizontalBox);
			if (F > 0.005f) Fill->AddSlot().FillWidth(F)[ SNew(SBorder).BorderImage(&White2).BorderBackgroundColor(C) ];
			if (F < 0.995f) Fill->AddSlot().FillWidth(1.f - F)[ SNew(SSpacer) ];
			return SNew(SBox).HeightOverride(Height).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[ SNew(SBorder).BorderImage(&White2).BorderBackgroundColor(FLinearColor(0.07f, 0.07f, 0.07f)) ]
				+ SOverlay::Slot()[ Fill ]
			];
		}

		static TSharedRef<SWidget> TrackIcon(const FArenaTrack& T, float Size, const FLinearColor& C)
		{
			return T.Weapon >= 0 ? GunPicture((EArenaWeapon)T.Weapon, Size * 1.5f, Size * 0.75f, C) : Picture(T.Icon, Size, Size, C);
		}

		/** Goal being worked on: its index, or the number of goals when all are done. */
		static int32 NextGoal(UArenaProgressionSubsystem* P, const FArenaTrack& T)
		{
			int32 i = 0;
			while (T.Tiers.IsValidIndex(i) && P->IsClaimed(T.Tiers[i].Id)) ++i;
			return i;
		}

		TSharedRef<SWidget> TrackTile(UArenaProgressionSubsystem* P, int32 Index, float W)
		{
			const FArenaTrack& T = ArenaMilestones::Tracks()[Index];
			const int32 Next = NextGoal(P, T);
			const bool bDone = Next >= T.Tiers.Num();
			const FArenaTrackTier& Goal = T.Tiers[FMath::Min(Next, T.Tiers.Num() - 1)];
			bool bNew = false;
			TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
			for (const FArenaTrackTier& M : T.Tiers)
			{
				bNew |= P->IsNewMilestone(M.Id);
				Pips->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)[ SNew(SBox).WidthOverride(9.f)[ Bar(P->IsClaimed(M.Id) ? 1.0 : 0.0, 5.f, Gold) ] ];
			}
			const double V = P->TrackValue(T);
			const FString Unlock = bDone ? FString() : ArenaMilestones::UnlockText(Goal);
			return Card(
				SNew(SHorizontalBox).Visibility(EVisibility::HitTestInvisible)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 4.f, 0.f)[ SNew(SBox).WidthOverride(74.f).HAlign(HAlign_Center)[ TrackIcon(T, 48.f, bDone ? Gold : White) ] ]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(4.f, 0.f, 20.f, 0.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(T.Title, 16.f, bNew ? Gold : White, EFace::Semi, 30) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ bNew ? Text(TEXT("NEW"), 13.f, Gold, EFace::Semi, 60) : StaticCastSharedRef<SWidget>(Pips) ]
					]
					+ SVerticalBox::Slot().AutoHeight()[ Text(Goal.Text, 14.f, Soft, EFace::Regular, 0, true) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 3.f)[ Bar(bDone ? 1.0 : V / Goal.Value, 5.f, bDone ? Gold : White) ]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(bDone ? FString(TEXT("COMPLETE")) : Count(V) + TEXT(" / ") + Count(Goal.Value), 13.f, bDone ? Gold : Soft) ]
						+ SHorizontalBox::Slot().AutoWidth()[ Text(bDone ? FString() : FString::Printf(TEXT("+%d shards"), Goal.Shards), 13.f, Color(ECat::Shard), EFace::Semi) ]
					]
					+ SVerticalBox::Slot().AutoHeight()[ Text(Unlock, 13.f, Gold, EFace::Semi) ]
				],
				W, 138.f, Track == Index ? FLinearColor::White : bDone || bNew ? Gold : FLinearColor(0.16f, 0.16f, 0.16f), [this, Index]() { Page = 4; Track = Index; Later(); }, Track == Index || bNew);
		}

		/** Tracks with goals left, the nearly reached ones first. */
		static TArray<int32> Closest(UArenaProgressionSubsystem* P, int32 Max)
		{
			TArray<TPair<double, int32>> L;
			const TArray<FArenaTrack>& All = ArenaMilestones::Tracks();
			for (int32 i = 0; i < All.Num(); ++i)
			{
				const int32 Next = NextGoal(P, All[i]);
				if (Next >= All[i].Tiers.Num()) continue;
				// Goals that unlock something come a little earlier.
				const FArenaTrackTier& G = All[i].Tiers[Next];
				L.Emplace(P->TrackValue(All[i]) / G.Value + (G.Unlock != EArenaUnlock::None && G.Unlock != EArenaUnlock::WeaponPower ? 0.08 : 0.0), i);
			}
			L.StableSort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key > B.Key; });
			TArray<int32> Out;
			for (int32 i = 0; i < L.Num() && i < Max; ++i) Out.Add(L[i].Value);
			return Out;
		}

		TSharedRef<SWidget> Milestones(UArenaProgressionSubsystem* P, TSharedPtr<SWidget>& Detail)
		{
			const TArray<FArenaTrack>& All = ArenaMilestones::Tracks();
			const TArray<FArenaRank>& Ranks = ArenaMilestones::Ranks();
			const int32 Done = P->CountClaimed(), Rank = P->GetRank();
			const bool bTop = !Ranks.IsValidIndex(Rank + 1);
			const FArenaRank& Now = Ranks[Rank];
			const FArenaRank& Up = Ranks[bTop ? Rank : Rank + 1];
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

			// Rank banner
			Box->AddSlot().AutoHeight().Padding(7.f, 0.f, 7.f, 10.f)
			[
				Card(
					SNew(SHorizontalBox).Visibility(EVisibility::HitTestInvisible)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(26.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Text(FString::Printf(TEXT("RANK %d"), Rank), 13.f, Soft, EFace::Semi, 180) ]
						+ SVerticalBox::Slot().AutoHeight()[ Text(Now.Name, 32.f, Gold, EFace::Display, 60) ]
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(16.f, 0.f, 30.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(bTop ? FString::Printf(TEXT("%d milestones"), Done) : FString::Printf(TEXT("%d / %d milestones"), Done, Up.Need), 17.f, White, EFace::Semi) ]
							+ SHorizontalBox::Slot().AutoWidth()[ Text(bTop ? FString(TEXT("Highest rank")) : FString::Printf(TEXT("Next: %s"), *Up.Name), 17.f, Soft) ]
						]
						+ SVerticalBox::Slot().AutoHeight()[ Bar(bTop ? 1.0 : double(Done - Now.Need) / FMath::Max(1, Up.Need - Now.Need), 9.f, Gold) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[ Text(bTop ? FString() : Up.Reward, 16.f, Gold, EFace::Italic) ]
					],
					1168.f, 108.f, Track < 0 ? FLinearColor::White : Gold, [this]() { Track = -1; Later(); }, true)
			];

			// Categories
			TSharedRef<SHorizontalBox> Chips = SNew(SHorizontalBox);
			auto Chip = [&](const FString& Label, int32 Cat)
			{
				const bool bOn = Category == Cat;
				Chips->AddSlot().AutoWidth().Padding(0.f, 0.f, 26.f, 0.f)
				[
					SNew(SButton).ButtonStyle(&InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(0.f))
					.OnClicked_Lambda([this, Cat]() { Category = Cat; Later(); return FReply::Handled(); })
					[ Text(Label, 17.f, bOn ? Gold : Soft, EFace::Semi, 40) ]
				];
			};
			Chip(TEXT("CLOSEST"), -1);
			for (int32 c = 0; c < ArenaMilestones::Categories().Num(); ++c)
			{
				int32 N = 0, D = 0;
				for (const FArenaTrack& T : All) if (T.Category == c) for (const FArenaTrackTier& M : T.Tiers) { ++N; D += P->IsClaimed(M.Id) ? 1 : 0; }
				Chip(FString::Printf(TEXT("%s %d/%d"), *ArenaMilestones::Categories()[c], D, N), c);
			}
			Box->AddSlot().AutoHeight().Padding(12.f, 2.f, 0.f, 10.f)[ Chips ];

			TArray<int32> Shown;
			if (Category < 0)
			{
				// Freshly reached ones first, then what is nearly done.
				for (int32 i = 0; i < All.Num(); ++i) if (All[i].Tiers.ContainsByPredicate([P](const FArenaTrackTier& M) { return P->IsNewMilestone(M.Id); })) Shown.Add(i);
				for (const int32 i : Closest(P, 15)) Shown.AddUnique(i);
			}
			else for (int32 i = 0; i < All.Num(); ++i) if (All[i].Category == Category) Shown.Add(i);
			TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(7.f));
			for (int32 i = 0; i < Shown.Num(); ++i) Grid->AddSlot(i % 3, i / 3)[ TrackTile(P, Shown[i], 380.f) ];
			Box->AddSlot().AutoHeight().HAlign(HAlign_Left)[ Grid ];

			// Panel: one track, or the rank ladder
			TSharedRef<SScrollBox> List = SNew(SScrollBox).ScrollBarVisibility(EVisibility::Collapsed);
			auto Step = [&](const FString& Head, const FString& Right, const FString& Extra, bool bGot, bool bNext)
			{
				List->AddSlot().Padding(0.f, All.IsValidIndex(Track) ? 6.f : 2.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 8.f, 14.f, 0.f)[ SNew(SBox).WidthOverride(12.f)[ Bar(bGot ? 1.0 : 0.0, 12.f, Gold) ] ]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Text(Head, 18.f, bGot ? Gold : bNext ? White : Soft, bNext ? EFace::Semi : EFace::Regular, 0, true) ]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).Visibility(Extra.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible)[ Text(Extra, 15.f, bGot || bNext ? Gold : Faint * 2.f, EFace::Semi, 0, true) ] ]
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f)[ Text(Right, 17.f, bGot ? Faint * 1.6f : Color(ECat::Shard), EFace::Semi) ]
				];
			};
			TSharedPtr<SVerticalBox> D;
			if (All.IsValidIndex(Track))
			{
				const FArenaTrack& T = All[Track];
				const int32 Next = NextGoal(P, T);
				D = DetailHead(T.Title, FString::Printf(TEXT("%d OF %d DONE"), Next, T.Tiers.Num()), Next >= T.Tiers.Num() ? Gold : Soft, TrackIcon(T, 96.f, White));
				D->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 8.f)[ Text(FString::Printf(TEXT("%s  %s"), T.bOneRun ? TEXT("Your best:") : TEXT("So far:"), *Count(P->TrackValue(T))), 18.f, White, EFace::Italic) ];
				for (int32 i = 0; i < T.Tiers.Num(); ++i)
				{
					const FArenaTrackTier& M = T.Tiers[i];
					Step(M.Text, FString::Printf(TEXT("+%d"), M.Shards), ArenaMilestones::UnlockText(M), P->IsClaimed(M.Id), i == Next);
				}
			}
			else
			{
				D = DetailHead(Now.Name, FString::Printf(TEXT("%d MILESTONES"), Done), Gold, Picture(TEXT("T_Icon_Gold"), 44.f, 44.f, Gold));
				for (int32 i = 1; i < Ranks.Num(); ++i) Step(FString::Printf(TEXT("%d  %s"), i, *Ranks[i].Name), FString::Printf(TEXT("%d"), Ranks[i].Need), Ranks[i].Reward, i <= Rank, i == Rank + 1);
			}
			D->AddSlot().FillHeight(1.f)[ List ];
			Detail = D;
			return Box;
		}

		static FString Price(int32 Cost) { return FString::Printf(TEXT("%d shards"), Cost); }

		TSharedRef<SWidget> Armory(UArenaProgressionSubsystem* P, TSharedPtr<SWidget>& Detail)
		{
			TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(7.f));
			int32 i = 0;
			const int32 Shards = P->GetShards();
			for (const FArenaWeaponUnlockInfo& I : P->GetWeaponUnlocks())
			{
				const int32 Id = (int32)I.Weapon;
				const FString Mark = I.bSelected ? FString(TEXT("EQUIPPED")) : I.bUnlocked ? FString() : I.Cost > 0 ? Price(I.Cost) : FString(TEXT("LOCKED"));
				const FLinearColor TagC = I.bSelected ? Gold : I.Cost > 0 && Shards >= I.Cost ? Color(ECat::Shard) : Faint * 1.7f;
				Grid->AddSlot(i % 5, i / 5)
				[
					Tile(I.Name, Mark, TagC, GunPicture(I.Weapon, 150.f, 66.f, I.bUnlocked ? White : FLinearColor(0.2f, 0.2f, 0.2f)), Sel[0] == Id, I.bSelected, I.bUnlocked || I.Cost > 0 ? 1.f : 0.6f,
						[this, Id]() { Sel[0] = Id; Later(); }, 214.f, 158.f)
				];
				++i;
				if (Sel[0] != Id) continue;
				TSharedRef<SVerticalBox> D = DetailHead(I.Name, I.bSelected ? TEXT("STARTING WEAPON") : P->IsWeaponMastered(I.Weapon) ? TEXT("MASTERED") : I.bUnlocked ? TEXT("OWNED") : TEXT("LOCKED"), I.bSelected ? Gold : Soft, GunPicture(I.Weapon, 340.f, 140.f, White));
				D->AddSlot().AutoHeight().Padding(0.f, 6.f)[ Rich(I.Description, 21.f) ];
				Line(D, TEXT("STRENGTH"), Color(ECat::Health), I.Strength);
				Line(D, TEXT("WEAKNESS"), Color(ECat::Damage), I.Weakness);
				Line(D, TEXT("RELOAD"), Color(ECat::Rate), I.Reload);
				if (!P->IsWeaponMastered(I.Weapon)) Line(D, TEXT("MASTERY 20"), Gold, TEXT("Master it in a run to unlock your next weapon for free."));
				Line(D, TEXT("GIGA FORM"), Gold, I.GigaName);
				D->AddSlot().FillHeight(1.f);
				if (I.bUnlocked && !I.bSelected) D->AddSlot().AutoHeight()[ Button(TEXT("EQUIP"), 20.f, [this, Id]() { Act(EArenaHubCardKind::Weapon, Id, false); }, Gold) ];
				else if (!I.bUnlocked && I.Cost > 0) D->AddSlot().AutoHeight()[ Button(TEXT("BUY   ") + Price(I.Cost), 20.f, [this, Id]() { Act(EArenaHubCardKind::Weapon, Id, false); }, Color(ECat::Shard), Shards >= I.Cost) ];
				else if (!I.bUnlocked) D->AddSlot().AutoHeight()[ Text(TEXT("Unlocks when you: ") + I.Requirement, 18.f, Soft, EFace::Italic, 0, true) ];
				Detail = D;
			}
			return Grid;
		}

		TSharedRef<SWidget> Upgrades(UArenaProgressionSubsystem* P, TSharedPtr<SWidget>& Detail)
		{
			TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(7.f));
			const TArray<FArenaUpgradeInfo> All = P->GetUpgrades();
			const int32 Shards = P->GetShards();
			int32 Equipped = 0;
			for (int32 i = 0; i < All.Num(); ++i)
			{
				const FArenaUpgradeInfo& I = All[i];
				Equipped += I.bEquipped ? 1 : 0;
				const FString Key = I.Description + TEXT(" ") + I.ValueText;
				const bool bLocked = !I.Locked.IsEmpty();
				const FString Mark = bLocked ? FString(TEXT("LOCKED")) : I.Level == 0 ? Price(I.NextCost) : FString::Printf(TEXT("LEVEL %d%s"), I.Level, I.bEquipped ? TEXT(" - EQUIPPED") : TEXT(""));
				const FLinearColor TagC = I.bEquipped ? Gold : bLocked ? Faint * 1.7f : I.Level > 0 ? Soft : Shards >= I.NextCost ? Color(ECat::Shard) : Faint * 1.7f;
				Grid->AddSlot(i % 5, i / 5)[ Tile(I.Name, Mark, TagC, Glyph(Key, 62.f, I.Level > 0 ? 1.f : 0.35f), Sel[1] == i, I.bEquipped, bLocked ? 0.6f : 1.f, [this, i]() { Sel[1] = i; Later(); }, 218.f, 158.f) ];
				if (Sel[1] != i) continue;
				TSharedRef<SVerticalBox> D = DetailHead(I.Name, I.Level > 0 ? FString::Printf(TEXT("LEVEL %d OF %d"), I.Level, I.MaxLevel) : FString(bLocked ? TEXT("LOCKED") : TEXT("NOT OWNED")), I.bEquipped ? Gold : Soft, Glyph(Key, 110.f));
				D->AddSlot().AutoHeight().Padding(0.f, 6.f)[ Rich(I.Description, 21.f) ];
				Line(D, TEXT("EFFECT"), Color(MainCat(Key)), I.ValueText);
				Line(D, TEXT("GROWTH"), Gold, TEXT("Equipped upgrades get stronger with every floor you clear."));
				D->AddSlot().FillHeight(1.f);
				if (bLocked) LockedPart(P, D, EArenaUnlock::Upgrade, i);
				else if (I.Level == 0) D->AddSlot().AutoHeight()[ Button(TEXT("BUY   ") + Price(I.NextCost), 20.f, [this, i]() { Act(EArenaHubCardKind::Upgrade, i, false); }, Color(ECat::Shard), Shards >= I.NextCost) ];
				else
				{
					D->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[ Button(I.bEquipped ? TEXT("REMOVE") : TEXT("EQUIP"), 20.f, [this, i]() { Act(EArenaHubCardKind::Upgrade, i, false); }, I.bEquipped ? Soft : Gold) ];
					if (I.Level < I.MaxLevel) D->AddSlot().AutoHeight()[ Button(TEXT("LEVEL UP   ") + Price(I.NextCost), 20.f, [this, i]() { Act(EArenaHubCardKind::Upgrade, i, true); }, Color(ECat::Shard), Shards >= I.NextCost) ];
				}
				Detail = D;
			}
			return SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(8.f, 0.f, 0.f, 10.f)[ Text(FString::Printf(TEXT("Equip up to %d.   %d of %d slots used.   Higher ranks give more slots and levels (Milestones)."), P->SlotCount(), Equipped, P->SlotCount()), 18.f, Soft, EFace::Italic) ]
				+ SVerticalBox::Slot().AutoHeight()[ Grid ];
		}

		TSharedRef<SWidget> Shop(UArenaProgressionSubsystem* P, TSharedPtr<SWidget>& Detail)
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			const int32 Shards = P->GetShards();
			auto Group = [&](const TCHAR* Title, const TCHAR* Hint) -> TSharedRef<SUniformGridPanel>
			{
				TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(6.f));
				Box->AddSlot().AutoHeight().Padding(8.f, 8.f, 0.f, 4.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(Title, 20.f, White, EFace::Display, 100) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.f, 3.f, 0.f, 0.f)[ Text(Hint, 16.f, Soft, EFace::Italic) ]
				];
				Box->AddSlot().AutoHeight()[ Grid ];
				return Grid;
			};
			auto Entry = [&](TSharedRef<SUniformGridPanel> Grid, int32 Cell, int32 Id, const FString& Name, const FString& Desc, int32 Cost, bool bHave, const TCHAR* HaveTag, const TCHAR* Kind, bool bLocked, EArenaUnlock Unlock, int32 UnlockIndex)
			{
				const FLinearColor TagC = bHave ? Gold : !bLocked && Shards >= Cost ? Color(ECat::Shard) : Faint * 1.7f;
				Grid->AddSlot(Cell % 5, Cell / 5)[ Tile(Name, bHave ? FString(HaveTag) : bLocked ? FString(TEXT("LOCKED")) : Price(Cost), TagC, Glyph(Desc, 42.f, bLocked ? 0.35f : 1.f), Sel[2] == Id, bHave, bLocked ? 0.6f : 1.f, [this, Id]() { Sel[2] = Id; Later(); }, 216.f, 122.f) ];
				if (Sel[2] != Id) return;
				TSharedRef<SVerticalBox> D = DetailHead(Name, bLocked ? TEXT("LOCKED") : Kind, bHave ? Gold : Soft, Glyph(Desc, 110.f));
				D->AddSlot().AutoHeight().Padding(0.f, 6.f)[ Rich(Desc, 22.f) ];
				D->AddSlot().FillHeight(1.f);
				if (bHave) D->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(HaveTag, 20.f, Gold, EFace::Semi, 100) ];
				else if (bLocked) LockedPart(P, D, Unlock, UnlockIndex);
				else D->AddSlot().AutoHeight()[ Button(TEXT("BUY   ") + Price(Cost), 20.f, [this, Id]() { Act(EArenaHubCardKind::Boost, Id, false); }, Color(ECat::Shard), Shards >= Cost) ];
				Detail = D;
			};
			TSharedRef<SUniformGridPanel> G1 = Group(TEXT("BOOSTS"), TEXT("for your next run only"));
			const TArray<FArenaBoostInfo> Boosts = P->GetBoosts();
			for (int32 i = 0; i < Boosts.Num(); ++i) Entry(G1, i, i, Boosts[i].Name, Boosts[i].Description, Boosts[i].Cost, Boosts[i].bReady, TEXT("READY"), TEXT("ONE RUN"), !Boosts[i].Locked.IsEmpty(), EArenaUnlock::Boost, i);
			TSharedRef<SUniformGridPanel> G2 = Group(TEXT("PERKS"), TEXT("bought once, yours forever"));
			const TArray<FArenaPerkInfo> Perks = P->GetPerks();
			for (int32 i = 0; i < Perks.Num(); ++i) Entry(G2, i, (int32)EArenaBoost::Count + i, Perks[i].Name, Perks[i].Description, Perks[i].Cost, Perks[i].bOwned, TEXT("OWNED"), TEXT("PERMANENT"), !Perks[i].Locked.IsEmpty(), EArenaUnlock::Perk, i);
			TSharedRef<SUniformGridPanel> G3 = Group(TEXT("LEGACY"), TEXT("no limit: every level stays forever"));
			for (int32 i = 0; i < (int32)EArenaLegacy::Count; ++i)
			{
				const FArenaLegacyInfo I = P->GetLegacy((EArenaLegacy)i);
				Entry(G3, i, (int32)EArenaBoost::Count + (int32)EArenaPerk::Count + i, FString::Printf(TEXT("%s  %d"), *I.Name, I.Level), I.Description, I.Cost, false, TEXT(""), *FString::Printf(TEXT("LEVEL %d"), I.Level), false, EArenaUnlock::None, 0);
			}
			return Box;
		}

		TSharedRef<SWidget> History(UArenaProgressionSubsystem* P, TSharedPtr<SWidget>& Detail)
		{
			auto Clock = [](float S) { return FString::Printf(TEXT("%d:%02d"), (int32)S / 60, (int32)S % 60); };
			const FArenaRecords R = P->GetRecords();
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			TSharedRef<SHorizontalBox> Top = SNew(SHorizontalBox);
			auto Stat = [&](const FString& V, const TCHAR* L, const FLinearColor& C)
			{
				Top->AddSlot().FillWidth(1.f).HAlign(HAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(V, 40.f, C, EFace::Display) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(L, 13.f, Soft, EFace::Semi, 160) ]
				];
			};
			Stat(FString::FromInt(R.BestFloor), TEXT("DEEPEST FLOOR"), White);
			Stat(FString::FromInt(R.MostKills), TEXT("MOST KILLS"), Color(ECat::Damage));
			Stat(Clock(R.LongestRun), TEXT("LONGEST RUN"), White);
			Stat(FString::FromInt(R.MostShards), TEXT("MOST SHARDS"), Color(ECat::Shard));
			Box->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 20.f)[ Top ];
			const TArray<FArenaRunRecord> H = P->GetRunHistory();
			if (H.Num() == 0) Box->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(TEXT("No runs yet."), 20.f, Soft, EFace::Italic) ];
			for (int32 i = 0; i < H.Num() && i < 12; ++i)
			{
				const FArenaRunRecord& Run = H[i];
				auto Cell = [](const FString& S, const FLinearColor& C) { return Text(S, 17.f, C); };
				Box->AddSlot().AutoHeight().Padding(8.f, 5.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.1f)[ Cell(Run.When.ToString(TEXT("%m-%d  %H:%M")), Soft) ]
					+ SHorizontalBox::Slot().FillWidth(1.3f)[ Cell(FString::Printf(TEXT("Floor %d, room %d"), Run.Floor, Run.Rooms), White) ]
					+ SHorizontalBox::Slot().FillWidth(0.7f)[ Cell(Clock(Run.Seconds), Soft) ]
					+ SHorizontalBox::Slot().FillWidth(0.9f)[ Cell(FString::Printf(TEXT("%d kills"), Run.Kills), Color(ECat::Damage)) ]
					+ SHorizontalBox::Slot().FillWidth(1.f)[ Cell(FString::Printf(TEXT("+%d shards"), Run.Shards), Color(ECat::Shard)) ]
					+ SHorizontalBox::Slot().FillWidth(2.4f)[ Cell(Run.NewRecords.Num() > 0 ? FString(TEXT("NEW RECORD")) : Run.EndWeapons.IsEmpty() ? Run.StartWeapon : Run.EndWeapons, Run.NewRecords.Num() > 0 ? Gold : Soft) ]
				];
			}
			TSharedRef<SVerticalBox> Near = SNew(SVerticalBox);
			for (const int32 i : Closest(P, 5)) Near->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f)[ TrackTile(P, i, 472.f) ];
			Detail = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(TEXT("CLOSEST MILESTONES"), 22.f, White, EFace::Display, 60) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(360.f, 0.7f) ]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 8.f, 0.f, 0.f)[ SNew(SScrollBox).ScrollBarVisibility(EVisibility::Collapsed) + SScrollBox::Slot()[ Near ] ];
			return Box;
		}

		/** The hero on a turntable, wearing what is selected. */
		TSharedRef<SWidget> DollView(float W, float H)
		{
			UWorld* World = Hub.IsValid() ? Hub->GetWorld() : nullptr;
			if (!Doll.IsValid() && World) Doll = World->SpawnActor<AArenaDoll>(FVector(0.f, 0.f, 30000.f), FRotator::ZeroRotator);
			DollBrush.SetResourceObject(AArenaDoll::Picture());
			DollBrush.ImageSize = FVector2D(W, H);
			DollBrush.DrawAs = ESlateBrushDrawType::Image;
			return SNew(SBox).WidthOverride(W).HeightOverride(H)[ SNew(SImage).Image(&DollBrush) ];
		}

		TSharedRef<SWidget> Wardrobe(UArenaProgressionSubsystem* P, TSharedPtr<SWidget>& Detail)
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			TSharedRef<SWrapBox> Chips = SNew(SWrapBox).UseAllottedSize(true);
			const int32 Guns = (int32)EArenaWear::Count;
			for (int32 t = 0; t <= Guns; ++t)
			{
				int32 Have = 0, N = 0;
				if (t < Guns) for (const FArenaCosmetic& C : ArenaCosmetics::All()) { if ((int32)C.Wear == t) { ++N; Have += ArenaCosmetics::IsUnlocked(P, C) ? 1 : 0; } }
				else for (int32 w = 0; w < (int32)EArenaWeapon::Count; ++w) { N += 3; Have += ArenaCosmetics::GunUnlocked(P, (EArenaWeapon)w); }
				const FString Label = FString::Printf(TEXT("%s %d/%d"), t < Guns ? ArenaCosmetics::WearName((EArenaWear)t) : TEXT("GUNS"), Have, N);
				Chips->AddSlot().Padding(0.f, 0.f, 24.f, 8.f)
				[
					SNew(SButton).ButtonStyle(&InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(0.f))
					.OnClicked_Lambda([this, t]() { WearTab = t; WearSel = FName(); Later(); return FReply::Handled(); })
					[ Text(Label, 17.f, WearTab == t ? Gold : Soft, EFace::Semi, 40) ]
				];
			}
			Box->AddSlot().AutoHeight().Padding(12.f, 2.f, 0.f, 10.f)[ Chips ];

			TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(6.f));
			int32 n = 0;
			static const TCHAR* Icons[] = { TEXT("T_Icon_Gold"), TEXT("T_Icon_Skull"), TEXT("T_Icon_Move"), TEXT("T_Icon_Damage"), TEXT("T_Icon_Health"), TEXT("T_Icon_Fire"), TEXT("T_Icon_Rate"), TEXT("T_Icon_Frost"), TEXT("T_Icon_Crit") };
			FName Goal;             // milestone of the selected thing
			FString Title, Why, Mark;
			bool bOpen = false, bOn = false;
			TFunction<void()> Action;
			FString ActionText;
			FLinearColor SelColor = White;

			if (WearTab < Guns)
			{
				const EArenaWear Wear = (EArenaWear)WearTab;
				const FName Now = P->Equipped(Wear);
				if (WearSel.IsNone()) WearSel = Now;
				// Yours first.
				TArray<const FArenaCosmetic*> Items;
				for (const FArenaCosmetic& C : ArenaCosmetics::All()) if (C.Wear == Wear) Items.Add(&C);
				Items.StableSort([P](const FArenaCosmetic& A, const FArenaCosmetic& B) { return ArenaCosmetics::IsUnlocked(P, A) && !ArenaCosmetics::IsUnlocked(P, B); });
				if (WearSel.IsNone() && Items.Num() > 0) WearSel = Items[0]->Id;
				for (const FArenaCosmetic* C : Items)
				{
					const bool bHave = ArenaCosmetics::IsUnlocked(P, *C);
					FLinearColor Tint = C->Look == EArenaLook::Sparks ? C->Fx.A : C->Glow.GetLuminance() > 0.03f ? C->Glow : C->Trim;
					Tint = FMath::Lerp(Tint, FLinearColor::White, 0.25f);
					Tint.A = 1.f;
					const FName Id = C->Id;
					Grid->AddSlot(n % 5, n / 5)
					[ Tile(C->Name, Id == Now ? TEXT("WORN") : bHave ? TEXT("YOURS") : TEXT("LOCKED"), Id == Now ? Gold : bHave ? White : Soft, Picture(Icons[WearTab], 46.f, 46.f, Tint), Id == WearSel, Id == Now, bHave ? 1.f : 0.45f, [this, Id]() { WearSel = Id; Later(); }, 218.f, 124.f) ];
					++n;
				}
				if (const FArenaCosmetic* C = ArenaCosmetics::Find(WearSel))
				{
					Title = C->Name;
					Why = C->Why;
					Mark = ArenaCosmetics::WearName(Wear);
					Goal = C->Need;
					bOpen = ArenaCosmetics::IsUnlocked(P, *C);
					bOn = Now == WearSel;
					const FName Id = WearSel;
					Action = [this, Wear, Id, bOn]() { if (Hub.IsValid() && Hub->Progression()) Hub->Progression()->Equip(Wear, bOn ? FName() : Id); Later(); };
					ActionText = bOn ? TEXT("TAKE OFF") : TEXT("WEAR");
					if (!bOpen && C->Need.IsNone()) Mark += FString::Printf(TEXT("   RANK %d"), C->Rank);
				}
			}
			else
			{
				for (int32 w = 0; w < (int32)EArenaWeapon::Count; ++w)
				{
					const EArenaWeapon Type = (EArenaWeapon)w;
					const int32 Have = ArenaCosmetics::GunUnlocked(P, Type);
					Grid->AddSlot(n % 5, n / 5)
					[ Tile(ArenaWeaponData::Get(Type).Name, FString::Printf(TEXT("%d / 3"), Have), Have == 3 ? Gold : Have ? White : Soft, GunPicture(Type, 110.f, 52.f, FLinearColor::White), GunSel == w, Have == 3, Have ? 1.f : 0.45f, [this, w]() { GunSel = w; Later(); }, 218.f, 124.f) ];
					++n;
				}
				const EArenaWeapon Type = (EArenaWeapon)GunSel;
				const FArenaGunStyle& G = ArenaCosmetics::Gun(Type);
				const int32 Have = ArenaCosmetics::GunUnlocked(P, Type), Shown = P->GunStyle(Type);
				Title = G.Name;
				Why = G.Why + TEXT("\n\nI  the gun glows.   II  sparks from the muzzle.   III  sparks from every kill.");
				Mark = FString::Printf(TEXT("%s   STEP %d OF 3"), *ArenaWeaponData::Get(Type).Name, Shown);
				bOpen = Have > 0;
				if (Have < 3) Goal = ArenaCosmetics::GunNeed(Type, Have);
				Action = [this, Type, Have, Shown]() { if (Hub.IsValid() && Hub->Progression()) Hub->Progression()->SetGunStyle(Type, Shown >= Have ? 0 : Shown + 1); Later(); };
				ActionText = Shown >= Have ? TEXT("SWITCH OFF") : FString::Printf(TEXT("SHOW STEP %d"), Shown + 1);
			}
			Box->AddSlot().AutoHeight()[ Grid ];

			TSharedRef<SVerticalBox> D = SNew(SVerticalBox);
			D->AddSlot().AutoHeight().HAlign(HAlign_Center)[ DollView(352.f, 440.f) ];
			D->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)[ Text(Title, 28.f, White, EFace::Display, 30) ];
			D->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(Mark, 14.f, Gold, EFace::Semi, 100) ];
			D->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)[ Text(Why, 17.f, Soft, EFace::Italic, 0, true, ETextJustify::Center) ];
			int32 GoalTrack = -1;
			const FArenaTrackTier* Tier = nullptr;
			for (int32 i = 0; i < ArenaMilestones::Tracks().Num() && !Tier && !Goal.IsNone(); ++i)
			{
				for (const FArenaTrackTier& M : ArenaMilestones::Tracks()[i].Tiers) if (M.Id == Goal) { Tier = &M; GoalTrack = i; }
			}
			if (Tier && !P->IsClaimed(Goal))
			{
				const double V = P->TrackValue(ArenaMilestones::Tracks()[GoalTrack]);
				D->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 2.f)[ Text((WearTab == Guns ? TEXT("NEXT STEP: ") : TEXT("EARN IT: ")) + Tier->Text, 16.f, Gold, EFace::Semi, 0, true, ETextJustify::Center) ];
				D->AddSlot().AutoHeight().Padding(0.f, 2.f)[ Bar(V / Tier->Value, 7.f, Gold) ];
				D->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(Count(V) + TEXT(" / ") + Count(Tier->Value), 14.f, Soft) ];
			}
			if (bOpen && Action) D->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 0.f)[ Button(ActionText, 22.f, Action, Gold) ];

			if (Doll.IsValid() && Doll->Wardrobe)
			{
				UArenaWardrobe* Dress = Doll->Wardrobe;
				Dress->TryOn.Reset();
				Dress->Demo = WearTab < Guns ? (EArenaWear)WearTab : EArenaWear::Count;
				Dress->DemoGun = WearTab == Guns ? GunSel : -1;
				if (WearTab < Guns && !WearSel.IsNone()) Dress->TryOn.Add((EArenaWear)WearTab, WearSel);
			}
			Detail = D;
			return Box;
		}

		void Rebuild()
		{
			UArenaProgressionSubsystem* P = Hub.IsValid() ? Hub->Progression() : nullptr;
			if (!P) return;
			TSharedPtr<SWidget> Detail;
			TSharedRef<SWidget> Left = Page == 0 ? Armory(P, Detail) : Page == 1 ? Upgrades(P, Detail) : Page == 2 ? Shop(P, Detail) : Page == 4 ? Milestones(P, Detail) : Page == 5 ? Wardrobe(P, Detail) : History(P, Detail);
			if (Page != 5) DropDoll();
			// A click rebuilds the page: stay where the list was scrolled to.
			const int32 Key = Page * 100 + (Page == 4 ? Category + 1 : Page == 5 ? WearTab : 0);
			const float Offset = Scroll.IsValid() && ScrollPage == Key ? Scroll->GetScrollOffset() : 0.f;
			ScrollPage = Key;
			SAssignNew(Scroll, SScrollBox) + SScrollBox::Slot()[ Left ];
			if (Offset > 0.f) Scroll->SetScrollOffset(Offset);
			const int32 Fresh = P->CountNewMilestones();
			TWeakObjectPtr<UUserWidget> Weak = Hub.Get();
			TSharedRef<SOverlay> Root = SNew(SOverlay)
				+ SOverlay::Slot()
				[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(70.f, 40.f, 70.f, 14.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)[ Text(TEXT("ENDLESS"), 34.f, White, EFace::Display, 140) ]
					+ SOverlay::Slot().HAlign(HAlign_Center)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f)[ Tab(TEXT("ARMORY"), 0) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f)[ Tab(TEXT("UPGRADES"), 1) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f)[ Tab(TEXT("SHOP"), 2) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f)[ Tab(Fresh > 0 ? FString::Printf(TEXT("MILESTONES  +%d"), Fresh) : FString(TEXT("MILESTONES")), 4) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f)[ Tab(TEXT("WARDROBE"), 5) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f)[ Tab(TEXT("HISTORY"), 3) ]
					]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Picture(TEXT("T_Icon_Shard"), 30.f, 30.f, Color(ECat::Shard)) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)[ Text(FString::FromInt(P->GetShards()), 30.f, White, EFace::Semi) ]
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(62.f, 0.f, 70.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 26.f, 0.f)[ Scroll.ToSharedRef() ]
					+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(560.f)[ Panel(Detail.IsValid() ? Detail.ToSharedRef() : SNullWidget::NullWidget, FMargin(44.f, 36.f)) ] ]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
				[ Live([Weak]() { return FText::FromString(Weak.IsValid() && Weak->WidgetTree && Weak->WidgetTree->FindWidget(TEXT("MessageText")) && Weak->WidgetTree->FindWidget(TEXT("MessageText"))->GetRenderOpacity() > 0.05f ? TextOf(Weak, TEXT("MessageText")) : FString(TEXT(" "))); }, 18.f, Gold, EFace::Italic) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(70.f, 8.f, 70.f, 36.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Left)[ Button(TEXT("BACK"), 20.f, [Weak]() { Press(Weak, TEXT("BackButton")); }, Soft) ]
					+ SOverlay::Slot().HAlign(HAlign_Right)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 16.f, 0.f)[ Button(TextOf(Weak, TEXT("MapText")), 20.f, [this, Weak]()
						{
							if (UArenaProgressionSubsystem::bDunesOpen) Press(Weak, TEXT("MapButton"));
							else bWorkInProgress = true;
							Later();
						}, Soft) ]
						+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT("BEGIN RUN"), 24.f, [Weak]() { Press(Weak, TEXT("PlayButton")); }, FLinearColor::White) ]
					]
				]
				];
			if (bWorkInProgress)
			{
				// The dark border takes every click, so nothing behind the pop-up can be pressed.
				Root->AddSlot()
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.85f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(760.f)
						[
							Panel(
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(TEXT("THE DUNES"), 18.f, Gold, EFace::Semi, 200) ]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)[ Text(TEXT("WORK IN PROGRESS"), 44.f, White, EFace::Display, 80) ]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Divider(520.f) ]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 30.f)[ Text(TEXT("The desert is still being built. It will open in a later version."), 20.f, Soft, EFace::Italic, 0, true, ETextJustify::Center) ]
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Button(TEXT("OK"), 22.f, [this]() { bWorkInProgress = false; Later(); }, Gold) ],
								FMargin(50.f, 46.f), Gold)
						]
					]
				];
			}
			ChildSlot[ Root ];
		}
	};

	TSharedRef<SWidget> BuildHub(UUserWidget* W)
	{
		UArenaHubWidget* H = Cast<UArenaHubWidget>(W);
		if (!H) return SNullWidget::NullWidget;
		return Screen(SNew(SDrogHub, H), false, 0.97f);
	}

	// ============================================================================ end of a run
	/** The headline numbers, then three panels: the run, the shards, and what it unlocked. */
	TSharedRef<SWidget> BuildResults(UUserWidget* W)
	{
		TWeakObjectPtr<UUserWidget> Weak = W;
		FMenuItems Items;
		Items.Emplace(TEXT("RUN AGAIN"), [Weak]() { Press(Weak, TEXT("RetryButton")); });
		Items.Emplace(TEXT("QUIT TO MENU"), [Weak]() { Press(Weak, TEXT("MenuButton")); });
		const FString Records = TextOf(Weak, TEXT("RecordsText"));
		const bool bRecord = Records.StartsWith(TEXT("NEW"));
		const UArenaProgressionSubsystem* P = Prog(W);
		FArenaRunRecord R;
		const bool bRun = P && P->GetLastRun(R);

		auto Stat = [](const FString& V, const TCHAR* Label, const FLinearColor& C)
		{
			return SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(V, 60.f, C, EFace::Display) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Label, 15.f, Soft, EFace::Semi, 200) ];
		};
		TSharedRef<SHorizontalBox> Top = SNew(SHorizontalBox);
		Top->AddSlot().AutoWidth().Padding(44.f, 0.f)[ Stat(FString::FromInt(R.Floor), TEXT("FLOOR"), White) ];
		Top->AddSlot().AutoWidth().Padding(44.f, 0.f)[ Stat(FString::FromInt(R.Wave), TEXT("WAVE"), White) ];
		Top->AddSlot().AutoWidth().Padding(44.f, 0.f)[ Stat(FString::Printf(TEXT("%d:%02d"), (int32)R.Seconds / 60, (int32)R.Seconds % 60), TEXT("TIME"), White) ];
		Top->AddSlot().AutoWidth().Padding(44.f, 0.f)[ Stat(FString::FormatAsNumber(R.Kills), TEXT("KILLS"), Color(ECat::Damage)) ];
		Top->AddSlot().AutoWidth().Padding(44.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Live([Weak]() { return FText::FromString(TextOf(Weak, TEXT("ShardsText"))); }, 60.f, Color(ECat::Shard), EFace::Display) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(TEXT("SHARDS"), 15.f, Soft, EFace::Semi, 200) ]
		];

		auto Column = [](const TCHAR* Title)
		{
			return SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Text(Title, 20.f, White, EFace::Display, 100) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)[ Divider(300.f, 0.6f) ];
		};
		auto Row = [](TSharedRef<SVerticalBox> Box, const FString& Label, const FString& Value, const FLinearColor& C)
		{
			Box->AddSlot().AutoHeight().Padding(0.f, 3.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(Label, 18.f, Soft) ]
				+ SHorizontalBox::Slot().AutoWidth()[ Text(Value, 18.f, C, EFace::Semi) ]
			];
		};
		auto Num = [](double V) { return V >= 1.0e6 ? FString::Printf(TEXT("%.1f M"), V / 1.0e6) : FString::FormatAsNumber((int32)V); };

		TSharedRef<SVerticalBox> Fight = Column(TEXT("THE FIGHT"));
		Row(Fight, TEXT("Rooms"), FString::FromInt(R.Rooms), White);
		Row(Fight, TEXT("Wardens slain"), FString::FromInt(R.BossKills), White);
		Row(Fight, TEXT("Elites killed"), FString::FromInt(R.EliteKills), White);
		Row(Fight, TEXT("Cards taken"), FString::FromInt(R.Cards), White);
		Row(Fight, TEXT("Damage dealt"), Num(R.Damage), Color(ECat::Damage));
		Row(Fight, TEXT("Biggest hit"), Num(R.BigHit), Color(ECat::Damage));
		Fight->AddSlot().FillHeight(1.f);
		Fight->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(R.EndWeapons.IsEmpty() ? R.StartWeapon : R.EndWeapons, 15.f, Faint * 2.f, EFace::Italic, 0, true, ETextJustify::Center) ];

		TSharedRef<SVerticalBox> Pay = Column(TEXT("SHARDS"));
		const int32 FromFloors = FMath::Max(0, R.BonusShards - R.MilestoneShards);
		Row(Pay, TEXT("Kills"), FString::Printf(TEXT("+%d"), FMath::Max(0, R.Shards - R.BonusShards)), Color(ECat::Shard));
		Row(Pay, TEXT("Floors and bonuses"), FString::Printf(TEXT("+%d"), FromFloors), Color(ECat::Shard));
		Row(Pay, TEXT("Milestones"), FString::Printf(TEXT("+%d"), R.MilestoneShards), Color(ECat::Shard));
		Pay->AddSlot().FillHeight(1.f);
		Pay->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(FString::FormatAsNumber(P ? P->GetShards() : 0), 36.f, White, EFace::Display) ];
		Pay->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(TEXT("TO SPEND"), 13.f, Soft, EFace::Semi, 160) ];

		TSharedRef<SVerticalBox> Got = Column(TEXT("PROGRESS"));
		if (P)
		{
			const TArray<FArenaRank>& Ranks = ArenaMilestones::Ranks();
			const int32 Rank = P->GetRank(), Done = P->CountClaimed();
			const bool bTop = !Ranks.IsValidIndex(Rank + 1);
			const bool bUp = R.RankAfter > R.RankBefore;
			Got->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Text(bUp ? FString::Printf(TEXT("NEW RANK: %s"), *Ranks[Rank].Name) : Ranks[Rank].Name, 22.f, bUp ? Gold : White, EFace::Semi, 40) ];
			Got->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 4.f)[ SDrogHub::Bar(bTop ? 1.0 : double(Done - Ranks[Rank].Need) / FMath::Max(1, Ranks[Rank + 1].Need - Ranks[Rank].Need), 8.f, Gold) ];
			Got->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 10.f)
			[ Text(R.Milestones.Num() > 0 ? FString::Printf(TEXT("%d milestone%s reached"), R.Milestones.Num(), R.Milestones.Num() == 1 ? TEXT("") : TEXT("s")) : FString(TEXT("No new milestones")), 17.f, Soft, EFace::Italic) ];
			// Real unlocks first; the small weapon damage bonuses only fill up.
			TArray<FString> Best = R.Unlocks.FilterByPredicate([](const FString& S) { return !S.StartsWith(TEXT("+")); });
			Best.Append(R.Unlocks.FilterByPredicate([](const FString& S) { return S.StartsWith(TEXT("+")); }));
			const int32 Max = Best.Num() > 5 ? 4 : 5;
			for (int32 i = 0; i < Best.Num() && i < Max; ++i) Got->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f)[ Text(Best[i], 18.f, Gold, EFace::Semi) ];
			if (Best.Num() > Max) Got->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f)[ Text(FString::Printf(TEXT("and %d more"), Best.Num() - Max), 17.f, Soft, EFace::Italic) ];
		}

		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 70.f, 0.f, 0.f)[ Header(TextOf(Weak, TEXT("TitleText")), 64.f) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 26.f)[ Text(Records, 21.f, bRecord ? Gold : Soft, bRecord ? EFace::Semi : EFace::Italic) ];
		if (bRun)
		{
			Box->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Top ];
			Box->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 34.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ SNew(SBox).WidthOverride(440.f).HeightOverride(360.f)[ Panel(Fight, FMargin(40.f, 30.f)) ] ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ SNew(SBox).WidthOverride(440.f).HeightOverride(360.f)[ Panel(Pay, FMargin(40.f, 30.f)) ] ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ SNew(SBox).WidthOverride(440.f).HeightOverride(360.f)[ Panel(Got, FMargin(40.f, 30.f), Gold) ] ]
			];
		}
		else Box->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 40.f)[ Text(TextOf(Weak, TEXT("DetailsText")), 20.f, Soft, EFace::Italic) ];
		Box->AddSlot().AutoHeight().HAlign(HAlign_Center)[ Menu(Items, 28.f) ];
		return Screen(Box, false, 0.95f);
	}

	// ============================================================================ which screen is up
	struct FFace
	{
		const TCHAR* Class;
		int32 Z;
		TSharedRef<SWidget> (*Build)(UUserWidget*);
		FString (*Key)(UUserWidget*) = nullptr;
		TWeakObjectPtr<UUserWidget> Source;
		TSharedPtr<SWidget> Widget;
		FString Built;
	};

	TArray<FFace>& Faces()
	{
		static TArray<FFace> F = []()
		{
			TArray<FFace> A;
			auto Add = [&A](const TCHAR* C, int32 Z, TSharedRef<SWidget> (*B)(UUserWidget*), FString (*K)(UUserWidget*) = nullptr) { FFace X; X.Class = C; X.Z = Z; X.Build = B; X.Key = K; A.Add(X); };
			Add(TEXT("WBP_MainMenu_C"), 15, &BuildMainMenu);
			Add(TEXT("WBP_EndlessHub_C"), 25, &BuildHub);
			Add(TEXT("WBP_RunOverlay_C"), 35, &BuildOverlay);
			Add(TEXT("WBP_UpgradeCards_C"), 55, &BuildCards, &CardsKey);
			Add(TEXT("ArenaArmoryWidget"), 65, &BuildArmory, &ArmoryKey);
			Add(TEXT("WBP_PauseMenu_C"), 70, &BuildPause);
			Add(TEXT("WBP_EndScreen_C"), 72, &BuildEnd);
			Add(TEXT("WBP_RunResults_C"), 74, &BuildResults);
			return A;
		}();
		return F;
	}

	bool FaceTick(float)
	{
		UWorld* World = nullptr;
		UGameViewportClient* V = nullptr;
		if (GEngine)
		{
			for (const FWorldContext& C : GEngine->GetWorldContexts())
			{
				if ((C.WorldType == EWorldType::PIE || C.WorldType == EWorldType::Game) && C.World() && C.GameViewport) { World = C.World(); V = C.GameViewport; break; }
			}
		}
		if (!V)
		{
			bool bAny = false;
			for (FFace& F : Faces()) { bAny |= F.Widget.IsValid(); F.Widget.Reset(); F.Source.Reset(); }
			if (bAny) SetKeys(nullptr);
			return true;
		}
		// The widget of each screen that is up now.
		TMap<FName, UUserWidget*> Up;
		for (TObjectIterator<UUserWidget> It; It; ++It)
		{
			UUserWidget* W = *It;
			if (!IsValid(W) || W->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || W->GetWorld() != World || !W->IsInViewport()) continue;
			if (W->GetVisibility() == ESlateVisibility::Collapsed || W->GetVisibility() == ESlateVisibility::Hidden) continue;
			Up.Add(W->GetClass()->GetFName(), W);
		}
		bool bRemoved = false;
		for (FFace& F : Faces())
		{
			UUserWidget* W = Up.FindRef(FName(F.Class));
			if (F.Widget.IsValid() && (!W || F.Source.Get() != W || !F.Widget->IsParentValid()))
			{
				V->RemoveViewportWidgetContent(F.Widget.ToSharedRef());
				F.Widget.Reset();
				bRemoved = true;
			}
		}
		if (bRemoved)
		{
			// Keys go back to the screen below: it is built again and takes them.
			SetKeys(nullptr);
			for (FFace& F : Faces())
			{
				if (F.Widget.IsValid()) { V->RemoveViewportWidgetContent(F.Widget.ToSharedRef()); F.Widget.Reset(); }
			}
		}
		for (FFace& F : Faces())
		{
			UUserWidget* W = Up.FindRef(FName(F.Class));
			if (!W) continue;
			if (W->GetRenderOpacity() > 0.f) W->SetRenderOpacity(0.f);
			if (W->GetVisibility() == ESlateVisibility::Visible || W->GetVisibility() == ESlateVisibility::SelfHitTestInvisible) W->SetVisibility(ESlateVisibility::HitTestInvisible);
			const FString Key = F.Key ? F.Key(W) : FString();
			if (F.Widget.IsValid() && Key != F.Built)
			{
				V->RemoveViewportWidgetContent(F.Widget.ToSharedRef());
				F.Widget.Reset();
			}
			if (!F.Widget.IsValid())
			{
				F.Source = W;
				F.Built = Key;
				SetKeys(nullptr); // the screen may take the keys while it is built
				F.Widget = F.Build(W);
				V->AddViewportWidgetContent(F.Widget.ToSharedRef(), F.Z);
			}
		}
		return true;
	}

	struct FFaceStarter
	{
		FFaceStarter()
		{
			FCoreDelegates::OnPostEngineInit.AddLambda([]() { FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&FaceTick)); });
		}
	} GFaceStarter;
}

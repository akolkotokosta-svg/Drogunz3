#include "ArenaArmoryWidget.h"
#include "UI/DrogunzStyle.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"

void UArenaArmoryWidget::Setup(UArenaWeaponComponent* InWeapons)
{
	Weapons = InWeapons;
}

UTextBlock* UArenaArmoryWidget::MakeText(const FString& Text, float Size, const FLinearColor& Color, bool bWrap)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = T->GetFont();
	Font.Size = Size;
	Font.OutlineSettings.OutlineSize = 1;
	Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.8f);
	T->SetFont(Font);
	T->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(Color)));
	T->SetText(FText::FromString(Text));
	T->SetAutoWrapText(bWrap);
	return T;
}

UButton* UArenaArmoryWidget::MakeCard(float Width, float Height, UVerticalBox*& OutContent)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	B->SetBackgroundColor(DrogunzStyle::Mono(FLinearColor(0.06f, 0.06f, 0.08f, 0.96f)));
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetMinDesiredHeight(Height);
	if (UButtonSlot* BS = Cast<UButtonSlot>(B->AddChild(Box)))
	{
		BS->SetPadding(FMargin(18.f, 16.f));
		BS->SetHorizontalAlignment(HAlign_Fill);
		BS->SetVerticalAlignment(VAlign_Fill);
	}
	OutContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Box->AddChild(OutContent);
	return B;
}

TSharedRef<SWidget> UArenaArmoryWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Dim->SetBrushColor(DrogunzStyle::Mono(FLinearColor(0.f, 0.f, 0.f, 0.8f)));
		Dim->SetHorizontalAlignment(HAlign_Center);
		Dim->SetVerticalAlignment(VAlign_Center);
		UCanvasPanelSlot* DS = Root->AddChildToCanvas(Dim);
		DS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		DS->SetOffsets(FMargin(0.f));

		UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Dim->AddChild(Main);

		Title = MakeText(TEXT("ARMORY"), 40.f, FLinearColor(1.f, 0.8f, 0.2f));
		Main->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);
		Subtitle = MakeText(TEXT(""), 16.f, FLinearColor(0.8f, 0.8f, 0.85f));
		Main->AddChildToVerticalBox(Subtitle)->SetHorizontalAlignment(HAlign_Center);

		Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBoxSlot* RS = Main->AddChildToVerticalBox(Row);
		RS->SetHorizontalAlignment(HAlign_Center);
		RS->SetPadding(FMargin(0.f, 28.f));

		Footer = MakeText(TEXT(""), 13.f, FLinearColor(0.6f, 0.6f, 0.65f));
		Main->AddChildToVerticalBox(Footer)->SetHorizontalAlignment(HAlign_Center);
	}
	return Super::RebuildWidget();
}

void UArenaArmoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ShowOffers();
}

void UArenaArmoryWidget::ShowOffers()
{
	UArenaWeaponComponent* W = Weapons.Get();
	if (!W || !Row) return;
	ChosenOffer = -1;
	Row->ClearChildren();
	FirstButton = nullptr;
	Title->SetText(FText::FromString(TEXT("ARMORY")));
	Subtitle->SetText(FText::FromString(TEXT("The Warden dropped its arsenal. Choose one.")));
	Footer->SetText(FText::FromString(TEXT("You carry 2 weapons. A dropped weapon keeps its mastery and giga if you find it again.")));

	const TArray<FArenaArmoryOffer>& Offers = W->GetOffers();
	const int32 Shown = FMath::Min(Offers.Num(), 5); // ARMORY PLUS / EXPANSION can make it 5
	for (int32 i = 0; i < Shown; ++i)
	{
		const FArenaArmoryOffer& O = Offers[i];
		UVerticalBox* C = nullptr;
		UButton* B = MakeCard(Shown > 4 ? 250.f : 280.f, 420.f, C);
		C->AddChildToVerticalBox(MakeText(O.Status, 12.f, O.AccentColor));
		C->AddChildToVerticalBox(MakeText(O.Title, 24.f, O.Color, true))->SetPadding(FMargin(0, 6, 0, 2));
		C->AddChildToVerticalBox(MakeText(O.Subtitle, 13.f, O.AccentColor, true))->SetPadding(FMargin(0, 0, 0, 12));
		C->AddChildToVerticalBox(MakeText(O.Body, 13.f, FLinearColor(0.88f, 0.88f, 0.9f), true));
		C->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("\n[ %d ]"), i + 1), 13.f, FLinearColor(0.5f, 0.5f, 0.55f)))
			->SetHorizontalAlignment(HAlign_Center);
		switch (i)
		{
		case 0: B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnCard0); break;
		case 1: B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnCard1); break;
		case 2: B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnCard2); break;
		case 3: B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnCard3); break;
		default: B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnCard4); break;
		}
		Row->AddChildToHorizontalBox(B)->SetPadding(FMargin(10.f, 0.f));
		if (!FirstButton) FirstButton = B;
	}
	// Shard Shop boost: reroll the offers once.
	if (W->GetArmoryRerolls() > 0)
	{
		UVerticalBox* C = nullptr;
		UButton* B = MakeCard(150.f, 420.f, C);
		C->AddChildToVerticalBox(MakeText(TEXT("BOOST"), 12.f, FLinearColor(0.45f, 0.8f, 1.f)));
		C->AddChildToVerticalBox(MakeText(TEXT("REROLL"), 24.f, FLinearColor(0.45f, 0.8f, 1.f)))->SetPadding(FMargin(0, 6, 0, 8));
		C->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("New offers.\n%d left"), W->GetArmoryRerolls()), 13.f, FLinearColor(0.88f, 0.88f, 0.9f), true));
		B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnReroll);
		Row->AddChildToHorizontalBox(B)->SetPadding(FMargin(10.f, 0.f));
	}
	bFocusPending = true;
}

void UArenaArmoryWidget::ShowReplace()
{
	UArenaWeaponComponent* W = Weapons.Get();
	if (!W || !Row) return;
	Row->ClearChildren();
	FirstButton = nullptr;
	const FArenaArmoryOffer& O = W->GetOffers()[ChosenOffer];
	Title->SetText(FText::FromString(TEXT("SLOTS FULL")));
	Subtitle->SetText(FText::FromString(FString::Printf(TEXT("Which weapon makes room for the %s?"), *O.Title)));
	Footer->SetText(FText::FromString(TEXT("The dropped weapon keeps its mastery level and giga for this run.")));

	for (int32 SlotIdx = 0; SlotIdx < 2; ++SlotIdx)
	{
		UVerticalBox* C = nullptr;
		UButton* B = MakeCard(300.f, 160.f, C);
		C->AddChildToVerticalBox(MakeText(W->SlotLabel(SlotIdx), 20.f, FLinearColor(1.f, 0.5f, 0.4f), true));
		if (SlotIdx == 0) B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnSlot0);
		else B->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnSlot1);
		Row->AddChildToHorizontalBox(B)->SetPadding(FMargin(10.f, 0.f));
		if (!FirstButton) FirstButton = B;
	}
	UVerticalBox* C = nullptr;
	UButton* Back = MakeCard(160.f, 160.f, C);
	C->AddChildToVerticalBox(MakeText(TEXT("BACK"), 20.f, FLinearColor(0.8f, 0.8f, 0.85f)));
	Back->OnClicked.AddDynamic(this, &UArenaArmoryWidget::OnBack);
	Row->AddChildToHorizontalBox(Back)->SetPadding(FMargin(10.f, 0.f));
	bFocusPending = true;
}

void UArenaArmoryWidget::OnCard0() { Pick(0); }
void UArenaArmoryWidget::OnCard1() { Pick(1); }
void UArenaArmoryWidget::OnCard2() { Pick(2); }
void UArenaArmoryWidget::OnCard3() { Pick(3); }
void UArenaArmoryWidget::OnCard4() { Pick(4); }
void UArenaArmoryWidget::OnSlot0() { Pick(10); }
void UArenaArmoryWidget::OnSlot1() { Pick(11); }
void UArenaArmoryWidget::OnBack() { Pick(20); }
void UArenaArmoryWidget::OnReroll() { Pick(30); }

void UArenaArmoryWidget::Pick(int32 Action)
{
	if (PendingAction < 0)
	{
		PendingAction = Action;
	}
}

void UArenaArmoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (bFocusPending && FirstButton)
	{
		bFocusPending = false;
		FirstButton->SetKeyboardFocus(); // gamepad / Tab + Enter navigation
	}

	if (PendingAction < 0) return;
	const int32 Action = PendingAction;
	PendingAction = -1;
	UArenaWeaponComponent* W = Weapons.Get();
	if (!W)
	{
		RemoveFromParent();
		return;
	}
	if (Action >= 0 && Action <= 3)
	{
		if (W->NeedsReplaceChoice(Action))
		{
			ChosenOffer = Action;
			ShowReplace();
		}
		else
		{
			W->ChooseOffer(Action, 0);
		}
	}
	else if (Action == 10 || Action == 11)
	{
		W->ChooseOffer(ChosenOffer, Action - 10);
	}
	else if (Action == 20)
	{
		ShowOffers();
	}
	else if (Action == 30)
	{
		if (W->RerollArmory()) ShowOffers();
	}
}

FReply UArenaArmoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Number keys pick a card directly (1-4), or a slot on the replace page (1-2).
	const FKey Key = InKeyEvent.GetKey();
	int32 Index = -1;
	if (Key == EKeys::One || Key == EKeys::NumPadOne) Index = 0;
	else if (Key == EKeys::Two || Key == EKeys::NumPadTwo) Index = 1;
	else if (Key == EKeys::Three || Key == EKeys::NumPadThree) Index = 2;
	else if (Key == EKeys::Four || Key == EKeys::NumPadFour) Index = 3;
	else if (Key == EKeys::Five || Key == EKeys::NumPadFive) Index = 4;
	if (Index >= 0)
	{
		if (ChosenOffer >= 0)
		{
			if (Index <= 1) Pick(10 + Index);
		}
		else if (Weapons.IsValid() && Weapons->GetOffers().IsValidIndex(Index))
		{
			Pick(Index);
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

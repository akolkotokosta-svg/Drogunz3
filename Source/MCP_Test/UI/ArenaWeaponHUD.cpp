#include "ArenaWeaponHUD.h"
#include "UI/DrogunzStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "GameFramework/Pawn.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

UTextBlock* UArenaWeaponHUD::MakeText(float Size, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = T->GetFont();
	Font.Size = Size;
	Font.OutlineSettings.OutlineSize = 2;
	Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.9f);
	T->SetFont(Font);
	T->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(Color)));
	return T;
}

TSharedRef<SWidget> UArenaWeaponHUD::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		Root->SetVisibility(ESlateVisibility::HitTestInvisible); // never blocks clicks

		// ---- Weapon panel, bottom right ----
		UVerticalBox* Panel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* PS = Root->AddChildToCanvas(Panel);
		PS->SetAnchors(FAnchors(1.f, 1.f));
		PS->SetAlignment(FVector2D(1.f, 1.f));
		PS->SetPosition(FVector2D(-40.f, -36.f));
		PS->SetAutoSize(true);

		OtherText = MakeText(13.f, FLinearColor(0.65f, 0.65f, 0.7f));
		Panel->AddChildToVerticalBox(OtherText)->SetPadding(FMargin(0, 0, 0, 6));

		UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Panel->AddChildToVerticalBox(NameRow);
		NameText = MakeText(24.f, FLinearColor::White);
		NameRow->AddChildToHorizontalBox(NameText);
		LevelText = MakeText(15.f, FLinearColor(1.f, 0.8f, 0.2f));
		NameRow->AddChildToHorizontalBox(LevelText)->SetVerticalAlignment(VAlign_Bottom);
		GigaText = MakeText(15.f, FLinearColor(1.f, 0.25f, 0.85f));
		NameRow->AddChildToHorizontalBox(GigaText)->SetVerticalAlignment(VAlign_Bottom);

		VariantText = MakeText(12.f, FLinearColor::White);
		Panel->AddChildToVerticalBox(VariantText);

		// Mastery XP bar (thin, gold)
		USizeBox* XPBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		XPBox->SetWidthOverride(320.f);
		XPBox->SetHeightOverride(4.f);
		XPBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		XPBar->SetFillColorAndOpacity(DrogunzStyle::Mono(FLinearColor(1.f, 0.8f, 0.2f)));
		XPBox->AddChild(XPBar);
		Panel->AddChildToVerticalBox(XPBox)->SetPadding(FMargin(0, 3, 0, 6));

		AmmoText = MakeText(22.f, FLinearColor::White);
		Panel->AddChildToVerticalBox(AmmoText);

		USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarBox->SetWidthOverride(320.f);
		BarBox->SetHeightOverride(10.f);
		Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		BarBox->AddChild(Bar);
		Panel->AddChildToVerticalBox(BarBox)->SetPadding(FMargin(0, 2, 0, 2));

		BarLabel = MakeText(12.f, FLinearColor(0.85f, 0.85f, 0.9f));
		Panel->AddChildToVerticalBox(BarLabel);

		PromptText = MakeText(16.f, FLinearColor(1.f, 0.45f, 0.3f));
		Panel->AddChildToVerticalBox(PromptText);

		// ---- Messages (mastery, giga, boosts...): upper centre, big, on a dark plate, 4.5 s ----
		UVerticalBox* Toasts = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* TS = Root->AddChildToCanvas(Toasts);
		TS->SetAnchors(FAnchors(0.5f, 0.19f));
		TS->SetAlignment(FVector2D(0.5f, 0.f));
		TS->SetPosition(FVector2D(0.f, 0.f));
		TS->SetAutoSize(true);
		for (int32 i = 0; i < 3; ++i)
		{
			ToastBoxes[i] = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			ToastBoxes[i]->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.72f));
			ToastBoxes[i]->SetPadding(FMargin(22.f, 8.f));
			ToastBoxes[i]->SetVisibility(ESlateVisibility::Collapsed);
			ToastTexts[i] = MakeText(i == 0 ? 26.f : 20.f, FLinearColor::White);
			ToastTexts[i]->SetJustification(ETextJustify::Center);
			ToastBoxes[i]->SetContent(ToastTexts[i]);
			Toasts->AddChildToVerticalBox(ToastBoxes[i])->SetHorizontalAlignment(HAlign_Center);
			Cast<UVerticalBoxSlot>(ToastBoxes[i]->Slot)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}
	}
	return Super::RebuildWidget();
}

void UArenaWeaponHUD::Refresh(const UArenaWeaponComponent::FHudState& S)
{
	if (!NameText) return;
	NameText->SetText(FText::FromString(S.Name));
	NameText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(S.Color)));
	LevelText->SetText(FText::FromString(S.Level >= 10 ? FString(TEXT("   MASTERED")) : FString::Printf(TEXT("   LV %d"), S.Level)));
	GigaText->SetText(FText::FromString(S.GigaTier >= 3 ? TEXT("  GIGA III") : (S.GigaTier == 2 ? TEXT("  GIGA II") : (S.GigaTier == 1 ? TEXT("  GIGA") : TEXT("")))));
	VariantText->SetText(FText::FromString(S.Variant));
	VariantText->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(S.VariantColor)));
	XPBar->SetPercent(S.LevelProgress);
	AmmoText->SetText(FText::FromString(S.AmmoText));
	Bar->SetPercent(S.Bar);
	Bar->SetFillColorAndOpacity(DrogunzStyle::Mono(S.BarColor));
	BarLabel->SetText(FText::FromString(S.BarLabel));
	OtherText->SetText(FText::FromString(S.OtherSlot));
	PromptText->SetText(FText::FromString(S.Prompt));
}

void UArenaWeaponHUD::ShowToast(const FString& Text, const FLinearColor& Color)
{
	if (!ToastTexts[0]) return;
	// Newest on top, older ones move down.
	for (int32 i = 2; i > 0; --i)
	{
		ToastTexts[i]->SetText(ToastTexts[i - 1]->GetText());
		ToastTexts[i]->SetColorAndOpacity(ToastTexts[i - 1]->GetColorAndOpacity());
		ToastTimes[i] = ToastTimes[i - 1];
	}
	ToastTexts[0]->SetText(FText::FromString(Text));
	ToastTexts[0]->SetColorAndOpacity(FSlateColor(DrogunzStyle::Mono(Color)));
	ToastTimes[0] = 4.5f;
	if (ToastBoxes[0]) ToastBoxes[0]->SetRenderScale(FVector2D(1.15f, 1.15f)); // pops, settles in NativeTick
}

void UArenaWeaponHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 i = 0; i < 3; ++i)
	{
		if (!ToastTexts[i] || !ToastBoxes[i]) continue;
		ToastTimes[i] = FMath::Max(0.f, ToastTimes[i] - InDeltaTime);
		ToastBoxes[i]->SetVisibility(ToastTimes[i] > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		ToastBoxes[i]->SetRenderOpacity(FMath::Clamp(ToastTimes[i] / 0.8f, 0.f, 1.f));
		const FVector2D Sc = ToastBoxes[i]->GetRenderTransform().Scale;
		ToastBoxes[i]->SetRenderScale(FMath::Vector2DInterpTo(Sc, FVector2D(1.f, 1.f), InDeltaTime, 12.f));
	}
	UpdateHealthBar(InDeltaTime);
}

void UArenaWeaponHUD::UpdateHealthBar(float Dt)
{
	// WBP_HUD (the player's "HUD" variable) owns the HealthBar and sets its percent; we size it and label it.
	APawn* Pawn = GetOwningPlayerPawn();
	if (!Pawn) return;
	const FObjectPropertyBase* HudProp = CastField<FObjectPropertyBase>(Pawn->GetClass()->FindPropertyByName(TEXT("HUD")));
	UUserWidget* Hud = HudProp ? Cast<UUserWidget>(HudProp->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	UWidget* BarW = Hud ? Hud->GetWidgetFromName(TEXT("HealthBar")) : nullptr;
	UCanvasPanelSlot* BarSlot = BarW ? Cast<UCanvasPanelSlot>(BarW->Slot) : nullptr;
	UCanvasPanel* HudRoot = Hud && Hud->WidgetTree ? Cast<UCanvasPanel>(Hud->WidgetTree->RootWidget) : nullptr;
	if (!BarSlot || !HudRoot) return;

	auto Num = [Pawn](FName Name, float Def)
	{
		const FProperty* P = Pawn->GetClass()->FindPropertyByName(Name);
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Pawn);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Pawn);
		return Def;
	};
	const float MaxHP = FMath::Max(1.f, Num(TEXT("MaxHealth"), 100.f));
	const float HP = FMath::Clamp(Num(TEXT("Health"), MaxHP), 0.f, MaxHP);

	// 3 px per max HP (100 HP = 300 px), eased so a max-HP upgrade visibly grows the bar.
	const float Target = FMath::Clamp(MaxHP * 3.f, 240.f, 900.f);
	HPBarWidth = HPBarWidth < 0.f ? Target : FMath::FInterpTo(HPBarWidth, Target, Dt, 6.f);
	const FVector2D Size(HPBarWidth, FMath::Max(BarSlot->GetSize().Y, 26.f));
	BarSlot->SetSize(Size);

	if (!HPText)
	{
		HPText = Hud->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = HPText->GetFont();
		Font.Size = 14;
		Font.TypefaceFontName = TEXT("Bold");
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.95f);
		HPText->SetFont(Font);
		HPText->SetJustification(ETextJustify::Center);
		HPText->SetVisibility(ESlateVisibility::HitTestInvisible);
		HudRoot->AddChildToCanvas(HPText);
	}
	if (UCanvasPanelSlot* TS = Cast<UCanvasPanelSlot>(HPText->Slot))
	{
		TS->SetAnchors(BarSlot->GetAnchors());
		TS->SetAlignment(BarSlot->GetAlignment());
		TS->SetPosition(BarSlot->GetPosition() + FVector2D(0.f, 3.f));
		TS->SetSize(Size);
		TS->SetZOrder(BarSlot->GetZOrder() + 1);
	}
	HPText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(HP), FMath::RoundToInt(MaxHP))));
}

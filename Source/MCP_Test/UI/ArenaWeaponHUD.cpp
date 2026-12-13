// The in-game HUD in the Drogunz menu style (DrogUI.h), 2026-12-07: painted in one go, no boxes. WBP_HUD still
// holds the values (wave, banner, combo, boss bar) and the red screen effects; its own texts and bars are made
// invisible and drawn here instead.
#include "UI/ArenaWeaponHUD.h"
#include "UI/DrogUI.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "Weapons/ArenaWeaponVisuals.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

using namespace Drog;

TSharedRef<SWidget> UArenaWeaponHUD::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		Root->SetVisibility(ESlateVisibility::HitTestInvisible); // never blocks clicks
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UArenaWeaponHUD::Refresh(const UArenaWeaponComponent::FHudState& S)
{
	State = S;
}

void UArenaWeaponHUD::ShowToast(const FString& Text, const FLinearColor& Color)
{
	Toasts.Insert({ Text, Color, 0.f }, 0);
	if (Toasts.Num() > 2) Toasts.SetNum(2);
}

namespace
{
	float PawnNum(const APawn* Pawn, FName Name, float Def)
	{
		const FProperty* P = Pawn->GetClass()->FindPropertyByName(Name);
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Pawn);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Pawn);
		return Def;
	}

	bool Shown(const UWidget* W) { return W && W->GetVisibility() != ESlateVisibility::Hidden && W->GetVisibility() != ESlateVisibility::Collapsed; }
}

void UArenaWeaponHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Dt = FMath::Min(InDeltaTime, 0.1f);
	Clock += Dt;
	for (int32 i = Toasts.Num() - 1; i >= 0; --i)
	{
		Toasts[i].Age += Dt;
		if (Toasts[i].Age > 4.5f) Toasts.RemoveAt(i);
	}
	const APawn* Pawn = GetOwningPlayerPawn();
	if (!Pawn) return;

	// Health.
	MaxHP = FMath::Max(1.f, PawnNum(Pawn, TEXT("MaxHealth"), 100.f));
	HP = FMath::Clamp(PawnNum(Pawn, TEXT("Health"), MaxHP), 0.f, MaxHP);
	const float Frac = HP / MaxHP;
	if (Frac < HPShown - 0.005f) HurtAge = 0.f;
	HurtAge += Dt;
	HPShown = FMath::FInterpTo(HPShown, Frac, Dt, 18.f);
	HPTrail = Frac > HPTrail ? Frac : HurtAge > 0.35f ? FMath::FInterpConstantTo(HPTrail, Frac, Dt, 0.8f) : HPTrail;
	const float WantWidth = FMath::Clamp(140.f + MaxHP * 1.4f, 240.f, 440.f);
	HPWidth = HPWidth < 0.f ? WantWidth : FMath::FInterpTo(HPWidth, WantWidth, Dt, 6.f);

	// What WBP_HUD knows.
	const FObjectPropertyBase* HudProp = CastField<FObjectPropertyBase>(Pawn->GetClass()->FindPropertyByName(TEXT("HUD")));
	UUserWidget* Hud = HudProp ? Cast<UUserWidget>(HudProp->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	if (!Hud) return;
	auto Take = [Hud](const TCHAR* Name, bool& bShown)
	{
		UWidget* W = Hud->GetWidgetFromName(Name);
		bShown = Shown(W);
		if (W && W->GetRenderOpacity() > 0.f) W->SetRenderOpacity(0.f);
		const UTextBlock* T = Cast<UTextBlock>(W);
		return T ? T->GetText().ToString() : FString();
	};
	bool bOn = false;
	Take(TEXT("HealthBar"), bOn);
	ShardsText = Take(TEXT("ShardsText"), bOn);
	const FString WaveLine = Take(TEXT("WaveText"), bOn);
	const FString NewBanner = Take(TEXT("BannerText"), bOn);
	if (bOn && (!bBanner || NewBanner != Banner)) BannerAge = 0.f;
	if (bOn) Banner = NewBanner;
	BannerAlpha = FMath::FInterpConstantTo(BannerAlpha, bOn ? 1.f : 0.f, Dt, bOn ? 5.f : 2.5f);
	bBanner = bOn;
	BannerAge += Dt;
	const FString NewCombo = Take(TEXT("ComboText"), bOn);
	if (bOn && NewCombo != Combo) ComboAge = 0.f;
	Combo = bOn ? NewCombo : FString();
	ComboAge += Dt;
	Take(TEXT("BossName"), bOn);
	Take(TEXT("BossBar"), bOn);
	bBoss = bOn;
	if (const UProgressBar* B = Cast<UProgressBar>(Hud->GetWidgetFromName(TEXT("BossBar"))))
	{
		const float P = B->GetPercent();
		if (P < BossShown - 0.001f) BossHurtAge = 0.f;
		BossHurtAge += Dt;
		BossShown = P;
		BossTrail = P > BossTrail ? P : BossHurtAge > 0.35f ? FMath::FInterpConstantTo(BossTrail, P, Dt, 0.6f) : BossTrail;
	}
	// "WAVE 3     ENEMIES 12"
	FString A, B;
	if (WaveLine.Split(TEXT("ENEMIES"), &A, &B))
	{
		Wave = A.TrimStartAndEnd();
		EnemyCount = FMath::Max(0, FCString::Atoi(*B));
	}
	// "FLOOR 1   ROOM 2   WAVE 3   1:20 ..."
	Place.Reset();
	const UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
	const UArenaProgressionSubsystem* Prog = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
	const FString Status = Prog ? Prog->GetRunStatusText() : FString();
	if (Status.StartsWith(TEXT("FLOOR")) && Status.Split(TEXT("   WAVE"), &A, &B)) Place = A.Replace(TEXT("   "), TEXT("  -  "));

	const UArenaWeaponComponent* W = Pawn->FindComponentByClass<UArenaWeaponComponent>();
	GunBrush = nullptr;
	if (W)
	{
		const TCHAR* Path = ArenaWeaponVisuals::Icon(W->GetActiveWeapon());
		GunBrush = Path ? ImgPath(Path) : nullptr;
		GigaShown = FMath::FInterpTo(GigaShown, W->GetGigaCharge(), Dt, 8.f);
	}
}

int32 UArenaWeaponHUD::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 LayerId,
	const FWidgetStyle& Style, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, G, Cull, Out, LayerId, Style, bParentEnabled) + 1;
	const FVector2D View(G.GetLocalSize());
	if (View.X < 10.f || View.Y < 10.f) return Layer;
	const float S = FMath::Min(View.X / 1920.f, View.Y / 1080.f); // laid out for 1080p, from each edge

	// ---- brushes, all in screen units
	auto Pic = [&](const FSlateBrush* B, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& C)
	{
		if (Size.X > 0.f && Size.Y > 0.f && C.A > 0.003f) FSlateDrawElement::MakeBox(Out, Layer++, G.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Pos))), B, ESlateDrawEffect::None, C);
	};
	const FSlateBrush* White1 = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	auto Box = [&](const FVector2D& Pos, const FVector2D& Size, const FLinearColor& C) { Pic(White1, Pos, Size, C); };
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	/** Align 0 left, 0.5 centre, 1 right; Pos.Y is the top. Returns the size. */
	auto Say = [&](const FString& T, const FVector2D& Pos, float Align, float Size, const FLinearColor& C, EFace Face = EFace::Regular, int32 Spacing = 0, float Scale = 1.f)
	{
		FSlateFontInfo F = Font(Size * S, Face, Spacing);
		F.OutlineSettings.OutlineSize = 1;
		F.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.85f * C.A);
		const FVector2D Sz = FVector2D(Measure->Measure(T, F)) * Scale;
		const FVector2D At(Pos.X - Sz.X * Align, Pos.Y - (Scale - 1.f) * Sz.Y * 0.5f / Scale);
		if (C.A > 0.003f) FSlateDrawElement::MakeText(Out, Layer++, G.ToPaintGeometry(FVector2f(Sz / Scale), FSlateLayoutTransform(Scale, FVector2f(At))), T, F, ESlateDrawEffect::None, C);
		return Sz;
	};
	auto Shade = [&](const FVector2D& Center, const FVector2D& Size, float A) { Pic(Img(TEXT("T_UI_Glow")), Center - Size * 0.5f, Size, FLinearColor(0.f, 0.f, 0.f, A)); };
	auto Gem = [&](const FVector2D& Center, float Size, const FLinearColor& C) { Pic(Img(TEXT("T_Icon_Shard")), Center - FVector2D(Size, Size) * 0.5f * S, FVector2D(Size, Size) * S, C); };
	/** Thin framed bar with a gem at each end. */
	auto Bar = [&](const FVector2D& Pos, const FVector2D& Size, float Fill, float Trail, const FLinearColor& C, float A)
	{
		Box(Pos - FVector2D(1, 1), Size + FVector2D(2, 2), FLinearColor(0.5f, 0.5f, 0.5f, 0.5f * A));
		Box(Pos, Size, FLinearColor(0.008f, 0.008f, 0.008f, 0.92f * A));
		if (Trail > Fill) Box(Pos + FVector2D(Size.X * Fill, 0), FVector2D(Size.X * (Trail - Fill), Size.Y), FLinearColor(0.9f, 0.88f, 0.8f, 0.9f * A));
		Box(Pos, FVector2D(Size.X * FMath::Clamp(Fill, 0.f, 1.f), Size.Y), FLinearColor(C.R, C.G, C.B, A));
		Box(Pos, FVector2D(Size.X * FMath::Clamp(Fill, 0.f, 1.f), Size.Y * 0.35f), FLinearColor(1.f, 1.f, 1.f, 0.13f * A));
		Gem(Pos + FVector2D(0, Size.Y * 0.5f), 18.f, FLinearColor(0.9f, 0.9f, 0.88f, A));
		Gem(Pos + FVector2D(Size.X, Size.Y * 0.5f), 18.f, FLinearColor(0.9f, 0.9f, 0.88f, A));
	};
	const FLinearColor Gold = Color(ECat::Gold), Red(0.33f, 0.006f, 0.006f);
	const FLinearColor Body(0.62f, 0.62f, 0.6f), Dim(0.36f, 0.36f, 0.36f);

	// ---------------------------------------------------------------- health and shards, top left
	{
		Shade(FVector2D(250, 80) * S, FVector2D(900, 330) * S, 0.5f);
		const FVector2D Pos = FVector2D(112, 52) * S;
		const bool bLow = HPShown < 0.3f;
		const float Beat = bLow ? 0.5f + 0.5f * FMath::Sin(Clock * 8.f) : 0.f;
		const FLinearColor Heart = FMath::Lerp(FLinearColor(0.8f, 0.03f, 0.03f), FLinearColor(1.f, 0.35f, 0.3f), Beat);
		const float HeartSize = (40.f + 4.f * Beat + (HurtAge < 0.2f ? 6.f : 0.f)) * S;
		Pic(Img(TEXT("T_Icon_Health")), Pos + FVector2D(-36, 8) * S - FVector2D(HeartSize, HeartSize) * 0.5f, FVector2D(HeartSize, HeartSize), Heart);
		Bar(Pos, FVector2D(HPWidth, 16) * S, HPShown, HPTrail, bLow ? FMath::Lerp(Red, FLinearColor(1.f, 0.1f, 0.06f), Beat) : Red, 1.f);
		const FString Now = FString::FromInt(FMath::CeilToInt(HP));
		const FVector2D Sz = Say(Now, Pos + FVector2D(0, 22) * S, 0.f, 22.f, White, EFace::Semi);
		Say(FString::Printf(TEXT("/ %d"), FMath::RoundToInt(MaxHP)), Pos + FVector2D(0, 27) * S + FVector2D(Sz.X + 6.f * S, 0), 0.f, 16.f, Dim);
		// "SHARDS 24   [+8 this run]"
		FString Total = ShardsText.Replace(TEXT("SHARDS "), TEXT("")), Run;
		Total.Split(TEXT("["), &Total, &Run);
		Run = Run.Replace(TEXT(" this run]"), TEXT(""));
		Gem(Pos + FVector2D(-36, 76) * S, 28.f, Color(ECat::Shard));
		const FVector2D Sh = Say(Total.TrimStartAndEnd(), Pos + FVector2D(0, 62) * S, 0.f, 20.f, White, EFace::Semi);
		if (!Run.IsEmpty() && Run != TEXT("+0")) Say(Run, Pos + FVector2D(0, 65) * S + FVector2D(Sh.X + 10.f * S, 0), 0.f, 16.f, Color(ECat::Shard), EFace::Italic);
	}

	// ---------------------------------------------------------------- floor, wave and enemies, top right
	{
		const FVector2D Pos(View.X - 64.f * S, 40.f * S);
		Shade(Pos + FVector2D(-150, 50) * S, FVector2D(760, 330) * S, 0.5f);
		if (!Place.IsEmpty()) Say(Place, Pos, 1.f, 15.f, Body, EFace::Semi, 160);
		const FVector2D Sz = Say(Wave, Pos + FVector2D(0, Place.IsEmpty() ? 0.f : 22.f * S), 1.f, 30.f, White, EFace::Display, 90);
		const FVector2D Row = Pos + FVector2D(0, (Place.IsEmpty() ? 44.f : 68.f) * S);
		const FVector2D Num = Say(FString::FromInt(EnemyCount), Row, 1.f, 22.f, EnemyCount > 0 ? FLinearColor(0.9f, 0.12f, 0.1f) : Dim, EFace::Semi);
		Pic(Img(TEXT("T_Icon_Skull")), Row + FVector2D(-Num.X - 38.f * S, 1.f * S), FVector2D(28, 28) * S, EnemyCount > 0 ? FLinearColor(0.9f, 0.88f, 0.85f) : Dim);
	}

	// ---------------------------------------------------------------- boss, top centre
	float Top = 60.f * S;
	if (bBoss)
	{
		Shade(FVector2D(View.X * 0.5f, 86 * S), FVector2D(1300, 260) * S, 0.55f);
		Say(TEXT("THE WARDEN"), FVector2D(View.X * 0.5f, 34 * S), 0.5f, 28.f, White, EFace::Display, 260);
		Bar(FVector2D(View.X * 0.5f - 370 * S, 84 * S), FVector2D(740, 14) * S, BossShown, BossTrail, FLinearColor(0.38f, 0.006f, 0.006f), 1.f);
		Top = 150.f * S;
	}

	// ---------------------------------------------------------------- combo, banner, messages
	float Y = FMath::Max(Top, 118.f * S);
	if (!Combo.IsEmpty())
	{
		const float Pop = ComboAge < 0.15f ? FMath::Lerp(1.35f, 1.f, ComboAge / 0.15f) : 1.f;
		Say(Combo.Replace(TEXT("  x"), TEXT("  \x00D7")), FVector2D(View.X * 0.5f, Y), 0.5f, 27.f, FLinearColor(0.95f, 0.05f, 0.04f), EFace::Semi, 140, Pop);
	}
	Y += 58.f * S;
	if (BannerAlpha > 0.01f)
	{
		const float A = FMath::SmoothStep(0.f, 1.f, BannerAlpha);
		const float In = FMath::Clamp(BannerAge / 0.5f, 0.f, 1.f);
		Shade(FVector2D(View.X * 0.5f, Y + 44 * S), FVector2D(1500, 330) * S, 0.75f * A);
		FLinearColor C = White;
		C.A = A;
		Say(Banner, FVector2D(View.X * 0.5f, Y), 0.5f, 46.f, C, EFace::Display, 100 + FMath::RoundToInt(90.f * (1.f - In) * (1.f - In)));
		const FVector2D Line = FVector2D(620, 62) * (S * FMath::Lerp(0.6f, 1.f, 1.f - FMath::Square(1.f - In)));
		Pic(Img(TEXT("T_UI_Divider")), FVector2D(View.X * 0.5f - Line.X * 0.5f, Y + 66 * S), Line, FLinearColor(1.f, 1.f, 1.f, A));
		Y += 140.f * S;
	}
	for (int32 i = 0; i < Toasts.Num(); ++i)
	{
		const FToast& T = Toasts[i];
		const float A = FMath::Clamp(T.Age / 0.15f, 0.f, 1.f) * FMath::Clamp((4.5f - T.Age) / 0.8f, 0.f, 1.f) * (i == 0 ? 1.f : 0.7f);
		// "PISTOL MASTERY 3: +15% damage": a title and what it means.
		FString Title = T.Text, More;
		T.Text.Split(TEXT(": "), &Title, &More);
		FLinearColor C = T.Color.GetLuminance() > 0.02f ? T.Color : White;
		C.A = A;
		const float Size = i == 0 ? 26.f : 20.f;
		Shade(FVector2D(View.X * 0.5f, Y + (More.IsEmpty() ? 18 : 32) * S), FVector2D(1100, More.IsEmpty() ? 130 : 190) * S, 0.8f * A);
		const FVector2D Sz = Say(Title, FVector2D(View.X * 0.5f, Y), 0.5f, Size, C, EFace::Semi, 90);
		Gem(FVector2D(View.X * 0.5f - Sz.X * 0.5f - 26 * S, Y + Sz.Y * 0.5f), 18.f, C);
		Gem(FVector2D(View.X * 0.5f + Sz.X * 0.5f + 26 * S, Y + Sz.Y * 0.5f), 18.f, C);
		Y += Sz.Y + 2.f * S;
		if (!More.IsEmpty()) Y += Say(More, FVector2D(View.X * 0.5f, Y), 0.5f, Size * 0.76f, FLinearColor(White.R, White.G, White.B, A), EFace::Italic).Y;
		Y += 12.f * S;
	}

	// ---------------------------------------------------------------- weapon, bottom right
	{
		const FVector2D Pos(View.X - 64.f * S, View.Y - 52.f * S); // bottom right corner of the block
		Shade(Pos + FVector2D(-190, -110) * S, FVector2D(1000, 620) * S, 0.6f);
		const float W = 330.f * S;
		float Yb = Pos.Y;
		const bool bGigaLine = State.Prompt.StartsWith(TEXT("GIGA MODE")) || State.Prompt.StartsWith(TEXT("[G]"));
		if (!State.Prompt.IsEmpty() && !bGigaLine)
		{
			Yb -= 26.f * S;
			Say(State.Prompt, FVector2D(Pos.X, Yb), 1.f, 18.f, FLinearColor(0.95f, 0.16f, 0.1f, 0.7f + 0.3f * FMath::Sin(Clock * 6.f)), EFace::Semi, 60);
		}
		else if (!State.BarLabel.IsEmpty())
		{
			Yb -= 24.f * S;
			Say(State.BarLabel, FVector2D(Pos.X, Yb), 1.f, 15.f, Body, EFace::Italic);
		}
		// ammo / reload / heat
		Yb -= 14.f * S;
		Bar(FVector2D(Pos.X - W, Yb), FVector2D(W, 6 * S), State.Bar, 0.f, FLinearColor(0.85f, 0.85f, 0.82f), 1.f);
		Yb -= 64.f * S;
		FString Ammo = State.AmmoText, Mag;
		const bool bSplit = State.AmmoText.Split(TEXT(" / "), &Ammo, &Mag);
		const FVector2D MagSize = bSplit ? Say(TEXT("/ ") + Mag, FVector2D(Pos.X, Yb + 22 * S), 1.f, 22.f, Dim) : FVector2D::ZeroVector;
		const bool bEmpty = bSplit && FCString::Atoi(*Ammo) == 0;
		Say(Ammo, FVector2D(Pos.X - (bSplit ? MagSize.X + 8.f * S : 0.f), Yb), 1.f, bSplit ? 44.f : 30.f, bEmpty ? FLinearColor(0.95f, 0.1f, 0.08f) : White, EFace::Display);
		if (GunBrush) Pic(GunBrush, FVector2D(Pos.X - W - 151 * S, Yb - 20 * S), FVector2D(156, 78) * S, FLinearColor::White); // 2:1, as the icons are
		// mastery
		Yb -= 12.f * S;
		Box(FVector2D(Pos.X - W, Yb), FVector2D(W, 2 * S), FLinearColor(0.12f, 0.12f, 0.12f, 0.9f));
		Box(FVector2D(Pos.X - W, Yb), FVector2D(W * State.LevelProgress, 2 * S), Gold);
		Yb -= 28.f * S;
		static const TCHAR* GigaNames[] = { TEXT(""), TEXT("GIGA"), TEXT("GIGA II"), TEXT("GIGA III"), TEXT("GIGA IV"), TEXT("GIGA V") };
		FString Rank = State.Level >= 20 ? FString(TEXT("TRANSCENDENT")) : FString::Printf(TEXT("MASTERY %d"), State.Level);
		const FVector2D RankSize = Say(Rank, FVector2D(Pos.X, Yb), 1.f, 15.f, Gold, EFace::Semi, 120);
		if (State.GigaTier > 0) Say(GigaNames[FMath::Clamp(State.GigaTier, 0, 5)], FVector2D(Pos.X - RankSize.X - 18.f * S, Yb), 1.f, 15.f, FLinearColor(1.f, 0.12f, 0.45f), EFace::Semi, 120);
		Yb -= 40.f * S;
		Say(State.Name, FVector2D(Pos.X, Yb), 1.f, 28.f, White, EFace::Display, 50);
		if (!State.Variant.IsEmpty())
		{
			Yb -= 20.f * S;
			Say(State.Variant, FVector2D(Pos.X, Yb), 1.f, 14.f, Body, EFace::Italic);
		}
		if (!State.OtherSlot.IsEmpty())
		{
			Yb -= 26.f * S;
			Say(State.OtherSlot, FVector2D(Pos.X, Yb), 1.f, 14.f, Dim, EFace::Semi, 40);
		}

		// ------------------------------------------------------------ Giga Mode, bottom centre
		if (State.GigaTier > 0)
		{
			const FVector2D C(View.X * 0.5f, View.Y - 84.f * S);
			const bool bActive = bGigaLine && State.Prompt.StartsWith(TEXT("GIGA MODE")) && State.Prompt.EndsWith(TEXT(" s"));
			const bool bReady = State.Prompt.StartsWith(TEXT("[G]"));
			const float Pulse = 0.5f + 0.5f * FMath::Sin(Clock * (bActive ? 10.f : 5.f));
			const FLinearColor Hot(1.f, 0.12f, 0.45f);
			Shade(C + FVector2D(0, 20) * S, FVector2D(760, 200) * S, 0.6f);
			if (bReady || bActive) Pic(Img(TEXT("T_UI_Glow")), C + FVector2D(-260, -50) * S, FVector2D(520, 130) * S, FLinearColor(Hot.R, Hot.G, Hot.B, 0.12f + 0.2f * Pulse));
			Say(bActive ? State.Prompt : bReady ? FString(TEXT("PRESS G  -  GIGA MODE")) : FString(TEXT("GIGA MODE")), C + FVector2D(0, -22) * S, 0.5f, bReady || bActive ? 20.f : 14.f,
				bReady || bActive ? FMath::Lerp(White, Hot, Pulse) : Dim, EFace::Semi, 160);
			Bar(C + FVector2D(-160, 16) * S, FVector2D(320, 6) * S, bActive || bReady ? 1.f : GigaShown, 0.f, bReady || bActive ? FMath::Lerp(Hot, White, Pulse * 0.4f) : Gold, 1.f);
		}
	}
	return Layer;
}

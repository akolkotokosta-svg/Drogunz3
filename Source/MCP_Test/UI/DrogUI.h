// The Drogunz menu style (2026-12-07): black, a glowing serif title, thin ornaments, one clear focus, and colour
// only where it means something. Slate building blocks shared by every menu (DrogScreens.cpp, ArenaGraphicsMenu.cpp).
//
// Colour code (same on cards, info panels and shops): red = damage, amber = fire rate / ammo, yellow = crit,
// green = health, cyan = movement / dash, violet = projectiles, orange = fire / blasts, ice = frost / stun,
// gold = mastery / giga, light blue = shards.
#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Text/TextLayout.h"
#include "InputCoreTypes.h"
#include "Layout/Margin.h"
#include "Widgets/SWidget.h"

struct FSlateBrush;
struct FButtonStyle;

namespace Drog
{
	enum class EFace : uint8 { Display, Regular, Semi, Italic };
	enum class ECat : uint8 { None, Number, Damage, Rate, Crit, Health, Move, Shots, Fire, Frost, Gold, Shard, Bad, Count };
	using FMenuItems = TArray<TPair<FString, TFunction<void()>>>;

	const FLinearColor White(0.95f, 0.95f, 0.93f);
	const FLinearColor Soft(0.56f, 0.56f, 0.55f);   // body text
	const FLinearColor Faint(0.24f, 0.24f, 0.24f);  // labels, hints

	FLinearColor Color(ECat Cat);
	/** Icon texture name of a category ("T_Icon_Damage"). */
	const TCHAR* Icon(ECat Cat);
	/** The mechanic a text is mainly about. */
	ECat MainCat(const FString& Text);
	/** Adds colour tags to the numbers and mechanic words of a text. */
	FString Markup(const FString& Text);

	FSlateFontInfo Font(float Size, EFace Face = EFace::Regular, int32 Spacing = 0);
	const FSlateBrush* Img(const FString& Name);            // /Game/Arena/UI/Menu/<Name>
	const FSlateBrush* ImgPath(const FString& ObjectPath);  // any texture
	const FButtonStyle& InvisibleButton();

	TSharedRef<SWidget> Text(const FString& S, float Size, const FLinearColor& C = White, EFace Face = EFace::Regular, int32 Spacing = 0, bool bWrap = false,
		ETextJustify::Type Just = ETextJustify::Left);
	TSharedRef<SWidget> Live(TFunction<FText()> Get, float Size, const FLinearColor& C = White, EFace Face = EFace::Regular, int32 Spacing = 0);
	/** Wrapping body text with coloured mechanics. */
	TSharedRef<SWidget> Rich(const FString& S, float Size, ETextJustify::Type Just = ETextJustify::Left);
	/** A multi-line description as readable rows: "Key: value", "Label  value" and chips ("a   b   c"). */
	TSharedRef<SWidget> Info(const FString& S, float Size);
	TSharedRef<SWidget> Divider(float Width, float Alpha = 1.f);
	TSharedRef<SWidget> Picture(const FString& Name, float W, float H, const FLinearColor& C = FLinearColor::White);
	/** Dark panel with a thin line and ornate corners. */
	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, const FMargin& Pad, const FLinearColor& Accent = FLinearColor(0.35f, 0.35f, 0.35f));
	/** Big centred menu lines; ornaments mark the selected one (mouse, arrow keys + Enter). */
	TSharedRef<SWidget> Menu(const FMenuItems& Items, float Size, float Gap = 8.f);
	/** Framed button. */
	TSharedRef<SWidget> Button(const FString& Label, float Size, TFunction<void()> OnClick, const FLinearColor& Accent = White, bool bEnabled = true);
	/** Card to click: frame in Accent, lights up under the mouse. */
	TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, float W, float H, const FLinearColor& Accent, TFunction<void()> OnClick, bool bBright = false);
	/** Scales a 1080p layout to the window. */
	TSharedRef<SWidget> Scaled(TSharedRef<SWidget> Content);
	/** Animated backdrop: the main menu scene, or (bScene = false) a dark veil with mist over the game. */
	TSharedRef<SWidget> Backdrop(bool bScene, float Veil = 0.86f);

	/** The screen on top may look at keys first (number keys on cards, arrows in menus). Null = off. */
	void SetKeys(TFunction<bool(const FKey&)> Handler);
}

namespace DrogGraphics { void Open(); bool IsOpen(); }

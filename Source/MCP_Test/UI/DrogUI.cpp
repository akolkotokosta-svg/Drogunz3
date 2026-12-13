#include "UI/DrogUI.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/SRichTextBlock.h"
#include "Widgets/Text/STextBlock.h"

namespace Drog
{
	// ============================================================================ colours and keywords
	FLinearColor Color(ECat Cat)
	{
		switch (Cat)
		{
		case ECat::Number: return White;
		case ECat::Damage: return FLinearColor(0.90f, 0.10f, 0.08f);
		case ECat::Rate:   return FLinearColor(0.95f, 0.42f, 0.06f);
		case ECat::Crit:   return FLinearColor(1.00f, 0.80f, 0.10f);
		case ECat::Health: return FLinearColor(0.16f, 0.72f, 0.24f);
		case ECat::Move:   return FLinearColor(0.10f, 0.66f, 0.88f);
		case ECat::Shots:  return FLinearColor(0.50f, 0.30f, 1.00f);
		case ECat::Fire:   return FLinearColor(1.00f, 0.22f, 0.02f);
		case ECat::Frost:  return FLinearColor(0.42f, 0.78f, 1.00f);
		case ECat::Gold:   return FLinearColor(0.86f, 0.56f, 0.14f);
		case ECat::Shard:  return FLinearColor(0.30f, 0.66f, 1.00f);
		case ECat::Bad:    return FLinearColor(0.55f, 0.12f, 0.10f);
		default:           return Soft;
		}
	}

	const TCHAR* Icon(ECat Cat)
	{
		switch (Cat)
		{
		case ECat::Damage: return TEXT("T_Icon_Damage");
		case ECat::Rate:   return TEXT("T_Icon_Rate");
		case ECat::Crit:   return TEXT("T_Icon_Crit");
		case ECat::Health: return TEXT("T_Icon_Health");
		case ECat::Move:   return TEXT("T_Icon_Move");
		case ECat::Shots:  return TEXT("T_Icon_Shots");
		case ECat::Fire:   return TEXT("T_Icon_Fire");
		case ECat::Frost:  return TEXT("T_Icon_Frost");
		case ECat::Gold:   return TEXT("T_Icon_Gold");
		case ECat::Shard:  return TEXT("T_Icon_Shard");
		default:           return TEXT("T_Icon_Skull");
		}
	}

	namespace
	{
		struct FTok { FString S, Core; ECat Cat = ECat::None; int32 Clause = 0; bool bNum = false, bMod = false; };

		ECat WordCat(const FString& W)
		{
			struct FKeyword { const TCHAR* Stem; ECat Cat; };
			// Stems: a word that starts with one of these belongs to the category (first match wins).
			static const FKeyword Words[] = {
				{ TEXT("rate"), ECat::Rate }, { TEXT("reload"), ECat::Rate }, { TEXT("magazine"), ECat::Rate }, { TEXT("ammo"), ECat::Rate },
				{ TEXT("loading"), ECat::Rate }, { TEXT("shots/s"), ECat::Rate }, { TEXT("spin"), ECat::Rate },
				{ TEXT("crit"), ECat::Crit },
				{ TEXT("damage"), ECat::Damage }, { TEXT("execute"), ECat::Damage }, { TEXT("bleed"), ECat::Damage }, { TEXT("finishes"), ECat::Damage },
				{ TEXT("opener"), ECat::Damage }, { TEXT("momentum"), ECat::Damage },
				{ TEXT("hp"), ECat::Health }, { TEXT("heal"), ECat::Health }, { TEXT("revive"), ECat::Health }, { TEXT("lifesteal"), ECat::Health },
				{ TEXT("move"), ECat::Move }, { TEXT("dash"), ECat::Move }, { TEXT("speed"), ECat::Move }, { TEXT("invulnerable"), ECat::Move },
				{ TEXT("projectile"), ECat::Shots }, { TEXT("pellet"), ECat::Shots }, { TEXT("pierce"), ECat::Shots }, { TEXT("bounce"), ECat::Shots },
				{ TEXT("ricochet"), ECat::Shots }, { TEXT("chain"), ECat::Shots }, { TEXT("arcs"), ECat::Shots }, { TEXT("homing"), ECat::Shots },
				{ TEXT("bullet"), ECat::Shots }, { TEXT("range"), ECat::Shots }, { TEXT("spread"), ECat::Shots }, { TEXT("echo"), ECat::Shots },
				{ TEXT("shockwave"), ECat::Fire }, { TEXT("burn"), ECat::Fire }, { TEXT("flame"), ECat::Fire }, { TEXT("explo"), ECat::Fire }, { TEXT("blast"), ECat::Fire },
				{ TEXT("hotter"), ECat::Fire }, { TEXT("inferno"), ECat::Fire }, { TEXT("ignite"), ECat::Fire },
				{ TEXT("lightning"), ECat::Shard }, { TEXT("shock"), ECat::Shard }, { TEXT("zaps"), ECat::Shard },
				{ TEXT("blade"), ECat::Damage }, { TEXT("drone"), ECat::Shots }, { TEXT("missile"), ECat::Fire }, { TEXT("mine"), ECat::Fire }, { TEXT("meteor"), ECat::Fire }, { TEXT("barrier"), ECat::Health },
				{ TEXT("slowed"), ECat::Frost }, { TEXT("frozen"), ECat::Frost }, { TEXT("solid"), ECat::Frost }, { TEXT("frost"), ECat::Frost }, { TEXT("freez"), ECat::Frost }, { TEXT("slows"), ECat::Frost }, { TEXT("stun"), ECat::Frost }, { TEXT("knock"), ECat::Frost },
				{ TEXT("giga"), ECat::Gold }, { TEXT("mastery"), ECat::Gold }, { TEXT("capstone"), ECat::Gold }, { TEXT("variant"), ECat::Gold }, { TEXT("growth"), ECat::Gold },
				{ TEXT("shard"), ECat::Shard },
			};
			for (const FKeyword& K : Words) if (W.StartsWith(K.Stem)) return K.Cat;
			return ECat::None;
		}

		TArray<FTok> Tokens(const FString& Line)
		{
			TArray<FString> Raw;
			Line.ParseIntoArray(Raw, TEXT(" "), true);
			TArray<FTok> T;
			int32 Clause = 0;
			const FString Tail(TEXT(",.;:()!\"")), Lead(TEXT("(\"")), Sign(TEXT("+-x<")), End(TEXT(",.;)"));
			for (const FString& R : Raw)
			{
				FTok K;
				K.S = R;
				K.Core = R.ToLower();
				while (K.Core.Len() && Tail.Contains(K.Core.Right(1))) K.Core.LeftChopInline(1);
				while (K.Core.Len() && Lead.Contains(K.Core.Left(1))) K.Core.RightChopInline(1);
				if (K.Core == TEXT("and")) ++Clause;
				K.Clause = Clause;
				// A unit stays on the line of its number.
				if ((K.Core == TEXT("s") || K.Core == TEXT("m")) && T.Num() > 0 && T.Last().bNum)
				{
					T.Last().S += FString(TEXT("\x00A0")) + R;
					if (End.Contains(R.Right(1))) ++Clause;
					continue;
				}
				const FString Digits = K.Core.Len() > 1 && Sign.Contains(K.Core.Left(1)) ? K.Core.Mid(1) : K.Core;
				K.bNum = Digits.Len() > 0 && FChar::IsDigit(Digits[0]);
				K.bMod = K.Core == TEXT("faster") || K.Core == TEXT("shorter") || K.Core == TEXT("slower") || K.Core == TEXT("cooldown") || K.Core == TEXT("max") || K.Core == TEXT("chance");
				K.Cat = K.bNum ? ECat::None : WordCat(K.Core);
				T.Add(K);
				if (End.Contains(R.Right(1))) ++Clause;
			}
			// "Fire 5% faster" and "fire rate" are about the trigger, any other "fire" burns.
			for (int32 i = 0; i < T.Num(); ++i)
			{
				if (T[i].Core != TEXT("fire") && T[i].Core != TEXT("attack")) continue;
				bool bRate = false;
				for (const FTok& O : T) if (O.Clause == T[i].Clause && (O.Core == TEXT("faster") || O.Core == TEXT("rate") || O.Core == TEXT("slower"))) bRate = true;
				T[i].Cat = bRate ? ECat::Rate : T[i].Core == TEXT("fire") ? ECat::Fire : ECat::None;
			}
			// Numbers and "faster" / "shorter" take the colour of the mechanic they belong to.
			for (int32 i = 0; i < T.Num(); ++i)
			{
				if (!T[i].bNum && !T[i].bMod) continue;
				ECat C = ECat::None;
				for (int32 j = i + 1; j < T.Num() && C == ECat::None && T[j].Clause == T[i].Clause; ++j) if (!T[j].bNum && !T[j].bMod) C = T[j].Cat;
				for (int32 j = i - 1; j >= 0 && C == ECat::None && T[j].Clause == T[i].Clause; --j) if (!T[j].bNum && !T[j].bMod) C = T[j].Cat;
				T[i].Cat = C != ECat::None ? C : T[i].bNum ? ECat::Number : ECat::None;
			}
			return T;
		}
	}

	ECat MainCat(const FString& Text)
	{
		for (const FTok& T : Tokens(Text.Replace(TEXT("\n"), TEXT(" "))))
		{
			if (T.Cat != ECat::None && T.Cat != ECat::Number) return T.Cat;
		}
		return ECat::None;
	}

	FString Markup(const FString& In)
	{
		TArray<FString> Lines, OutLines;
		In.ParseIntoArray(Lines, TEXT("\n"), false);
		for (const FString& Line : Lines)
		{
			FString Out;
			ECat Open = ECat::None;
			for (const FTok& T : Tokens(Line))
			{
				if (T.Cat != Open)
				{
					if (Open != ECat::None) Out += TEXT("</>");
					if (!Out.IsEmpty()) Out += TEXT(" ");
					if (T.Cat != ECat::None) Out += FString::Printf(TEXT("<c%d>"), (int32)T.Cat);
					Open = T.Cat;
				}
				else if (!Out.IsEmpty()) Out += TEXT(" ");
				Out += T.S.Replace(TEXT("&"), TEXT("&amp;")).Replace(TEXT("<"), TEXT("&lt;")).Replace(TEXT(">"), TEXT("&gt;"));
			}
			if (Open != ECat::None) Out += TEXT("</>");
			OutLines.Add(Out);
		}
		return FString::Join(OutLines, TEXT("\n"));
	}

	// ============================================================================ fonts, pictures
	FSlateFontInfo Font(float Size, EFace Face, int32 Spacing)
	{
		// Linux Libertine (SIL Open Font License), shipped as loose files in Content/Arena/UI/Fonts.
		static TMap<EFace, TSharedPtr<const FCompositeFont>> Faces;
		TSharedPtr<const FCompositeFont>& F = Faces.FindOrAdd(Face);
		if (!F.IsValid())
		{
			const TCHAR* File = Face == EFace::Display ? TEXT("LinLibertine_DR_G") : Face == EFace::Semi ? TEXT("LinLibertine_RZ_G")
				: Face == EFace::Italic ? TEXT("LinLibertine_RI_G") : TEXT("LinLibertine_R_G");
			const FString Path = FPaths::ProjectContentDir() / TEXT("Arena/UI/Fonts") / (FString(File) + TEXT(".ttf"));
			F = MakeShared<FStandaloneCompositeFont>(FName(File), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		FSlateFontInfo Info(F, Size);
		Info.LetterSpacing = Spacing;
		return Info;
	}

	const FSlateBrush* ImgPath(const FString& Path)
	{
		static TMap<FString, TSharedPtr<FSlateBrush>> Cache;
		TSharedPtr<FSlateBrush>& B = Cache.FindOrAdd(Path);
		if (!B.IsValid())
		{
			B = MakeShared<FSlateBrush>();
			B->DrawAs = ESlateBrushDrawType::NoDrawType;
			if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path))
			{
				T->AddToRoot();
				B->SetResourceObject(T);
				B->DrawAs = ESlateBrushDrawType::Image;
				B->ImageSize = FVector2D(T->GetSizeX(), T->GetSizeY());
			}
		}
		return B.Get();
	}

	const FSlateBrush* Img(const FString& Name) { return ImgPath(FString::Printf(TEXT("/Game/Arena/UI/Menu/%s.%s"), *Name, *Name)); }

	const FButtonStyle& InvisibleButton()
	{
		static FButtonStyle Style = []()
		{
			FButtonStyle S = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
			S.SetNormalPadding(FMargin(0.f));
			S.SetPressedPadding(FMargin(0.f));
			auto Sound = [](const TCHAR* Path, FSlateSound& Out)
			{
				if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, Path)) { Snd->AddToRoot(); Out.SetResourceObject(Snd); }
			};
			Sound(TEXT("/Game/Arena/Audio/UI/Hover.Hover"), S.HoveredSlateSound);
			Sound(TEXT("/Game/Arena/Audio/UI/Click.Click"), S.PressedSlateSound);
			return S;
		}();
		return Style;
	}

	// ============================================================================ text
	TSharedRef<SWidget> Text(const FString& S, float Size, const FLinearColor& C, EFace Face, int32 Spacing, bool bWrap, ETextJustify::Type Just)
	{
		return SNew(STextBlock).Text(FText::FromString(S)).Font(Font(Size, Face, Spacing)).ColorAndOpacity(C).AutoWrapText(bWrap).Justification(Just);
	}

	TSharedRef<SWidget> Live(TFunction<FText()> Get, float Size, const FLinearColor& C, EFace Face, int32 Spacing)
	{
		return SNew(STextBlock).Text_Lambda([Get]() { return Get(); }).Font(Font(Size, Face, Spacing)).ColorAndOpacity(C);
	}

	TSharedRef<SWidget> Rich(const FString& S, float Size, ETextJustify::Type Just)
	{
		static TMap<int32, TSharedPtr<FSlateStyleSet>> Sets;
		static TMap<int32, TSharedPtr<FTextBlockStyle>> Base;
		const int32 Key = FMath::RoundToInt(Size);
		TSharedPtr<FSlateStyleSet>& Set = Sets.FindOrAdd(Key);
		TSharedPtr<FTextBlockStyle>& Plain = Base.FindOrAdd(Key);
		if (!Set.IsValid())
		{
			Set = MakeShared<FSlateStyleSet>(FName(*FString::Printf(TEXT("DrogText%d"), Key)));
			Plain = MakeShared<FTextBlockStyle>();
			Plain->SetFont(Font(Key)).SetColorAndOpacity(Soft);
			for (int32 C = 1; C < (int32)ECat::Count; ++C)
			{
				FTextBlockStyle St;
				St.SetFont(Font(Key, EFace::Semi)).SetColorAndOpacity(Color((ECat)C));
				Set->Set(FName(*FString::Printf(TEXT("c%d"), C)), St);
			}
		}
		return SNew(SRichTextBlock).Text(FText::FromString(Markup(S))).TextStyle(Plain.Get()).DecoratorStyleSet(Set.Get()).AutoWrapText(true).Justification(Just);
	}

	TSharedRef<SWidget> Info(const FString& S, float Size)
	{
		static const FSlateRoundedBoxBrush Chip(FLinearColor(0.03f, 0.03f, 0.03f), 4.f, FLinearColor(0.1f, 0.1f, 0.1f), 1.f);
		TArray<FString> Lines;
		S.ParseIntoArray(Lines, TEXT("\n"), true);
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		for (const FString& L : Lines)
		{
			const FString Line = L.TrimStartAndEnd();
			FString A, B;
			if (Line.IsEmpty()) continue;
			if ((Line.StartsWith(TEXT("+ ")) || Line.StartsWith(TEXT("- "))) && Line.Len() > 2 && !FChar::IsDigit(Line[2]))
			{
				// Strength / weakness.
				const bool bGood = Line[0] == TEXT('+');
				Box->AddSlot().AutoHeight().Padding(0.f, 4.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ SNew(SBox).WidthOverride(Size * 0.8f)[ Text(Line.Left(1), Size * 1.1f, Color(bGood ? ECat::Health : ECat::Damage), EFace::Semi) ] ]
					+ SHorizontalBox::Slot().FillWidth(1.f)[ Rich(Line.Mid(2), Size) ]
				];
			}
			else if (Line.Split(TEXT(": "), &A, &B) && A.Len() < 30 && (A == TEXT("Reload") || !B.Contains(TEXT(": "))))
			{
				Box->AddSlot().AutoHeight().Padding(0.f, 5.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ Text(A.ToUpper(), Size * 0.68f, Faint * 1.5f, EFace::Semi, 120) ]
					+ SVerticalBox::Slot().AutoHeight()[ Rich(B, Size) ]
				];
			}
			else if (Line.Contains(TEXT("   ")))
			{
				TArray<FString> Parts;
				Line.ParseIntoArray(Parts, TEXT("   "), true);
				TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(8.f, 8.f));
				for (const FString& P : Parts)
				{
					if (P.TrimStartAndEnd().IsEmpty()) continue;
					const ECat Cat = MainCat(P);
					Wrap->AddSlot()[ SNew(SBorder).BorderImage(&Chip).Padding(FMargin(10.f, 3.f))[ Text(P.TrimStartAndEnd(), Size, Cat == ECat::None ? White : Color(Cat), EFace::Semi) ] ];
				}
				Box->AddSlot().AutoHeight().Padding(0.f, 5.f)[ Wrap ];
			}
			else if (Line.Split(TEXT("  "), &A, &B))
			{
				const ECat Cat = MainCat(A);
				Box->AddSlot().AutoHeight().Padding(0.f, 4.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[ Text(A, Size, Soft) ]
					+ SHorizontalBox::Slot().AutoWidth()[ Text(B.TrimStartAndEnd(), Size, Cat == ECat::None ? White : Color(Cat), EFace::Semi) ]
				];
			}
			else
			{
				Box->AddSlot().AutoHeight().Padding(0.f, 4.f)[ Rich(Line, Size) ];
			}
		}
		return Box;
	}

	// ============================================================================ shapes
	TSharedRef<SWidget> Picture(const FString& Name, float W, float H, const FLinearColor& C)
	{
		return SNew(SBox).WidthOverride(W).HeightOverride(H).Visibility(EVisibility::HitTestInvisible)[ SNew(SImage).Image(Img(Name)).ColorAndOpacity(C) ];
	}

	TSharedRef<SWidget> Divider(float Width, float Alpha) { return Picture(TEXT("T_UI_Divider"), Width, Width / 10.f, FLinearColor(1.f, 1.f, 1.f, Alpha)); }

	namespace
	{
		TSharedRef<SWidget> Corners(TAttribute<FSlateColor> C, float Size)
		{
			TSharedRef<SOverlay> O = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible);
			for (int32 i = 0; i < 4; ++i)
			{
				const bool bR = (i & 1) != 0, bB = (i & 2) != 0;
				O->AddSlot().HAlign(bR ? HAlign_Right : HAlign_Left).VAlign(bB ? VAlign_Bottom : VAlign_Top)
				[
					SNew(SBox).WidthOverride(Size).HeightOverride(Size)
					[
						SNew(SImage).Image(Img(TEXT("T_UI_Corner"))).ColorAndOpacity(C)
							.RenderTransform(FSlateRenderTransform(FScale2D(bR ? -1.f : 1.f, bB ? -1.f : 1.f))).RenderTransformPivot(FVector2D(0.5f, 0.5f))
					]
				];
			}
			return O;
		}

		const FSlateBrush* Frame()
		{
			static const FSlateRoundedBoxBrush B(FLinearColor(0.006f, 0.006f, 0.007f, 0.94f), 3.f, FLinearColor(0.07f, 0.07f, 0.07f), 1.f);
			return &B;
		}
	}

	TSharedRef<SWidget> Panel(TSharedRef<SWidget> Content, const FMargin& Pad, const FLinearColor& Accent)
	{
		return SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Frame()).Padding(Pad)[ Content ] ]
			+ SOverlay::Slot()[ Corners(FSlateColor(Accent), 56.f) ];
	}

	TSharedRef<SWidget> Scaled(TSharedRef<SWidget> Content)
	{
		// Fitted to the space it really gets. (The viewport already applies the project's DPI scale: scaling by
		// the pixel size on top of it made everything 1.33x too big at 1440p.)
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[ SNew(SBox).WidthOverride(1920.f).HeightOverride(1080.f)[ Content ] ];
	}

	// ============================================================================ buttons
	TSharedRef<SWidget> Button(const FString& Label, float Size, TFunction<void()> OnClick, const FLinearColor& Accent, bool bEnabled)
	{
		static const FSlateRoundedBoxBrush Fill(FLinearColor::White, 3.f);
		static const FSlateRoundedBoxBrush Line(FLinearColor(0.02f, 0.02f, 0.02f, 0.9f), 3.f, FLinearColor(0.25f, 0.25f, 0.25f), 1.f);
		TSharedRef<SButton> B = SNew(SButton).ButtonStyle(&InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(0.f)).IsEnabled(bEnabled)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); });
		TWeakPtr<SButton> Weak = B;
		auto Hot = [Weak]() { const TSharedPtr<SButton> P = Weak.Pin(); return P.IsValid() && P->IsHovered() && P->IsEnabled(); };
		B->SetContent(
			SNew(SBorder).BorderImage_Lambda([Hot]() -> const FSlateBrush* { return Hot() ? (const FSlateBrush*)&Fill : (const FSlateBrush*)&Line; })
				.BorderBackgroundColor_Lambda([Hot, Accent]() { return FSlateColor(Hot() ? Accent : FLinearColor::White); })
				.Padding(FMargin(Size * 1.1f, Size * 0.36f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(Size, EFace::Semi, 60))
					.ColorAndOpacity_Lambda([Hot, Accent, bEnabled]() { return FSlateColor(!bEnabled ? Faint : Hot() ? FLinearColor(0.f, 0.f, 0.f) : Accent); })
			]);
		return B;
	}

	TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, float W, float H, const FLinearColor& Accent, TFunction<void()> OnClick, bool bBright)
	{
		static const FSlateRoundedBoxBrush Glow(FLinearColor::White, 4.f);
		TSharedRef<SButton> B = SNew(SButton).ButtonStyle(&InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(0.f)).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); });
		TWeakPtr<SButton> Weak = B;
		auto Hot = [Weak]() { const TSharedPtr<SButton> P = Weak.Pin(); return P.IsValid() && P->IsHovered(); };
		B->SetContent(
			SNew(SBox).WidthOverride(W).HeightOverride(H)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Frame()) ]
				+ SOverlay::Slot()
				[
					SNew(SBorder).BorderImage(&Glow).BorderBackgroundColor_Lambda([Hot, Accent, bBright]() { return FSlateColor(FLinearColor(Accent.R, Accent.G, Accent.B, Hot() ? 0.16f : bBright ? 0.07f : 0.02f)); })
				]
				+ SOverlay::Slot()
				[
					Corners(TAttribute<FSlateColor>::CreateLambda([Hot, Accent, bBright]() { return FSlateColor(Hot() || bBright ? Accent : FLinearColor(Accent.R * 0.5f, Accent.G * 0.5f, Accent.B * 0.5f)); }), FMath::Min(W, H) * 0.24f)
				]
				+ SOverlay::Slot()[ Content ]
			]);
		return B;
	}

	// ============================================================================ menu lines
	namespace
	{
		TFunction<bool(const FKey&)> GKeys;

		class FDrogKeys : public IInputProcessor
		{
		public:
			virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
			virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override
			{
				const TFunction<bool(const FKey&)> Handler = GKeys; // the handler may replace itself
				return Handler && !E.IsRepeat() && Handler(E.GetKey());
			}
		};

		class SDrogMenu : public SCompoundWidget
		{
		public:
			SLATE_BEGIN_ARGS(SDrogMenu) {}
			SLATE_END_ARGS()

			FMenuItems Items;
			int32 Sel = 0;

			void Construct(const FArguments&, const FMenuItems& InItems, float Size, float Gap)
			{
				Items = InItems;
				TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
				for (int32 i = 0; i < Items.Num(); ++i)
				{
					auto On = [this, i]() { return Sel == i; };
					auto Flank = [this, i, Size](bool bFlip)
					{
						return SNew(SBox).WidthOverride(Size * 2.4f).HeightOverride(Size * 1.4f)
							[
								SNew(SImage).Image(Img(TEXT("T_UI_Flank"))).ColorAndOpacity_Lambda([this, i]() { return FSlateColor(FLinearColor(1.f, 1.f, 1.f, Sel == i ? 1.f : 0.f)); })
									.RenderTransform(FSlateRenderTransform(FScale2D(bFlip ? -1.f : 1.f, 1.f))).RenderTransformPivot(FVector2D(0.5f, 0.5f))
							];
					};
					Box->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, Gap)
					[
						SNew(SButton).ButtonStyle(&InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(0.f))
						.OnHovered_Lambda([this, i]() { Sel = i; })
						.OnClicked_Lambda([this, i]() { const TFunction<void()> F = Items[i].Value; F(); return FReply::Handled(); })
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Flank(false) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Size * 0.8f, 0.f)
							[
								SNew(STextBlock).Text(FText::FromString(Items[i].Key)).Font(Font(Size, EFace::Regular, 70))
									.ColorAndOpacity_Lambda([On]() { return FSlateColor(On() ? FLinearColor::White : FLinearColor(0.42f, 0.42f, 0.42f)); })
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Flank(true) ]
						]
					];
				}
				ChildSlot[ Box ];
				TWeakPtr<SDrogMenu> Weak = SharedThis(this);
				SetKeys([Weak](const FKey& Key)
				{
					const TSharedPtr<SDrogMenu> M = Weak.Pin();
					if (!M.IsValid() || M->Items.Num() == 0 || DrogGraphics::IsOpen()) return false;
					const int32 N = M->Items.Num();
					if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up) M->Sel = (M->Sel + N - 1) % N;
					else if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down) M->Sel = (M->Sel + 1) % N;
					else if (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) M->Items[M->Sel].Value();
					else return false;
					return true;
				});
			}
		};
	}

	void SetKeys(TFunction<bool(const FKey&)> Handler)
	{
		static bool bRegistered = false;
		if (!bRegistered && FSlateApplication::IsInitialized())
		{
			bRegistered = true;
			FSlateApplication::Get().RegisterInputPreProcessor(MakeShared<FDrogKeys>());
		}
		GKeys = MoveTemp(Handler);
	}

	TSharedRef<SWidget> Menu(const FMenuItems& Items, float Size, float Gap) { return SNew(SDrogMenu, Items, Size, Gap); }

	// ============================================================================ backdrop
	namespace
	{
		/** Layers of a scene rendered from the game (blurred by depth), drifting against each other and the mouse. */
		class SDrogBackdrop : public SLeafWidget
		{
		public:
			SLATE_BEGIN_ARGS(SDrogBackdrop) {}
			SLATE_END_ARGS()

			bool bScene = false;
			float Veil = 0.86f;
			double Born = 0.0;
			mutable FVector2D Look = FVector2D::ZeroVector;

			void Construct(const FArguments&, bool bInScene, float InVeil)
			{
				bScene = bInScene;
				Veil = InVeil;
				Born = FPlatformTime::Seconds();
				ForceVolatile(true);
				SetClipping(EWidgetClipping::ClipToBounds);
			}

			virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f, 1.f); }
			virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); } // nothing below is clickable

			virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
			{
				static const FSlateColorBrush Solid(FLinearColor::White);
				const FVector2D Size(Geo.GetLocalSize());
				if (Size.X < 2.f || Size.Y < 2.f) return Layer;
				const float T = float(FPlatformTime::Seconds() - Born);
				const float In = FMath::SmoothStep(0.f, 1.f, T / (bScene ? 1.6f : 0.25f));
				const float S = FMath::Max(Size.X / 1920.f, Size.Y / 1080.f);
				const FVector2D Mid = Size * 0.5f;
				const FVector2D Mouse = FVector2D(Geo.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos())) / Size - FVector2D(0.5, 0.5);
				Look += (FVector2D(FMath::Clamp(Mouse.X, -0.5, 0.5), FMath::Clamp(Mouse.Y, -0.5, 0.5)) - Look) * 0.03;
				auto Box = [&](const FSlateBrush* B, const FVector2D& Center, const FVector2D& Sz, const FLinearColor& C)
				{
					FSlateDrawElement::MakeBox(Out, Layer++, Geo.ToPaintGeometry(FVector2f(Sz), FSlateLayoutTransform(FVector2f(Center - Sz * 0.5))), B, ESlateDrawEffect::None, C);
				};
				// Depth: how far a layer slides with the drift and the mouse.
				auto Slide = [&](float Depth) { return (FVector2D(FMath::Sin(T * 0.13f) * 16.f, FMath::Sin(T * 0.17f + 1.f) * 7.f) - Look * 46.f) * (Depth * S); };
				auto Full = [&](const TCHAR* Name, float Depth, float Zoom, float A) { Box(Img(Name), Mid + Slide(Depth), FVector2D(1920.f, 1080.f) * (S * Zoom), FLinearColor(A, A, A, 1.f)); };
				auto Mist = [&](float Speed, float Y, float H, float A, float Seed)
				{
					const float W = H * 1.9f, Off = FMath::Fmod(T * Speed + Seed * W, W);
					for (float X = -Off; X < Size.X; X += W) Box(Img(TEXT("T_UI_Mist")), FVector2D(X + W * 0.5f, Y), FVector2D(W + 1.f, H), FLinearColor(0.8f, 0.86f, 0.95f, A * In));
				};

				Box(&Solid, Mid, Size, FLinearColor(0.f, 0.f, 0.f, bScene ? 1.f : Veil * In));
				if (bScene)
				{
					Full(TEXT("T_Menu_Back"), 0.25f, 1.12f, In);
					const float Ray = 0.75f + 0.25f * FMath::Sin(T * 0.6f) * FMath::Sin(T * 0.23f);
					Box(Img(TEXT("T_Menu_Rays")), Mid + Slide(0.2f), FVector2D(2080.f, 1170.f) * S, FLinearColor(1.f, 0.97f, 0.9f, Ray * In));
					Full(TEXT("T_Menu_Far"), 0.5f, 1.06f, In);
					Mist(11.f * S, Size.Y * 0.62f, 820.f * S, 0.10f, 0.1f);
					Full(TEXT("T_Menu_Near"), 0.9f, 1.06f, In * 0.85f);
					Mist(24.f * S, Size.Y * 0.80f, 700.f * S, 0.10f, 0.55f);
					const float Breath = 1.f + 0.004f * FMath::Sin(T * 1.3f);
					Box(Img(TEXT("T_Menu_Hero")), Mid + FVector2D(-510.f * S, 14.f * S) + Slide(1.3f), FVector2D(900.f, 1080.f) * (S * 1.03f * Breath), FLinearColor(In, In, In, 1.f));
					Mist(40.f * S, Size.Y * 0.97f, 520.f * S, 0.12f, 0.3f);
					Box(Img(TEXT("T_Menu_Front")), Mid + Slide(2.f), FVector2D(1920.f, 1080.f) * (S * 1.14f), FLinearColor::White);
				}
				else
				{
					Mist(14.f * S, Size.Y * 0.55f, 1100.f * S, 0.035f, 0.2f);
					Mist(30.f * S, Size.Y * 0.85f, 700.f * S, 0.04f, 0.7f);
					Box(Img(TEXT("T_UI_Glow")), FVector2D(Mid.X, Size.Y * 0.06f), FVector2D(1700.f, 620.f) * S, FLinearColor(0.75f, 0.8f, 0.9f, 0.06f * In));
				}
				// Ash: pale motes rising, black flakes falling in front of the scene.
				for (int32 i = 0; i < (bScene ? 70 : 26); ++i)
				{
					const float R1 = FMath::Frac(i * 0.6180f + 0.13f), R2 = FMath::Frac(i * 0.7549f + 0.41f), R3 = FMath::Frac(i * 0.5698f + 0.77f);
					const bool bDark = bScene && i % 5 == 0;
					const float Life = FMath::Frac(R2 + T * (0.012f + 0.02f * R3) * (bDark ? 1.4f : 1.f));
					const float Y = bDark ? Life : 1.f - Life;
					const FVector2D P((FMath::Frac(R1 + 0.02f * FMath::Sin(T * 0.4f + i)) * 1.1f - 0.05f) * Size.X, (Y * 1.1f - 0.05f) * Size.Y);
					const float D = (bDark ? 10.f + 26.f * R3 : 4.f + 9.f * R3) * S;
					const float A = FMath::Sin(Life * PI) * (bDark ? 0.75f : 0.28f + 0.2f * FMath::Sin(T * 2.f + i)) * In;
					Box(Img(TEXT("T_UI_Glow")), P + Slide(bDark ? 2.2f : 0.8f + R3), FVector2D(D, D), bDark ? FLinearColor(0.f, 0.f, 0.f, A) : FLinearColor(1.f, 0.97f, 0.9f, A));
				}
				return Layer;
			}
		};
	}

	TSharedRef<SWidget> Backdrop(bool bScene, float Veil) { return SNew(SDrogBackdrop, bScene, Veil); }
}

#include "UI/ArenaCombatText.h"
#include "UI/DrogUI.h"
#include "Weapons/ArenaWeaponComponent.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FSlateBrush* WhiteBox()
	{
		return FCoreStyle::Get().GetBrush("GenericWhiteBox");
	}

	void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& C)
	{
		if (Size.X <= 0.f || Size.Y <= 0.f) return;
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), WhiteBox(), ESlateDrawEffect::None, C);
	}

	FSlateFontInfo Font(float Size)
	{
		FSlateFontInfo F = Drog::Font(FMath::RoundToInt(Size), Drog::EFace::Semi);
		F.OutlineSettings.OutlineSize = Size >= 14.f ? 2 : 1;
		F.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.95f);
		return F;
	}

	/** Text centred on a point. */
	void CenteredText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FVector2D& Center, const FString& Text,
		const FSlateFontInfo& F, const FLinearColor& C, float Scale = 1.f)
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2D Size = Measure->Measure(Text, F) * Scale;
		const FSlateLayoutTransform T(Scale, Center - Size * 0.5f);
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Size / Scale, T), Text, F, ESlateDrawEffect::None, C);
	}

	FLinearColor KindColor(EArenaDamageKind K)
	{
		switch (K)
		{
		case EArenaDamageKind::Crit:      return Drog::Color(Drog::ECat::Crit);
		case EArenaDamageKind::Fire:      return Drog::Color(Drog::ECat::Fire);
		case EArenaDamageKind::Frost:     return Drog::Color(Drog::ECat::Frost);
		case EArenaDamageKind::Energy:    return Drog::Color(Drog::ECat::Shard);
		case EArenaDamageKind::Explosive: return Drog::Color(Drog::ECat::Rate);
		case EArenaDamageKind::DoT:       return Drog::Color(Drog::ECat::Fire);
		case EArenaDamageKind::Execute:   return Drog::Color(Drog::ECat::Damage);
		default:                          return FLinearColor(0.95f, 0.95f, 0.95f);
		}
	}
}

void UArenaCombatTextWidget::AddNumber(AActor* Target, const FVector& Where, float Amount, EArenaDamageKind Kind)
{
	if (Amount < 0.5f && Kind != EArenaDamageKind::Execute) return;
	// Merge: damage-over-time ticks and same-frame hits (shotgun pellets) on one enemy add up into one number.
	const float MergeWindow = Kind == EArenaDamageKind::DoT ? 0.45f : 0.06f;
	for (FNumber& N : Numbers)
	{
		if (N.Target.Get() == Target && Target && N.Kind == Kind && N.Age < MergeWindow)
		{
			N.Amount += Amount;
			N.Age = FMath::Min(N.Age, 0.05f); // re-pop
			return;
		}
	}
	if (Numbers.Num() >= 60) Numbers.RemoveAt(0);
	FNumber N;
	N.Target = Target;
	N.World = Where;
	N.Amount = Amount;
	N.Kind = Kind;
	N.Jitter = FVector2D(FMath::FRandRange(-22.f, 22.f), FMath::FRandRange(-6.f, 6.f));
	N.Life = (Kind == EArenaDamageKind::Crit || Kind == EArenaDamageKind::Execute) ? 1.1f : 0.85f;
	Numbers.Add(N);
}

void UArenaCombatTextWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 i = Numbers.Num() - 1; i >= 0; --i)
	{
		Numbers[i].Age += InDeltaTime;
		if (Numbers[i].Age >= Numbers[i].Life) Numbers.RemoveAt(i);
	}
	const UArenaWeaponComponent* W = Weapons.Get();
	const UArenaWeaponComponent::FHudState H = W ? W->BuildHudState() : UArenaWeaponComponent::FHudState();
	MeterAlpha = FMath::FInterpConstantTo(MeterAlpha, H.bMeter ? 1.f : 0.f, InDeltaTime, H.bMeter ? 8.f : 2.5f);
	MeterShown = FMath::FInterpTo(MeterShown, H.MeterFrac, InDeltaTime, 18.f);
	FlashAge = H.Flash.IsEmpty() ? 99.f : H.FlashAge;
}

int32 UArenaCombatTextWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, G, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled) + 1;
	APlayerController* PC = GetOwningPlayer();
	if (!PC) return Layer;

	// ---------------------------------------------------------------- damage numbers
	for (const FNumber& N : Numbers)
	{
		FVector2D P;
		const FVector World = N.Target.IsValid() ? N.Target->GetActorLocation() + FVector(0, 0, 90.f) : N.World;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, World, P, false)) continue;
		const float T = N.Age / N.Life;
		const bool bBig = N.Kind == EArenaDamageKind::Crit || N.Kind == EArenaDamageKind::Execute;
		// Pop: 1.6x -> 1x in the first 0.12 s, drift up with ease-out, fade in the last 40 %.
		const float Pop = N.Age < 0.12f ? FMath::Lerp(1.6f, 1.f, N.Age / 0.12f) : 1.f;
		const float Rise = 46.f * (1.f - FMath::Square(1.f - T));
		const float Alpha = T < 0.6f ? 1.f : 1.f - (T - 0.6f) / 0.4f;
		FLinearColor C = KindColor(N.Kind);
		C.A = Alpha;
		const FString Text = N.Kind == EArenaDamageKind::Execute ? FString(TEXT("EXECUTE"))
			: FString::FromInt(FMath::RoundToInt(N.Amount)) + (bBig ? TEXT("!") : TEXT(""));
		CenteredText(Out, Layer + 2, G, P + N.Jitter + FVector2D(0.f, -Rise), Text, Font(bBig ? 28.f : 20.f), C, Pop);
	}

	// ---------------------------------------------------------------- weapon meter under the player
	const UArenaWeaponComponent* W = Weapons.Get();
	const APawn* Pawn = PC->GetPawn();
	if (W && Pawn && (MeterAlpha > 0.01f || FlashAge < 1.f))
	{
		const UArenaWeaponComponent::FHudState H = W->BuildHudState();
		FVector2D Feet;
		if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Pawn->GetActorLocation() - FVector(0, 0, 80.f), Feet, false))
		{
			const FVector2D Size(170.f, 6.f);
			const FVector2D TopLeft = Feet + FVector2D(-Size.X * 0.5f, 30.f);
			const float A = MeterAlpha;
			if (A > 0.01f)
			{
				// Frame, background, optional perfect-reload zone, fill, then the head marker.
				Box(Out, Layer, G, TopLeft - FVector2D(1, 1), Size + FVector2D(2, 2), FLinearColor(0.5f, 0.5f, 0.5f, 0.5f * A));
				Box(Out, Layer + 1, G, TopLeft, Size, FLinearColor(0.008f, 0.008f, 0.008f, 0.92f * A));
				if (H.ZoneEnd > H.ZoneStart)
				{
					Box(Out, Layer + 2, G, TopLeft + FVector2D(Size.X * H.ZoneStart, 0.f), FVector2D(Size.X * (H.ZoneEnd - H.ZoneStart), Size.Y),
						FLinearColor(1.f, 0.78f, 0.15f, 0.55f * A));
				}
				FLinearColor Fill = H.MeterColor;
				Fill.A = 0.95f * A;
				Box(Out, Layer + 3, G, TopLeft, FVector2D(Size.X * FMath::Clamp(MeterShown, 0.f, 1.f), Size.Y), Fill);
				Box(Out, Layer + 4, G, TopLeft + FVector2D(Size.X * FMath::Clamp(MeterShown, 0.f, 1.f) - 1.f, -2.f), FVector2D(2.f, Size.Y + 4.f),
					FLinearColor(1.f, 1.f, 1.f, A));
				if (!H.MeterLabel.IsEmpty())
				{
					CenteredText(Out, Layer + 5, G, TopLeft + FVector2D(Size.X * 0.5f, Size.Y + 12.f), H.MeterLabel, Font(14.f),
						FLinearColor(0.9f, 0.9f, 0.9f, A));
				}
			}
			// PERFECT / JAMMED / OVERHEATED flash: pops above the bar and fades.
			if (H.FlashAge < 1.f && !H.Flash.IsEmpty())
			{
				const float Fa = H.FlashAge;
				FLinearColor C = H.FlashColor;
				C.A = Fa < 0.7f ? 1.f : 1.f - (Fa - 0.7f) / 0.3f;
				const float Pop = Fa < 0.1f ? FMath::Lerp(1.5f, 1.f, Fa / 0.1f) : 1.f;
				CenteredText(Out, Layer + 6, G, TopLeft + FVector2D(Size.X * 0.5f, -14.f - 10.f * Fa), H.Flash, Font(20.f), C, Pop);
			}
		}
	}
	return Layer + 8;
}

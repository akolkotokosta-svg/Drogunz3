#include "ArenaEnemyBarsWidget.h"
#include "UI/DrogunzStyle.h"
#include "UI/DrogUI.h"
#include "Weapons/ArenaMonster.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/ProgressBar.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarShowAllBars(TEXT("Drogunz.ShowAllBars"), 0,
		TEXT("1 = show the health bar of every enemy (debug), 0 = only hurt enemies and elites"));

	float ReadNum(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	bool ReadBool(const UObject* Obj, FName Name)
	{
		const FBoolProperty* B = Obj ? CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr;
		return B ? B->GetPropertyValue_InContainer(Obj) : false;
	}

	UObject* ReadObj(const UObject* Obj, FName Name)
	{
		const FObjectPropertyBase* P = Obj ? CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr;
		return P ? P->GetObjectPropertyValue_InContainer(Obj) : nullptr;
	}

	/** Smooth fill + WoW-style lagging chunk: the white part waits a moment, then drains. */
	void StepBar(float Target, float Now, float Dt, float& Shown, float& Trail, float LastHitTime)
	{
		Shown = FMath::FInterpTo(Shown, Target, Dt, 18.f);
		if (Target > Trail)
		{
			Trail = Target; // healing: no chunk
		}
		else if (Now - LastHitTime > 0.35f)
		{
			Trail = FMath::FInterpConstantTo(Trail, Target, Dt, 0.9f);
		}
	}

	const FSlateBrush* White()
	{
		return FCoreStyle::Get().GetBrush("GenericWhiteBox");
	}

	void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		if (Size.X <= 0.f || Size.Y <= 0.f) return;
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), White(), ESlateDrawEffect::None, DrogunzStyle::Mono(Color));
	}
}

void UArenaEnemyBarsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnemyClass = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/BP_Enemy.BP_Enemy_C"));
	DirectorClass = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/Endless/BP_EndlessDirector.BP_EndlessDirector_C"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UArenaEnemyBarsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	DrawList.Reset();
	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayer();
	if (!World || !PC || !EnemyClass)
	{
		return;
	}

	DirectorCheck -= InDeltaTime;
	if (DirectorCheck <= 0.f)
	{
		DirectorCheck = 1.f;
		bEndless = DirectorClass && UGameplayStatics::GetActorOfClass(World, DirectorClass) != nullptr;
	}
	if (!bEndless)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	const float Dt = FMath::Min(InDeltaTime, 0.1f);
	const APawn* Player = PC->GetPawn();
	const FVector PlayerLoc = Player ? Player->GetActorLocation() : FVector::ZeroVector;

	struct FCandidate { AActor* Actor; float Dist; bool bElite; };
	TArray<FCandidate> Candidates;
	TSet<TWeakObjectPtr<AActor>> Seen;
	Boss = nullptr;

	for (TActorIterator<AActor> It(World, EnemyClass); It; ++It)
	{
		AActor* E = *It;
		if (!E || E->IsActorBeingDestroyed()) continue;
		if (ReadBool(E, TEXT("bIsBoss")))
		{
			Boss = E;
			continue;
		}
		Seen.Add(E);
		FBarState& S = States.FindOrAdd(E);
		const float HP = FMath::Max(0.f, ReadNum(E, TEXT("Health"), 0.f));
		float MaxHP = ReadNum(E, TEXT("MaxHP"), 0.f);
		if (S.LastHealth < 0.f)
		{
			S.LastHealth = HP; // first sight: no hit
		}
		MaxHP = FMath::Max3(MaxHP, HP, S.MaxHealth > 1.f ? S.MaxHealth : 1.f);
		S.MaxHealth = MaxHP;
		if (HP < S.LastHealth - 0.01f)
		{
			S.LastHitTime = Now;
		}
		S.LastHealth = HP;
		StepBar(HP / MaxHP, Now, Dt, S.Shown, S.Trail, S.LastHitTime);

		const bool bElite = ReadBool(E, TEXT("bElite"));
		const float Dist = FVector::Dist2D(PlayerLoc, E->GetActorLocation());
		const bool bRecentlyHit = Now - S.LastHitTime < ShowSeconds + FadeSeconds;
		const bool bWant = HP > 0.f && (bRecentlyHit || (bElite && Dist < EliteRange) || CVarShowAllBars.GetValueOnGameThread() != 0);
		const float TargetAlpha = !bWant ? 0.f
			: (bRecentlyHit && Now - S.LastHitTime > ShowSeconds && !bElite) ? 1.f - (Now - S.LastHitTime - ShowSeconds) / FadeSeconds
			: 1.f;
		S.Alpha = FMath::FInterpTo(S.Alpha, TargetAlpha, Dt, 14.f);
		if (S.Alpha > 0.02f)
		{
			Candidates.Add({ E, Dist, bElite });
		}
	}

	// Forget enemies that are gone.
	for (auto It = States.CreateIterator(); It; ++It)
	{
		if (!Seen.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}

	// Nearest first, capped.
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Dist < B.Dist; });
	for (int32 i = 0; i < Candidates.Num() && i < MaxBars; ++i)
	{
		AActor* E = Candidates[i].Actor;
		const FBarState& S = States[E];
		float Half = 90.f;
		if (const ACharacter* C = Cast<ACharacter>(E))
		{
			Half = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
		const FVector Head = E->GetActorLocation() + FVector(0.f, 0.f, Half + 45.f);
		FVector2D ScreenPos;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Head, ScreenPos, false))
		{
			continue;
		}
		FDrawBar Bar;
		Bar.Pos = ScreenPos;
		const bool bNest = E->GetClass()->GetName().Contains(TEXT("Nest"));
		Bar.Width = bNest ? 120.f : (Candidates[i].bElite ? 84.f : 64.f);
		Bar.Fill = S.Shown;
		Bar.Trail = S.Trail;
		Bar.Alpha = S.Alpha;
		Bar.bElite = Candidates[i].bElite;
		if (const UArenaWeaponComponent* W = Player ? Player->FindComponentByClass<UArenaWeaponComponent>() : nullptr)
		{
			const FArenaStatus St = W->StatusOf(E);
			auto Say = [&](bool b, const TCHAR* Text, const FLinearColor& C) { if (b && Bar.Status.IsEmpty()) { Bar.Status = Text; Bar.StatusColor = C; } };
			Say(St.bFrozen, TEXT("FROZEN"), FLinearColor(0.45f, 0.9f, 1.f));
			Say(St.bShocked, TEXT("SHOCKED"), FLinearColor(0.5f, 0.7f, 1.f));
			Say(St.bSlowed, TEXT("SLOWED"), FLinearColor(0.45f, 0.8f, 1.f));
			Say(St.bBurning, TEXT("BURNING"), FLinearColor(1.f, 0.4f, 0.06f));
			Say(St.bBleeding, TEXT("BLEEDING"), FLinearColor(1.f, 0.08f, 0.06f));
			Say(St.bMarked, TEXT("MARKED"), FLinearColor(1.f, 0.2f, 0.15f));
		}
		DrawList.Add(Bar);
	}

	UpdateBossBar(Now, Dt);
}

void UArenaEnemyBarsWidget::UpdateBossBar(float Now, float Dt)
{
	AActor* B = Boss.Get();
	if (!B)
	{
		bBossChunkVisible = false;
		BossState = FBarState();
		return;
	}
	const float HP = FMath::Max(0.f, ReadNum(B, TEXT("Health"), 0.f));
	const float MaxHP = FMath::Max(1.f, ReadNum(B, TEXT("MaxHP"), HP));
	if (BossState.LastHealth < 0.f) BossState.LastHealth = HP;
	if (HP < BossState.LastHealth - 0.01f) BossState.LastHitTime = Now;
	BossState.LastHealth = HP;
	StepBar(HP / MaxHP, Now, Dt, BossState.Shown, BossState.Trail, BossState.LastHitTime);

	if (!BossBarWidget.IsValid())
	{
		const APlayerController* PC = GetOwningPlayer();
		UObject* Hud = PC ? ReadObj(PC->GetPawn(), TEXT("HUD")) : nullptr;
		BossBarWidget = Cast<UProgressBar>(ReadObj(Hud, TEXT("BossBar")));
	}
	if (UProgressBar* Bar = BossBarWidget.Get())
	{
		Bar->SetPercent(BossState.Shown); // smooth fill (the Blueprint only updates it 4x a second)
	}
	bBossChunkVisible = false; // the HUD draws the boss bar itself
	BossChunkFrom = BossState.Shown;
	BossChunkTo = BossState.Trail;
}

int32 UArenaEnemyBarsWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, G, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled) + 1;

	const float H = 4.f;
	const FSlateFontInfo TagFont = Drog::Font(10.f, Drog::EFace::Semi, 160);

	for (const FDrawBar& B : DrawList)
	{
		const float A = B.Alpha;
		const float W = B.Width;
		const FVector2D TopLeft(B.Pos.X - W * 0.5f, B.Pos.Y - H * 0.5f);
		const float Frame = 1.f;
		// frame
		Box(Out, Layer, G, TopLeft - FVector2D(Frame), FVector2D(W + 2 * Frame, H + 2 * Frame),
			FLinearColor(0.f, 0.f, 0.f, 0.9f * A));
		// background
		Box(Out, Layer + 1, G, TopLeft, FVector2D(W, H), FLinearColor(0.05f, 0.02f, 0.02f, 0.85f * A));
		// damage chunk (lagging)
		if (B.Trail > B.Fill)
		{
			Box(Out, Layer + 2, G, TopLeft + FVector2D(W * B.Fill, 0.f), FVector2D(W * (B.Trail - B.Fill), H),
				FLinearColor(1.f, 0.93f, 0.8f, 0.95f * A));
		}
		// fill: red, brighter when low
		const FLinearColor Fill = FMath::Lerp(FLinearColor(1.f, 0.18f, 0.08f), FLinearColor(0.78f, 0.06f, 0.05f), B.Fill);
		Box(Out, Layer + 3, G, TopLeft, FVector2D(W * B.Fill, H), Fill * FLinearColor(1, 1, 1, A));
		// top highlight
		Box(Out, Layer + 4, G, TopLeft, FVector2D(W * B.Fill, 2.f), FLinearColor(1.f, 0.6f, 0.5f, 0.35f * A));
		if (!B.Status.IsEmpty())
		{
			FSlateDrawElement::MakeText(Out, Layer + 5, G.ToPaintGeometry(FVector2D(90.f, 16.f), FSlateLayoutTransform(TopLeft + FVector2D(W * 0.5f - B.Status.Len() * 4.4f, 6.f))),
				B.Status, TagFont, ESlateDrawEffect::None, B.StatusColor * FLinearColor(1.f, 1.f, 1.f, A));
		}
		if (B.bElite)
		{
			const FLinearColor EliteGold = Drog::Color(Drog::ECat::Gold) * FLinearColor(1.f, 1.f, 1.f, A);
			const FVector2D Gem(12.f, 12.f);
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FSlateDrawElement::MakeBox(Out, Layer + 5, G.ToPaintGeometry(Gem, FSlateLayoutTransform(TopLeft + FVector2D(Side * W, H * 0.5f) - Gem * 0.5f)),
					Drog::Img(TEXT("T_Icon_Shard")), ESlateDrawEffect::None, EliteGold);
			}
			FSlateDrawElement::MakeText(Out, Layer + 5,
				G.ToPaintGeometry(FVector2D(80.f, 16.f), FSlateLayoutTransform(TopLeft + FVector2D(W * 0.5f - 24.f, -19.f))),
				FString(TEXT("ELITE")), TagFont, ESlateDrawEffect::None, EliteGold);
		}
	}

	// Boss bar damage chunk, drawn over WBP_HUD's BossBar.
	if (bBossChunkVisible)
	{
		if (const UProgressBar* Bar = BossBarWidget.Get())
		{
			const FGeometry& BG = Bar->GetCachedGeometry();
			const FVector2D Size = BG.GetLocalSize();
			const FVector2D Local = G.AbsoluteToLocal(BG.LocalToAbsolute(FVector2D::ZeroVector));
			const float Scale = G.GetAccumulatedLayoutTransform().GetScale() > 0.f
				? BG.GetAccumulatedLayoutTransform().GetScale() / G.GetAccumulatedLayoutTransform().GetScale() : 1.f;
			const FVector2D LocalSize = Size * Scale;
			if (Bar->IsVisible() && LocalSize.X > 1.f)
			{
				Box(Out, Layer + 6, G, Local + FVector2D(LocalSize.X * BossChunkFrom, 0.f),
					FVector2D(LocalSize.X * (BossChunkTo - BossChunkFrom), LocalSize.Y), FLinearColor(1.f, 0.93f, 0.8f, 0.9f));
			}
		}
	}
	return Layer + 7;
}

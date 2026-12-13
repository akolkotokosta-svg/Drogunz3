// Graphics settings (2026-12-06): OPTIONS in the main and pause menus: a panel of "< value >" rows.
// Plain Slate, so no widget asset is needed. The arrows only choose;
// APPLY puts the choices to work and saves them (UGameUserSettings), BACK forgets what was not applied.
// Drogunz.Graphics opens / closes the panel anywhere, also during a run.
#include "CoreMinimal.h"
#include "UI/ArenaComicWidget.h"
#include "UI/ArenaHubWidgets.h"
#include "UI/DrogUI.h"

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CoreDelegates.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TSharedPtr<SWidget> GfxPanel;
	bool bGfxOpen = false;
	bool bGfxFps = false;     // shown now
	bool bGfxFpsWant = false; // chosen in the panel
	TArray<FString> GfxSaved; // value of every row as applied
	double GfxAppliedAt = -100.0;

	UGameUserSettings* Gfx() { return GEngine ? GEngine->GetGameUserSettings() : nullptr; }

	UGameViewportClient* GfxViewport(UWorld*& OutWorld)
	{
		OutWorld = nullptr;
		if (!GEngine) return nullptr;
		for (const FWorldContext& C : GEngine->GetWorldContexts())
		{
			if ((C.WorldType == EWorldType::PIE || C.WorldType == EWorldType::Game) && C.World() && C.GameViewport)
			{
				OutWorld = C.World();
				return C.GameViewport;
			}
		}
		return nullptr;
	}

	void GfxSave()
	{
		if (UGameUserSettings* S = Gfx())
		{
			S->ApplySettings(false);
			S->ConfirmVideoMode();
			S->SaveSettings();
		}
	}

	FString GfxQuality(int32 Level)
	{
		static const TCHAR* Names[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC"), TEXT("CINEMATIC") };
		return Level >= 0 && Level < 5 ? Names[Level] : TEXT("CUSTOM");
	}

	/** Index of the nearest option, stepped by Dir with wrap-around. */
	template <class T>
	T GfxNext(const TArray<T>& Options, T Current, int32 Dir)
	{
		int32 Best = 0;
		for (int32 i = 1; i < Options.Num(); ++i)
		{
			if (FMath::Abs(float(Options[i] - Current)) < FMath::Abs(float(Options[Best] - Current))) Best = i;
		}
		return Options[(Best + Dir + Options.Num()) % Options.Num()];
	}

	struct FGfxRow
	{
		FString Label;
		TFunction<FString(UGameUserSettings*)> Get;
		TFunction<void(UGameUserSettings*, int32)> Step;
	};

	FGfxRow GfxQualityRow(const TCHAR* Label, int32 (UGameUserSettings::*Get)() const, void (UGameUserSettings::*Set)(int32))
	{
		return { Label,
			[Get](UGameUserSettings* S) { return GfxQuality((S->*Get)()); },
			[Get, Set](UGameUserSettings* S, int32 D) { (S->*Set)((FMath::Clamp((S->*Get)(), 0, 3) + D + 4) % 4); } };
	}

	TArray<FGfxRow> GfxRows()
	{
		TArray<FGfxRow> R;
		R.Add({ TEXT("QUALITY PRESET"),
			[](UGameUserSettings* S) { return GfxQuality(S->GetOverallScalabilityLevel()); },
			[](UGameUserSettings* S, int32 D)
			{
				const float Scale = S->GetResolutionScaleNormalized(); // the preset must not touch the render scale row
				const int32 Now = S->GetOverallScalabilityLevel();
				S->SetOverallScalabilityLevel(Now < 0 ? (D > 0 ? 3 : 0) : (FMath::Min(Now, 3) + D + 4) % 4);
				S->SetResolutionScaleNormalized(Scale);
			} });
		R.Add({ TEXT("WINDOW"),
			[](UGameUserSettings* S)
			{
				const EWindowMode::Type M = S->GetFullscreenMode();
				return FString(M == EWindowMode::Fullscreen ? TEXT("FULLSCREEN") : M == EWindowMode::WindowedFullscreen ? TEXT("BORDERLESS") : TEXT("WINDOWED"));
			},
			[](UGameUserSettings* S, int32 D) { S->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(((int32)S->GetFullscreenMode() + D + 3) % 3)); } });
		R.Add({ TEXT("RESOLUTION"),
			[](UGameUserSettings* S) { const FIntPoint P = S->GetScreenResolution(); return FString::Printf(TEXT("%d x %d"), P.X, P.Y); },
			[](UGameUserSettings* S, int32 D)
			{
				TArray<FIntPoint> L;
				UKismetSystemLibrary::GetSupportedFullscreenResolutions(L);
				if (L.Num() == 0) return;
				const int32 i = L.IndexOfByKey(S->GetScreenResolution());
				S->SetScreenResolution(i == INDEX_NONE ? L.Last() : L[(i + D + L.Num()) % L.Num()]);
			} });
		R.Add({ TEXT("RENDER SCALE"),
			[](UGameUserSettings* S)
			{
				float N, V, Min, Max;
				S->GetResolutionScaleInformationEx(N, V, Min, Max);
				return V <= 0.f ? FString(TEXT("AUTO")) : FString::Printf(TEXT("%d %%"), FMath::RoundToInt(V));
			},
			[](UGameUserSettings* S, int32 D)
			{
				float N, V, Min, Max;
				S->GetResolutionScaleInformationEx(N, V, Min, Max);
				S->SetResolutionScaleValueEx(GfxNext<float>({ 50.f, 60.f, 67.f, 75.f, 85.f, 100.f }, V <= 0.f ? 67.f : V, D));
			} });
		R.Add({ TEXT("FPS LIMIT"),
			[](UGameUserSettings* S) { const float F = S->GetFrameRateLimit(); return F <= 0.f ? FString(TEXT("UNLIMITED")) : FString::FromInt(FMath::RoundToInt(F)); },
			[](UGameUserSettings* S, int32 D)
			{
				const float Now = S->GetFrameRateLimit();
				const float Next = GfxNext<float>({ 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 999.f }, Now <= 0.f ? 999.f : Now, D);
				S->SetFrameRateLimit(Next > 900.f ? 0.f : Next);
			} });
		R.Add({ TEXT("VSYNC"),
			[](UGameUserSettings* S) { return FString(S->IsVSyncEnabled() ? TEXT("ON") : TEXT("OFF")); },
			[](UGameUserSettings* S, int32) { S->SetVSyncEnabled(!S->IsVSyncEnabled()); } });
		R.Add(GfxQualityRow(TEXT("LIGHTING (GI)"), &UGameUserSettings::GetGlobalIlluminationQuality, &UGameUserSettings::SetGlobalIlluminationQuality));
		R.Add(GfxQualityRow(TEXT("REFLECTIONS"), &UGameUserSettings::GetReflectionQuality, &UGameUserSettings::SetReflectionQuality));
		R.Add(GfxQualityRow(TEXT("SHADOWS"), &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality));
		R.Add(GfxQualityRow(TEXT("EFFECTS"), &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality));
		R.Add(GfxQualityRow(TEXT("POST PROCESS"), &UGameUserSettings::GetPostProcessingQuality, &UGameUserSettings::SetPostProcessingQuality));
		R.Add(GfxQualityRow(TEXT("TEXTURES"), &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality));
		R.Add(GfxQualityRow(TEXT("ANTI-ALIASING"), &UGameUserSettings::GetAntiAliasingQuality, &UGameUserSettings::SetAntiAliasingQuality));
		R.Add(GfxQualityRow(TEXT("FOLIAGE"), &UGameUserSettings::GetFoliageQuality, &UGameUserSettings::SetFoliageQuality));
		R.Add({ TEXT("SHOW FPS"),
			[](UGameUserSettings*) { return FString(bGfxFpsWant ? TEXT("ON") : TEXT("OFF")); },
			[](UGameUserSettings*, int32) { bGfxFpsWant = !bGfxFpsWant; } });
		return R;
	}

	const TArray<FGfxRow>& GfxTable()
	{
		static const TArray<FGfxRow> R = GfxRows();
		return R;
	}

	FString GfxValue(int32 Row)
	{
		UGameUserSettings* S = Gfx();
		return S ? GfxTable()[Row].Get(S) : FString();
	}

	bool GfxChanged(int32 Row) { return GfxSaved.IsValidIndex(Row) && GfxSaved[Row] != GfxValue(Row); }

	bool GfxAnyChanged()
	{
		for (int32 i = 0; i < GfxTable().Num(); ++i) if (GfxChanged(i)) return true;
		return false;
	}

	void GfxRemember()
	{
		GfxSaved.Reset();
		for (int32 i = 0; i < GfxTable().Num(); ++i) GfxSaved.Add(GfxValue(i));
	}

	void GfxApply()
	{
		GfxSave();
		UWorld* W = nullptr;
		if (UGameViewportClient* V = GfxViewport(W))
		{
			if (bGfxFps != bGfxFpsWant)
			{
				bGfxFps = bGfxFpsWant;
				V->ConsoleCommand(TEXT("stat fps"));
			}
		}
		GfxRemember();
		GfxAppliedAt = FPlatformTime::Seconds();
	}

	void GfxBack()
	{
		if (GfxAnyChanged())
		{
			if (UGameUserSettings* S = Gfx()) S->LoadSettings(true);
			bGfxFpsWant = bGfxFps;
		}
		bGfxOpen = false;
	}

	TSharedRef<SWidget> GfxArrow(const FString& Label, TFunction<void()> OnClick)
	{
		return SNew(SButton).ButtonStyle(&Drog::InvisibleButton()).IsFocusable(false).ContentPadding(FMargin(16.f, 2.f))
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[ Drog::Text(Label, 18.f, Drog::Soft, Drog::EFace::Semi) ];
	}

	TSharedRef<SWidget> GfxBuildPanel()
	{
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		GfxRemember();
		GfxAppliedAt = -100.0;
		for (int32 Index = 0; Index < GfxTable().Num(); ++Index)
		{
			const FGfxRow& Row = GfxTable()[Index];
			auto Step = [Row](int32 D)
			{
				if (UGameUserSettings* S = Gfx())
				{
					Row.Step(S, D);
				}
			};
			List->AddSlot().AutoHeight().Padding(0.f, 3.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Drog::Text(Row.Label, 18.f, Drog::Soft, Drog::EFace::Regular, 50) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ GfxArrow(TEXT("<"), [Step]() { Step(-1); }) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(210.f).HAlign(HAlign_Center)
					[
						SNew(SOverlay) // gold while it waits for APPLY
						+ SOverlay::Slot().HAlign(HAlign_Center)[ Drog::Live([Index]() { return FText::FromString(GfxChanged(Index) ? FString() : GfxValue(Index)); }, 18.f, Drog::White, Drog::EFace::Semi) ]
						+ SOverlay::Slot().HAlign(HAlign_Center)[ Drog::Live([Index]() { return FText::FromString(GfxChanged(Index) ? GfxValue(Index) : FString()); }, 18.f, Drog::Color(Drog::ECat::Gold), Drog::EFace::Semi) ]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ GfxArrow(TEXT(">"), [Step]() { Step(1); }) ]
			];
		}
		return SNew(SOverlay)
			+ SOverlay::Slot()[ Drog::Backdrop(false, 0.93f) ]
			+ SOverlay::Slot()
			[
				Drog::Scaled(
					SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Drog::Text(TEXT("OPTIONS"), 48.f, Drog::White, Drog::EFace::Display, 120) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 22.f)[ Drog::Divider(620.f) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(SBox).WidthOverride(720.f)[ List ] ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 20.f, 0.f, 12.f)
						[
							Drog::Live([]()
							{
								return FText::FromString(GfxAnyChanged() ? TEXT("Changes are not applied yet. BACK throws them away.")
									: FPlatformTime::Seconds() - GfxAppliedAt < 4.0 ? TEXT("Settings applied and saved.") : TEXT(" "));
							}, 18.f, Drog::Color(Drog::ECat::Gold), Drog::EFace::Italic)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ Drog::Button(TEXT("APPLY"), 22.f, []() { GfxApply(); }, Drog::Color(Drog::ECat::Gold)) ]
							+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ Drog::Button(TEXT("BACK"), 22.f, []() { GfxBack(); }) ]
						]
					])
			];
	}

	/** Puts a widget on screen or takes it off; copes with the engine clearing the viewport on level changes. */
	void GfxShow(UGameViewportClient* V, TSharedPtr<SWidget>& W, bool bWant, TSharedRef<SWidget> (*Build)(), int32 Z)
	{
		const bool bOn = W.IsValid() && W->IsParentValid();
		if (bWant && !bOn)
		{
			W = Build();
			V->AddViewportWidgetContent(W.ToSharedRef(), Z);
		}
		else if (!bWant && W.IsValid())
		{
			V->RemoveViewportWidgetContent(W.ToSharedRef());
			W.Reset();
		}
	}

	bool GfxTick(float)
	{
		UWorld* World = nullptr;
		UGameViewportClient* V = GfxViewport(World);
		if (!V)
		{
			GfxPanel.Reset();
			return true;
		}
		static TWeakObjectPtr<UWorld> LastWorld;
		if (LastWorld.Get() != World)
		{
			LastWorld = World;
			if (GfxPanel.IsValid()) { V->RemoveViewportWidgetContent(GfxPanel.ToSharedRef()); GfxPanel.Reset(); }
		}
		GfxShow(V, GfxPanel, bGfxOpen, &GfxBuildPanel, 300);
		return true;
	}

	struct FGfxStarter
	{
		FGfxStarter()
		{
			FCoreDelegates::OnPostEngineInit.AddLambda([]() { FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&GfxTick)); });
		}
	} GfxStarter;

	FAutoConsoleCommand GfxCmd(TEXT("Drogunz.Graphics"), TEXT("Open or close the graphics settings."),
		FConsoleCommandDelegate::CreateLambda([]() { if (bGfxOpen) GfxBack(); else bGfxOpen = true; }));
}

namespace DrogGraphics
{
	void Open() { bGfxOpen = true; }
	bool IsOpen() { return bGfxOpen; }
}

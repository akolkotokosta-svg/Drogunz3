#include "ArenaFirstRunSubsystem.h"
#include "MCP_Test.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* FirstRunSection = TEXT("/Script/MCP_Test.ArenaFirstRun");
	const TCHAR* FirstRunKey = TEXT("bConfigured");
	constexpr float DefaultFrameRateLimit = 120.f;
}

void UArenaFirstRunSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (GIsEditor || !GEngine)
	{
		return; // only packaged builds; keep the editor's own settings
	}
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	if (!Settings)
	{
		return;
	}

	bool bConfigured = false;
	GConfig->GetBool(FirstRunSection, FirstRunKey, bConfigured, GGameUserSettingsIni);
	if (!bConfigured)
	{
		// Picks Low..Epic scalability from a quick CPU/GPU test on this machine.
		Settings->RunHardwareBenchmark();
		Settings->ApplyHardwareBenchmarkResults();
		Settings->SetFrameRateLimit(DefaultFrameRateLimit);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
		GConfig->SetBool(FirstRunSection, FirstRunKey, true, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		UE_LOG(LogArenaWeapons, Log, TEXT("First run: benchmark scalability %d, frame cap %.0f"),
			Settings->GetOverallScalabilityLevel(), DefaultFrameRateLimit);
	}
	else if (Settings->GetFrameRateLimit() <= 0.f)
	{
		// Never run uncapped.
		Settings->SetFrameRateLimit(DefaultFrameRateLimit);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
}

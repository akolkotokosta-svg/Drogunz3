// First launch on a new PC: detect sensible graphics settings (hardware benchmark) and cap the
// frame rate, so the game doesn't start on maximum quality or pin the CPU/GPU at 100 % in menus.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ArenaFirstRunSubsystem.generated.h"

UCLASS()
class MCP_TEST_API UArenaFirstRunSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
};

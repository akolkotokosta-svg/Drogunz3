// Drogunz profile: everything that persists between Endless runs, apart from Shards and the
// shop levels, which still live in BP_ArenaSave until stage 4 of the progression overhaul.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ArenaProfileSave.generated.h"

/** One finished Endless run (shown in Run History). */
USTRUCT(BlueprintType)
struct FArenaRunRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, SaveGame) FDateTime When;
	/** "Died" or "Quit". */
	UPROPERTY(BlueprintReadOnly, SaveGame) FString EndReason;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 Floor = 1;
	/** Rooms entered in total (Endless Depth + 1). */
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 Rooms = 1;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 Wave = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) float Seconds = 0.f;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 EliteKills = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 BossKills = 0;
	/** All shards earned this run, milestone and floor bonuses included. */
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 Shards = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 BonusShards = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) FString StartWeapon;
	UPROPERTY(BlueprintReadOnly, SaveGame) FString EndWeapons;
	UPROPERTY(BlueprintReadOnly, SaveGame) TArray<FString> NewRecords;
	UPROPERTY(BlueprintReadOnly, SaveGame) TArray<FString> Milestones;
};

/** Personal records and lifetime totals. */
USTRUCT(BlueprintType)
struct FArenaRecords
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, SaveGame) int32 BestFloor = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 BestRooms = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 MostKills = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) float LongestRun = 0.f;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 MostShards = 0;

	UPROPERTY(BlueprintReadOnly, SaveGame) int32 TotalRuns = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 TotalKills = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 TotalEliteKills = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 TotalBossKills = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 TotalShardsEarned = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) float TotalSeconds = 0.f;

	/** Imported once from BP_ArenaSave (the old main-menu records line). */
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 LegacyBestWave = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) int32 LegacyWins = 0;
	UPROPERTY(BlueprintReadOnly, SaveGame) float LegacyBestTime = 0.f;
};

UCLASS()
class MCP_TEST_API UArenaProfileSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame) int32 Version = 1;
	UPROPERTY(SaveGame) bool bImportedLegacy = false;
	UPROPERTY(SaveGame) FArenaRecords Records;
	/** Claimed one-time milestones (ids). */
	UPROPERTY(SaveGame) TArray<FName> Milestones;
	/** Newest first, capped. */
	UPROPERTY(SaveGame) TArray<FArenaRunRecord> History;

	/** Weapons that can be picked as the starting weapon (EArenaWeapon names). */
	UPROPERTY(SaveGame) TArray<FName> UnlockedWeapons;
	/** Starting weapon for the next Endless run. */
	UPROPERTY(SaveGame) FName SelectedWeapon;

	/** Unlocked Endless levels besides FACILITY (e.g. "Dunes"), and the one picked in the hub (2026-12-06). */
	UPROPERTY(SaveGame) TArray<FName> UnlockedLevels;
	UPROPERTY(SaveGame) FName SelectedLevel;

	/** Story comic chapters already shown, and chapters waiting for a calm moment (2026-12-06). */
	UPROPERTY(SaveGame) TArray<int32> StorySeen;
	UPROPERTY(SaveGame) TArray<int32> StoryPending;

	// Stage 4: starting upgrades (level per EArenaStartUpgrade), the 3 equipped ones, and bought boosts.
	UPROPERTY(SaveGame) bool bImportedUpgrades = false;
	UPROPERTY(SaveGame) TArray<int32> UpgradeLevels;
	UPROPERTY(SaveGame) TArray<int32> EquippedUpgrades;
	UPROPERTY(SaveGame) TArray<int32> BoostsReady;

	/** Permanent Shard Shop perks owned (EArenaPerk indices, 2026-12-06). */
	UPROPERTY(BlueprintReadOnly, SaveGame) TArray<int32> PerksOwned;
};

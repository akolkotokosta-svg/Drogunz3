// Drogunz progression (stage 1): tracks every Endless run, awards floor and milestone Shards,
// keeps run history and personal records in the profile save, and builds the end-of-run summary.
//
// It watches the game instead of being called from Blueprints: a run starts when a
// BP_EndlessDirector exists, kills are counted when a BP_Enemy is destroyed with Health <= 0,
// and the run ends when the player's bDead turns true (or the level closes). The 3-room Arena
// mode has no director and is ignored.
//
// Shards still go through BP_ArenaGameInstance.AddShards (instant, saved, HUD updated).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "ArenaProfileSave.h"
#include "Weapons/ArenaWeaponTypes.h"
#include "ArenaUpgradeTypes.h"
#include "ArenaMilestones.h"
#include "ArenaProgressionSubsystem.generated.h"

/** A one-time milestone, for the hub UI. */
USTRUCT(BlueprintType)
struct FArenaMilestoneInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName Id;
	UPROPERTY(BlueprintReadOnly) FString Text;
	UPROPERTY(BlueprintReadOnly) int32 Shards = 0;
	UPROPERTY(BlueprintReadOnly) bool bClaimed = false;
};

/** A weapon as the Armory / Loadout screens show it. */
USTRUCT(BlueprintType)
struct FArenaWeaponUnlockInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EArenaWeapon Weapon = EArenaWeapon::Pistol;
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) FString Description;
	UPROPERTY(BlueprintReadOnly) FString Strength;
	UPROPERTY(BlueprintReadOnly) FString Weakness;
	UPROPERTY(BlueprintReadOnly) FString Reload;
	UPROPERTY(BlueprintReadOnly) FString GigaName;
	UPROPERTY(BlueprintReadOnly) bool bUnlocked = false;
	UPROPERTY(BlueprintReadOnly) bool bSelected = false;
	/** Shard price, or 0 when it unlocks through a milestone (or is free). */
	UPROPERTY(BlueprintReadOnly) int32 Cost = 0;
	/** "Free", "120 shards" or the milestone text. */
	UPROPERTY(BlueprintReadOnly) FString Requirement;
};

enum class EArenaWear : uint8;

UCLASS()
class MCP_TEST_API UArenaProgressionSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bReady; }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional; }
	virtual UWorld* GetTickableGameObjectWorld() const override;

	// ---- Blueprint API (hub UI, death screen) ----
	/** Multi-line summary of the last finished run (finishes the current run first if needed). */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Progression")
	FString GetRunSummaryText();

	UFUNCTION(BlueprintPure, Category = "Drogunz|Progression")
	FArenaRecords GetRecords() const;

	UFUNCTION(BlueprintPure, Category = "Drogunz|Progression")
	TArray<FArenaRunRecord> GetRunHistory() const;

	UFUNCTION(BlueprintPure, Category = "Drogunz|Progression")
	TArray<FArenaMilestoneInfo> GetMilestones() const;

	/** Current Shards (from BP_ArenaSave). */
	UFUNCTION(BlueprintPure, Category = "Drogunz|Progression")
	int32 GetShards() const;

	UFUNCTION(BlueprintPure, Category = "Drogunz|Progression")
	bool IsRunActive() const { return bRunActive; }

	// ---- Weapon unlocks & starting weapon (stage 3) ----
	UFUNCTION(BlueprintPure, Category = "Drogunz|Weapons")
	TArray<FArenaWeaponUnlockInfo> GetWeaponUnlocks() const;

	UFUNCTION(BlueprintPure, Category = "Drogunz|Weapons")
	bool IsWeaponUnlocked(EArenaWeapon Weapon) const;

	/** Spends Shards on a shop weapon. False if locked by a milestone, already owned or too expensive. */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Weapons")
	bool TryUnlockWeapon(EArenaWeapon Weapon);

	/** Picks the starting weapon for the next Endless run (must be unlocked). */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Weapons")
	bool SelectStartingWeapon(EArenaWeapon Weapon);

	UFUNCTION(BlueprintPure, Category = "Drogunz|Weapons")
	EArenaWeapon GetSelectedWeapon() const;

	// ---- Starting upgrades & Shard Shop boosts (stage 4) ----
	static constexpr int32 MaxEquipped = 3;

	UFUNCTION(BlueprintPure, Category = "Drogunz|Upgrades")
	TArray<FArenaUpgradeInfo> GetUpgrades() const;

	/** Buys the next level (level 1 = you own it). */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Upgrades")
	bool TryBuyUpgradeLevel(EArenaStartUpgrade Upgrade);

	/** Equips (if a slot is free) or unequips an owned upgrade. Returns 1 equipped, 2 unequipped, 0 refused. */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Upgrades")
	int32 ToggleEquipUpgrade(EArenaStartUpgrade Upgrade);

	UFUNCTION(BlueprintPure, Category = "Drogunz|Upgrades")
	TArray<FArenaBoostInfo> GetBoosts() const;

	UFUNCTION(BlueprintCallable, Category = "Drogunz|Upgrades")
	bool TryBuyBoost(EArenaBoost Boost);

	// ---- Story cutscenes (2026-12-06, see UI/ArenaComicWidget.h) ----
	bool IsStorySeen(int32 Chapter) const;
	void MarkStorySeen(int32 Chapter);
	/** Queues a chapter for the next calm moment (results screen, hub). */
	void QueueStory(int32 Chapter);
	/** Next queued chapter that has not been seen, or 0. */
	int32 PopStory();
	/** Runs in the history that ended in death. */
	int32 CountDeaths() const;
	void ResetStory();

	// ---- Levels (2026-12-06): FACILITY (Endless_Main) and DUNES (Desert_Main) ----
	static const FName LevelFacility;
	static const FName LevelDunes;
	static constexpr int32 DunesCost = 400;
	/** THE DUNES is work in progress: closed for everyone, whatever the save says. True opens it again. */
	static constexpr bool bDunesOpen = false;

	UFUNCTION(BlueprintPure, Category = "Drogunz|Levels")
	bool IsLevelUnlocked(FName Level) const;

	/** Buys a level with shards. True if it is (now) unlocked. */
	UFUNCTION(BlueprintCallable, Category = "Drogunz|Levels")
	bool TryUnlockLevel(FName Level);

	UFUNCTION(BlueprintCallable, Category = "Drogunz|Levels")
	bool SelectLevel(FName Level);

	UFUNCTION(BlueprintPure, Category = "Drogunz|Levels")
	FName GetSelectedLevel() const;

	/** Map to open for a level ("Endless_Main" / "Desert_Main"). */
	static FName LevelMap(FName Level);
	static FString LevelDisplayName(FName Level);
	/** Unlock without paying (milestone, dev command). */
	void GrantLevel(FName Level, bool bAnnounce);

	// ---- Milestones, ranks and what they unlock (2026-12-07, ArenaMilestones.h) ----
	void CountStat(EArenaStat Stat, double N, bool bMax);
	/** How far a track is: lifetime total or best run, the current run included. */
	double TrackValue(const FArenaTrack& T) const;
	bool IsClaimed(FName Id) const;
	bool IsNewMilestone(FName Id) const;
	int32 CountNewMilestones() const;
	void ClearNewMilestones();
	int32 CountClaimed() const;
	int32 GetRank() const;
	/** The goal that still has to be reached, empty when unlocked. */
	FString LockText(EArenaUnlock Kind, int32 Index) const;
	static FString ItemName(EArenaUnlock Kind, int32 Index);
	// ---- Cosmetics (ArenaCosmetics.h) ----
	FName Equipped(EArenaWear W) const;
	void Equip(EArenaWear W, FName Id);
	/** Effect step shown on a weapon: 0 none .. 3, never more than unlocked. */
	int32 GunStyle(EArenaWeapon W) const;
	void SetGunStyle(EArenaWeapon W, int32 Step);
	int32 SlotCount() const;
	int32 UpgradeCap() const;
	int32 GrowthCap() const;

	// ---- Permanent perks (Shard Shop, 2026-12-06) ----
	UFUNCTION(BlueprintPure, Category = "Drogunz|Upgrades")
	TArray<FArenaPerkInfo> GetPerks() const;

	UFUNCTION(BlueprintCallable, Category = "Drogunz|Upgrades")
	bool TryBuyPerk(EArenaPerk Perk);

	bool HasPerk(EArenaPerk Perk) const;

	// ---- Legacy (no limit) and shards spent inside a run (2026-12-07) ----
	int32 LegacyLevel(EArenaLegacy L) const;
	FArenaLegacyInfo GetLegacy(EArenaLegacy L) const;
	bool TryBuyLegacy(EArenaLegacy L);
	/** Pays with shards during a run (card and armory rerolls) and refreshes the HUD. */
	static bool SpendInRun(const UObject* Context, int32 Amount);
	bool IsWeaponMastered(EArenaWeapon Weapon) const;

	// Debug
	// ---- Stage 5: Tab overlay and results screen ----
	/** Floor, room, wave, time, kills and shards of the run in progress. */
	FString GetRunStatusText() const;
	/** Equipped starting upgrades with their value right now (growth included), and this run's boosts. */
	FString GetRunUpgradesText() const;
	/** The run that just ended (for the results screen). False when there is none. */
	UFUNCTION(BlueprintPure, Category = "Drogunz|Progression")
	bool GetLastRun(FArenaRunRecord& OutRun) const;

	FString DebugDescribe() const;
	FString DebugDescribeWeapons() const;

private:
	// Milestones (ArenaMilestones.cpp)
	void LoadStats();
	void StoreStats();
	void FoldRunStats();
	/** Pays every milestone that is reached and not paid yet. Returns the shards. */
	int32 ClaimMilestones(bool bDuringRun);
	void GiveShards(int32 Amount);
	double StatTotal[(int32)EArenaStat::Count] = {};
	double StatBest[(int32)EArenaStat::Count] = {};
	double RunStat[(int32)EArenaStat::Count] = {};
	int32 RunStreak = 0;
	bool bRoomHurt = false;
	TArray<double> RecentKills;
	float ClaimTimer = 0.f;

	struct FWeaponUnlockDef
	{
		EArenaWeapon Weapon;
		int32 Cost;        // > 0: bought with Shards
		FName Milestone;   // set: unlocked by this milestone
	};
	static const TArray<FWeaponUnlockDef>& WeaponUnlockDefs();
	void CheckWeaponUnlocks(bool bAnnounce);
	/** Mastery 20 with a weapon unlocks the next starting weapon for good. */
	void CheckMasteredWeapons();
	bool SpendShards(int32 Amount);

	struct FUpgradeDef
	{
		FString Name;
		FString Desc;
		float PerLevel;   // value per bought level
		float PerFloor;   // growth per floor cleared in a run
		FString Unit;     // "max HP", "% damage", ...
		FName LegacyProp; // BP_ArenaSave field imported once
	};
	static const TArray<FUpgradeDef>& UpgradeDefs();
	int32 UpgradeCost(int32 CurrentLevel) const;
	static constexpr int32 MaxUpgradeLevel = 5;
	static constexpr int32 MaxGrowthSteps = 5;
	struct FBoostDef { FString Name; FString Desc; int32 Cost; };
	static const TArray<FBoostDef>& BoostDefs();
	static const TArray<FBoostDef>& PerkDefs();
	/** Boosts and perks for the weapon component (run start). */
	void ApplyRunMods(APawn* Pawn);
	FArenaRunMods BuildRunMods() const;
	/** Upgrades grew or something was unlocked mid-run. */
	void RefreshRunMods();
	void GiveStartCards(APawn* Pawn);
	int32 RevivesAllowed() const;

	void EnsureUpgradeData();
	float UpgradeValue(EArenaStartUpgrade U, int32 Steps) const;
	bool IsEquipped(EArenaStartUpgrade U) const;
	void ApplyUpgradeSteps(APawn* Pawn, int32 FromSteps, int32 ToSteps, bool bReset);
	bool TryRevive(APawn* Pawn);
	void PayEndOfRunBonus();

	// Run state for stage 4
	int32 RunGrowthSteps = 0;
	bool RunBoosts[(int32)EArenaBoost::Count] = {};
	int32 RevivesUsed = 0;
	bool bSecondWindUsed = false;
	bool bUpgradesApplied = false;

	void LoadProfile();
	void SaveProfile();
	void ImportLegacy();

	void StartRun(UWorld* World, AActor* Director);
	void FinishRun(const FString& Reason);
	void PollRun();
	void CheckMilestones();
	void AwardShards(int32 Amount, const FString& Why, const FLinearColor& Color);
	void Toast(const FString& Text, const FLinearColor& Color) const;
	int32 ReadRunShards() const;

	void OnActorSpawned(AActor* Actor);
	void TrackEnemy(AActor* Actor);
	UFUNCTION()
	void HandleEnemyDestroyed(AActor* Actor);
	void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	UPROPERTY()
	TObjectPtr<UArenaProfileSave> Profile;

	UPROPERTY()
	TSubclassOf<AActor> DirectorClass;

	UPROPERTY()
	TSubclassOf<AActor> EnemyClass;

	bool bReady = false;

	// Current run
	bool bRunActive = false;
	TWeakObjectPtr<UWorld> RunWorld;
	TWeakObjectPtr<AActor> RunDirector;
	FDelegateHandle SpawnHandle;
	FDelegateHandle CleanupHandle;
	FArenaRunRecord Run;
	int32 RunStartShards = 0;
	bool bHasLastRun = false;
	FArenaRunRecord LastRun;
};

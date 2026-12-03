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

	// Debug
	FString DebugDescribe() const;

private:
	struct FMilestoneDef
	{
		FName Id;
		FString Text;
		int32 Shards;
		enum class EKind : uint8 { Floor, RunKills, TotalKills, TotalBosses, RunMinutes, TotalRuns } Kind;
		int32 Value;
	};
	static const TArray<FMilestoneDef>& MilestoneDefs();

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

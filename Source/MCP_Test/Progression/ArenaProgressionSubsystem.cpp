#include "ArenaProgressionSubsystem.h"
#include "ArenaCosmetics.h"
#include "MCP_Test.h"
#include "UI/ArenaComicWidget.h"
#include "Audio/DrogunzAudio.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponData.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* ProfileSlot = TEXT("DrogunzProfile");
	const TCHAR* LegacySlot = TEXT("ArenaSave");
	constexpr int32 MaxHistory = 30;

	const FLinearColor ShardBlue(0.45f, 0.8f, 1.f);
	const FLinearColor RecordGold(1.f, 0.8f, 0.2f);

	// The game's Blueprints (player, enemies, director, game instance, save) are read by name.
	const FProperty* FindProp(const UObject* Obj, FName Name)
	{
		return Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
	}

	float GetNum(const UObject* Obj, FName Name, float Default = 0.f)
	{
		const FProperty* P = FindProp(Obj, Name);
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(P)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	void SetNum(UObject* Obj, FName Name, float Value)
	{
		FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (FDoubleProperty* D = CastField<FDoubleProperty>(P)) D->SetPropertyValue_InContainer(Obj, Value);
		else if (FFloatProperty* F = CastField<FFloatProperty>(P)) F->SetPropertyValue_InContainer(Obj, Value);
	}

	bool GetBool(const UObject* Obj, FName Name)
	{
		const FBoolProperty* B = CastField<FBoolProperty>(FindProp(Obj, Name));
		return B ? B->GetPropertyValue_InContainer(Obj) : false;
	}

	UObject* GetObj(const UObject* Obj, FName Name)
	{
		const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(FindProp(Obj, Name));
		return P ? P->GetObjectPropertyValue_InContainer(Obj) : nullptr;
	}

	/** Calls a Blueprint function whose only parameter is a number (int or float). */
	bool CallWithNumber(UObject* Obj, FName Function, double Value)
	{
		UFunction* Fn = Obj ? Obj->FindFunction(Function) : nullptr;
		if (!Fn) return false;
		uint8* Buffer = (uint8*)FMemory_Alloca(FMath::Max<int32>(Fn->ParmsSize, 1));
		FMemory::Memzero(Buffer, Fn->ParmsSize);
		for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_ReturnParm | CPF_OutParm)) continue;
			if (FIntProperty* I = CastField<FIntProperty>(*It)) { I->SetPropertyValue_InContainer(Buffer, (int32)Value); break; }
			if (FDoubleProperty* D = CastField<FDoubleProperty>(*It)) { D->SetPropertyValue_InContainer(Buffer, Value); break; }
			if (FFloatProperty* F = CastField<FFloatProperty>(*It)) { F->SetPropertyValue_InContainer(Buffer, (float)Value); break; }
		}
		Obj->ProcessEvent(Fn, Buffer);
		return true;
	}

	FString FormatTime(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::RoundToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}
}

// ============================================================================ lifecycle
void UArenaProgressionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	DirectorClass = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/Endless/BP_EndlessDirector.BP_EndlessDirector_C"));
	EnemyClass = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/BP_Enemy.BP_Enemy_C"));
	LoadProfile();
	CleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &UArenaProgressionSubsystem::OnWorldCleanup);
	bReady = true;
}

void UArenaProgressionSubsystem::Deinitialize()
{
	if (bRunActive)
	{
		FinishRun(TEXT("Quit"));
	}
	FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
	bReady = false;
	Super::Deinitialize();
}

TStatId UArenaProgressionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UArenaProgressionSubsystem, STATGROUP_Tickables);
}

UWorld* UArenaProgressionSubsystem::GetTickableGameObjectWorld() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}

// ============================================================================ save
void UArenaProgressionSubsystem::LoadProfile()
{
	if (UGameplayStatics::DoesSaveGameExist(ProfileSlot, 0))
	{
		Profile = Cast<UArenaProfileSave>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
	}
	if (!Profile)
	{
		Profile = Cast<UArenaProfileSave>(UGameplayStatics::CreateSaveGameObject(UArenaProfileSave::StaticClass()));
	}
	if (!Profile->bImportedLegacy)
	{
		ImportLegacy();
	}
	CheckWeaponUnlocks(false);
	EnsureUpgradeData();
	LoadStats();
}

void UArenaProgressionSubsystem::SaveProfile()
{
	if (Profile)
	{
		UGameplayStatics::SaveGameToSlot(Profile, ProfileSlot, 0);
	}
}

void UArenaProgressionSubsystem::ImportLegacy()
{
	// Shards and shop levels stay in BP_ArenaSave (the shop still uses it); only the records move.
	if (UGameplayStatics::DoesSaveGameExist(LegacySlot, 0))
	{
		if (USaveGame* Old = UGameplayStatics::LoadGameFromSlot(LegacySlot, 0))
		{
			Profile->Records.LegacyBestWave = (int32)GetNum(Old, TEXT("BestWave"));
			Profile->Records.LegacyWins = (int32)GetNum(Old, TEXT("Wins"));
			Profile->Records.LegacyBestTime = GetNum(Old, TEXT("BestTime"));
			UE_LOG(LogArenaWeapons, Log, TEXT("Progression: imported legacy records (best wave %d, wins %d)."),
				Profile->Records.LegacyBestWave, Profile->Records.LegacyWins);
		}
	}
	Profile->bImportedLegacy = true;
	SaveProfile();
}

int32 UArenaProgressionSubsystem::GetShards() const
{
	const UGameInstance* GI = GetGameInstance();
	if (const UObject* Save = GetObj(GI, TEXT("Save")))
	{
		return (int32)GetNum(Save, TEXT("Shards"));
	}
	if (UGameplayStatics::DoesSaveGameExist(LegacySlot, 0))
	{
		return (int32)GetNum(UGameplayStatics::LoadGameFromSlot(LegacySlot, 0), TEXT("Shards"));
	}
	return 0;
}

int32 UArenaProgressionSubsystem::ReadRunShards() const
{
	return (int32)GetNum(GetGameInstance(), TEXT("RunShards"));
}

// ============================================================================ run tracking
void UArenaProgressionSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || !World->IsGameWorld() || !DirectorClass)
	{
		return;
	}
	if (!bRunActive && World->GetFirstPlayerController() && (ClaimTimer -= DeltaTime) <= 0.f)
	{
		ClaimTimer = 0.5f;
		ClaimMilestones(false); // menus: shop goals, and old records that reach a new milestone
	}
	if (!bRunActive || RunWorld.Get() != World)
	{
		if (bRunActive)
		{
			FinishRun(TEXT("Quit"));
		}
		// One run per level load: after a death, wait for the next level (Retry / menu).
		if (!bRunActive && World == RunWorld.Get())
		{
			return;
		}
		if (AActor* Director = UGameplayStatics::GetActorOfClass(World, DirectorClass))
		{
			StartRun(World, Director);
		}
		return;
	}
	PollRun();
}

void UArenaProgressionSubsystem::StartRun(UWorld* World, AActor* Director)
{
	bRunActive = true;
	RunWorld = World;
	RunDirector = Director;
	Run = FArenaRunRecord();
	Run.When = FDateTime::Now();
	RunStartShards = ReadRunShards();
	Run.RankBefore = GetRank();

	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			if (const UArenaWeaponComponent* W = Pawn->FindComponentByClass<UArenaWeaponComponent>())
			{
				Run.StartWeapon = W->DescribeStartingWeapon();
			}
		}
	}

	// Stage 4: consume bought boosts and apply the equipped starting upgrades.
	EnsureUpgradeData();
	RunGrowthSteps = 0;
	RevivesUsed = 0;
	for (double& V : RunStat) V = 0.0;
	RunStreak = 0;
	bRoomHurt = false;
	RecentKills.Reset();
	bSecondWindUsed = false;
	bUpgradesApplied = false;
	for (int32 i = 0; i < (int32)EArenaBoost::Count; ++i)
	{
		RunBoosts[i] = Profile && Profile->BoostsReady.IsValidIndex(i) && Profile->BoostsReady[i] > 0;
		if (RunBoosts[i])
		{
			Profile->BoostsReady[i] = 0;
			CountStat(EArenaStat::BoostsUsed, 1.0, false);
		}
	}
	SaveProfile();
	if (APlayerController* PC0 = World->GetFirstPlayerController())
	{
		if (APawn* Pawn0 = PC0->GetPawn())
		{
			ApplyUpgradeSteps(Pawn0, 0, 0, true);
			if (UArenaWeaponComponent* W0 = Pawn0->FindComponentByClass<UArenaWeaponComponent>())
			{
				if (RunBoosts[(int32)EArenaBoost::Veteran]) W0->DebugSetLevel(2);
				if (RunBoosts[(int32)EArenaBoost::ArmoryReroll]) W0->AddArmoryRerolls(1);
			}
			ApplyRunMods(Pawn0); // Shard Shop boosts + permanent perks (2026-12-06)
		}
	}
	SpawnHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UArenaProgressionSubsystem::OnActorSpawned));
	if (EnemyClass)
	{
		for (TActorIterator<AActor> It(World, EnemyClass); It; ++It)
		{
			TrackEnemy(*It);
		}
	}
	UE_LOG(LogArenaWeapons, Log, TEXT("Progression: Endless run started."));
	UArenaComicWidget::OnRunStarted(World); // story intro / Zone 02 chapter
}

void UArenaProgressionSubsystem::OnActorSpawned(AActor* Actor)
{
	TrackEnemy(Actor);
}

void UArenaProgressionSubsystem::TrackEnemy(AActor* Actor)
{
	if (Actor && EnemyClass && Actor->IsA(EnemyClass))
	{
		Actor->OnDestroyed.AddUniqueDynamic(this, &UArenaProgressionSubsystem::HandleEnemyDestroyed);
		DrogunzAudio::EnemySpawned(Actor);
	}
}

void UArenaProgressionSubsystem::HandleEnemyDestroyed(AActor* Actor)
{
	if (!bRunActive || !Actor || Actor->GetWorld() != RunWorld.Get())
	{
		return;
	}
	if (GetNum(Actor, TEXT("Health"), 1.f) > 0.f)
	{
		return; // removed for another reason (level change, kill-Z), not killed
	}
	++Run.Kills;
	DrogunzAudio::EnemyKilled(Actor, GetBool(Actor, TEXT("bIsBoss")));
	if (GetBool(Actor, TEXT("bElite")))
	{
		++Run.EliteKills;
		if (HasPerk(EArenaPerk::EliteBounty))
		{
			const int32 Pay = Run.EliteKills % 2 == 0 ? 1 : 0;
			if (Pay > 0) GiveShards(Pay);
			Run.BonusShards += Pay;
		}
	}
	const double T = Actor->GetWorld()->GetTimeSeconds();
	RecentKills.RemoveAll([T](double K) { return T - K > 1.0; });
	RecentKills.Add(T);
	CountStat(EArenaStat::Multi, RecentKills.Num(), true);
	CountStat(EArenaStat::Streak, ++RunStreak, true);
	const APlayerController* KillerPC = Actor->GetWorld()->GetFirstPlayerController();
	if (const APawn* Killer = KillerPC ? KillerPC->GetPawn() : nullptr)
	{
		if (GetNum(Killer, TEXT("Health"), 100.f) < 0.3f * GetNum(Killer, TEXT("MaxHealth"), 100.f)) CountStat(EArenaStat::LowKills, 1.0, false);
	}
	if (GetBool(Actor, TEXT("bIsBoss")))
	{
		++Run.BossKills;
		// Floor-clear bonus for the boss room: 10 shards per floor number.
		AwardShards(10 * FMath::Max(1, Run.Floor), FString::Printf(TEXT("FLOOR %d CLEARED"), Run.Floor), ShardBlue);
		if (RunBoosts[(int32)EArenaBoost::BossBounty]) AwardShards(20, TEXT("BOSS BOUNTY"), ShardBlue);
	}
}

void UArenaProgressionSubsystem::PollRun()
{
	AActor* Director = RunDirector.Get();
	UWorld* World = RunWorld.Get();
	if (!Director || !World)
	{
		return;
	}
	const int32 Floor = FMath::Max(1, (int32)GetNum(Director, TEXT("Floor"), 1.f));
	const bool bNewFloor = Floor > Run.Floor;
	Run.Floor = Floor;
	const int32 OldRooms = Run.Rooms;
	Run.Rooms = FMath::Max(Run.Rooms, (int32)GetNum(Director, TEXT("Depth")) + 1);
	if (Run.Rooms > OldRooms)
	{
		if (!bRoomHurt && Run.Kills > 0) CountStat(EArenaStat::CleanRooms, 1.0, false);
		bRoomHurt = false;
	}
	Run.Wave = FMath::Max(Run.Wave, (int32)GetNum(Director, TEXT("Wave")));
	Run.Seconds = GetNum(Director, TEXT("RunTime"), Run.Seconds);
	// The player Blueprint's own BeginPlay can run after StartRun and reset HP / damage / fire rate to
	// their defaults, so the starting upgrades are applied again, cleanly, one second into the run.
	if (!bUpgradesApplied && Run.Seconds >= 1.f)
	{
		bUpgradesApplied = true;
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				ApplyUpgradeSteps(Pawn, 0, RunGrowthSteps, true);
				GiveStartCards(Pawn);
			}
		}
	}
	if (bNewFloor)
	{
		CheckMilestones();
		// Stage 4: equipped starting upgrades grow one step per floor cleared.
		const int32 Steps = FMath::Min(Floor - 1, GrowthCap());
		if (Steps > RunGrowthSteps && Profile && Profile->EquippedUpgrades.Num() > 0)
		{
			APlayerController* PCg = World->GetFirstPlayerController();
			if (APawn* Pg = PCg ? PCg->GetPawn() : nullptr)
			{
				ApplyUpgradeSteps(Pg, RunGrowthSteps, Steps, false);
				Toast(FString::Printf(TEXT("STARTING UPGRADES GROW  (%d / %d)"), Steps, GrowthCap()), FLinearColor(0.6f, 1.f, 0.5f));
			}
			RunGrowthSteps = Steps;
			RefreshRunMods();
		}
	}

	// Timed milestones, about once per second.
	static float Accum = 0.f;
	Accum += World->GetDeltaSeconds();
	if (Accum > 0.5f)
	{
		Accum = 0.f;
		CheckMilestones();
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
	{
		// SECOND WIND boost: the first time under 25 % HP, heal 40 %.
		if (RunBoosts[(int32)EArenaBoost::SecondWind] && !bSecondWindUsed && !GetBool(Pawn, TEXT("bDead")))
		{
			const float HP = GetNum(Pawn, TEXT("Health"), 100.f);
			const float MaxHP = FMath::Max(1.f, GetNum(Pawn, TEXT("MaxHealth"), 100.f));
			if (HP > 0.f && HP < MaxHP * 0.25f)
			{
				bSecondWindUsed = true;
				SetNum(Pawn, TEXT("Health"), FMath::Min(MaxHP, HP + MaxHP * 0.4f));
				Toast(TEXT("SECOND WIND"), FLinearColor(0.45f, 0.8f, 1.f));
			}
		}
		if (GetBool(Pawn, TEXT("bDead")) && !TryRevive(Pawn))
		{
			if (const UArenaWeaponComponent* W = Pawn->FindComponentByClass<UArenaWeaponComponent>())
			{
				Run.EndWeapons = W->DescribeLoadout();
			}
			FinishRun(TEXT("Died"));
		}
		else if (const UArenaWeaponComponent* W = Pawn->FindComponentByClass<UArenaWeaponComponent>())
		{
			Run.EndWeapons = W->DescribeLoadout();
		}
	}
}

void UArenaProgressionSubsystem::CheckMilestones()
{
	if (!Profile || !bRunActive)
	{
		return;
	}
	// DUNES unlocks for free the first time a run reaches floor 4 (or for shards in the hub).
	if (bDunesOpen && Run.Floor >= 4 && !IsLevelUnlocked(LevelDunes))
	{
		GrantLevel(LevelDunes, true);
	}
	RunStat[(int32)EArenaStat::Floor] = Run.Floor;
	RunStat[(int32)EArenaStat::Rooms] = Run.Rooms;
	RunStat[(int32)EArenaStat::Minutes] = Run.Seconds / 60.0;
	RunStat[(int32)EArenaStat::Kills] = Run.Kills;
	RunStat[(int32)EArenaStat::Elites] = Run.EliteKills;
	RunStat[(int32)EArenaStat::Bosses] = Run.BossKills;
	RunStat[(int32)EArenaStat::Shards] = FMath::Max(0, ReadRunShards() - RunStartShards);
	const UWorld* World = RunWorld.Get();
	if (World && World->GetMapName().Contains(TEXT("Desert"))) RunStat[(int32)EArenaStat::DunesFloor] = Run.Floor;
	if (const UArenaWeaponComponent* W = UArenaWeaponComponent::OfPlayer(World))
	{
		int32 Level = 0, Tier = 0;
		W->GetBestProgress(Level, Tier);
		CountStat(EArenaStat::Mastery, Level, true);
		CountStat(EArenaStat::GigaTier, Tier, true);
		if (Level >= ArenaWeaponData::MaxLevel) CheckMasteredWeapons();
	}
	ClaimMilestones(true);
}

void UArenaProgressionSubsystem::GiveShards(int32 Amount)
{
	CallWithNumber(GetGameInstance(), TEXT("AddShards"), Amount);
}

void UArenaProgressionSubsystem::AwardShards(int32 Amount, const FString& Why, const FLinearColor& Color)
{
	if (Amount <= 0) return;
	if (CallWithNumber(GetGameInstance(), TEXT("AddShards"), Amount))
	{
		Run.BonusShards += Amount;
		Toast(FString::Printf(TEXT("%s  +%d SHARDS"), *Why, Amount), Color);
	}
}

void UArenaProgressionSubsystem::Toast(const FString& Text, const FLinearColor& Color) const
{
	UWorld* World = RunWorld.Get();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (UArenaWeaponComponent* W = Pawn ? Pawn->FindComponentByClass<UArenaWeaponComponent>() : nullptr)
	{
		W->ShowToast(Text, Color);
	}
	UE_LOG(LogArenaWeapons, Log, TEXT("Progression: %s"), *Text);
}

void UArenaProgressionSubsystem::FinishRun(const FString& Reason)
{
	if (!bRunActive)
	{
		return;
	}
	CheckMilestones(); // everything up to the last second counts
	bRunActive = false; // RunWorld stays set, so the same level never starts a second run
	if (UWorld* World = RunWorld.Get())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}

	Run.EndReason = Reason;
	PayEndOfRunBonus(); // Shard Sense + Shard Rush
	Run.Shards = FMath::Max(0, ReadRunShards() - RunStartShards);

	// Runs that never really started (no kills, quit within 30 s) aren't recorded.
	if (Run.Seconds < 30.f && Run.Kills == 0)
	{
		LastRun = Run; // still show the death summary, just don't save it
		bHasLastRun = true;
		return;
	}

	FArenaRecords& R = Profile->Records;
	if (R.TotalRuns > 0) // no "new record" badges on the very first run
	{
		if (Run.Floor > R.BestFloor || (Run.Floor == R.BestFloor && Run.Rooms > R.BestRooms)) Run.NewRecords.Add(TEXT("Deepest run"));
		if (Run.Kills > R.MostKills) Run.NewRecords.Add(TEXT("Most kills"));
		if (Run.Seconds > R.LongestRun) Run.NewRecords.Add(TEXT("Longest run"));
		if (Run.Shards > R.MostShards) Run.NewRecords.Add(TEXT("Most shards"));
	}
	R.BestFloor = FMath::Max(R.BestFloor, Run.Floor);
	R.BestRooms = FMath::Max(R.BestRooms, Run.Rooms);
	R.MostKills = FMath::Max(R.MostKills, Run.Kills);
	R.LongestRun = FMath::Max(R.LongestRun, Run.Seconds);
	R.MostShards = FMath::Max(R.MostShards, Run.Shards);
	R.TotalRuns += 1;
	R.TotalKills += Run.Kills;
	R.TotalEliteKills += Run.EliteKills;
	R.TotalBossKills += Run.BossKills;
	R.TotalShardsEarned += Run.Shards;
	R.TotalSeconds += Run.Seconds;

	// Run-count and shard milestones are paid now; their shards still count for this run.
	RunStat[(int32)EArenaStat::Shards] = Run.Shards;
	RunStat[(int32)EArenaStat::Runs] = 1.0;
	if (Reason == TEXT("Died")) RunStat[(int32)EArenaStat::Deaths] = 1.0;
	Run.Cards = (int32)RunStat[(int32)EArenaStat::Cards];
	Run.BigHit = (int32)RunStat[(int32)EArenaStat::BigHit];
	Run.Damage = RunStat[(int32)EArenaStat::Damage];
	FoldRunStats();
	const int32 Paid = ClaimMilestones(true);
	Run.Shards += Paid;
	Run.RankAfter = GetRank();
	R.TotalShardsEarned += Paid;

	Profile->History.Insert(Run, 0);
	if (Profile->History.Num() > MaxHistory)
	{
		Profile->History.SetNum(MaxHistory);
	}
	SaveProfile();
	LastRun = Run;
	bHasLastRun = true;
	UE_LOG(LogArenaWeapons, Log, TEXT("Progression: run saved (%s, floor %d, %d kills, %d shards). Runs: %d."),
		*Reason, Run.Floor, Run.Kills, Run.Shards, R.TotalRuns);
}

void UArenaProgressionSubsystem::OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (bRunActive && World && World == RunWorld.Get())
	{
		FinishRun(TEXT("Quit"));
	}
}

// ============================================================================ Blueprint API
FString UArenaProgressionSubsystem::GetRunSummaryText()
{
	if (bRunActive)
	{
		FinishRun(TEXT("Died"));
	}
	if (!bHasLastRun)
	{
		return FString();
	}
	const FArenaRunRecord& R = LastRun;
	FString Out = FString::Printf(TEXT("\n\nFloor %d  -  room %d  -  wave %d  -  %s"), R.Floor, R.Rooms, R.Wave, *FormatTime(R.Seconds));
	Out += FString::Printf(TEXT("\n%d kills  (%d elite, %d boss)"), R.Kills, R.EliteKills, R.BossKills);
	Out += FString::Printf(TEXT("\n+%d SHARDS"), R.Shards);
	if (R.BonusShards > 0)
	{
		Out += FString::Printf(TEXT("  (%d from kills, %d from floors and milestones)"), FMath::Max(0, R.Shards - R.BonusShards), R.BonusShards);
	}
	Out += FString::Printf(TEXT("   -   total %d"), GetShards());
	if (R.Milestones.Num() > 0)
	{
		Out += TEXT("\nMilestones: ") + FString::Join(R.Milestones, TEXT(", "));
	}
	if (R.NewRecords.Num() > 0)
	{
		Out += TEXT("\nNEW RECORD: ") + FString::Join(R.NewRecords, TEXT(", "));
	}
	else if (Profile)
	{
		Out += FString::Printf(TEXT("\nBest: floor %d, room %d"), Profile->Records.BestFloor, Profile->Records.BestRooms);
	}
	// Next goal, so a lost run still points somewhere.
	const FArenaTrackTier* Next = nullptr;
	double BestFraction = -1.0;
	for (const FArenaTrack& T : ArenaMilestones::Tracks())
	{
		for (const FArenaTrackTier& M : T.Tiers)
		{
			if (IsClaimed(M.Id)) continue;
			const double Fraction = TrackValue(T) / FMath::Max(1.0, M.Value);
			if (Fraction > BestFraction)
			{
				BestFraction = Fraction;
				Next = &M;
			}
			break;
		}
	}
	if (Next) Out += FString::Printf(TEXT("\nClosest milestone: %s  (+%d)"), *Next->Text, Next->Shards);
	return Out;
}

FArenaRecords UArenaProgressionSubsystem::GetRecords() const
{
	return Profile ? Profile->Records : FArenaRecords();
}

TArray<FArenaRunRecord> UArenaProgressionSubsystem::GetRunHistory() const
{
	return Profile ? Profile->History : TArray<FArenaRunRecord>();
}

TArray<FArenaMilestoneInfo> UArenaProgressionSubsystem::GetMilestones() const
{
	TArray<FArenaMilestoneInfo> Out;
	for (const FArenaTrack& T : ArenaMilestones::Tracks()) for (const FArenaTrackTier& M : T.Tiers)
	{
		FArenaMilestoneInfo I;
		I.Id = M.Id;
		I.Text = M.Text;
		I.Shards = M.Shards;
		I.bClaimed = Profile && Profile->Milestones.Contains(M.Id);
		Out.Add(I);
	}
	return Out;
}

// ============================================================================ debug
FString UArenaProgressionSubsystem::DebugDescribe() const
{
	if (!Profile) return TEXT("no profile");
	const FArenaRecords& R = Profile->Records;
	FString S = FString::Printf(TEXT("shards=%d runs=%d kills=%d bosses=%d bestFloor=%d bestRooms=%d mostKills=%d milestones=%d history=%d legacyBestWave=%d active=%d"),
		GetShards(), R.TotalRuns, R.TotalKills, R.TotalBossKills, R.BestFloor, R.BestRooms, R.MostKills,
		Profile->Milestones.Num(), Profile->History.Num(), R.LegacyBestWave, bRunActive ? 1 : 0);
	if (bRunActive)
	{
		S += FString::Printf(TEXT(" | run: floor=%d rooms=%d wave=%d t=%.0f kills=%d elite=%d boss=%d bonus=%d start=%s"),
			Run.Floor, Run.Rooms, Run.Wave, Run.Seconds, Run.Kills, Run.EliteKills, Run.BossKills, Run.BonusShards, *Run.StartWeapon);
	}
	return S;
}

namespace
{
	UArenaProgressionSubsystem* FindProgression(UWorld* World)
	{
		auto FromWorld = [](UWorld* W) -> UArenaProgressionSubsystem*
		{
			UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
			return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
		};
		if (UArenaProgressionSubsystem* P = FromWorld(World)) return P;
		if (GEngine)
		{
			for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
			{
				if (Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game)
				{
					if (UArenaProgressionSubsystem* P = FromWorld(Ctx.World())) return P;
				}
			}
		}
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs ProgressCmd(
		TEXT("Drogunz.Progress"), TEXT("Print the progression profile and the current run"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaProgressionSubsystem* P = FindProgression(World)) UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *P->DebugDescribe());
		}));

	// Removes the newest run from the history and the lifetime totals (to undo test runs).
	FAutoConsoleCommandWithWorldAndArgs RemoveLastRunCmd(
		TEXT("Drogunz.RemoveLastRun"), TEXT("Remove the newest run from Run History and the totals (undo a test run)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			UArenaProgressionSubsystem* P = FindProgression(World);
			const FObjectPropertyBase* Prop = P ? CastField<FObjectPropertyBase>(P->GetClass()->FindPropertyByName(TEXT("Profile"))) : nullptr;
			UArenaProfileSave* Save = Prop ? Cast<UArenaProfileSave>(Prop->GetObjectPropertyValue_InContainer(P)) : nullptr;
			if (!Save || Save->History.Num() == 0) return;
			const FArenaRunRecord Run = Save->History[0];
			Save->History.RemoveAt(0);
			FArenaRecords& R = Save->Records;
			R.TotalRuns = FMath::Max(0, R.TotalRuns - 1);
			R.TotalKills = FMath::Max(0, R.TotalKills - Run.Kills);
			R.TotalEliteKills = FMath::Max(0, R.TotalEliteKills - Run.EliteKills);
			R.TotalBossKills = FMath::Max(0, R.TotalBossKills - Run.BossKills);
			R.TotalShardsEarned = FMath::Max(0, R.TotalShardsEarned - Run.Shards);
			R.TotalSeconds = FMath::Max(0.f, R.TotalSeconds - Run.Seconds);
			UGameplayStatics::SaveGameToSlot(Save, ProfileSlot, 0);
			UE_LOG(LogArenaWeapons, Log, TEXT("Removed run %s (floor %d, %d kills). Runs now %d."),
				*Run.When.ToString(TEXT("%m-%d %H:%M")), Run.Floor, Run.Kills, R.TotalRuns);
		}));

	FAutoConsoleCommandWithWorldAndArgs SummaryCmd(
		TEXT("Drogunz.RunSummary"), TEXT("Print the end-of-run summary of the last run"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaProgressionSubsystem* P = FindProgression(World)) UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *P->GetRunSummaryText());
		}));
}

// ============================================================================ levels (2026-12-06)
const FName UArenaProgressionSubsystem::LevelFacility(TEXT("Facility"));
const FName UArenaProgressionSubsystem::LevelDunes(TEXT("Dunes"));

bool UArenaProgressionSubsystem::IsLevelUnlocked(FName Level) const
{
	if (Level == LevelDunes && !bDunesOpen) return false;
	return Level == LevelFacility || (Profile && Profile->UnlockedLevels.Contains(Level));
}

void UArenaProgressionSubsystem::GrantLevel(FName Level, bool bAnnounce)
{
	if (!Profile || IsLevelUnlocked(Level)) return;
	Profile->UnlockedLevels.AddUnique(Level);
	if (Level == LevelDunes) QueueStory(4); // the Zone 02 comic plays at the next calm moment
	SaveProfile();
	if (bAnnounce) Toast(FString::Printf(TEXT("NEW LEVEL UNLOCKED: %s"), *LevelDisplayName(Level)), FLinearColor(1.f, 0.82f, 0.2f));
}

bool UArenaProgressionSubsystem::TryUnlockLevel(FName Level)
{
	if (IsLevelUnlocked(Level)) return true;
	if (Level != LevelDunes || !bDunesOpen || !SpendShards(DunesCost)) return false;
	GrantLevel(Level, false);
	return true;
}

bool UArenaProgressionSubsystem::SelectLevel(FName Level)
{
	if (!Profile || !IsLevelUnlocked(Level)) return false;
	Profile->SelectedLevel = Level;
	SaveProfile();
	return true;
}

FName UArenaProgressionSubsystem::GetSelectedLevel() const
{
	return Profile && IsLevelUnlocked(Profile->SelectedLevel) ? Profile->SelectedLevel : LevelFacility;
}

FName UArenaProgressionSubsystem::LevelMap(FName Level)
{
	return Level == LevelDunes ? FName(TEXT("Desert_Main")) : FName(TEXT("Endless_Main"));
}

FString UArenaProgressionSubsystem::LevelDisplayName(FName Level)
{
	return Level == LevelDunes ? TEXT("THE DUNES") : TEXT("THE FACILITY");
}

// Drogunz.RemoveRunAt <index> (2026-12-06): like RemoveLastRun, but for any entry (0 = newest), so a
// test run can be undone without touching newer real runs. Also lists the history with no argument.
namespace
{
	FAutoConsoleCommandWithWorldAndArgs RemoveRunAtCmd(
		TEXT("Drogunz.RemoveRunAt"), TEXT("Drogunz.RemoveRunAt <index>: remove one run (0 = newest) from Run History and the totals; no index lists the runs"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaProgressionSubsystem* P = FindProgression(World);
			const FObjectPropertyBase* Prop = P ? CastField<FObjectPropertyBase>(P->GetClass()->FindPropertyByName(TEXT("Profile"))) : nullptr;
			UArenaProfileSave* Save = Prop ? Cast<UArenaProfileSave>(Prop->GetObjectPropertyValue_InContainer(P)) : nullptr;
			if (!Save) return;
			if (Args.Num() == 0)
			{
				for (int32 i = 0; i < Save->History.Num(); ++i)
				{
					const FArenaRunRecord& R = Save->History[i];
					UE_LOG(LogArenaWeapons, Log, TEXT("Run %d: %s %s floor %d, %d kills, %d shards, %.0f s"), i,
						*R.When.ToString(TEXT("%m-%d %H:%M")), *R.EndReason, R.Floor, R.Kills, R.Shards, R.Seconds);
				}
				return;
			}
			const int32 Index = FCString::Atoi(*Args[0]);
			if (!Save->History.IsValidIndex(Index)) return;
			const FArenaRunRecord Run = Save->History[Index];
			Save->History.RemoveAt(Index);
			FArenaRecords& R = Save->Records;
			R.TotalRuns = FMath::Max(0, R.TotalRuns - 1);
			R.TotalKills = FMath::Max(0, R.TotalKills - Run.Kills);
			R.TotalEliteKills = FMath::Max(0, R.TotalEliteKills - Run.EliteKills);
			R.TotalBossKills = FMath::Max(0, R.TotalBossKills - Run.BossKills);
			R.TotalShardsEarned = FMath::Max(0, R.TotalShardsEarned - Run.Shards);
			R.TotalSeconds = FMath::Max(0.f, R.TotalSeconds - Run.Seconds);
			UGameplayStatics::SaveGameToSlot(Save, ProfileSlot, 0);
			UE_LOG(LogArenaWeapons, Log, TEXT("Removed run %d (%s, floor %d, %d kills). Runs now %d."),
				Index, *Run.When.ToString(TEXT("%m-%d %H:%M")), Run.Floor, Run.Kills, R.TotalRuns);
		}));
}

// ============================================================================ story cutscenes (2026-12-06)
bool UArenaProgressionSubsystem::IsStorySeen(int32 Chapter) const
{
	return Profile && Profile->StorySeen.Contains(Chapter);
}

void UArenaProgressionSubsystem::MarkStorySeen(int32 Chapter)
{
	if (!Profile) return;
	Profile->StorySeen.AddUnique(Chapter);
	Profile->StoryPending.Remove(Chapter);
	SaveProfile();
}

void UArenaProgressionSubsystem::QueueStory(int32 Chapter)
{
	if (!Profile || IsStorySeen(Chapter) || Profile->StoryPending.Contains(Chapter)) return;
	Profile->StoryPending.Add(Chapter);
	Profile->StoryPending.Sort();
	SaveProfile();
}

int32 UArenaProgressionSubsystem::PopStory()
{
	if (!Profile) return 0;
	while (Profile->StoryPending.Num() > 0)
	{
		const int32 C = Profile->StoryPending[0];
		Profile->StoryPending.RemoveAt(0);
		if (!IsStorySeen(C))
		{
			SaveProfile();
			return C;
		}
	}
	SaveProfile();
	return 0;
}

int32 UArenaProgressionSubsystem::CountDeaths() const
{
	int32 N = 0;
	if (Profile)
	{
		for (const FArenaRunRecord& R : Profile->History) N += R.EndReason == TEXT("Died") ? 1 : 0;
	}
	return N;
}

void UArenaProgressionSubsystem::ResetStory()
{
	if (!Profile) return;
	Profile->StorySeen.Reset();
	Profile->StoryPending.Reset();
	SaveProfile();
}

// ============================================================================ cosmetics
FName UArenaProgressionSubsystem::Equipped(EArenaWear W) const
{
	const FName* Id = Profile ? Profile->Worn.Find(ArenaCosmetics::WearName(W)) : nullptr;
	return Id ? *Id : FName();
}

void UArenaProgressionSubsystem::Equip(EArenaWear W, FName Id)
{
	if (!Profile) return;
	const FArenaCosmetic* C = ArenaCosmetics::Find(Id);
	if (C && (C->Wear != W || !ArenaCosmetics::IsUnlocked(this, *C))) return;
	if (C) Profile->Worn.Add(ArenaCosmetics::WearName(W), Id);
	else Profile->Worn.Remove(ArenaCosmetics::WearName(W));
	SaveProfile();
}

int32 UArenaProgressionSubsystem::GunStyle(EArenaWeapon W) const
{
	const int32 Open = ArenaCosmetics::GunUnlocked(this, W);
	const int32* Pick = Profile ? Profile->GunStyles.Find(FName(*StaticEnum<EArenaWeapon>()->GetNameStringByValue((int32)W))) : nullptr;
	return Pick ? FMath::Min(*Pick, Open) : Open;
}

void UArenaProgressionSubsystem::SetGunStyle(EArenaWeapon W, int32 Step)
{
	if (!Profile) return;
	Profile->GunStyles.Add(FName(*StaticEnum<EArenaWeapon>()->GetNameStringByValue((int32)W)), FMath::Clamp(Step, 0, 3));
	SaveProfile();
}

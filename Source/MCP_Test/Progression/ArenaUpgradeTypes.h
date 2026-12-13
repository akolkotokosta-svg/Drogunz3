// Progression stage 4: permanent starting upgrades (own many, equip 3, they grow per floor)
// and one-run boosts from the Shard Shop.
#pragma once

#include "CoreMinimal.h"
#include "ArenaUpgradeTypes.generated.h"

UENUM(BlueprintType)
enum class EArenaStartUpgrade : uint8
{
	Vitality,
	Firepower,
	Agility,
	Reflexes,
	RapidHands,
	ShardSense,
	// 2026-12-07: unlocked by milestones
	DeadlyAim,
	Brutality,
	QuickLoader,
	BigMags,
	BloodDrinker,
	Resolve,
	Scholar,
	GigaBattery,
	Demolition,
	Hunter,
	Fortune,
	Regrowth,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EArenaBoost : uint8
{
	Revive,
	Veteran,
	ArmoryReroll,
	ShardRush,
	// 2026-12-06 Shard Shop expansion
	SecondWind,
	GigaStart,
	ArmoryPlus,
	MasteryTome,
	IronSkin,
	Overclock,
	Executioner,
	BossBounty,
	StarterPack,
	LuckyVariant,
	// 2026-12-07: unlocked by milestones
	FullDeck,
	LegendaryStart,
	CardShark,
	GigaReady,
	GlassCannon,
	Phoenix,
	Count UMETA(Hidden)
};

/** Permanent Shard Shop perks: bought once, always on in Endless. */
UENUM(BlueprintType)
enum class EArenaPerk : uint8
{
	ArmoryExpansion,
	MasteryMemory,
	GigaInsight,
	DeepPockets,
	BloodPact,
	Scavenger,
	KeenEye,
	// 2026-12-07: unlocked by milestones
	FourthCard,
	SecondChance,
	BossHunter,
	CardSharp,
	FastHands,
	ThickHide,
	GigaBlood,
	OpeningHand,
	EliteBounty,
	Count UMETA(Hidden)
};

/** A starting upgrade as the hub shows it. */
USTRUCT(BlueprintType)
struct FArenaUpgradeInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EArenaStartUpgrade Upgrade = EArenaStartUpgrade::Vitality;
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) FString Description;
	UPROPERTY(BlueprintReadOnly) int32 Level = 0;
	UPROPERTY(BlueprintReadOnly) int32 MaxLevel = 5;
	UPROPERTY(BlueprintReadOnly) bool bEquipped = false;
	/** Price of the next level, 0 at max level. */
	UPROPERTY(BlueprintReadOnly) int32 NextCost = 0;
	/** e.g. "+16 max HP at the start, +4 per floor (max +36)". */
	UPROPERTY(BlueprintReadOnly) FString ValueText;
	/** Milestone that unlocks it, empty when it can be bought. */
	UPROPERTY(BlueprintReadOnly) FString Locked;
};

/** A one-run boost as the Shard Shop shows it. */
USTRUCT(BlueprintType)
struct FArenaBoostInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EArenaBoost Boost = EArenaBoost::Revive;
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) FString Description;
	UPROPERTY(BlueprintReadOnly) int32 Cost = 0;
	/** Bought and waiting for the next Endless run. */
	UPROPERTY(BlueprintReadOnly) bool bReady = false;
	/** Milestone that unlocks it, empty when it can be bought. */
	UPROPERTY(BlueprintReadOnly) FString Locked;
};

/** A permanent perk as the Shard Shop shows it. */
USTRUCT(BlueprintType)
struct FArenaPerkInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) EArenaPerk Perk = EArenaPerk::ArmoryExpansion;
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) FString Description;
	UPROPERTY(BlueprintReadOnly) int32 Cost = 0;
	UPROPERTY(BlueprintReadOnly) bool bOwned = false;
	/** Milestone that unlocks it, empty when it can be bought. */
	UPROPERTY(BlueprintReadOnly) FString Locked;
};

/** Legacy: shop levels without a limit, so shards always have a use (2026-12-07). */
enum class EArenaLegacy : uint8 { Might, Vigor, Wisdom, Count };

struct FArenaLegacyInfo
{
	FString Name;
	FString Description;
	int32 Level = 0;
	int32 Cost = 0;
};

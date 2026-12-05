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
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EArenaBoost : uint8
{
	Revive,
	Veteran,
	ArmoryReroll,
	ShardRush,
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
};

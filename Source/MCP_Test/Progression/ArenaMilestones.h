// Milestones (2026-12-07): tracks of goals ("Slay 1 / 3 / 5 ... Wardens"). Every goal pays shards once, many unlock
// something (starting upgrades, shop boosts and perks, cards, weapons, permanent weapon damage), and every goal is a
// step on the rank ladder. The tables are in ArenaMilestones.cpp; UArenaProgressionSubsystem counts and pays.
#pragma once

#include "CoreMinimal.h"

/** What is counted. Saved by name (see ArenaMilestones::StatName), so the order may change. */
enum class EArenaStat : uint8
{
	Floor, Rooms, Minutes, Runs, DunesFloor, Kills, Elites, Bosses, Shards, Deaths,
	Multi, Streak, CleanRooms, Crits, CritKills, BigHit, Damage, BlastKills, BurnKills, FrostKills, LowKills,
	Mastery, GigaTier, GigaModes, Reloads, PerfectReloads, Armory, Cards, Legendaries, Mythics, Rerolls,
	Dashes, Hurt, Healed, BoostsUsed,
	// Read from the profile instead of counted
	WeaponsOwned, UpgradeLevels, PerksOwned,
	// Kills per enemy
	ChaserKills, SwarmKills, ShooterKills, ChargerKills, HunterKills, NestKills,
	School0,                // cards taken per school (8)
	Weapon0 = School0 + 8,  // kills per weapon (15)
	Count = Weapon0 + 15
};

enum class EArenaUnlock : uint8 { None, Weapon, Level, Upgrade, Boost, Perk, Card, WeaponPower };

struct FArenaTrackTier
{
	FName Id;
	FString Text;
	double Value = 0.0;
	int32 Shards = 0;
	EArenaUnlock Unlock = EArenaUnlock::None;
	int32 Index = 0;
};

struct FArenaTrack
{
	FString Title;
	FString Icon;       // T_Icon_*, unused when Weapon >= 0
	int32 Weapon = -1;
	int32 Category = 0;
	EArenaStat Stat = EArenaStat::Kills;
	bool bOneRun = false; // best single run instead of the lifetime total
	TArray<FArenaTrackTier> Tiers;
};

struct FArenaRank
{
	int32 Need;     // milestones done
	FString Name;
	FString Reward;
};

namespace ArenaMilestones
{
	const TArray<FArenaTrack>& Tracks();
	const TArray<FArenaRank>& Ranks();
	const TArray<FString>& Categories();
	FName StatName(int32 Stat);
	/** "UPGRADE: DEADLY AIM", or empty. */
	FString UnlockText(const FArenaTrackTier& T);
	/** Finds the goal that unlocks something. */
	const FArenaTrackTier* Find(EArenaUnlock Kind, int32 Index, int32* OutTrack = nullptr);
	/** Percent damage of the weapon goals (tier 1 / 2 / 3). */
	constexpr float WeaponPower[3] = { 2.f, 3.f, 5.f };

	/** Counts something in the Endless run in progress (does nothing outside a run). */
	void Add(const UObject* Context, EArenaStat Stat, double N = 1.0);
	void Max(const UObject* Context, EArenaStat Stat, double Value);
}

// Endless card system (2026-12-07): 100 cards in 8 schools. Most cards have tiers (I-III): taking one again
// raises its tier. Every tier is a point in its school; 3, 7, 12 and 18 points unlock the school's bonuses. Two
// matching cards at tier II open a MYTHIC fusion. The table is in ArenaCards.cpp, what the cards do is in
// ArenaWeaponCards.cpp (part of UArenaWeaponComponent).
#pragma once

#include "CoreMinimal.h"

enum class EArenaSchool : uint8 { Gunplay, Blood, Fire, Frost, Storm, Shadow, Machine, Warlord, Count };

enum class EArenaCard : uint8
{
	// Gunplay
	QuickTrigger, SharpenedRounds, DeepMags, Brawler, Marksman, RapidFire, HeavyRounds, Ricochet, PiercingRounds, GiantSlayer,
	TwinShot, HollowPoints, BulletStorm, Overkill, Volatile, Hydra, DeathsHand, BulletHell,
	// Blood
	ThickSkin, FieldDressing, Regeneration, Vitality, Vampirism, Serrated, Berserker, Juggernaut, Bloodlust, BloodNova, Undying,
	// Fire
	Kindling, Incendiary, Pyroclasm, FireTrail, Wildfire, FlameShield, Meteor,
	// Frost
	ColdHands, ChillingRounds, IceArmor, Shatter, FrostNova, DeepFreeze,
	// Storm
	Conductor, Static, Overload, Tesla, Thunderstrike,
	// Shadow
	LightStep, SecondBreath, Momentum, Deadeye, GhostStep, FirstBlood, Adrenaline, Assassin, Ambush, ShadowClone, Phantom, Executioner,
	// Machine
	Overclock, Mines, EchoChamber, Blades, Barrier, Missiles, Drone,
	// Warlord (mastery and giga)
	Student, Training, DualWield, GigaHeart, LuckyStar, GigaCore, WarMachine, FourthChoice, Grandmaster, GigaSpark,
	// Mythic fusions
	InfernoEngine, AbsoluteZero, StormKing, BloodGod, Reaper, SwarmMind, BulletGod, Overlord,
	// Unlocked by the school milestones (2026-12-07)
	GunKata, BloodHarvest, Hellfire, Permafrost, BallLightning, KillerInstinct, WarFactory, Ascension,
	// Focus cards: no limit, for a school with 7 points or more (2026-12-07). Order = EArenaSchool.
	FocusGunplay, FocusBlood, FocusFire, FocusFrost, FocusStorm, FocusShadow, FocusMachine, FocusWarlord,
	Count
};

struct FArenaCardDef
{
	EArenaCard Id = EArenaCard::Count;
	FString Name;
	EArenaSchool School = EArenaSchool::Gunplay;
	int32 Rarity = 0;         // 0 common, 1 rare, 2 epic, 3 legendary, 4 mythic
	TArray<FString> Tiers;    // what the card does at each tier
	bool bRepeat = false;     // no tiers: can be taken any number of times
	EArenaCard NeedA = EArenaCard::Count, NeedB = EArenaCard::Count; // mythic: both at tier II

	int32 MaxTier() const { return bRepeat ? 999 : Tiers.Num(); }
	const FString& Text(int32 Tier) const { return Tiers[FMath::Clamp(Tier - 1, 0, Tiers.Num() - 1)]; }
};

namespace ArenaCards
{
	/** Cards that only show up once their milestone is reached. */
	inline bool NeedsMilestone(EArenaCard Id) { return Id >= EArenaCard::GunKata && Id <= EArenaCard::Ascension; }
	inline bool IsFocus(EArenaCard Id) { return Id >= EArenaCard::FocusGunplay && Id <= EArenaCard::FocusWarlord; }
	constexpr int32 BonusSteps = 4;
	constexpr int32 BonusPoints[BonusSteps] = { 3, 7, 12, 18 };
	const FArenaCardDef& Get(EArenaCard Id);
	FString SchoolName(EArenaSchool S);
	FString SchoolBonus(EArenaSchool S, int32 Step); // Step 0..3
	FString RarityName(int32 Rarity);
	FString Roman(int32 Tier);
	EArenaCard FromName(const FString& Name);
}

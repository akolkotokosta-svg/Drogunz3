// Weapon arsenal: the tuning table. All numbers for the 15 weapons, their mastery
// steps, giga modifiers and the random variants live in ArenaWeaponData.cpp.
#pragma once

#include "CoreMinimal.h"
#include "ArenaWeaponTypes.h"

struct FArenaMasteryStep
{
	FString Text;
	FArenaWeaponMods Mods;
};

struct FArenaWeaponDef
{
	FString Name;
	FString Desc;
	FString Strength;
	FString Weakness;
	FString ReloadDesc;
	FString GigaName;
	FString GigaDesc;
	EArenaWeaponFamily Family = EArenaWeaponFamily::Ballistic;
	FArenaWeaponStats Base;
	TArray<FArenaMasteryStep> Mastery; // 20 steps, unlocked by mastery level 1..20 (LV 10 = capstone, 15 = signature)
	FArenaWeaponMods GigaMods;         // plain stat part of the giga (behaviour is in code)
	FString CapstoneName;              // LV 10 mechanic, unique to the weapon (code in ArenaWeaponComponent)
	FString CapstoneDesc;
	FString GigaTierDesc[4];           // GIGA II (OVERDRIVE), III (APEX), IV (ASCENDED), V (DIVINE)
	FArenaWeaponMods GigaTierMods[4];
};

struct FArenaVariantDef
{
	FString Name;
	FString Desc;
	FLinearColor Color;
	FArenaWeaponMods Mods;
};

namespace ArenaWeaponData
{
	static constexpr int32 MaxLevel = 20;
	static constexpr int32 CapstoneLevel = 10;
	static constexpr int32 MaxGigaTier = 5;

	/** Mastery level the next giga tier needs (3 / 6 / 9 / 13 / 18), before perks. */
	int32 GigaLevelFor(int32 Tier);
	FString GigaTierName(int32 Tier);

	const FArenaWeaponDef& Get(EArenaWeapon Type);
	const TArray<FArenaVariantDef>& Variants();
	bool IsVariantValid(EArenaWeapon Type, int32 Variant);

	/** Total weapon XP (damage dealt) needed to reach Level (1..20). */
	float XPForLevel(int32 Level);

	/** Base stats + mastery steps up to Level + variant + giga + global (card / meta) mods. */
	FArenaWeaponStats Compute(EArenaWeapon Type, const FArenaWeaponProgress& Progress, const FArenaWeaponMods& Global);

	// Specializations: boss armory rewards for a weapon at mastery 20 (2026-12-07).
	static constexpr int32 SpecCount = 4;
	static constexpr int32 MaxSpecRank = 5;
	FString SpecName(int32 Spec);
	FString SpecText(int32 Spec, int32 Rank);

	EArenaWeapon FromName(const FString& Name, bool& bOk);
}

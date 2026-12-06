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
	TArray<FArenaMasteryStep> Mastery; // 10 steps, unlocked by mastery level 1..10 (LV 10 = capstone)
	FArenaWeaponMods GigaMods;         // plain stat part of the giga (behaviour is in code)
	FString CapstoneName;              // LV 10 mechanic, unique to the weapon (code in ArenaWeaponComponent)
	FString CapstoneDesc;
	FString GigaTierDesc[2];           // GIGA II (OVERDRIVE) and III (APEX)
	FArenaWeaponMods GigaTierMods[2];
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
	static constexpr int32 MaxLevel = 10;
	static constexpr int32 MaxGigaTier = 3;

	/** Mastery level the next giga tier needs (3 / 6 / 9), before perks. */
	int32 GigaLevelFor(int32 Tier);
	FString GigaTierName(int32 Tier);

	const FArenaWeaponDef& Get(EArenaWeapon Type);
	const TArray<FArenaVariantDef>& Variants();
	bool IsVariantValid(EArenaWeapon Type, int32 Variant);

	/** Total weapon XP (damage dealt) needed to reach Level (1..10). */
	float XPForLevel(int32 Level);

	/** Base stats + mastery steps up to Level + variant + giga + global (card / meta) mods. */
	FArenaWeaponStats Compute(EArenaWeapon Type, const FArenaWeaponProgress& Progress, const FArenaWeaponMods& Global);

	EArenaWeapon FromName(const FString& Name, bool& bOk);
}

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
	TArray<FArenaMasteryStep> Mastery; // 5 steps, unlocked by mastery level 1..5
	FArenaWeaponMods GigaMods;         // plain stat part of the giga (behaviour is in code)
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
	static constexpr int32 MaxLevel = 5;

	const FArenaWeaponDef& Get(EArenaWeapon Type);
	const TArray<FArenaVariantDef>& Variants();
	bool IsVariantValid(EArenaWeapon Type, int32 Variant);

	/** Total weapon XP (damage dealt) needed to reach Level (1..5). */
	float XPForLevel(int32 Level);

	/** Base stats + mastery steps up to Level + variant + giga + global (card / meta) mods. */
	FArenaWeaponStats Compute(EArenaWeapon Type, const FArenaWeaponProgress& Progress, const FArenaWeaponMods& Global);

	EArenaWeapon FromName(const FString& Name, bool& bOk);
}

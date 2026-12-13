// Cosmetic rewards (2026-12-08): things to wear and effects, earned with milestones. They change nothing but the looks.
// The table is in ArenaCosmetics.cpp; UArenaWardrobe (Weapons/ArenaWardrobe.h) shows them on the hero.
#pragma once

#include "CoreMinimal.h"
#include "Weapons/ArenaWeaponTypes.h"

class UArenaProgressionSubsystem;

enum class EArenaWear : uint8 { Head, Face, Hair, Back, Skin, Aura, Dash, Steps, Kill, Count };

enum class EArenaLook : uint8
{
	Mesh,       // a sculpted piece on the head or the back
	Hair, Cloth, Tentacles, SpiderArms, BladeArms, Wings, Tails, Chains, Tumor,
	Skin,       // a layer over the hero's body
	Sparks      // particles
};

/** Little glowing shapes. Shape: cell of T_Shapes (0 dot, 1 ring, 2 star, 3 petal, 4 feather, 5 skull, 6 bone, 7 spade, 8 heart, 9 diamond, 10 snow, 11 bolt, 12 rune, 13 coin, 14 bee, 15 pumpkin). */
struct FArenaSparks
{
	uint8 ShapeA = 0, ShapeB = 0;
	FLinearColor A = FLinearColor::White, B = FLinearColor::White;
	float Size = 1.f;
	float Gravity = 0.f; // cm/s2, minus falls
};

struct FArenaCosmetic
{
	FName Id;
	EArenaWear Wear = EArenaWear::Head;
	FString Name;
	FString Why;             // the thought behind it
	FName Need;              // milestone id, or none when a rank is needed
	int32 Rank = 0;
	EArenaLook Look = EArenaLook::Mesh;
	FString Mesh;
	int32 Variant = 0;
	FLinearColor Base = FLinearColor::Black, Trim = FLinearColor::White, Glow = FLinearColor::Red;
	FArenaSparks Fx;
};

/** Every weapon has its own effect in three steps: a glow on the gun, sparks from the muzzle, sparks from the kill. */
struct FArenaGunStyle
{
	FString Name, Why;
	FArenaSparks Fx;
};

namespace ArenaCosmetics
{
	const TArray<FArenaCosmetic>& All();
	const FArenaCosmetic* Find(FName Id);
	const TCHAR* WearName(EArenaWear W);
	const FArenaGunStyle& Gun(EArenaWeapon W);
	/** Milestone id of a weapon's step (0..2). */
	FName GunNeed(EArenaWeapon W, int32 Step);
	/** "HAT: FEDORA" for the milestone that pays it, or empty. */
	FString RewardText(FName Milestone);
	bool IsUnlocked(const UArenaProgressionSubsystem* P, const FArenaCosmetic& C);
	int32 GunUnlocked(const UArenaProgressionSubsystem* P, EArenaWeapon W); // 0..3
}

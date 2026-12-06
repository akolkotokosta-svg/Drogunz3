// Weapon arsenal: shared types (weapon ids, stats, modifiers, per-run progress).
#pragma once

#include "CoreMinimal.h"
#include "ArenaWeaponTypes.generated.h"

UENUM(BlueprintType)
enum class EArenaWeapon : uint8
{
	Pistol,
	Revolver,
	SMG,
	AssaultRifle,
	Shotgun,
	DoubleBarrel,
	Sniper,
	Minigun,
	Laser,
	Rocket,
	GrenadeLauncher,
	Flamethrower,
	Railgun,
	Plasma,
	Gloves,
	Count UMETA(Hidden)
};

/** How a weapon delivers damage. */
enum class EArenaFireMode : uint8
{
	Projectile, // spawns AArenaProjectile
	Hitscan,    // instant line (sniper)
	Beam,       // continuous line while held (laser)
	Cone,       // continuous cone while held (flamethrower)
	Rail,       // hold to charge, release fires a line (railgun)
	Melee       // jabs / charged punch / slam (gloves)
};

/** How a weapon refills. Every weapon gets its own flavour in UArenaWeaponComponent. */
enum class EArenaReloadStyle : uint8
{
	Magazine, // whole magazine at once
	PerRound, // one round at a time, firing interrupts
	Manual,   // never automatic, press Reload
	Heat,     // builds heat, overheats, vents
	Recharge, // cells come back over time
	None      // no ammo at all
};

/** Weapon families: the armory offers one weapon per family when it can, so choices differ in kind. */
enum class EArenaWeaponFamily : uint8
{
	Ballistic,
	Shotgun,
	Explosive,
	Energy,
	Melee
};

/** Multiplicative / additive modifiers. Mastery steps, variants and the player's cards all use this. */
struct FArenaWeaponMods
{
	float DamageMult = 1.f;
	float IntervalMult = 1.f;
	float MagMult = 1.f;
	float ReloadMult = 1.f;
	float SpreadMult = 1.f;
	float RadiusMult = 1.f;
	float RangeMult = 1.f;
	float SpeedMult = 1.f;
	float KnockbackMult = 1.f;
	float ChargeMult = 1.f; // charge, spin-up and fuse times
	float HeatMult = 1.f;   // heat / fuel per shot
	int32 MagAdd = 0;
	int32 PelletsAdd = 0;
	int32 PierceAdd = 0;
	int32 BouncesAdd = 0;
	int32 ProjectilesAdd = 0;
	float CritChanceAdd = 0.f;
	float CritMultAdd = 0.f;
	float BurnDpsAdd = 0.f;
	float BleedFraction = 0.f;    // share of hit damage dealt again as bleed over 2 s
	float Lifesteal = 0.f;        // HP per hit
	float KillBlastFraction = 0.f; // kills explode for this share of the hit
	float FrostTime = 0.f;        // seconds of slow per hit
	float MoveMultAdd = 0.f;      // less movement penalty while firing
	// Mastery mechanics (LV 7 / 9, Shard Shop, perks)
	float ExecuteFraction = 0.f;  // enemies under this share of max HP die on hit
	float MomentumDmg = 0.f;      // up to this much extra damage while moving at full speed
	float AdrenalineRate = 0.f;   // this much faster fire below 40 % HP
	int32 EchoEvery = 0;          // every Nth shot fires a free extra shot (0 = off)
	float OpenerBonus = 0.f;      // extra damage against unhurt enemies
	int32 ChainOnCrit = 0;        // crits arc to this many enemies for 60 % damage
	float KillHeal = 0.f;         // HP per kill

	void Combine(const FArenaWeaponMods& O)
	{
		DamageMult *= O.DamageMult;
		IntervalMult *= O.IntervalMult;
		MagMult *= O.MagMult;
		ReloadMult *= O.ReloadMult;
		SpreadMult *= O.SpreadMult;
		RadiusMult *= O.RadiusMult;
		RangeMult *= O.RangeMult;
		SpeedMult *= O.SpeedMult;
		KnockbackMult *= O.KnockbackMult;
		ChargeMult *= O.ChargeMult;
		HeatMult *= O.HeatMult;
		MagAdd += O.MagAdd;
		PelletsAdd += O.PelletsAdd;
		PierceAdd += O.PierceAdd;
		BouncesAdd += O.BouncesAdd;
		ProjectilesAdd += O.ProjectilesAdd;
		CritChanceAdd += O.CritChanceAdd;
		CritMultAdd += O.CritMultAdd;
		BurnDpsAdd += O.BurnDpsAdd;
		BleedFraction += O.BleedFraction;
		Lifesteal += O.Lifesteal;
		KillBlastFraction += O.KillBlastFraction;
		FrostTime = FMath::Max(FrostTime, O.FrostTime);
		MoveMultAdd += O.MoveMultAdd;
		ExecuteFraction = FMath::Max(ExecuteFraction, O.ExecuteFraction);
		MomentumDmg += O.MomentumDmg;
		AdrenalineRate += O.AdrenalineRate;
		if (O.EchoEvery > 0) EchoEvery = EchoEvery > 0 ? FMath::Min(EchoEvery, O.EchoEvery) : O.EchoEvery;
		OpenerBonus += O.OpenerBonus;
		ChainOnCrit += O.ChainOnCrit;
		KillHeal += O.KillHeal;
	}
};

/** Final numbers a weapon fires with (base stats with every modifier applied). */
struct FArenaWeaponStats
{
	EArenaFireMode Mode = EArenaFireMode::Projectile;
	EArenaReloadStyle Reload = EArenaReloadStyle::Magazine;
	float Damage = 10.f;
	float Interval = 0.15f;
	int32 Mag = 12;
	float ReloadTime = 1.f;   // magazine time, time per round, vent time or time per cell
	int32 Pellets = 1;
	float Spread = 2.f;       // degrees (full cone for pellets, random jitter otherwise; half-angle for cones)
	float Bloom = 0.f;        // extra spread at full sustained fire
	float ProjSpeed = 2600.f;
	float Range = 1500.f;     // cm
	float Gravity = 0.f;
	int32 Pierce = 0;
	int32 Bounces = 0;
	float Radius = 0.f;       // explosion radius
	float CritChance = 0.05f;
	float CritMult = 2.f;
	float Knockback = 1.f;
	float BurnDps = 0.f;
	float BurnTime = 3.f;
	float ChargeTime = 0.f;
	float MoveMult = 1.f;     // movement speed while firing / charging
	float ProjScale = 1.f;
	float HeatPerShot = 0.f;
	float CoolRate = 30.f;
	float Fuse = 0.f;
	float Shake = 3.f;
	FLinearColor Color = FLinearColor(0.3f, 0.85f, 1.f);
	int32 ExtraProjectiles = 0;
	float FanAngle = 10.f;
	float BleedFraction = 0.f;
	float Lifesteal = 0.f;
	float KillBlastFraction = 0.f;
	float FrostTime = 0.f;
	float ExecuteFraction = 0.f;
	float MomentumDmg = 0.f;
	float AdrenalineRate = 0.f;
	int32 EchoEvery = 0;
	float OpenerBonus = 0.f;
	int32 ChainOnCrit = 0;
	float KillHeal = 0.f;
};

/** Per weapon, kept for the whole run even after the weapon is dropped. */
struct FArenaWeaponProgress
{
	int32 Level = 0;   // mastery level 0..5
	float XP = 0.f;    // damage dealt with this weapon
	bool bGiga = false;   // Giga tier >= 1 (kept for the tier-I behaviour checks)
	int32 GigaTier = 0;   // 0 none, 1 GIGA, 2 OVERDRIVE, 3 APEX
	int32 Variant = 0;
	bool bEverOwned = false;
};

/** Runtime state of one carried weapon. */
struct FArenaSlot
{
	bool bValid = false;
	EArenaWeapon Type = EArenaWeapon::Pistol;
	int32 Ammo = 0;
	float Heat = 0.f;          // heat (laser, plasma) or used fuel (flamethrower)
	bool bOverheated = false;
	bool bReloading = false;
	float ReloadStart = 0.f;
	float ReloadEnd = 0.f;
	bool bActiveReloadTried = false;
	bool bBonusMag = false;    // assault rifle perfect reload
	float NextFireTime = 0.f;
	float LastFireTime = -100.f;
	float Spin = 0.f;          // minigun barrel spin 0..1
	float Bloom = 0.f;         // 0..1 sustained-fire spread
	float RechargeAccum = 0.f; // railgun cell regen
	int32 ShotCounter = 0;
	int32 Combo = 0;           // gloves
	float LastComboTime = -100.f;
};

/** Run-wide modifiers from Shard Shop boosts and permanent perks (set by the progression subsystem). */
struct FArenaRunMods
{
	float XPMult = 1.f;           // MASTERY TOME
	float MagMult = 1.f;          // DEEP POCKETS
	float CritAdd = 0.f;          // KEEN EYE
	float KillHeal = 0.f;         // BLOOD PACT
	float ExecuteFraction = 0.f;  // EXECUTIONER
	int32 ExtraArmoryCards = 0;   // ARMORY PLUS / ARMORY EXPANSION
	int32 GigaLevelOffset = 0;    // GIGA INSIGHT (-1)
	int32 StartMastery = 0;       // MASTERY MEMORY: weapons start at this mastery level
};

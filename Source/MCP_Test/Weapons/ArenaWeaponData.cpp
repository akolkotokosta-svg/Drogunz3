#include "ArenaWeaponData.h"

namespace ArenaWeaponData { void ExtendMastery(TArray<FArenaWeaponDef>& T); void ExtendMastery2(TArray<FArenaWeaponDef>& T); }

namespace
{
	/** Small builder so the table below stays readable. */
	struct FM : public FArenaWeaponMods
	{
		FM& Dmg(float V) { DamageMult *= V; return *this; }
		FM& Rate(float V) { IntervalMult *= V; return *this; }   // < 1 = faster
		FM& MagX(float V) { MagMult *= V; return *this; }
		FM& Mag(int32 V) { MagAdd += V; return *this; }
		FM& Reload(float V) { ReloadMult *= V; return *this; }   // < 1 = faster
		FM& Spread(float V) { SpreadMult *= V; return *this; }
		FM& Radius(float V) { RadiusMult *= V; return *this; }
		FM& Range(float V) { RangeMult *= V; return *this; }
		FM& Speed(float V) { SpeedMult *= V; return *this; }
		FM& Knock(float V) { KnockbackMult *= V; return *this; }
		FM& Charge(float V) { ChargeMult *= V; return *this; }   // < 1 = faster
		FM& Heat(float V) { HeatMult *= V; return *this; }       // < 1 = less heat
		FM& Pellets(int32 V) { PelletsAdd += V; return *this; }
		FM& Pierce(int32 V) { PierceAdd += V; return *this; }
		FM& Bounce(int32 V) { BouncesAdd += V; return *this; }
		FM& Proj(int32 V) { ProjectilesAdd += V; return *this; }
		FM& Crit(float V) { CritChanceAdd += V; return *this; }
		FM& CritX(float V) { CritMultAdd += V; return *this; }
		FM& Burn(float V) { BurnDpsAdd += V; return *this; }
		FM& Bleed(float V) { BleedFraction += V; return *this; }
		FM& Steal(float V) { Lifesteal += V; return *this; }
		FM& KillBlast(float V) { KillBlastFraction += V; return *this; }
		FM& Frost(float V) { FrostTime = V; return *this; }
		FM& Move(float V) { MoveMultAdd += V; return *this; }
	};

	FArenaMasteryStep Step(const TCHAR* Text, const FM& Mods)
	{
		FArenaMasteryStep S;
		S.Text = Text;
		S.Mods = Mods;
		return S;
	}

	TArray<FArenaWeaponDef> BuildTable()
	{
		TArray<FArenaWeaponDef> T;
		T.SetNum((int32)EArenaWeapon::Count);

		// ---------------------------------------------------------------- Pistol
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Pistol];
			D.Name = TEXT("PISTOL");
			D.Desc = TEXT("Fast, accurate sidearm.");
			D.Strength = TEXT("Pinpoint aim, quick reload");
			D.Weakness = TEXT("Low damage per shot");
			D.ReloadDesc = TEXT("Tactical reload: 40% faster with rounds left");
			D.GigaName = TEXT("BOTTOMLESS FAN");
			D.GigaDesc = TEXT("Never reloads. Every 6th shot fans out 5 bullets.");
			D.Family = EArenaWeaponFamily::Ballistic;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::Magazine;
			S.Damage = 13.8f; S.Interval = 0.17f; S.Mag = 14; S.ReloadTime = 0.85f;
			S.Spread = 1.5f; S.ProjSpeed = 3000.f; S.Range = 1600.f; S.CritChance = 0.1f;
			S.Color = FLinearColor(0.3f, 0.85f, 1.f); S.Shake = 2.5f;
			D.Mastery = {
				Step(TEXT("+15% damage"), FM().Dmg(1.15f)),
				Step(TEXT("+6 magazine"), FM().Mag(6)),
				Step(TEXT("+18% fire rate"), FM().Rate(0.85f)),
				Step(TEXT("Shots pierce 1 enemy"), FM().Pierce(1)),
				Step(TEXT("+15% crit chance, +15% damage"), FM().Crit(0.15f).Dmg(1.15f)) };
		}
		// ---------------------------------------------------------------- Revolver
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Revolver];
			D.Name = TEXT("REVOLVER");
			D.Desc = TEXT("Six heavy rounds. Crits hit for triple and pierce.");
			D.Strength = TEXT("Huge crits, the 6th round always crits");
			D.Weakness = TEXT("Slow trigger, slow reload");
			D.ReloadDesc = TEXT("Loads one round at a time; firing interrupts");
			D.GigaName = TEXT("DEAD MAN'S HAND");
			D.GigaDesc = TEXT("Every crit arcs to 2 more enemies for full crit damage.");
			D.Family = EArenaWeaponFamily::Ballistic;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::PerRound;
			S.Damage = 25.9f; S.Interval = 0.55f; S.Mag = 6; S.ReloadTime = 0.32f;
			S.Spread = 0.5f; S.ProjSpeed = 3600.f; S.Range = 2000.f;
			S.CritChance = 0.3f; S.CritMult = 3.f; S.Knockback = 2.f; S.ProjScale = 1.3f;
			S.Color = FLinearColor(1.f, 0.75f, 0.2f); S.Shake = 6.f;
			D.Mastery = {
				Step(TEXT("+10% crit chance"), FM().Crit(0.1f)),
				Step(TEXT("Crits x4 instead of x3"), FM().CritX(1.f)),
				Step(TEXT("30% faster loading"), FM().Reload(0.7f)),
				Step(TEXT("+25% fire rate"), FM().Rate(0.8f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
		}
		// ---------------------------------------------------------------- SMG
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::SMG];
			D.Name = TEXT("SMG");
			D.Desc = TEXT("A hose of small bullets.");
			D.Strength = TEXT("Extreme fire rate, great on-hit effects");
			D.Weakness = TEXT("Low damage, spread grows while firing");
			D.ReloadDesc = TEXT("Quick mag swap, burns ammo fast");
			D.GigaName = TEXT("HORNET SWARM");
			D.GigaDesc = TEXT("Bullets home in on the nearest enemy.");
			D.Family = EArenaWeaponFamily::Ballistic;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::Magazine;
			S.Damage = 5.75f; S.Interval = 0.05f; S.Mag = 40; S.ReloadTime = 1.25f;
			S.Spread = 5.f; S.Bloom = 9.f; S.ProjSpeed = 2600.f; S.Range = 1100.f;
			S.Knockback = 0.3f; S.ProjScale = 0.7f;
			S.Color = FLinearColor(0.5f, 1.f, 0.3f); S.Shake = 1.2f;
			D.Mastery = {
				Step(TEXT("+15 magazine"), FM().Mag(15)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("40% less spread"), FM().Spread(0.6f)),
				Step(TEXT("Bullets ricochet once"), FM().Bounce(1)),
				Step(TEXT("+18% fire rate"), FM().Rate(0.85f)) };
		}
		// ---------------------------------------------------------------- Assault rifle
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::AssaultRifle];
			D.Name = TEXT("ASSAULT RIFLE");
			D.Desc = TEXT("Balanced automatic. Master the perfect reload.");
			D.Strength = TEXT("Good at every range");
			D.Weakness = TEXT("Long reload if you miss the timing");
			D.ReloadDesc = TEXT("Press R again in the gold zone: instant + 25% damage mag");
			D.GigaName = TEXT("UNDERBARREL");
			D.GigaDesc = TEXT("Every 8th shot also launches a grenade.");
			D.Family = EArenaWeaponFamily::Ballistic;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::Magazine;
			S.Damage = 10.f; S.Interval = 0.1f; S.Mag = 30; S.ReloadTime = 1.6f;
			S.Spread = 2.f; S.Bloom = 4.f; S.ProjSpeed = 3000.f; S.Range = 1600.f;
			S.Color = FLinearColor(1.f, 0.9f, 0.6f); S.Shake = 2.f;
			D.Mastery = {
				Step(TEXT("+15% damage"), FM().Dmg(1.15f)),
				Step(TEXT("+10 magazine"), FM().Mag(10)),
				Step(TEXT("20% faster reload"), FM().Reload(0.8f)),
				Step(TEXT("Shots pierce 1 enemy"), FM().Pierce(1)),
				Step(TEXT("+18% fire rate"), FM().Rate(0.85f)) };
		}
		// ---------------------------------------------------------------- Shotgun
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Shotgun];
			D.Name = TEXT("SHOTGUN");
			D.Desc = TEXT("Pump action. Point blank is the sweet spot.");
			D.Strength = TEXT("Massive close damage, knocks enemies back");
			D.Weakness = TEXT("Short range, slow pump");
			D.ReloadDesc = TEXT("Shell by shell; fire any time to interrupt");
			D.GigaName = TEXT("DRAGON'S BREATH");
			D.GigaDesc = TEXT("Pellets set enemies on fire and ricochet once.");
			D.Family = EArenaWeaponFamily::Shotgun;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::PerRound;
			S.Damage = 7.7f; S.Pellets = 8; S.Interval = 0.8f; S.Mag = 6; S.ReloadTime = 0.42f;
			S.Spread = 24.f; S.ProjSpeed = 2400.f; S.Range = 650.f; S.Knockback = 3.f; S.ProjScale = 0.8f;
			S.Color = FLinearColor(1.f, 0.55f, 0.15f); S.Shake = 9.f;
			D.Mastery = {
				Step(TEXT("+2 pellets"), FM().Pellets(2)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("Tighter choke (25% less spread), +20% range"), FM().Spread(0.75f).Range(1.2f)),
				Step(TEXT("+2 shells"), FM().Mag(2)),
				Step(TEXT("Pellets pierce 1 enemy"), FM().Pierce(1)) };
			D.GigaMods = FM().Burn(15.f).Bounce(1);
		}
		// ---------------------------------------------------------------- Double barrel
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::DoubleBarrel];
			D.Name = TEXT("DOUBLE BARREL");
			D.Desc = TEXT("Two devastating blasts. The recoil throws you back.");
			D.Strength = TEXT("Biggest burst in the game, recoil is a free dodge");
			D.Weakness = TEXT("Only 2 shells, manual reload");
			D.ReloadDesc = TEXT("Manual: press R to break it open and reload");
			D.GigaName = TEXT("QUAD BARREL");
			D.GigaDesc = TEXT("4 shells, and every trigger pull fires two at once.");
			D.Family = EArenaWeaponFamily::Shotgun;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::Manual;
			S.Damage = 8.f; S.Pellets = 12; S.Interval = 0.22f; S.Mag = 2; S.ReloadTime = 1.3f;
			S.Spread = 30.f; S.ProjSpeed = 2300.f; S.Range = 600.f; S.Knockback = 4.f; S.ProjScale = 0.8f;
			S.Color = FLinearColor(1.f, 0.35f, 0.1f); S.Shake = 14.f;
			D.Mastery = {
				Step(TEXT("+4 pellets"), FM().Pellets(4)),
				Step(TEXT("+25% damage"), FM().Dmg(1.25f)),
				Step(TEXT("30% faster reload"), FM().Reload(0.7f)),
				Step(TEXT("+50% knockback, pellets pierce 1"), FM().Knock(1.5f).Pierce(1)),
				Step(TEXT("+25% damage"), FM().Dmg(1.25f)) };
			D.GigaMods = FM().Mag(2);
		}
		// ---------------------------------------------------------------- Sniper
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Sniper];
			D.Name = TEXT("SNIPER RIFLE");
			D.Desc = TEXT("Instant precision shots that pierce lines of enemies.");
			D.Strength = TEXT("Huge damage, pierces 3, double damage to unhurt enemies");
			D.Weakness = TEXT("Slow bolt, weak against swarms up close");
			D.ReloadDesc = TEXT("Slow 5-round magazine");
			D.GigaName = TEXT("GODSLAYER");
			D.GigaDesc = TEXT("Shots pierce everything, even walls. Kills explode.");
			D.Family = EArenaWeaponFamily::Ballistic;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Hitscan; S.Reload = EArenaReloadStyle::Magazine;
			S.Damage = 88.f; S.Interval = 1.1f; S.Mag = 5; S.ReloadTime = 2.1f;
			S.Spread = 0.f; S.Range = 4000.f; S.Pierce = 3; S.Knockback = 2.5f; S.CritChance = 0.f;
			S.Color = FLinearColor(0.7f, 0.9f, 1.f); S.Shake = 10.f;
			D.Mastery = {
				Step(TEXT("Pierces 2 more enemies"), FM().Pierce(2)),
				Step(TEXT("+25% damage"), FM().Dmg(1.25f)),
				Step(TEXT("+25% fire rate"), FM().Rate(0.8f)),
				Step(TEXT("30% faster reload"), FM().Reload(0.7f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
			D.GigaMods = FM().Pierce(99).KillBlast(0.5f);
		}
		// ---------------------------------------------------------------- Minigun
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Minigun];
			D.Name = TEXT("MINIGUN");
			D.Desc = TEXT("Spin up, then never stop.");
			D.Strength = TEXT("Fire rate climbs the longer you hold");
			D.Weakness = TEXT("Spin-up delay, slow movement while firing");
			D.ReloadDesc = TEXT("Huge belt, very slow reload");
			D.GigaName = TEXT("BULLET HELL");
			D.GigaDesc = TEXT("Instant full spin, endless belt, bullets ricochet.");
			D.Family = EArenaWeaponFamily::Ballistic;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::Magazine;
			S.Damage = 5.46f; S.Interval = 0.13f; S.Mag = 220; S.ReloadTime = 3.2f;
			S.Spread = 6.f; S.ProjSpeed = 2800.f; S.Range = 1300.f; S.ChargeTime = 2.2f;
			S.MoveMult = 0.6f; S.Knockback = 0.4f; S.ProjScale = 0.8f;
			S.Color = FLinearColor(1.f, 0.85f, 0.35f); S.Shake = 1.5f;
			D.Mastery = {
				Step(TEXT("+80 belt"), FM().Mag(80)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("40% faster spin-up"), FM().Charge(0.6f)),
				Step(TEXT("Move faster while firing"), FM().Move(0.2f)),
				Step(TEXT("Bullets ricochet once"), FM().Bounce(1)) };
			D.GigaMods = FM().Bounce(1);
		}
		// ---------------------------------------------------------------- Laser
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Laser];
			D.Name = TEXT("LASER RIFLE");
			D.Desc = TEXT("A continuous beam that cuts through every enemy in line.");
			D.Strength = TEXT("Pierces everything, perfect accuracy");
			D.Weakness = TEXT("Overheats; walls stop the beam");
			D.ReloadDesc = TEXT("Heat: cools when idle, R vents instantly");
			D.GigaName = TEXT("PRISM");
			D.GigaDesc = TEXT("The beam splits into three.");
			D.Family = EArenaWeaponFamily::Energy;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Beam; S.Reload = EArenaReloadStyle::Heat;
			S.Damage = 6.9f; S.Interval = 0.06f; S.Mag = 0; S.ReloadTime = 0.9f;
			S.Range = 1500.f; S.HeatPerShot = 2.2f; S.CoolRate = 45.f; S.Knockback = 0.f; S.CritChance = 0.f;
			S.Color = FLinearColor(1.f, 0.1f, 0.15f); S.Shake = 0.6f;
			D.Mastery = {
				Step(TEXT("20% less heat"), FM().Heat(0.8f)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("+30% range"), FM().Range(1.3f)),
				Step(TEXT("20% less heat"), FM().Heat(0.8f)),
				Step(TEXT("+25% damage"), FM().Dmg(1.25f)) };
		}
		// ---------------------------------------------------------------- Rocket
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Rocket];
			D.Name = TEXT("ROCKET LAUNCHER");
			D.Desc = TEXT("Rockets explode on impact.");
			D.Strength = TEXT("Big area damage, clears groups");
			D.Weakness = TEXT("Slow rockets, 3 shots, slow loading");
			D.ReloadDesc = TEXT("Loads one rocket at a time");
			D.GigaName = TEXT("MIRV");
			D.GigaDesc = TEXT("Rockets split into 4 mini-rockets on impact.");
			D.Family = EArenaWeaponFamily::Explosive;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::PerRound;
			S.Damage = 60.f; S.Radius = 300.f; S.Interval = 0.9f; S.Mag = 3; S.ReloadTime = 0.8f;
			S.Spread = 0.5f; S.ProjSpeed = 1500.f; S.Range = 2500.f; S.Knockback = 3.f; S.ProjScale = 1.6f;
			S.CritChance = 0.f; S.Color = FLinearColor(1.f, 0.4f, 0.05f); S.Shake = 7.f;
			D.Mastery = {
				Step(TEXT("+20% blast radius"), FM().Radius(1.2f)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("+1 rocket"), FM().Mag(1)),
				Step(TEXT("25% faster loading"), FM().Reload(0.75f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
		}
		// ---------------------------------------------------------------- Grenade launcher
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::GrenadeLauncher];
			D.Name = TEXT("GRENADE LAUNCHER");
			D.Desc = TEXT("Sticky grenades. Every one on the same target hits harder.");
			D.Strength = TEXT("Burst on elites and bosses");
			D.Weakness = TEXT("Slow against crowds");
			D.ReloadDesc = TEXT("6-round drum, loads shell by shell");
			D.GigaName = TEXT("CLUSTER");
			D.GigaDesc = TEXT("Each grenade bursts into 5 bomblets.");
			D.Family = EArenaWeaponFamily::Explosive;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::PerRound;
			S.Damage = 50.f; S.Radius = 260.f; S.Interval = 0.6f; S.Mag = 6; S.ReloadTime = 0.5f;
			S.Spread = 2.f; S.ProjSpeed = 1300.f; S.Range = 3000.f; S.Gravity = 1.f; S.Fuse = 1.1f;
			S.Bounces = 3; S.Knockback = 2.f; S.ProjScale = 1.3f; S.CritChance = 0.f;
			S.Color = FLinearColor(0.7f, 1.f, 0.2f); S.Shake = 4.f;
			D.Mastery = {
				Step(TEXT("+2 drum"), FM().Mag(2)),
				Step(TEXT("+20% blast radius"), FM().Radius(1.2f)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("30% shorter fuse"), FM().Charge(0.7f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
		}
		// ---------------------------------------------------------------- Flamethrower
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Flamethrower];
			D.Name = TEXT("FLAMETHROWER");
			D.Desc = TEXT("A cone of fire that sets everything alight.");
			D.Strength = TEXT("Hits everything in the cone, burn keeps ticking");
			D.Weakness = TEXT("Medium range, fuel runs dry");
			D.ReloadDesc = TEXT("Fuel refills when idle; empty tank waits for 40%");
			D.GigaName = TEXT("INFERNO");
			D.GigaDesc = TEXT("Burning enemies explode on death and spread the fire. +40% range.");
			D.Family = EArenaWeaponFamily::Energy;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Cone; S.Reload = EArenaReloadStyle::Heat;
			S.Damage = 4.8f; S.Interval = 0.07f; S.Mag = 0; S.ReloadTime = 0.f;
			S.Range = 760.f; S.Spread = 20.f; S.HeatPerShot = 1.6f; S.CoolRate = 35.f;
			S.BurnDps = 12.f; S.BurnTime = 3.f; S.Knockback = 0.f; S.CritChance = 0.f;
			S.Color = FLinearColor(1.f, 0.45f, 0.05f); S.Shake = 0.8f;
			D.Mastery = {
				Step(TEXT("+20% range"), FM().Range(1.2f)),
				Step(TEXT("+8 burn damage per second"), FM().Burn(8.f)),
				Step(TEXT("25% less fuel use"), FM().Heat(0.75f)),
				Step(TEXT("30% wider cone"), FM().Spread(1.3f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
			D.GigaMods = FM().Range(1.4f);
		}
		// ---------------------------------------------------------------- Railgun
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Railgun];
			D.Name = TEXT("RAILGUN");
			D.Desc = TEXT("Hold to charge, release to fire a slug through everything.");
			D.Strength = TEXT("Penetrates every enemy; full charge goes through walls");
			D.Weakness = TEXT("Charging slows you down");
			D.ReloadDesc = TEXT("4 battery cells, each recharges on its own");
			D.GigaName = TEXT("ANNIHILATOR");
			D.GigaDesc = TEXT("Fully charged shots fire three rails.");
			D.Family = EArenaWeaponFamily::Energy;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Rail; S.Reload = EArenaReloadStyle::Recharge;
			S.Damage = 200.f; S.Interval = 0.35f; S.Mag = 4; S.ReloadTime = 1.4f;
			S.ChargeTime = 1.f; S.Range = 4000.f; S.Pierce = 999; S.MoveMult = 0.55f; S.Knockback = 3.f;
			S.CritChance = 0.f; S.Color = FLinearColor(0.45f, 0.4f, 1.f); S.Shake = 12.f;
			D.Mastery = {
				Step(TEXT("20% faster charge"), FM().Charge(0.8f)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("+1 battery cell"), FM().Mag(1)),
				Step(TEXT("25% faster recharge"), FM().Reload(0.75f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
		}
		// ---------------------------------------------------------------- Plasma
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Plasma];
			D.Name = TEXT("PLASMA CANNON");
			D.Desc = TEXT("Slow energy orbs burn through enemies, then explode.");
			D.Strength = TEXT("Rips through crowds: one orb hits everything on its way");
			D.Weakness = TEXT("Weak against one big target, overheats after 3 shots");
			D.ReloadDesc = TEXT("Heat: overheating forces a vent");
			D.GigaName = TEXT("SINGULARITY");
			D.GigaDesc = TEXT("Orbs pull nearby enemies into them.");
			D.Family = EArenaWeaponFamily::Explosive;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Projectile; S.Reload = EArenaReloadStyle::Heat;
			S.Damage = 108.f; S.Radius = 320.f; S.Interval = 1.f; S.Mag = 0; S.ReloadTime = 2.2f;
			S.Spread = 0.f; S.ProjSpeed = 750.f; S.Range = 1800.f; S.Pierce = 999;
			S.HeatPerShot = 34.f; S.CoolRate = 25.f; S.Knockback = 2.f; S.ProjScale = 2.4f; S.CritChance = 0.f;
			S.Color = FLinearColor(0.85f, 0.2f, 1.f); S.Shake = 6.f;
			D.Mastery = {
				Step(TEXT("+20% blast radius"), FM().Radius(1.2f)),
				Step(TEXT("+20% damage"), FM().Dmg(1.2f)),
				Step(TEXT("25% less heat"), FM().Heat(0.75f)),
				Step(TEXT("Faster orbs, +18% fire rate"), FM().Speed(1.3f).Rate(0.85f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
		}
		// ---------------------------------------------------------------- Gloves
		{
			FArenaWeaponDef& D = T[(int32)EArenaWeapon::Gloves];
			D.Name = TEXT("MELEE GLOVES");
			D.Desc = TEXT("Tap: 3-hit combo. Hold: charged lunge. Hold long: ground slam.");
			D.Strength = TEXT("No ammo, highest damage, heals 1 HP per hit");
			D.Weakness = TEXT("You have to get close");
			D.ReloadDesc = TEXT("Never reloads");
			D.GigaName = TEXT("TITAN FISTS");
			D.GigaDesc = TEXT("Combo finishers cause a shockwave. Charging is twice as fast.");
			D.Family = EArenaWeaponFamily::Melee;
			FArenaWeaponStats& S = D.Base;
			S.Mode = EArenaFireMode::Melee; S.Reload = EArenaReloadStyle::None;
			S.Damage = 22.f; S.Interval = 0.28f; S.Mag = 0; S.ReloadTime = 0.f;
			S.Range = 230.f; S.Spread = 75.f; S.ChargeTime = 1.f; S.Radius = 350.f;
			S.Knockback = 2.5f; S.CritChance = 0.1f; S.Lifesteal = 1.f;
			S.Color = FLinearColor(1.f, 0.25f, 0.2f); S.Shake = 5.f;
			D.Mastery = {
				Step(TEXT("+15% damage"), FM().Dmg(1.15f)),
				Step(TEXT("+20% reach"), FM().Range(1.2f)),
				Step(TEXT("30% faster charge"), FM().Charge(0.7f)),
				Step(TEXT("+25% punch speed"), FM().Rate(0.8f)),
				Step(TEXT("+30% damage"), FM().Dmg(1.3f)) };
			D.GigaMods = FM().Charge(0.5f);
		}
		ArenaWeaponData::ExtendMastery(T); // LV 6-10, capstones, giga tiers (ArenaWeaponMastery.cpp)
		ArenaWeaponData::ExtendMastery2(T); // LV 11-20, giga IV-V (ArenaWeaponMastery2.cpp)
		return T;
	}

	TArray<FArenaVariantDef> BuildVariants()
	{
		auto V = [](const TCHAR* Name, const TCHAR* Desc, FLinearColor C, const FM& M)
		{
			FArenaVariantDef D;
			D.Name = Name;
			D.Desc = Desc;
			D.Color = C;
			D.Mods = M;
			return D;
		};
		const FLinearColor Grey(0.8f, 0.8f, 0.8f);
		return {
			V(TEXT("STANDARD"), TEXT("Factory issue"), Grey, FM()),
			V(TEXT("HEAVY"), TEXT("+30% damage, -17% fire rate"), FLinearColor(1.f, 0.6f, 0.3f), FM().Dmg(1.3f).Rate(1.2f)),
			V(TEXT("OVERCLOCKED"), TEXT("+25% fire rate, slower reload"), FLinearColor(1.f, 0.9f, 0.2f), FM().Rate(0.8f).Reload(1.25f)),
			V(TEXT("EXTENDED"), TEXT("+50% magazine"), FLinearColor(0.6f, 0.8f, 1.f), FM().MagX(1.5f).Reload(1.1f)),
			V(TEXT("SERRATED"), TEXT("Hits bleed for 30% extra over 2 s"), FLinearColor(0.9f, 0.1f, 0.1f), FM().Bleed(0.3f)),
			V(TEXT("VOLATILE"), TEXT("Kills explode"), FLinearColor(1.f, 0.45f, 0.f), FM().KillBlast(0.6f)),
			V(TEXT("SIPHON"), TEXT("Heal 0.6 HP per hit"), FLinearColor(0.3f, 1.f, 0.5f), FM().Steal(0.6f)),
			V(TEXT("RICOCHET"), TEXT("+1 bounce off walls"), FLinearColor(0.4f, 1.f, 1.f), FM().Bounce(1)),
			V(TEXT("TWIN"), TEXT("+1 projectile"), FLinearColor(0.7f, 0.5f, 1.f), FM().Proj(1).Spread(1.2f)),
			V(TEXT("PRECISE"), TEXT("Half spread, +10% crit chance"), FLinearColor(0.9f, 0.9f, 1.f), FM().Spread(0.5f).Crit(0.1f)),
			V(TEXT("FROST"), TEXT("Hits slow enemies by 35%"), FLinearColor(0.5f, 0.8f, 1.f), FM().Frost(1.5f)),
			V(TEXT("QUICKLOAD"), TEXT("40% faster reload"), FLinearColor(0.6f, 1.f, 0.8f), FM().Reload(0.6f)),
			V(TEXT("BRUTAL"), TEXT("+80% knockback, crits +0.75x"), FLinearColor(1.f, 0.2f, 0.4f), FM().Knock(1.8f).CritX(0.75f)),
		};
	}
}

namespace ArenaWeaponData
{
	const FArenaWeaponDef& Get(EArenaWeapon Type)
	{
		static const TArray<FArenaWeaponDef> Table = BuildTable();
		return Table[FMath::Clamp((int32)Type, 0, Table.Num() - 1)];
	}

	const TArray<FArenaVariantDef>& Variants()
	{
		static const TArray<FArenaVariantDef> List = BuildVariants();
		return List;
	}

	bool IsVariantValid(EArenaWeapon Type, int32 Variant)
	{
		const FArenaWeaponDef& D = Get(Type);
		const EArenaFireMode Mode = D.Base.Mode;
		const EArenaReloadStyle Reload = D.Base.Reload;
		const FString& N = Variants().IsValidIndex(Variant) ? Variants()[Variant].Name : FString();
		const bool bShoots = Mode == EArenaFireMode::Projectile;
		if (N == TEXT("RICOCHET")) return (bShoots && D.Base.Radius <= 0.f && Type != EArenaWeapon::GrenadeLauncher) || Mode == EArenaFireMode::Hitscan || Mode == EArenaFireMode::Beam || Mode == EArenaFireMode::Rail;
		if (N == TEXT("TWIN")) return bShoots || Mode == EArenaFireMode::Beam || Mode == EArenaFireMode::Hitscan;
		if (N == TEXT("PRECISE")) return Mode != EArenaFireMode::Melee && Mode != EArenaFireMode::Cone && Mode != EArenaFireMode::Rail;
		if (N == TEXT("EXTENDED") || N == TEXT("QUICKLOAD")) return Reload != EArenaReloadStyle::None && Reload != EArenaReloadStyle::Heat;
		if (N == TEXT("OVERCLOCKED")) return Mode != EArenaFireMode::Rail;
		return true;
	}

	FString SpecName(int32 Spec)
	{
		static const TCHAR* Names[] = { TEXT("DEVASTATION"), TEXT("TEMPEST"), TEXT("DOMINION"), TEXT("ETERNAL") };
		return Names[FMath::Clamp(Spec, 0, SpecCount - 1)];
	}

	FString SpecText(int32 Spec, int32 Rank)
	{
		const bool bKey = Rank == MaxSpecRank;
		switch (Spec)
		{
		case 0: return bKey ? TEXT("+10% damage with it.\n\nFINAL RANK: crits hit 0.5x harder and hits execute enemies under 10% HP.") : TEXT("+10% damage with it.\n\nAt rank 5: harder crits and executions.");
		case 1: return bKey ? TEXT("+8% fire rate, 6% faster reload and cooling.\n\nFINAL RANK: every 5th shot is doubled.") : TEXT("+8% fire rate, 6% faster reload and cooling.\n\nAt rank 5: doubled shots.");
		case 2: return bKey ? TEXT("+6% blast radius and range, lose 2% less HP when hit.\n\nFINAL RANK: hits slow enemies for 0.5 s.") : TEXT("+6% blast radius and range, lose 2% less HP when hit.\n\nAt rank 5: hits slow enemies.");
		default: return TEXT("+4% damage with it.\n\nNo limit: take it as often as you like.");
		}
	}

	float XPForLevel(int32 Level)
	{
		static const float Table[] = { 0.f, 800.f, 2400.f, 5000.f, 9000.f, 15000.f, 23000.f, 33000.f, 46000.f, 62000.f, 82000.f,
			120000.f, 165000.f, 220000.f, 285000.f, 365000.f, 460000.f, 570000.f, 700000.f, 850000.f, 1020000.f };
		return Table[FMath::Clamp(Level, 0, MaxLevel)];
	}

	int32 GigaLevelFor(int32 Tier)
	{
		static const int32 Levels[] = { 3, 6, 9, 13, 18 };
		return Levels[FMath::Clamp(Tier - 1, 0, 4)];
	}

	FString GigaTierName(int32 Tier)
	{
		static const TCHAR* Names[] = { TEXT("GIGA"), TEXT("GIGA II  OVERDRIVE"), TEXT("GIGA III  APEX"), TEXT("GIGA IV  ASCENDED"), TEXT("GIGA V  DIVINE") };
		return Names[FMath::Clamp(Tier - 1, 0, 4)];
	}

	/** Giga damage per weapon, from the test range (2026-12-07): evens out the 15 gigas. */
	static float GigaTune(EArenaWeapon Type)
	{
		switch (Type)
		{
		case EArenaWeapon::SMG:          return 1.4f;
		case EArenaWeapon::Flamethrower: return 1.5f;
		case EArenaWeapon::Plasma:       return 1.15f; // the crowd weapon: pull and chains do the rest
		case EArenaWeapon::Gloves:       return 1.3f;
		case EArenaWeapon::Minigun:      return 1.2f;
		case EArenaWeapon::Railgun:      return 1.2f;
		case EArenaWeapon::Shotgun:      return 1.15f;
		case EArenaWeapon::AssaultRifle: return 1.1f;
		case EArenaWeapon::DoubleBarrel: return 0.45f; // fires both barrels at once
		case EArenaWeapon::Rocket:       return 0.85f;
		case EArenaWeapon::Laser:        return 0.75f; // three beams
		default:                         return 1.f;
		}
	}

	FArenaWeaponStats Compute(EArenaWeapon Type, const FArenaWeaponProgress& Progress, const FArenaWeaponMods& Global)
	{
		const FArenaWeaponDef& D = Get(Type);
		FArenaWeaponStats S = D.Base;

		FArenaWeaponMods M;
		for (int32 i = 0; i < FMath::Min(Progress.Level, D.Mastery.Num()); ++i)
		{
			M.Combine(D.Mastery[i].Mods);
		}
		if (Variants().IsValidIndex(Progress.Variant))
		{
			M.Combine(Variants()[Progress.Variant].Mods);
		}
		if (Progress.bGiga || Progress.GigaTier > 0)
		{
			M.Combine(D.GigaMods);
			M.DamageMult *= GigaTune(Type);
		}
		for (int32 t = 2; t <= FMath::Min(Progress.GigaTier, MaxGigaTier); ++t)
		{
			M.Combine(D.GigaTierMods[t - 2]);
		}
		// Beyond mastery 20: stars and specializations.
		M.DamageMult *= (1.f + 0.03f * Progress.Stars) * (1.f + 0.10f * Progress.Spec[0] + 0.04f * Progress.Spec[3]);
		M.IntervalMult /= 1.f + 0.08f * Progress.Spec[1];
		M.ReloadMult *= FMath::Pow(0.94f, (float)Progress.Spec[1]);
		M.HeatMult *= FMath::Pow(0.94f, (float)Progress.Spec[1]);
		M.RadiusMult *= 1.f + 0.06f * Progress.Spec[2];
		M.RangeMult *= 1.f + 0.06f * Progress.Spec[2];
		if (Progress.Spec[0] >= MaxSpecRank) { M.CritMultAdd += 0.5f; M.ExecuteFraction = FMath::Max(M.ExecuteFraction, 0.1f); }
		if (Progress.Spec[1] >= MaxSpecRank) M.EchoEvery = M.EchoEvery > 0 ? FMath::Min(M.EchoEvery, 5) : 5;
		if (Progress.Spec[2] >= MaxSpecRank) M.FrostTime = FMath::Max(M.FrostTime, 0.5f);
		M.Combine(Global);

		S.Damage *= M.DamageMult;
		S.Interval = FMath::Max(0.025f, S.Interval * M.IntervalMult);
		if (S.Mag > 0)
		{
			S.Mag = FMath::Max(1, FMath::RoundToInt(S.Mag * M.MagMult) + M.MagAdd);
		}
		if (Type == EArenaWeapon::DoubleBarrel) S.Mag = FMath::Min(S.Mag, 6);
		S.ReloadTime *= M.ReloadMult;
		S.Spread *= M.SpreadMult;
		S.Bloom *= M.SpreadMult;
		S.Radius *= M.RadiusMult;
		S.Range *= M.RangeMult;
		S.ProjSpeed *= M.SpeedMult;
		S.Knockback *= M.KnockbackMult;
		S.ChargeTime *= M.ChargeMult;
		S.Fuse *= M.ChargeMult;
		S.HeatPerShot *= M.HeatMult;
		S.Pierce += M.PierceAdd;
		S.Bounces += M.BouncesAdd;
		S.CritChance = FMath::Clamp(S.CritChance + M.CritChanceAdd, 0.f, 1.f);
		S.CritMult += M.CritMultAdd;
		S.BurnDps += M.BurnDpsAdd;
		S.MoveMult = FMath::Min(1.f, S.MoveMult + M.MoveMultAdd);
		S.BleedFraction += M.BleedFraction;
		S.Lifesteal += M.Lifesteal;
		S.KillBlastFraction += M.KillBlastFraction;
		S.FrostTime = FMath::Max(S.FrostTime, M.FrostTime);
		S.ExecuteFraction = FMath::Max(S.ExecuteFraction, M.ExecuteFraction);
		S.MomentumDmg += M.MomentumDmg;
		S.AdrenalineRate += M.AdrenalineRate;
		S.EchoEvery = M.EchoEvery;
		S.OpenerBonus += M.OpenerBonus;
		S.ChainOnCrit += M.ChainOnCrit;
		S.KillHeal += M.KillHeal;
		S.Procs.Combine(M.Procs);

		// Extra projectiles: shotguns get 2 pellets each instead of a fan.
		if (S.Pellets > 1)
		{
			S.Pellets += M.PelletsAdd + 2 * M.ProjectilesAdd;
		}
		else
		{
			S.Pellets += M.PelletsAdd;
			S.ExtraProjectiles = FMath::Max(0, M.ProjectilesAdd);
			// Balance (2026-12-02): each extra projectile adds 40 % total damage, not a full copy.
			// The damage is split across the fan, so Twin Shot = 1.4x, Hydra = 1.8x.
			const bool bUsesFan = S.Mode != EArenaFireMode::Melee && S.Mode != EArenaFireMode::Cone;
			if (bUsesFan && S.ExtraProjectiles > 0)
			{
				const float E = (float)S.ExtraProjectiles;
				S.Damage *= (1.f + 0.4f * E) / (1.f + E);
			}
		}
		return S;
	}

	EArenaWeapon FromName(const FString& Name, bool& bOk)
	{
		bOk = true;
		if (Name.IsNumeric())
		{
			const int32 Idx = FCString::Atoi(*Name);
			if (Idx >= 0 && Idx < (int32)EArenaWeapon::Count)
			{
				return (EArenaWeapon)Idx;
			}
		}
		const FString U = Name.ToUpper();
		for (int32 i = 0; i < (int32)EArenaWeapon::Count; ++i)
		{
			const FString N = Get((EArenaWeapon)i).Name.Replace(TEXT(" "), TEXT(""));
			if (N.Contains(U.Replace(TEXT(" "), TEXT("")))) // "gloves" finds MELEE GLOVES
			{
				return (EArenaWeapon)i;
			}
		}
		bOk = false;
		return EArenaWeapon::Pistol;
	}
}

// Mastery LV 6-10 (stat steps at 6 and 8, a mechanic at 7 and 9, a unique capstone at 10) and the
// Giga tiers II (OVERDRIVE) and III (APEX) for every weapon. Added to the weapon table by
// ArenaWeaponData::Get. Capstone and tier behaviour lives in ArenaWeaponComponent.cpp; the numbers
// here are the stat and mechanic parts.
#include "ArenaWeaponData.h"

namespace
{
	struct FMx : public FArenaWeaponMods
	{
		FMx& Dmg(float V) { DamageMult *= V; return *this; }
		FMx& Rate(float V) { IntervalMult *= V; return *this; }
		FMx& Mag(int32 V) { MagAdd += V; return *this; }
		FMx& Reload(float V) { ReloadMult *= V; return *this; }
		FMx& Radius(float V) { RadiusMult *= V; return *this; }
		FMx& Range(float V) { RangeMult *= V; return *this; }
		FMx& Charge(float V) { ChargeMult *= V; return *this; }
		FMx& Heat(float V) { HeatMult *= V; return *this; }
		FMx& Pellets(int32 V) { PelletsAdd += V; return *this; }
		FMx& Pierce(int32 V) { PierceAdd += V; return *this; }
		FMx& Bounce(int32 V) { BouncesAdd += V; return *this; }
		FMx& Proj(int32 V) { ProjectilesAdd += V; return *this; }
		FMx& Crit(float V) { CritChanceAdd += V; return *this; }
		FMx& Burn(float V) { BurnDpsAdd += V; return *this; }
		FMx& Bleed(float V) { BleedFraction += V; return *this; }
		FMx& Steal(float V) { Lifesteal += V; return *this; }
		FMx& KillBlast(float V) { KillBlastFraction += V; return *this; }
		FMx& Frost(float V) { FrostTime = V; return *this; }
		FMx& Execute(float V) { ExecuteFraction = V; return *this; }
		FMx& Momentum(float V) { MomentumDmg += V; return *this; }
		FMx& Adrenaline(float V) { AdrenalineRate += V; return *this; }
		FMx& Echo(int32 V) { EchoEvery = V; return *this; }
		FMx& Opener(float V) { OpenerBonus += V; return *this; }
		FMx& Chain(int32 V) { ChainOnCrit += V; return *this; }
		FMx& OnKillHeal(float V) { KillHeal += V; return *this; }
	};

	FArenaMasteryStep S(const TCHAR* Text, const FMx& Mods)
	{
		FArenaMasteryStep Step;
		Step.Text = Text;
		Step.Mods = Mods;
		return Step;
	}

	void Add(FArenaWeaponDef& D, const FArenaMasteryStep& L6, const FArenaMasteryStep& L7, const FArenaMasteryStep& L8,
		const FArenaMasteryStep& L9, const TCHAR* CapName, const TCHAR* CapDesc,
		const TCHAR* G2, const FMx& G2Mods, const TCHAR* G3, const FMx& G3Mods)
	{
		D.Mastery.SetNum(5); // the original LV 1-5 steps
		D.Mastery.Add(L6);
		D.Mastery.Add(L7);
		D.Mastery.Add(L8);
		D.Mastery.Add(L9);
		D.Mastery.Add(S(*FString::Printf(TEXT("MASTERED - %s: %s"), CapName, CapDesc), FMx()));
		D.CapstoneName = CapName;
		D.CapstoneDesc = CapDesc;
		D.GigaTierDesc[0] = G2;
		D.GigaTierMods[0] = G2Mods;
		D.GigaTierDesc[1] = G3;
		D.GigaTierMods[1] = G3Mods;
	}
}

namespace ArenaWeaponData
{
	void ExtendMastery(TArray<FArenaWeaponDef>& T)
	{
		auto W = [&T](EArenaWeapon E) -> FArenaWeaponDef& { return T[(int32)E]; };

		Add(W(EArenaWeapon::Pistol),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("ECHO: every 5th shot fires a free extra bullet"), FMx().Echo(5)),
			S(TEXT("+15% fire rate, +4 magazine"), FMx().Rate(0.87f).Mag(4)),
			S(TEXT("OPENER: +60% damage to unhurt enemies"), FMx().Opener(0.6f)),
			TEXT("QUICKDRAW"), TEXT("every 10th shot is a crit that pierces 2"),
			TEXT("Every 4th shot fans out 7 bullets. +15% damage."), FMx().Dmg(1.15f),
			TEXT("Every 3rd shot fans out 9 bullets. Fan bullets pierce."), FMx().Dmg(1.15f).Pierce(1));

		Add(W(EArenaWeapon::Revolver),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("EXECUTE: enemies under 15% HP die"), FMx().Execute(0.15f)),
			S(TEXT("Shots pierce 1 more enemy"), FMx().Pierce(1)),
			S(TEXT("CHAIN: crits arc to 2 enemies"), FMx().Chain(2)),
			TEXT("FAN THE HAMMER"), TEXT("an empty cylinder reloads instantly (every 3 s)"),
			TEXT("Crits arc to 3 enemies. +10% crit chance."), FMx().Crit(0.1f),
			TEXT("Crits arc to 5 enemies. +20% damage."), FMx().Dmg(1.2f));

		Add(W(EArenaWeapon::SMG),
			S(TEXT("+10 magazine"), FMx().Mag(10)),
			S(TEXT("BLEED: hits bleed for 20% more"), FMx().Bleed(0.2f)),
			S(TEXT("+15% damage"), FMx().Dmg(1.15f)),
			S(TEXT("ADRENALINE: +35% fire rate below 40% HP"), FMx().Adrenaline(0.35f)),
			TEXT("LEAD STORM"), TEXT("every 40th shot gives 2 s of +50% fire rate"),
			TEXT("Homing bullets pierce 1 enemy. +15% damage."), FMx().Pierce(1).Dmg(1.15f),
			TEXT("+1 homing bullet per shot, bullets ricochet."), FMx().Proj(1).Bounce(1));

		Add(W(EArenaWeapon::AssaultRifle),
			S(TEXT("+15% damage"), FMx().Dmg(1.15f)),
			S(TEXT("MOMENTUM: up to +25% damage while moving"), FMx().Momentum(0.25f)),
			S(TEXT("+8 magazine, 15% faster reload"), FMx().Mag(8).Reload(0.85f)),
			S(TEXT("KILL HEAL: +2 HP per kill"), FMx().OnKillHeal(2.f)),
			TEXT("OVERWATCH"), TEXT("every 5th shot is a crit that pierces 2"),
			TEXT("A grenade every 5th shot. +10% damage."), FMx().Dmg(1.1f),
			TEXT("A grenade every 3rd shot, grenades hit 50% harder."), FMx().Dmg(1.1f));

		Add(W(EArenaWeapon::Shotgun),
			S(TEXT("+2 pellets"), FMx().Pellets(2)),
			S(TEXT("FROST: hits slow enemies for 0.6 s"), FMx().Frost(0.6f)),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("KILL BLAST: kills explode for 30%"), FMx().KillBlast(0.3f)),
			TEXT("POINT BLANK"), TEXT("+60% damage within 3.5 m"),
			TEXT("Pellets ricochet twice, fire burns hotter."), FMx().Bounce(1).Burn(15.f),
			TEXT("+3 pellets, fire burns hotter still."), FMx().Pellets(3).Burn(15.f));

		Add(W(EArenaWeapon::DoubleBarrel),
			S(TEXT("+25% damage"), FMx().Dmg(1.25f)),
			S(TEXT("KILL HEAL: +4 HP per kill"), FMx().OnKillHeal(4.f)),
			S(TEXT("25% faster reload"), FMx().Reload(0.75f)),
			S(TEXT("EXECUTE: enemies under 15% HP die"), FMx().Execute(0.15f)),
			TEXT("SHOCK SHELL"), TEXT("every shot also blasts a shockwave around you"),
			TEXT("6 shells. +15% damage."), FMx().Mag(2).Dmg(1.15f),
			TEXT("+4 pellets per shell, +15% damage."), FMx().Pellets(4).Dmg(1.15f));

		Add(W(EArenaWeapon::Sniper),
			S(TEXT("+25% damage"), FMx().Dmg(1.25f)),
			S(TEXT("OPENER: +50% damage to unhurt enemies"), FMx().Opener(0.5f)),
			S(TEXT("+20% fire rate"), FMx().Rate(0.83f)),
			S(TEXT("CHAIN: crits arc to 2 enemies"), FMx().Chain(2)),
			TEXT("HEADHUNTER"), TEXT("kills refund the round and reset the cooldown"),
			TEXT("Kill blasts 30% stronger. +20% damage."), FMx().KillBlast(0.3f).Dmg(1.2f),
			TEXT("Fires 2 piercing shots in a fan."), FMx().Proj(1));

		Add(W(EArenaWeapon::Minigun),
			S(TEXT("+15% damage"), FMx().Dmg(1.15f)),
			S(TEXT("ADRENALINE: +25% fire rate below 40% HP"), FMx().Adrenaline(0.25f)),
			S(TEXT("20% faster spin-up"), FMx().Charge(0.8f)),
			S(TEXT("BLEED: hits bleed for 15% more"), FMx().Bleed(0.15f)),
			TEXT("BRASS STORM"), TEXT("+1 bullet per shot at full spin"),
			TEXT("+1 bullet per shot."), FMx().Proj(1),
			TEXT("+1 more bullet, bullets ricochet again."), FMx().Proj(1).Bounce(1));

		Add(W(EArenaWeapon::Laser),
			S(TEXT("+15% damage"), FMx().Dmg(1.15f)),
			S(TEXT("FROST: the beam slows for 0.4 s"), FMx().Frost(0.4f)),
			S(TEXT("20% less heat"), FMx().Heat(0.8f)),
			S(TEXT("EXECUTE: enemies under 12% HP die"), FMx().Execute(0.12f)),
			TEXT("FOCUS"), TEXT("beam damage ramps to x2 over 2 s of firing"),
			TEXT("Prism beams hit 35% harder."), FMx().Dmg(1.35f),
			TEXT("Prism beams burn and hit 25% harder."), FMx().Burn(20.f).Dmg(1.25f));

		Add(W(EArenaWeapon::Rocket),
			S(TEXT("+20% blast radius"), FMx().Radius(1.2f)),
			S(TEXT("ECHO: every 4th rocket is free and doubled"), FMx().Echo(4)),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("KILL HEAL: +3 HP per kill"), FMx().OnKillHeal(3.f)),
			TEXT("GRAVITY SHELL"), TEXT("explosions pull enemies in"),
			TEXT("Rockets split into 6 mini-rockets."), FMx().Dmg(1.1f),
			TEXT("Rockets split into 8 mini-rockets, +20% radius."), FMx().Radius(1.2f));

		Add(W(EArenaWeapon::GrenadeLauncher),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("FROST: blasts slow for 0.8 s"), FMx().Frost(0.8f)),
			S(TEXT("+20% blast radius"), FMx().Radius(1.2f)),
			S(TEXT("ECHO: every 3rd grenade is doubled"), FMx().Echo(3)),
			TEXT("STICKY FIRE"), TEXT("explosions set enemies on fire"),
			TEXT("Grenades burst into 7 bomblets."), FMx().Dmg(1.1f),
			TEXT("Grenades burst into 9 bomblets, +15% radius."), FMx().Radius(1.15f));

		Add(W(EArenaWeapon::Flamethrower),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("MOMENTUM: up to +20% damage while moving"), FMx().Momentum(0.2f)),
			S(TEXT("20% less fuel per second"), FMx().Heat(0.8f)),
			S(TEXT("KILL HEAL: +2 HP per kill"), FMx().OnKillHeal(2.f)),
			TEXT("WILDFIRE"), TEXT("burning enemies set their neighbours on fire"),
			TEXT("Inferno blasts are 30% bigger and 50% stronger."), FMx().Burn(10.f),
			TEXT("+30% range, fire burns hotter."), FMx().Range(1.3f).Burn(20.f));

		Add(W(EArenaWeapon::Railgun),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("OPENER: +50% damage to unhurt enemies"), FMx().Opener(0.5f)),
			S(TEXT("20% faster charge"), FMx().Charge(0.8f)),
			S(TEXT("EXECUTE: enemies under 18% HP die"), FMx().Execute(0.18f)),
			TEXT("OVERCHARGE"), TEXT("full-charge rails arc to 3 more enemies"),
			TEXT("Full charge fires 4 rails."), FMx().Dmg(1.1f),
			TEXT("Full charge fires 5 rails, +20% damage."), FMx().Dmg(1.2f));

		Add(W(EArenaWeapon::Plasma),
			S(TEXT("+15% damage"), FMx().Dmg(1.15f)),
			S(TEXT("FROST: orbs slow for 0.5 s"), FMx().Frost(0.5f)),
			S(TEXT("20% less heat"), FMx().Heat(0.8f)),
			S(TEXT("BLEED: orbs make enemies bleed for 20%"), FMx().Bleed(0.2f)),
			TEXT("EVENT HORIZON"), TEXT("orbs explode when they fade"),
			TEXT("Orbs hit 25% harder."), FMx().Dmg(1.25f),
			TEXT("Kills inside the singularity explode."), FMx().KillBlast(0.4f));

		Add(W(EArenaWeapon::Gloves),
			S(TEXT("+20% damage"), FMx().Dmg(1.2f)),
			S(TEXT("MOMENTUM: up to +30% damage while moving"), FMx().Momentum(0.3f)),
			S(TEXT("+15% reach"), FMx().Range(1.15f)),
			S(TEXT("EXECUTE: enemies under 20% HP die"), FMx().Execute(0.2f)),
			TEXT("BERSERKER"), TEXT("hits heal 2 HP, finishers heal 10"),
			TEXT("Shockwaves hit 25% harder."), FMx().Dmg(1.25f),
			TEXT("Hits steal life, charging is faster still."), FMx().Steal(2.f).Charge(0.7f));
	}
}

// Mastery LV 11-20 and Giga tiers IV (ASCENDED) and V (DIVINE), 2026-12-07. Every weapon gets its own SIGNATURE at
// LV 15; LV 20 (TRANSCENDENCE) doubles it. The mechanics behind the procs are in ArenaWeaponCards.cpp.
#include "ArenaWeaponData.h"

namespace
{
	struct FP : public FArenaWeaponMods
	{
		FP& Dmg(float V) { DamageMult *= V; return *this; }
		FP& Rate(float V) { IntervalMult *= V; return *this; }
		FP& Crit(float C, float X) { CritChanceAdd += C; CritMultAdd += X; return *this; }
		FP& MagX(float V) { MagMult *= V; return *this; }
		FP& Reload(float V) { ReloadMult *= V; return *this; }
		FP& Heat(float V) { HeatMult *= V; return *this; }
		FP& Range(float V) { RangeMult *= V; return *this; }
		FP& Radius(float V) { RadiusMult *= V; return *this; }
		FP& Pellets(int32 V) { PelletsAdd += V; return *this; }
		FP& Proj(int32 V) { ProjectilesAdd += V; return *this; }
		FP& Charge(float V) { ChargeMult *= V; return *this; }
		FP& KillBlast(float V) { KillBlastFraction += V; return *this; }
		FP& Soul(float V) { Procs.Soul += V; return *this; }
		FP& Frenzy(float V) { Procs.Frenzy += V; return *this; }
		FP& Mark(float V) { Procs.Mark += V; return *this; }
		FP& Storm(float V) { Procs.Static += V; return *this; }
		FP& Freeze(float V) { Procs.Freeze += V; return *this; }
		FP& Burn(float V) { Procs.BurnHit += V; return *this; }
		FP& Jump(float V) { Procs.HitJump += V; return *this; }
		FP& Over(float V) { Procs.Overkill += V; return *this; }
		FP& Nova(int32 V) { Procs.NovaKills = V; return *this; }
		FP& Ring(int32 V) { Procs.RingEvery = V; return *this; }
		FP& Homing() { Procs.bHoming = true; return *this; }
	};

	void Step(FArenaWeaponDef& D, const FString& Text, const FArenaWeaponMods& Mods)
	{
		FArenaMasteryStep S;
		S.Text = Text;
		S.Mods = Mods;
		D.Mastery.Add(S);
	}

	/** Name, what it does, what it does at LV 20, and the mods added at LV 15 and again at LV 20. */
	void Extend(FArenaWeaponDef& D, const TCHAR* Name, const TCHAR* Desc, const TCHAR* Desc20, const FP& At15, const FP& At20)
	{
		const EArenaFireMode Mode = D.Base.Mode;
		const EArenaReloadStyle Reload = D.Base.Reload;
		D.Mastery.SetNum(10);
		Step(D, TEXT("+10% damage"), FP().Dmg(1.1f)); // 11
		switch (D.Family) // 12: a mechanic of the weapon's family
		{
		case EArenaWeaponFamily::Ballistic: Step(D, TEXT("SOUL HARVEST: every kill with it gives +0.3% damage for the run (max 45%)"), FP().Soul(0.003f)); break;
		case EArenaWeaponFamily::Shotgun:   Step(D, TEXT("COLD STEEL: 8% chance to freeze enemies solid"), FP().Freeze(0.08f)); break;
		case EArenaWeaponFamily::Explosive: Step(D, TEXT("NAPALM: hits burn for 20% damage"), FP().Burn(0.2f)); break;
		case EArenaWeaponFamily::Energy:    Step(D, TEXT("CAPACITOR: hits have a 10% chance to arc lightning"), FP().Storm(0.10f)); break;
		default:                            Step(D, TEXT("SOUL HARVEST: every kill with it gives +0.4% damage for the run (max 45%)"), FP().Soul(0.004f)); break;
		}
		if (Mode == EArenaFireMode::Melee) Step(D, TEXT("+15% range, +10% damage"), FP().Range(1.15f).Dmg(1.1f)); // 13
		else if (Reload == EArenaReloadStyle::Heat) Step(D, TEXT("25% less heat"), FP().Heat(0.75f));
		else if (Mode == EArenaFireMode::Rail) Step(D, TEXT("20% faster charge and reload"), FP().Charge(0.8f).Reload(0.8f));
		else Step(D, TEXT("+25% magazine, reload 15% faster"), FP().MagX(1.25f).Reload(0.85f));
		Step(D, TEXT("FRENZY: every kill gives +6% fire rate for 4 s, up to 5 times"), FP().Frenzy(0.06f)); // 14
		Step(D, FString::Printf(TEXT("SIGNATURE - %s: %s"), Name, Desc), At15); // 15
		Step(D, TEXT("+12% damage"), FP().Dmg(1.12f)); // 16
		Step(D, TEXT("MARK: hit enemies take +20% damage for 3 s"), FP().Mark(0.2f)); // 17
		Step(D, TEXT("+6% crit chance, crits hit 0.25x harder"), FP().Crit(0.06f, 0.25f)); // 18
		Step(D, TEXT("NOVA: every 20th kill explodes in a huge blast"), FP().Nova(20)); // 19
		FP Last = At20;
		Last.Dmg(1.2f).Rate(0.91f);
		Step(D, FString::Printf(TEXT("TRANSCENDENCE: +20%% damage, +10%% fire rate, %s"), Desc20), Last); // 20

		// Giga IV and V.
		FP G4, G5;
		FString T4, T5;
		if (D.Base.Pellets > 1) { G4.Pellets(2).Dmg(1.1f); T4 = TEXT("+2 pellets, +10% damage."); G5.Pellets(3).Dmg(1.12f); T5 = TEXT("+3 pellets, +12% damage."); }
		else if (D.Family == EArenaWeaponFamily::Explosive && Mode != EArenaFireMode::Cone) { G4.Radius(1.15f).Dmg(1.12f); T4 = TEXT("+15% blast radius, +12% damage."); G5.Radius(1.15f).Dmg(1.15f); T5 = TEXT("+15% blast radius, +15% damage."); }
		else if (Mode == EArenaFireMode::Projectile || Mode == EArenaFireMode::Hitscan) { G4.Proj(1).Dmg(1.05f); T4 = TEXT("+1 projectile, +5% damage."); G5.Proj(1).Dmg(1.1f); T5 = TEXT("+1 more projectile, +10% damage."); }
		else { G4.Dmg(1.2f).Range(1.1f); T4 = TEXT("+20% damage, +10% range."); G5.Dmg(1.2f).Rate(0.91f); T5 = TEXT("+20% damage, +10% fire rate."); }
		G5.KillBlast(0.2f);
		D.GigaTierMods[2] = G4;
		D.GigaTierMods[3] = G5;
		D.GigaTierDesc[2] = T4 + TEXT(" Kills make Giga Mode longer.");
		D.GigaTierDesc[3] = T5 + TEXT(" Kills explode. Giga Mode rains meteors.");
	}
}

namespace ArenaWeaponData
{
	void ExtendMastery2(TArray<FArenaWeaponDef>& T)
	{
		auto W = [&T](EArenaWeapon E) -> FArenaWeaponDef& { return T[(int32)E]; };
		Extend(W(EArenaWeapon::Pistol), TEXT("GUN KATA"), TEXT("every 12th shot fires a ring of 10 bullets"), TEXT("a ring every 6th shot"), FP().Ring(12), FP().Ring(6));
		Extend(W(EArenaWeapon::Revolver), TEXT("DEADLOCK"), TEXT("marked enemies take +35% damage"), TEXT("marked enemies take +70% damage"), FP().Mark(0.35f), FP().Mark(0.35f));
		Extend(W(EArenaWeapon::SMG), TEXT("HAILSTORM"), TEXT("hits have a 12% chance to arc lightning"), TEXT("24% lightning chance"), FP().Storm(0.12f), FP().Storm(0.12f));
		Extend(W(EArenaWeapon::AssaultRifle), TEXT("SMART ROUNDS"), TEXT("bullets are homing"), TEXT("hits jump to a second enemy for 50%"), FP().Homing(), FP().Jump(0.5f));
		Extend(W(EArenaWeapon::Shotgun), TEXT("DRAGON'S BREATH"), TEXT("pellets burn enemies for 35% damage"), TEXT("pellets burn for 70% damage"), FP().Burn(0.35f), FP().Burn(0.35f));
		Extend(W(EArenaWeapon::DoubleBarrel), TEXT("SLAMFIRE"), TEXT("every 8th kill explodes in a huge blast"), TEXT("every 4th kill explodes"), FP().Nova(8), FP().Nova(4));
		Extend(W(EArenaWeapon::Sniper), TEXT("TRACER"), TEXT("hits jump to a second enemy for 60%"), TEXT("jumps hit for 120%"), FP().Jump(0.6f), FP().Jump(0.6f));
		Extend(W(EArenaWeapon::Minigun), TEXT("MEATGRINDER"), TEXT("spare damage from kills hits the 2 nearest enemies"), TEXT("spare damage counts double"), FP().Over(1.f), FP().Over(1.f));
		Extend(W(EArenaWeapon::Laser), TEXT("ARC LENS"), TEXT("the beam has a 15% chance to arc lightning"), TEXT("30% lightning chance"), FP().Storm(0.15f), FP().Storm(0.15f));
		Extend(W(EArenaWeapon::Rocket), TEXT("FALLOUT"), TEXT("explosions burn enemies for 40% damage"), TEXT("explosions burn for 80% damage"), FP().Burn(0.4f), FP().Burn(0.4f));
		Extend(W(EArenaWeapon::GrenadeLauncher), TEXT("CRYO BOMBS"), TEXT("explosions have a 20% chance to freeze enemies solid"), TEXT("40% freeze chance"), FP().Freeze(0.2f), FP().Freeze(0.2f));
		W(EArenaWeapon::GrenadeLauncher).GigaTierDesc[2] = TEXT("11 bomblets that hunt enemies down. +15% blast radius, +12% damage. Kills make Giga Mode longer.");
		W(EArenaWeapon::GrenadeLauncher).GigaTierDesc[3] = TEXT("13 bomblets. All grenades stuck to a target blow together, +50% burst. Kills explode. Giga Mode rains meteors.");
		Extend(W(EArenaWeapon::Flamethrower), TEXT("PHOENIX"), TEXT("every 10th kill explodes in a huge blast"), TEXT("every 5th kill explodes"), FP().Nova(10), FP().Nova(5));
		Extend(W(EArenaWeapon::Railgun), TEXT("THUNDERBOLT"), TEXT("rails have a 50% chance to arc lightning"), TEXT("rails always arc lightning"), FP().Storm(0.5f), FP().Storm(0.5f));
		Extend(W(EArenaWeapon::Plasma), TEXT("SUPERNOVA"), TEXT("every 14th kill explodes in a huge blast"), TEXT("every 9th kill explodes"), FP().Nova(14), FP().Nova(9));
		Extend(W(EArenaWeapon::Gloves), TEXT("SEISMIC FISTS"), TEXT("punches jump to a second enemy for 60%"), TEXT("jumps hit for 120%"), FP().Jump(0.6f), FP().Jump(0.6f));
	}
}

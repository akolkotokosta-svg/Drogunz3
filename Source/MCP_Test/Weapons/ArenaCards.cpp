#include "ArenaCards.h"

namespace
{
	TArray<FArenaCardDef> BuildCards()
	{
		TArray<FArenaCardDef> T;
		T.SetNum((int32)EArenaCard::Count);
		EArenaSchool School = EArenaSchool::Gunplay;
		auto Add = [&](EArenaCard Id, int32 Rarity, const TCHAR* Name, TArray<FString> Tiers, bool bRepeat = false) -> FArenaCardDef&
		{
			FArenaCardDef& D = T[(int32)Id];
			D.Id = Id;
			D.Name = Name;
			D.School = School;
			D.Rarity = Rarity;
			D.Tiers = MoveTemp(Tiers);
			D.bRepeat = bRepeat;
			return D;
		};
		auto Mythic = [&](EArenaCard Id, EArenaSchool S, const TCHAR* Name, EArenaCard A, EArenaCard B, const TCHAR* Text)
		{
			School = S;
			FArenaCardDef& D = Add(Id, 4, Name, { Text });
			D.NeedA = A;
			D.NeedB = B;
		};
		using C = EArenaCard;

		School = EArenaSchool::Gunplay;
		Add(C::QuickTrigger, 0, TEXT("Quick Trigger"), { TEXT("Fire 6% faster"), TEXT("Fire 13% faster"), TEXT("Fire 22% faster") });
		Add(C::SharpenedRounds, 0, TEXT("Sharpened Rounds"), { TEXT("+6% damage"), TEXT("+14% damage"), TEXT("+24% damage") });
		Add(C::DeepMags, 0, TEXT("Deep Mags"), { TEXT("+20% magazine, reload 8% faster"), TEXT("+45% magazine, reload 16% faster"), TEXT("+80% magazine, reload 25% faster") });
		Add(C::Brawler, 0, TEXT("Brawler"), { TEXT("+15% damage to enemies within 4 m"), TEXT("+28% damage to enemies within 4 m"), TEXT("+45% damage to enemies within 4 m") });
		Add(C::Marksman, 0, TEXT("Marksman"), { TEXT("+15% damage to enemies beyond 8 m"), TEXT("+28% damage to enemies beyond 8 m"), TEXT("+45% damage to enemies beyond 8 m") });
		Add(C::RapidFire, 1, TEXT("Rapid Fire"), { TEXT("Fire 10% faster"), TEXT("Fire 20% faster"), TEXT("Fire 32% faster") });
		Add(C::HeavyRounds, 1, TEXT("Heavy Rounds"), { TEXT("+10% damage"), TEXT("+22% damage"), TEXT("+36% damage") });
		Add(C::Ricochet, 1, TEXT("Ricochet"), { TEXT("Shots bounce off walls once more"), TEXT("Shots bounce off walls 2 more times"), TEXT("Shots bounce off walls 3 more times") });
		Add(C::PiercingRounds, 1, TEXT("Piercing Rounds"), { TEXT("Bullets pierce 1 more enemy"), TEXT("Bullets pierce 2 more enemies"), TEXT("Bullets pierce 3 more enemies") });
		Add(C::GiantSlayer, 1, TEXT("Giant Slayer"), { TEXT("+25% damage to elites and bosses"), TEXT("+45% damage to elites and bosses"), TEXT("+70% damage to elites and bosses") });
		Add(C::TwinShot, 2, TEXT("Twin Shot"), { TEXT("+1 projectile per shot (each extra adds 40% damage)"), TEXT("+2 projectiles per shot (each extra adds 40% damage)") });
		Add(C::HollowPoints, 2, TEXT("Hollow Points"), { TEXT("+15% damage"), TEXT("+30% damage"), TEXT("+50% damage") });
		Add(C::BulletStorm, 2, TEXT("Bullet Storm"), { TEXT("Fire 15% faster"), TEXT("Fire 28% faster"), TEXT("Fire 45% faster") });
		Add(C::Overkill, 2, TEXT("Overkill"), { TEXT("Spare damage from a kill hits the 2 nearest enemies for 60%"), TEXT("Spare damage from a kill hits the 2 nearest enemies in full"), TEXT("Spare damage from a kill hits the 2 nearest enemies for 160%") });
		Add(C::Volatile, 2, TEXT("Volatile"), { TEXT("Kills explode for 30% damage"), TEXT("Kills explode for 45% damage"), TEXT("Kills explode for 65% damage") });
		Add(C::Hydra, 3, TEXT("Hydra"), { TEXT("+2 projectiles per shot (each extra adds 40% damage)"), TEXT("+3 projectiles per shot (each extra adds 40% damage)") });
		Add(C::DeathsHand, 3, TEXT("Death's Hand"), { TEXT("+25% damage"), TEXT("+50% damage") });
		Add(C::BulletHell, 3, TEXT("Bullet Hell"), { TEXT("Every 12th shot fires a ring of 10 bullets"), TEXT("Every 9th shot fires a ring of 14 bullets"), TEXT("Every 6th shot fires a ring of 18 bullets") });

		School = EArenaSchool::Blood;
		Add(C::ThickSkin, 0, TEXT("Thick Skin"), { TEXT("+10 max HP and heal 10"), TEXT("+10 more max HP and heal 10"), TEXT("+10 more max HP and heal 10") });
		Add(C::FieldDressing, 0, TEXT("Field Dressing"), { TEXT("Heal 30% of max HP") }, true);
		Add(C::Regeneration, 0, TEXT("Regeneration"), { TEXT("Heal 0.4 HP per second"), TEXT("Heal 0.8 HP per second"), TEXT("Heal 1.3 HP per second") });
		Add(C::Vitality, 1, TEXT("Vitality"), { TEXT("+20 max HP and heal 20"), TEXT("+20 more max HP and heal 20"), TEXT("+20 more max HP and heal 20") });
		Add(C::Vampirism, 1, TEXT("Vampirism"), { TEXT("Heal 0.2 HP per hit"), TEXT("Heal 0.4 HP per hit"), TEXT("Heal 0.7 HP per hit") });
		Add(C::Serrated, 1, TEXT("Serrated"), { TEXT("Hits make enemies bleed for 15% damage"), TEXT("Hits make enemies bleed for 30% damage"), TEXT("Hits make enemies bleed for 50% damage") });
		Add(C::Berserker, 2, TEXT("Berserker"), { TEXT("Up to +30% damage the more HP you are missing"), TEXT("Up to +50% damage the more HP you are missing"), TEXT("Up to +80% damage the more HP you are missing") });
		Add(C::Juggernaut, 2, TEXT("Juggernaut"), { TEXT("+40 max HP and full heal"), TEXT("+40 more max HP and full heal") });
		Add(C::Bloodlust, 2, TEXT("Bloodlust"), { TEXT("Heal 1 HP on every kill"), TEXT("Heal 2 HP on every kill"), TEXT("Heal 3 HP on every kill") });
		Add(C::BloodNova, 2, TEXT("Blood Nova"), { TEXT("Getting hurt sets off a blast around you, every 3 s"), TEXT("The blast is 60% stronger and wider"), TEXT("The blast is twice as strong and wider still") });
		Add(C::Undying, 3, TEXT("Undying"), { TEXT("+75 max HP and full heal"), TEXT("+75 more max HP and full heal") });

		School = EArenaSchool::Fire;
		Add(C::Kindling, 0, TEXT("Kindling"), { TEXT("Burning enemies take +12% damage"), TEXT("Burning enemies take +24% damage"), TEXT("Burning enemies take +40% damage") });
		Add(C::Incendiary, 1, TEXT("Incendiary"), { TEXT("Hits burn enemies for 15% damage"), TEXT("Hits burn enemies for 28% damage"), TEXT("Hits burn enemies for 45% damage") });
		Add(C::Pyroclasm, 1, TEXT("Pyroclasm"), { TEXT("+15% blast radius"), TEXT("+30% blast radius"), TEXT("+50% blast radius") });
		Add(C::FireTrail, 1, TEXT("Fire Trail"), { TEXT("Your dash leaves a trail of fire"), TEXT("The fire trail burns 60% hotter"), TEXT("The fire trail burns twice as hot and lasts longer") });
		Add(C::Wildfire, 2, TEXT("Wildfire"), { TEXT("Burning enemies set 2 others on fire when they die"), TEXT("Burning enemies set 3 others on fire when they die"), TEXT("Burning enemies set 5 others on fire when they die") });
		Add(C::FlameShield, 2, TEXT("Flame Shield"), { TEXT("Enemies within 3 m of you burn"), TEXT("Enemies within 4 m of you burn hotter"), TEXT("Enemies within 5 m of you burn hotter still") });
		Add(C::Meteor, 3, TEXT("Meteor"), { TEXT("A meteor explodes on an enemy every 6 s"), TEXT("A meteor explodes on an enemy every 4.5 s"), TEXT("A meteor explodes on an enemy every 3 s") });

		School = EArenaSchool::Frost;
		Add(C::ColdHands, 0, TEXT("Cold Hands"), { TEXT("Frost: slowed enemies take +12% damage"), TEXT("Frost: slowed enemies take +24% damage"), TEXT("Frost: slowed enemies take +40% damage") });
		Add(C::ChillingRounds, 1, TEXT("Chilling Rounds"), { TEXT("Frost: hits slow enemies for 0.5 s"), TEXT("Frost: hits slow enemies for 0.9 s"), TEXT("Frost: hits slow enemies for 1.5 s") });
		Add(C::IceArmor, 1, TEXT("Ice Armor"), { TEXT("Frost armor: take 10% less harm"), TEXT("Frost armor: take 18% less harm"), TEXT("Frost armor: take 26% less harm") });
		Add(C::Shatter, 2, TEXT("Shatter"), { TEXT("Frost: slowed enemies burst into ice when they die"), TEXT("The frost burst is 50% stronger"), TEXT("The frost burst is twice as strong") });
		Add(C::FrostNova, 2, TEXT("Frost Nova"), { TEXT("A frost nova bursts around you every 8 s"), TEXT("A frost nova bursts around you every 6.5 s"), TEXT("A frost nova bursts around you every 5 s") });
		Add(C::DeepFreeze, 3, TEXT("Deep Freeze"), { TEXT("6% chance to freeze an enemy solid for 1.2 s"), TEXT("10% chance to freeze an enemy solid for 1.2 s"), TEXT("15% chance to freeze an enemy solid for 1.2 s") });

		School = EArenaSchool::Storm;
		Add(C::Conductor, 0, TEXT("Conductor"), { TEXT("+20% lightning power"), TEXT("+45% lightning power"), TEXT("+80% lightning power") });
		Add(C::Static, 1, TEXT("Static"), { TEXT("Hits have a 10% chance to arc lightning to 2 enemies"), TEXT("Hits have a 14% chance to arc lightning to 3 enemies"), TEXT("Hits have a 18% chance to arc lightning to 4 enemies") });
		Add(C::Overload, 1, TEXT("Overload"), { TEXT("Crits shock every enemy near the target for 30%"), TEXT("Crits shock every enemy near the target for 50%"), TEXT("Crits shock every enemy near the target for 75%") });
		Add(C::Tesla, 2, TEXT("Tesla Field"), { TEXT("Lightning zaps 1 enemy within 4 m, twice a second"), TEXT("Lightning zaps 2 enemies within 5 m, twice a second"), TEXT("Lightning zaps 3 enemies within 6 m, twice a second") });
		Add(C::Thunderstrike, 3, TEXT("Thunderstrike"), { TEXT("Lightning strikes the nearest enemy every 3 s"), TEXT("Lightning strikes the nearest enemy every 2.2 s"), TEXT("Lightning strikes the nearest enemy every 1.5 s") });

		School = EArenaSchool::Shadow;
		Add(C::LightStep, 0, TEXT("Light Step"), { TEXT("Move 5% faster"), TEXT("Move another 5% faster"), TEXT("Move another 5% faster") });
		Add(C::SecondBreath, 0, TEXT("Second Breath"), { TEXT("Dash cooldown 8% shorter"), TEXT("Dash cooldown another 8% shorter"), TEXT("Dash cooldown another 8% shorter") });
		Add(C::Momentum, 0, TEXT("Momentum"), { TEXT("Up to +10% damage while moving"), TEXT("Up to +20% damage while moving"), TEXT("Up to +32% damage while moving") });
		Add(C::Deadeye, 1, TEXT("Deadeye"), { TEXT("+6% crit chance"), TEXT("+13% crit chance"), TEXT("+22% crit chance") });
		Add(C::GhostStep, 1, TEXT("Ghost Step"), { TEXT("Dash cooldown 15% shorter, 0.05 s longer invulnerable"), TEXT("Dash cooldown another 15% shorter, 0.05 s longer invulnerable") });
		Add(C::FirstBlood, 1, TEXT("First Blood"), { TEXT("+30% damage to unhurt enemies"), TEXT("+55% damage to unhurt enemies"), TEXT("+90% damage to unhurt enemies") });
		Add(C::Adrenaline, 1, TEXT("Adrenaline"), { TEXT("Fire 20% faster below 40% HP"), TEXT("Fire 40% faster below 40% HP"), TEXT("Fire 65% faster below 40% HP") });
		Add(C::Assassin, 2, TEXT("Assassin"), { TEXT("Crits hit 0.5x harder"), TEXT("Crits hit 1x harder"), TEXT("Crits hit 1.6x harder") });
		Add(C::Ambush, 2, TEXT("Ambush"), { TEXT("+35% damage for 2 s after a dash"), TEXT("+60% damage for 2 s after a dash"), TEXT("+95% damage for 2 s after a dash") });
		Add(C::ShadowClone, 2, TEXT("Shadow Clone"), { TEXT("Your dash leaves a clone that explodes"), TEXT("The clone's blast is 50% stronger"), TEXT("The clone's blast is twice as strong") });
		Add(C::Phantom, 3, TEXT("Phantom"), { TEXT("Dash cooldown 25% shorter, 0.1 s longer invulnerable, move 8% faster"), TEXT("Dash cooldown another 25% shorter, 0.1 s longer invulnerable, move 8% faster") });
		Add(C::Executioner, 3, TEXT("Executioner"), { TEXT("Execute: hits finish enemies below 8% HP"), TEXT("Execute: hits finish enemies below 12% HP"), TEXT("Execute: hits finish enemies below 17% HP") });

		School = EArenaSchool::Machine;
		Add(C::Overclock, 0, TEXT("Overclock"), { TEXT("Reload, charge and cool down 10% faster"), TEXT("Reload, charge and cool down 20% faster"), TEXT("Reload, charge and cool down 32% faster") });
		Add(C::Mines, 1, TEXT("Minelayer"), { TEXT("Drop a blast mine every 5 s"), TEXT("Drop a blast mine every 4 s"), TEXT("Drop a blast mine every 3 s") });
		Add(C::EchoChamber, 2, TEXT("Echo Chamber"), { TEXT("Every 7th bullet is doubled"), TEXT("Every 5th bullet is doubled"), TEXT("Every 4th bullet is doubled") });
		Add(C::Blades, 2, TEXT("Orbital Blades"), { TEXT("2 damage blades circle around you"), TEXT("3 damage blades circle around you"), TEXT("5 damage blades circle around you") });
		Add(C::Barrier, 2, TEXT("Barrier"), { TEXT("A barrier saves your HP from one hit every 16 s"), TEXT("A barrier saves your HP from one hit every 12 s"), TEXT("A barrier saves your HP from one hit every 8 s") });
		Add(C::Missiles, 2, TEXT("Missile Swarm"), { TEXT("Every 12 kills launch 4 homing missiles"), TEXT("Every 10 kills launch 6 homing missiles"), TEXT("Every 8 kills launch 8 homing missiles") });
		Add(C::Drone, 3, TEXT("Drone"), { TEXT("A drone follows you and fires bullets"), TEXT("2 drones follow you and fire bullets"), TEXT("3 drones follow you and fire bullets") });

		School = EArenaSchool::Warlord;
		Add(C::Student, 0, TEXT("Student of War"), { TEXT("+25% weapon mastery XP"), TEXT("+55% weapon mastery XP"), TEXT("+90% weapon mastery XP") });
		Add(C::Training, 1, TEXT("Training"), { TEXT("Your weapon in hand gains 1 mastery level") }, true);
		Add(C::DualWield, 1, TEXT("Quick Hands"), { TEXT("+25% damage for 3 s after swapping weapons"), TEXT("+45% damage for 3 s after swapping weapons"), TEXT("+70% damage for 3 s after swapping weapons") });
		Add(C::GigaHeart, 1, TEXT("Giga Heart"), { TEXT("Giga Mode charges 25% faster"), TEXT("Giga Mode charges 55% faster"), TEXT("Giga Mode charges 90% faster") });
		Add(C::LuckyStar, 1, TEXT("Lucky Star"), { TEXT("Epic and Legendary cards show up 5% more often"), TEXT("Epic and Legendary cards show up 10% more often"), TEXT("Epic and Legendary cards show up 16% more often") });
		Add(C::GigaCore, 2, TEXT("Giga Core"), { TEXT("Giga weapons deal +15% damage"), TEXT("Giga weapons deal +28% damage"), TEXT("Giga weapons deal +45% damage") });
		Add(C::WarMachine, 2, TEXT("War Machine"), { TEXT("Giga Mode lasts 2 s longer"), TEXT("Giga Mode lasts 4 s longer"), TEXT("Giga Mode lasts 6 s longer") });
		Add(C::FourthChoice, 3, TEXT("Fourth Choice"), { TEXT("Choose from 4 cards instead of 3") });
		Add(C::Grandmaster, 3, TEXT("Grandmaster"), { TEXT("+1.5% damage for every mastery level of the weapon in hand"), TEXT("+2.5% damage for every mastery level of the weapon in hand"), TEXT("+4% damage for every mastery level of the weapon in hand") });
		Add(C::GigaSpark, 3, TEXT("Giga Spark"), { TEXT("The weapon in hand gains 3 mastery levels, and its next Giga tier if it is ready") }, true);

		Mythic(C::InfernoEngine, EArenaSchool::Fire, TEXT("Inferno Engine"), C::Incendiary, C::Meteor, TEXT("Burning enemies explode when they die"));
		Mythic(C::AbsoluteZero, EArenaSchool::Frost, TEXT("Absolute Zero"), C::ChillingRounds, C::FrostNova, TEXT("Frost novas freeze enemies solid. Frozen enemies take double damage"));
		Mythic(C::StormKing, EArenaSchool::Storm, TEXT("Storm King"), C::Static, C::Thunderstrike, TEXT("All lightning arcs to 4 more enemies"));
		Mythic(C::BloodGod, EArenaSchool::Blood, TEXT("Blood God"), C::Bloodlust, C::Berserker, TEXT("Every kill gives +1% damage for 20 s, up to +60%"));
		Mythic(C::Reaper, EArenaSchool::Shadow, TEXT("Reaper"), C::Deadeye, C::Assassin, TEXT("Crits kill enemies below 30% HP"));
		Mythic(C::SwarmMind, EArenaSchool::Machine, TEXT("Swarm Mind"), C::Blades, C::Drone, TEXT("+2 blades and +2 drones, all with +50% damage"));
		Mythic(C::BulletGod, EArenaSchool::Gunplay, TEXT("Bullet God"), C::TwinShot, C::Ricochet, TEXT("All bullets are homing"));
		Mythic(C::Overlord, EArenaSchool::Warlord, TEXT("Overlord"), C::GigaCore, C::Grandmaster, TEXT("Giga Mode doubles your damage, and every kill makes it longer"));

		// Milestone cards: one per school.
		School = EArenaSchool::Gunplay;
		Add(C::GunKata, 3, TEXT("Gun Kata"), { TEXT("+20% damage, fire 10% faster"), TEXT("+35% damage, fire 20% faster") });
		School = EArenaSchool::Blood;
		Add(C::BloodHarvest, 2, TEXT("Blood Harvest"), { TEXT("+8% damage, heal 1 HP on every kill"), TEXT("+16% damage, heal 1.5 HP on every kill"), TEXT("+26% damage, heal 2 HP on every kill") });
		School = EArenaSchool::Fire;
		Add(C::Hellfire, 3, TEXT("Hellfire"), { TEXT("Hits burn enemies for 25% damage, +25% blast radius"), TEXT("Hits burn enemies for 45% damage, +50% blast radius") });
		School = EArenaSchool::Frost;
		Add(C::Permafrost, 2, TEXT("Permafrost"), { TEXT("Frost: hits slow for 0.8 s, slowed enemies take +12% damage"), TEXT("Frost: hits slow for 1.3 s, slowed enemies take +22% damage"), TEXT("Frost: hits slow for 2 s, slowed enemies take +35% damage") });
		School = EArenaSchool::Storm;
		Add(C::BallLightning, 2, TEXT("Ball Lightning"), { TEXT("Hits have an 8% chance to arc lightning, +25% lightning power"), TEXT("Hits have a 12% chance to arc lightning, +50% lightning power"), TEXT("Hits have a 16% chance to arc lightning, +75% lightning power") });
		School = EArenaSchool::Shadow;
		Add(C::KillerInstinct, 3, TEXT("Killer Instinct"), { TEXT("+10% crit chance, crits hit 0.4x harder"), TEXT("+18% crit chance, crits hit 0.8x harder") });
		School = EArenaSchool::Machine;
		Add(C::WarFactory, 2, TEXT("War Factory"), { TEXT("Machines deal +30% damage, fire 8% faster"), TEXT("Machines deal +60% damage, fire 14% faster"), TEXT("Machines deal +100% damage, fire 20% faster") });
		const TCHAR* Focus[8][2] = {
			{ TEXT("Gunplay Focus"), TEXT("+4% damage") }, { TEXT("Blood Focus"), TEXT("+12 max HP and heal 12") },
			{ TEXT("Fire Focus"), TEXT("Burns are 12% hotter") }, { TEXT("Frost Focus"), TEXT("Frost: slowed enemies take +6% damage") },
			{ TEXT("Storm Focus"), TEXT("+12% lightning power") }, { TEXT("Shadow Focus"), TEXT("+2% crit chance, crits hit 0.08x harder") },
			{ TEXT("Machine Focus"), TEXT("Machines deal +12% damage") }, { TEXT("Warlord Focus"), TEXT("+8% mastery XP, Giga Mode charges 8% faster") } };
		for (int32 i = 0; i < 8; ++i)
		{
			School = (EArenaSchool)i;
			Add((EArenaCard)((int32)C::FocusGunplay + i), 1, Focus[i][0], { Focus[i][1] }, true);
		}
		School = EArenaSchool::Warlord;
		Add(C::Ascension, 3, TEXT("Ascension"), { TEXT("+40% mastery XP, Giga Mode charges 40% faster"), TEXT("+80% mastery XP, Giga Mode charges 80% faster") });
		return T;
	}

	const TArray<FArenaCardDef>& Table()
	{
		static const TArray<FArenaCardDef> T = BuildCards();
		return T;
	}
}

namespace ArenaCards
{
	const FArenaCardDef& Get(EArenaCard Id) { return Table()[FMath::Clamp((int32)Id, 0, (int32)EArenaCard::Count - 1)]; }

	FString SchoolName(EArenaSchool S)
	{
		static const TCHAR* Names[] = { TEXT("GUNPLAY"), TEXT("BLOOD"), TEXT("FIRE"), TEXT("FROST"), TEXT("STORM"), TEXT("SHADOW"), TEXT("MACHINE"), TEXT("WARLORD") };
		return Names[FMath::Clamp((int32)S, 0, 7)];
	}

	FString SchoolBonus(EArenaSchool S, int32 Step)
	{
		static const TCHAR* Texts[8][BonusSteps] = {
			{ TEXT("+8% damage"), TEXT("+1 projectile"), TEXT("fire 10% faster"), TEXT("ONE MAN ARMY: +20% damage, bullets pierce 1 more") },
			{ TEXT("+25 max HP"), TEXT("heal 1 HP per kill, take 10% less harm"), TEXT("+40 max HP"), TEXT("IMMORTAL: one more revive this run") },
			{ TEXT("burns are 50% hotter"), TEXT("burning enemies take +20% damage"), TEXT("burns are 50% hotter again"), TEXT("HELL ON EARTH: burning enemies explode when they die") },
			{ TEXT("slows last twice as long"), TEXT("slowed enemies take +20% damage"), TEXT("5% chance to freeze enemies solid"), TEXT("ICE AGE: slowed enemies take +30% more damage") },
			{ TEXT("lightning arcs to 1 more enemy"), TEXT("+60% lightning power"), TEXT("lightning arcs to 2 more enemies"), TEXT("THUNDER GOD: +100% lightning power") },
			{ TEXT("+6% crit chance"), TEXT("crits hit 0.5x harder"), TEXT("+8% crit chance"), TEXT("NIGHTFALL: crits hit 1x harder") },
			{ TEXT("machines deal +30% damage"), TEXT("+1 blade and +1 drone"), TEXT("machines deal +40% damage"), TEXT("UPRISING: machines deal +60% damage") },
			{ TEXT("+30% mastery XP"), TEXT("Giga Mode charges 50% faster"), TEXT("Giga Mode lasts 3 s longer"), TEXT("CONQUEROR: Giga weapons deal +20% damage") },
		};
		return Texts[FMath::Clamp((int32)S, 0, 7)][FMath::Clamp(Step, 0, BonusSteps - 1)];
	}

	FString RarityName(int32 Rarity)
	{
		static const TCHAR* Names[] = { TEXT("COMMON"), TEXT("RARE"), TEXT("EPIC"), TEXT("LEGENDARY"), TEXT("MYTHIC") };
		return Names[FMath::Clamp(Rarity, 0, 4)];
	}

	FString Roman(int32 Tier)
	{
		static const TCHAR* R[] = { TEXT(""), TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V") };
		return R[FMath::Clamp(Tier, 0, 5)];
	}

	EArenaCard FromName(const FString& Name)
	{
		const FString N = Name.Replace(TEXT(" "), TEXT("")).ToLower();
		for (const FArenaCardDef& D : Table())
		{
			if (D.Name.Replace(TEXT(" "), TEXT("")).ToLower().StartsWith(N)) return D.Id;
		}
		return EArenaCard::Count;
	}
}

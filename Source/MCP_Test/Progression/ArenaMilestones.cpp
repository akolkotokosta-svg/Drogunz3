// Milestone and rank tables, counting, paying and unlocking (see ArenaMilestones.h).
#include "ArenaMilestones.h"
#include "ArenaCosmetics.h"
#include "ArenaProgressionSubsystem.h"
#include "MCP_Test.h"
#include "Weapons/ArenaCards.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponData.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

static_assert((int32)EArenaWeapon::Count == 15, "EArenaStat::Weapon0 needs one entry per weapon");
static_assert((int32)EArenaSchool::Count == 8, "EArenaStat::School0 needs one entry per school");

namespace
{
	struct FGoal
	{
		int32 Value;
		int32 Shards;
		EArenaUnlock Unlock = EArenaUnlock::None;
		int32 Index = 0;
		FGoal(int32 V, int32 S) : Value(V), Shards(S) {}
		FGoal(int32 V, int32 S, EArenaStartUpgrade U) : Value(V), Shards(S), Unlock(EArenaUnlock::Upgrade), Index((int32)U) {}
		FGoal(int32 V, int32 S, EArenaBoost B) : Value(V), Shards(S), Unlock(EArenaUnlock::Boost), Index((int32)B) {}
		FGoal(int32 V, int32 S, EArenaPerk P) : Value(V), Shards(S), Unlock(EArenaUnlock::Perk), Index((int32)P) {}
		FGoal(int32 V, int32 S, EArenaWeapon W) : Value(V), Shards(S), Unlock(EArenaUnlock::Weapon), Index((int32)W) {}
		FGoal(int32 V, int32 S, EArenaCard C) : Value(V), Shards(S), Unlock(EArenaUnlock::Card), Index((int32)C) {}
		FGoal(int32 V, int32 S, EArenaUnlock K, int32 I) : Value(V), Shards(S), Unlock(K), Index(I) {}
	};

	TArray<FArenaTrack> BuildTracks()
	{
		using S = EArenaStat;
		using U = EArenaStartUpgrade;
		using B = EArenaBoost;
		using P = EArenaPerk;
		using W = EArenaWeapon;
		TArray<FArenaTrack> All;
		int32 Cat = 0;
		// Ids are Prefix + value: the first milestones (Floor2, Boss1, Kills1000...) keep the ids they were saved with.
		auto Track = [&](const TCHAR* Prefix, const FString& Title, const TCHAR* Icon, S Stat, bool bOneRun, const FString& Text, const TArray<FGoal>& Goals, int32 Weapon = -1)
		{
			FArenaTrack T;
			T.Title = Title;
			T.Icon = Icon;
			T.Weapon = Weapon;
			T.Category = Cat;
			T.Stat = Stat;
			T.bOneRun = bOneRun;
			for (const FGoal& G : Goals)
			{
				FArenaTrackTier X;
				X.Id = FName(*FString::Printf(TEXT("%s%d"), Prefix, G.Value));
				X.Text = Text.Replace(TEXT("{n}"), *FString::FormatAsNumber(G.Value)).Replace(TEXT("{s}"), G.Value == 1 ? TEXT("") : TEXT("s"));
				X.Value = G.Value;
				X.Shards = FMath::Max(5, FMath::RoundToInt(G.Shards * 0.1f) * 5); // half of the first version: the goals alone paid for the whole shop
				X.Unlock = G.Unlock;
				X.Index = G.Index;
				T.Tiers.Add(X);
			}
			All.Add(T);
		};
		const TCHAR *Skull = TEXT("T_Icon_Skull"), *Dmg = TEXT("T_Icon_Damage"), *Move = TEXT("T_Icon_Move"), *Gold = TEXT("T_Icon_Gold"), *Crit = TEXT("T_Icon_Crit"),
			*HP = TEXT("T_Icon_Health"), *Fire = TEXT("T_Icon_Fire"), *Frost = TEXT("T_Icon_Frost"), *Shard = TEXT("T_Icon_Shard"), *Rate = TEXT("T_Icon_Rate"), *Ammo = TEXT("T_Icon_Ammo"), *Shots = TEXT("T_Icon_Shots");

		// ---------------------------------------------------------------- 0 DESCENT
		Track(TEXT("Floor"), TEXT("THE DEEP"), Move, S::Floor, true, TEXT("Reach floor {n}"), { { 2, 20 }, { 3, 35, W::Rocket }, { 4, 45, UArenaProgressionSubsystem::bDunesOpen ? EArenaUnlock::Level : EArenaUnlock::None, 0 }, { 5, 60, W::Railgun },
			{ 6, 75, P::OpeningHand }, { 8, 100, B::Phoenix }, { 10, 150, P::SecondChance }, { 12, 180 }, { 15, 250 }, { 20, 400 } });
		Track(TEXT("Rooms"), TEXT("WANDERER"), Move, S::Rooms, false, TEXT("Enter {n} rooms in total"), { { 25, 20 }, { 100, 40 }, { 250, 80 }, { 600, 150 }, { 1500, 300 } });
		Track(TEXT("RunRooms"), TEXT("NO WAY BACK"), Move, S::Rooms, true, TEXT("Enter {n} rooms in one run"), { { 8, 20 }, { 15, 40 }, { 25, 80 }, { 40, 150 } });
		Track(TEXT("Survive"), TEXT("STILL STANDING"), HP, S::Minutes, true, TEXT("Survive {n} minutes in one run"), { { 10, 30 }, { 15, 45 }, { 25, 80 }, { 40, 140 }, { 60, 250 } });
		Track(TEXT("Minutes"), TEXT("TIME SERVED"), Gold, S::Minutes, false, TEXT("Fight for {n} minutes in total"), { { 60, 30 }, { 180, 60, U::Regrowth }, { 600, 150 }, { 1500, 300 } });
		Track(TEXT("Runs"), TEXT("AGAIN"), Skull, S::Runs, false, TEXT("Play {n} Endless runs"), { { 5, 15 }, { 10, 30 }, { 25, 60 }, { 50, 100 }, { 100, 200 }, { 250, 400 } });
		if (UArenaProgressionSubsystem::bDunesOpen) Track(TEXT("Dunes"), TEXT("ZONE 02"), Fire, S::DunesFloor, true, TEXT("Reach floor {n} in THE DUNES"), { { 2, 40 }, { 4, 80 }, { 6, 140 }, { 10, 250 } });

		// ---------------------------------------------------------------- 1 SLAUGHTER
		Cat = 1;
		Track(TEXT("Kills"), TEXT("BODY COUNT"), Skull, S::Kills, false, TEXT("{n} kills in total"), { { 250, 15 }, { 1000, 40 }, { 2500, 60, B::GlassCannon }, { 5000, 100 }, { 10000, 160 }, { 20000, 250 }, { 50000, 500 } });
		Track(TEXT("RunKills"), TEXT("MASSACRE"), Skull, S::Kills, true, TEXT("{n} kills in one run"), { { 150, 30 }, { 250, 50 }, { 400, 80 }, { 700, 150 }, { 1000, 250 } });
		Track(TEXT("Elite"), TEXT("ELITE HUNTER"), Gold, S::Elites, false, TEXT("Kill {n} elites"), { { 10, 20 }, { 50, 50, P::EliteBounty }, { 200, 120 }, { 500, 250 } });
		Track(TEXT("Boss"), TEXT("WARDEN SLAYER"), Skull, S::Bosses, false, TEXT("Slay {n} Warden{s}"), { { 1, 25, W::Sniper }, { 3, 40, U::Hunter }, { 5, 60 }, { 10, 100, P::BossHunter }, { 20, 150 }, { 50, 300 } });
		Track(TEXT("RunBoss"), TEXT("KINGBREAKER"), Skull, S::Bosses, true, TEXT("Slay {n} Wardens in one run"), { { 2, 40 }, { 4, 100 }, { 7, 200 } });
		Track(TEXT("Multi"), TEXT("CHAIN REACTION"), Dmg, S::Multi, true, TEXT("Kill {n} enemies within 1 second"), { { 4, 20 }, { 7, 50 }, { 12, 100 }, { 20, 200 } });
		Track(TEXT("Crit"), TEXT("SHARP EYE"), Crit, S::Crits, false, TEXT("Land {n} crits"), { { 100, 15 }, { 1000, 40, U::DeadlyAim }, { 5000, 100 }, { 25000, 250 } });
		Track(TEXT("CritKill"), TEXT("BETWEEN THE EYES"), Crit, S::CritKills, false, TEXT("Kill {n} enemies with crits"), { { 50, 20 }, { 400, 50, U::Brutality }, { 2500, 120 } });
		Track(TEXT("BigHit"), TEXT("HEAVY HAND"), Dmg, S::BigHit, true, TEXT("Take {n} HP off an enemy in one hit"), { { 100, 20 }, { 250, 50 }, { 600, 120 }, { 1500, 250 } });
		Track(TEXT("Damage"), TEXT("RUIN"), Dmg, S::Damage, false, TEXT("Deal {n} damage in total"), { { 50000, 25 }, { 250000, 60 }, { 1000000, 150 }, { 5000000, 350 } });
		Track(TEXT("Blast"), TEXT("DEMOLITION"), Fire, S::BlastKills, false, TEXT("Kill {n} enemies with explosions"), { { 50, 20 }, { 250, 50, U::Demolition }, { 1500, 140 } });
		Track(TEXT("Burn"), TEXT("ARSONIST"), Fire, S::BurnKills, false, TEXT("Kill {n} burning or bleeding enemies"), { { 50, 20 }, { 300, 60 }, { 1500, 140 } });
		Track(TEXT("Frost"), TEXT("COLD BLOODED"), Frost, S::FrostKills, false, TEXT("Kill {n} slowed or frozen enemies"), { { 50, 20 }, { 300, 60 }, { 1500, 140 } });

		// Know your enemy: what you slay is what you may wear (ArenaCosmetics.cpp).
		Track(TEXT("Chaser"), TEXT("BLADE BREAKER"), Dmg, S::ChaserKills, false, TEXT("Kill {n} Rippers"), { { 100, 20 }, { 500, 60 } });
		Track(TEXT("Spider"), TEXT("PEST CONTROL"), Skull, S::SwarmKills, false, TEXT("Kill {n} spiders"), { { 100, 20 }, { 500, 60 } });
		Track(TEXT("Eye"), TEXT("EYE FOR AN EYE"), Crit, S::ShooterKills, false, TEXT("Kill {n} Watchers"), { { 50, 20 }, { 250, 60 } });
		Track(TEXT("Bull"), TEXT("MATADOR"), HP, S::ChargerKills, false, TEXT("Kill {n} bulls"), { { 50, 20 }, { 200, 60 } });
		Track(TEXT("Cat"), TEXT("BIG GAME"), Move, S::HunterKills, false, TEXT("Kill {n} Stalkers"), { { 50, 20 }, { 200, 60 } });
		Track(TEXT("Tumor"), TEXT("THE SURGEON"), HP, S::NestKills, false, TEXT("Cut out {n} tumors"), { { 5, 20 }, { 25, 60 } });

		// ---------------------------------------------------------------- 2 ARSENAL
		Cat = 2;
		Track(TEXT("Mastery"), TEXT("MASTER AT ARMS"), Gold, S::Mastery, true, TEXT("Reach mastery {n} with a weapon"), { { 5, 25 }, { 10, 50, U::Scholar }, { 15, 100 }, { 20, 200 } });
		Track(TEXT("Giga"), TEXT("BEYOND LIMITS"), Gold, S::GigaTier, true, TEXT("Bring a weapon to Giga tier {n}"), { { 1, 30 }, { 2, 60 }, { 3, 100 }, { 4, 160 }, { 5, 250 } });
		Track(TEXT("GigaMode"), TEXT("UNLEASHED"), Gold, S::GigaModes, false, TEXT("Use Giga Mode {n} times"), { { 5, 25, B::GigaReady }, { 25, 60, U::GigaBattery }, { 100, 150, P::GigaBlood } });
		Track(TEXT("Reload"), TEXT("LOCK AND LOAD"), Ammo, S::Reloads, false, TEXT("Reload {n} times"), { { 100, 15 }, { 500, 40, U::QuickLoader }, { 2000, 100, P::FastHands } });
		Track(TEXT("Perfect"), TEXT("PERFECT TIMING"), Rate, S::PerfectReloads, false, TEXT("{n} perfect reloads with the Assault Rifle"), { { 10, 25 }, { 75, 75 }, { 300, 150 } });
		Track(TEXT("Armory"), TEXT("ARMS DEALER"), Ammo, S::Armory, false, TEXT("Take {n} rewards from boss armories"), { { 3, 20 }, { 15, 50, U::BigMags }, { 50, 120 } });
		Track(TEXT("Guns"), TEXT("COLLECTOR"), Ammo, S::WeaponsOwned, false, TEXT("Own {n} starting weapons"), { { 5, 20 }, { 8, 50 }, { 12, 100 }, { 15, 200 } });
		for (int32 i = 0; i < (int32)EArenaWeapon::Count; ++i)
		{
			const FString Name = ArenaWeaponData::Get((EArenaWeapon)i).Name;
			const FString Prefix = FString::Printf(TEXT("W%s_"), *StaticEnum<EArenaWeapon>()->GetNameStringByValue(i));
			Track(*Prefix, Name, Ammo, (S)((int32)S::Weapon0 + i), false, FString::Printf(TEXT("Kill {n} enemies with the %s"), *Name),
				{ { 75, 20, EArenaUnlock::WeaponPower, i * 3 }, { 400, 50, EArenaUnlock::WeaponPower, i * 3 + 1 }, { 1500, 120, EArenaUnlock::WeaponPower, i * 3 + 2 } }, i);
		}

		// ---------------------------------------------------------------- 3 CARDS
		Cat = 3;
		Track(TEXT("Cards"), TEXT("GAMBLER"), Shots, S::Cards, false, TEXT("Take {n} cards"), { { 10, 15 }, { 50, 40, B::FullDeck }, { 100, 60, U::Fortune }, { 300, 120, P::FourthCard }, { 1000, 300 } });
		Track(TEXT("RunCards"), TEXT("FULL HOUSE"), Shots, S::Cards, true, TEXT("Take {n} cards in one run"), { { 8, 20 }, { 15, 50 }, { 25, 100 }, { 40, 200 } });
		Track(TEXT("Legend"), TEXT("LEGENDARY"), Gold, S::Legendaries, false, TEXT("Take {n} Legendary card{s}"), { { 1, 20 }, { 5, 50, B::LegendaryStart }, { 25, 120 }, { 100, 300 } });
		Track(TEXT("Mythic"), TEXT("MYTHMAKER"), Gold, S::Mythics, false, TEXT("Forge {n} Mythic card{s}"), { { 1, 60 }, { 5, 150 }, { 15, 300 } });
		Track(TEXT("Reroll"), TEXT("ONE MORE TRY"), Shard, S::Rerolls, false, TEXT("Reroll cards {n} times"), { { 5, 15, B::CardShark }, { 25, 40, P::CardSharp }, { 100, 120 } });
		const EArenaCard Legacy[] = { EArenaCard::GunKata, EArenaCard::BloodHarvest, EArenaCard::Hellfire, EArenaCard::Permafrost, EArenaCard::BallLightning, EArenaCard::KillerInstinct, EArenaCard::WarFactory, EArenaCard::Ascension };
		const TCHAR* SchoolIcon[] = { Shots, HP, Fire, Frost, Shard, Crit, Rate, Gold };
		for (int32 i = 0; i < (int32)EArenaSchool::Count; ++i)
		{
			const FString Name = ArenaCards::SchoolName((EArenaSchool)i);
			const FString Prefix = FString::Printf(TEXT("School_%s_"), *Name);
			Track(*Prefix, FString::Printf(TEXT("SCHOOL OF %s"), *Name), SchoolIcon[i], (S)((int32)S::School0 + i), false, FString::Printf(TEXT("Take {n} %s cards"), *Name),
				{ { 5, 15 }, { 20, 40, Legacy[i] }, { 60, 120 } });
		}

		// ---------------------------------------------------------------- 4 SURVIVAL
		Cat = 4;
		Track(TEXT("Streak"), TEXT("UNTOUCHED"), Move, S::Streak, true, TEXT("Kill {n} enemies in a row without getting hurt"), { { 20, 20 }, { 50, 50 }, { 100, 100, P::ThickHide }, { 200, 200 } });
		Track(TEXT("Clean"), TEXT("FLAWLESS"), Move, S::CleanRooms, false, TEXT("Leave {n} rooms without getting hurt in them"), { { 3, 20 }, { 15, 60 }, { 50, 140 } });
		Track(TEXT("Low"), TEXT("ON THE EDGE"), HP, S::LowKills, false, TEXT("Kill {n} enemies while under 30% HP"), { { 25, 20 }, { 150, 60 }, { 600, 150 } });
		Track(TEXT("Dash"), TEXT("SHADOW"), Move, S::Dashes, false, TEXT("Dash {n} times"), { { 100, 10 }, { 1000, 40 }, { 5000, 100 } });
		Track(TEXT("Hurt"), TEXT("HARD TO KILL"), HP, S::Hurt, false, TEXT("Take {n} damage and live"), { { 500, 15 }, { 2500, 50, U::Resolve }, { 10000, 150 } });
		Track(TEXT("Heal"), TEXT("BLOOD BANK"), HP, S::Healed, false, TEXT("Heal {n} HP"), { { 250, 15 }, { 1500, 50, U::BloodDrinker }, { 8000, 150 } });
		Track(TEXT("Death"), TEXT("OLD FRIEND"), Skull, S::Deaths, false, TEXT("Die {n} time{s}"), { { 1, 10 }, { 10, 40 }, { 50, 100 } });

		// ---------------------------------------------------------------- 5 FORTUNE
		Cat = 5;
		Track(TEXT("Earn"), TEXT("SHARD BARON"), Shard, S::Shards, false, TEXT("Earn {n} shards in total"), { { 250, 15 }, { 1000, 40 }, { 3000, 100 }, { 10000, 250 } });
		Track(TEXT("RunEarn"), TEXT("BIG HAUL"), Shard, S::Shards, true, TEXT("Earn {n} shards in one run"), { { 75, 20 }, { 150, 40 }, { 300, 80 }, { 600, 150 } });
		Track(TEXT("Upgrade"), TEXT("SELF MADE"), Gold, S::UpgradeLevels, false, TEXT("Buy {n} levels of starting upgrades"), { { 5, 20 }, { 15, 50 }, { 30, 100 }, { 60, 200 }, { 90, 400 } });
		Track(TEXT("Perk"), TEXT("PERMANENT"), Gold, S::PerksOwned, false, TEXT("Own {n} perk{s}"), { { 1, 25 }, { 4, 75 }, { 8, 150 }, { 16, 400 } });
		Track(TEXT("Boost"), TEXT("BIG SPENDER"), Shard, S::BoostsUsed, false, TEXT("Use {n} boosts"), { { 3, 15 }, { 15, 50 }, { 50, 120 } });
		return All;
	}

	constexpr double EPS = 0.001;
}

namespace ArenaMilestones
{
	const TArray<FArenaTrack>& Tracks()
	{
		static const TArray<FArenaTrack> T = BuildTracks();
		return T;
	}

	const TArray<FString>& Categories()
	{
		static const TArray<FString> C = { TEXT("DESCENT"), TEXT("SLAUGHTER"), TEXT("ARSENAL"), TEXT("CARDS"), TEXT("SURVIVAL"), TEXT("FORTUNE") };
		return C;
	}

	const TArray<FArenaRank>& Ranks()
	{
		// Rewards are applied in SlotCount, UpgradeCap, GrowthCap, BuildRunMods, ApplyUpgradeSteps and GiveStartCards.
		static const TArray<FArenaRank> R = {
			{ 0,   TEXT("NOBODY"),   TEXT("") },
			{ 5,   TEXT("GUNHAND"),  TEXT("+1 card reroll in every run") },
			{ 12,  TEXT("KILLER"),   TEXT("A 4th slot for starting upgrades") },
			{ 20,  TEXT("HUNTER"),   TEXT("Starting upgrades go up to level 6") },
			{ 30,  TEXT("ENFORCER"), TEXT("+15 max HP in every run") },
			{ 42,  TEXT("SLAYER"),   TEXT("+5% damage with every weapon") },
			{ 55,  TEXT("REAPER"),   TEXT("A 5th slot for starting upgrades") },
			{ 70,  TEXT("WARLORD"),  TEXT("Starting upgrades go up to level 7") },
			{ 90,  TEXT("LEGEND"),   TEXT("Starting upgrades grow for 8 floors instead of 5") },
			{ 115, TEXT("MYTH"),     TEXT("Start every run with a random Epic card") },
			{ 150, TEXT("DROGUNZ"),  TEXT("A 6th slot for starting upgrades") },
		};
		return R;
	}

	FName StatName(int32 Stat)
	{
		static const TCHAR* Names[] = { TEXT("Floor"), TEXT("Rooms"), TEXT("Minutes"), TEXT("Runs"), TEXT("DunesFloor"), TEXT("Kills"), TEXT("Elites"), TEXT("Bosses"), TEXT("Shards"), TEXT("Deaths"),
			TEXT("Multi"), TEXT("Streak"), TEXT("CleanRooms"), TEXT("Crits"), TEXT("CritKills"), TEXT("BigHit"), TEXT("Damage"), TEXT("BlastKills"), TEXT("BurnKills"), TEXT("FrostKills"), TEXT("LowKills"),
			TEXT("Mastery"), TEXT("GigaTier"), TEXT("GigaModes"), TEXT("Reloads"), TEXT("PerfectReloads"), TEXT("Armory"), TEXT("Cards"), TEXT("Legendaries"), TEXT("Mythics"), TEXT("Rerolls"),
			TEXT("Dashes"), TEXT("Hurt"), TEXT("Healed"), TEXT("BoostsUsed"), TEXT("WeaponsOwned"), TEXT("UpgradeLevels"), TEXT("PerksOwned"),
			TEXT("ChaserKills"), TEXT("SwarmKills"), TEXT("ShooterKills"), TEXT("ChargerKills"), TEXT("HunterKills"), TEXT("NestKills") };
		static_assert(UE_ARRAY_COUNT(Names) == (int32)EArenaStat::School0, "one name per stat");
		if (Stat < (int32)EArenaStat::School0) return Names[Stat];
		if (Stat < (int32)EArenaStat::Weapon0) return FName(*(TEXT("School_") + ArenaCards::SchoolName((EArenaSchool)(Stat - (int32)EArenaStat::School0))));
		return FName(*(TEXT("Weapon_") + StaticEnum<EArenaWeapon>()->GetNameStringByValue(Stat - (int32)EArenaStat::Weapon0)));
	}

	static FString PlainUnlock(const FArenaTrackTier& T)
	{
		switch (T.Unlock)
		{
		case EArenaUnlock::Weapon: return TEXT("Weapon: ") + ArenaWeaponData::Get((EArenaWeapon)T.Index).Name;
		case EArenaUnlock::Level: return TEXT("Level: THE DUNES");
		case EArenaUnlock::Upgrade: return TEXT("Upgrade: ") + UArenaProgressionSubsystem::ItemName(T.Unlock, T.Index);
		case EArenaUnlock::Boost: return TEXT("Boost: ") + UArenaProgressionSubsystem::ItemName(T.Unlock, T.Index);
		case EArenaUnlock::Perk: return TEXT("Perk: ") + UArenaProgressionSubsystem::ItemName(T.Unlock, T.Index);
		case EArenaUnlock::Card: return TEXT("Card: ") + ArenaCards::Get((EArenaCard)T.Index).Name.ToUpper();
		case EArenaUnlock::WeaponPower: return FString::Printf(TEXT("+%d%% %s damage"), FMath::RoundToInt(WeaponPower[T.Index % 3]), *ArenaWeaponData::Get((EArenaWeapon)(T.Index / 3)).Name);
		default: return FString();
		}
	}

	FString UnlockText(const FArenaTrackTier& T)
	{
		const FString A = PlainUnlock(T), B = ArenaCosmetics::RewardText(T.Id);
		return A.IsEmpty() ? B : B.IsEmpty() ? A : A + TEXT("  +  ") + B;
	}

	const FArenaTrackTier* Find(EArenaUnlock Kind, int32 Index, int32* OutTrack)
	{
		const TArray<FArenaTrack>& All = Tracks();
		for (int32 i = 0; i < All.Num(); ++i)
		{
			for (const FArenaTrackTier& T : All[i].Tiers)
			{
				if (T.Unlock != Kind || T.Index != Index) continue;
				if (OutTrack) *OutTrack = i;
				return &T;
			}
		}
		return nullptr;
	}

	void Add(const UObject* Context, EArenaStat Stat, double N)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		if (UArenaProgressionSubsystem* P = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr) P->CountStat(Stat, N, false);
	}

	void Max(const UObject* Context, EArenaStat Stat, double Value)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		if (UArenaProgressionSubsystem* P = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr) P->CountStat(Stat, Value, true);
	}
}

// ============================================================================ counting
void UArenaProgressionSubsystem::CountStat(EArenaStat Stat, double N, bool bMax)
{
	if (!bRunActive) return;
	double& V = RunStat[(int32)Stat];
	V = bMax ? FMath::Max(V, N) : V + N;
	if (Stat == EArenaStat::Hurt)
	{
		RunStreak = 0;
		bRoomHurt = true;
	}
}

void UArenaProgressionSubsystem::LoadStats()
{
	for (int32 i = 0; i < (int32)EArenaStat::Count; ++i)
	{
		const double* T = Profile->StatTotal.Find(ArenaMilestones::StatName(i));
		const double* B = Profile->StatBest.Find(ArenaMilestones::StatName(i));
		StatTotal[i] = T ? *T : 0.0;
		StatBest[i] = B ? *B : 0.0;
		RunStat[i] = 0.0;
	}
	if (Profile->bStatsSeeded) return;

	// First start with the expanded milestones: what was recorded before counts.
	const FArenaRecords& R = Profile->Records;
	auto Seed = [this](EArenaStat S, double Total, double Best)
	{
		StatTotal[(int32)S] = FMath::Max(StatTotal[(int32)S], Total);
		StatBest[(int32)S] = FMath::Max(StatBest[(int32)S], Best);
	};
	Seed(EArenaStat::Kills, R.TotalKills, R.MostKills);
	Seed(EArenaStat::Elites, R.TotalEliteKills, 0);
	Seed(EArenaStat::Bosses, R.TotalBossKills, 0);
	Seed(EArenaStat::Runs, R.TotalRuns, 0);
	Seed(EArenaStat::Minutes, R.TotalSeconds / 60.0, R.LongestRun / 60.0);
	Seed(EArenaStat::Shards, R.TotalShardsEarned, R.MostShards);
	Seed(EArenaStat::Floor, 0, R.BestFloor);
	double Rooms = 0.0;
	for (const FArenaRunRecord& H : Profile->History)
	{
		Rooms += H.Rooms;
		Seed(EArenaStat::Elites, 0, H.EliteKills);
		Seed(EArenaStat::Bosses, 0, H.BossKills);
	}
	Seed(EArenaStat::Rooms, Rooms, R.BestRooms);
	Seed(EArenaStat::Deaths, CountDeaths(), 0);
	Profile->bStatsSeeded = true;
	StoreStats();
}

void UArenaProgressionSubsystem::StoreStats()
{
	for (int32 i = 0; i < (int32)EArenaStat::Count; ++i)
	{
		if (StatTotal[i] > 0.0) Profile->StatTotal.Add(ArenaMilestones::StatName(i), StatTotal[i]);
		if (StatBest[i] > 0.0) Profile->StatBest.Add(ArenaMilestones::StatName(i), StatBest[i]);
	}
}

void UArenaProgressionSubsystem::FoldRunStats()
{
	for (int32 i = 0; i < (int32)EArenaStat::Count; ++i)
	{
		StatTotal[i] += RunStat[i];
		StatBest[i] = FMath::Max(StatBest[i], RunStat[i]);
		RunStat[i] = 0.0;
	}
	StoreStats();
}

double UArenaProgressionSubsystem::TrackValue(const FArenaTrack& T) const
{
	const int32 i = (int32)T.Stat;
	if (!Profile) return 0.0;
	switch (T.Stat)
	{
	case EArenaStat::WeaponsOwned: return Profile->UnlockedWeapons.Num();
	case EArenaStat::PerksOwned: return Profile->PerksOwned.Num();
	case EArenaStat::UpgradeLevels:
	{
		int32 N = 0;
		for (const int32 L : Profile->UpgradeLevels) N += L;
		return N;
	}
	default: break;
	}
	const double Now = bRunActive ? RunStat[i] : 0.0;
	return T.bOneRun ? FMath::Max(StatBest[i], Now) : StatTotal[i] + Now;
}

// ============================================================================ paying
int32 UArenaProgressionSubsystem::ClaimMilestones(bool bDuringRun)
{
	if (!Profile) return 0;
	int32 Paid = 0;
	for (const FArenaTrack& T : ArenaMilestones::Tracks())
	{
		const double Value = TrackValue(T);
		for (const FArenaTrackTier& M : T.Tiers)
		{
			if (Value + EPS < M.Value) break;
			if (Profile->Milestones.Contains(M.Id)) continue;
			Profile->Milestones.Add(M.Id);
			Profile->MilestonesNew.AddUnique(M.Id);
			Paid += M.Shards;
			GiveShards(M.Shards);
			const FString Unlock = ArenaMilestones::UnlockText(M);
			if (bDuringRun)
			{
				Run.Milestones.Add(Unlock.IsEmpty() ? M.Text : FString::Printf(TEXT("%s (%s)"), *M.Text, *Unlock));
				Run.BonusShards += M.Shards;
				Run.MilestoneShards += M.Shards;
				if (!Unlock.IsEmpty()) Run.Unlocks.Add(Unlock);
				Toast(Unlock.IsEmpty() ? FString::Printf(TEXT("MILESTONE: %s  +%d SHARDS"), *M.Text, M.Shards)
					: FString::Printf(TEXT("UNLOCKED  %s   (%s, +%d SHARDS)"), *Unlock, *M.Text, M.Shards), FLinearColor(1.f, 0.8f, 0.2f));
			}
			else
			{
				UE_LOG(LogArenaWeapons, Log, TEXT("Progression: milestone %s, +%d shards"), *M.Text, M.Shards);
			}
		}
	}
	if (Paid > 0)
	{
		CheckWeaponUnlocks(false);
		const int32 Rank = GetRank();
		if (Rank > Profile->RankSeen)
		{
			Profile->RankSeen = Rank;
			const FArenaRank& R = ArenaMilestones::Ranks()[Rank];
			if (bDuringRun) Toast(FString::Printf(TEXT("NEW RANK: %s   %s"), *R.Name, *R.Reward), FLinearColor(1.f, 0.8f, 0.2f));
			if (bRunActive) RefreshRunMods();
		}
		else if (bRunActive) RefreshRunMods(); // weapon damage goals and new cards count at once
		SaveProfile();
	}
	return Paid;
}

int32 UArenaProgressionSubsystem::CountClaimed() const
{
	int32 N = 0;
	if (Profile) for (const FArenaTrack& T : ArenaMilestones::Tracks()) for (const FArenaTrackTier& M : T.Tiers) N += Profile->Milestones.Contains(M.Id) ? 1 : 0;
	return N;
}

int32 UArenaProgressionSubsystem::GetRank() const
{
	const int32 Done = CountClaimed();
	const TArray<FArenaRank>& R = ArenaMilestones::Ranks();
	int32 Rank = 0;
	while (R.IsValidIndex(Rank + 1) && Done >= R[Rank + 1].Need) ++Rank;
	return Rank;
}

bool UArenaProgressionSubsystem::IsClaimed(FName Id) const { return Profile && Profile->Milestones.Contains(Id); }
bool UArenaProgressionSubsystem::IsNewMilestone(FName Id) const { return Profile && Profile->MilestonesNew.Contains(Id); }
int32 UArenaProgressionSubsystem::CountNewMilestones() const { return Profile ? Profile->MilestonesNew.Num() : 0; }

void UArenaProgressionSubsystem::ClearNewMilestones()
{
	if (!Profile || Profile->MilestonesNew.Num() == 0) return;
	Profile->MilestonesNew.Reset();
	SaveProfile();
}

FString UArenaProgressionSubsystem::LockText(EArenaUnlock Kind, int32 Index) const
{
	const FArenaTrackTier* T = ArenaMilestones::Find(Kind, Index);
	return !T || IsClaimed(T->Id) ? FString() : T->Text;
}

FString UArenaProgressionSubsystem::ItemName(EArenaUnlock Kind, int32 Index)
{
	if (Kind == EArenaUnlock::Upgrade) return UpgradeDefs()[Index].Name;
	if (Kind == EArenaUnlock::Boost) return BoostDefs()[Index].Name;
	if (Kind == EArenaUnlock::Perk) return PerkDefs()[Index].Name;
	return FString();
}

// Rank rewards. The player's rank is read when it is needed, so nothing has to be saved twice.
int32 UArenaProgressionSubsystem::SlotCount() const { const int32 R = GetRank(); return MaxEquipped + (R >= 2 ? 1 : 0) + (R >= 6 ? 1 : 0) + (R >= 10 ? 1 : 0); }
int32 UArenaProgressionSubsystem::UpgradeCap() const { const int32 R = GetRank(); return MaxUpgradeLevel + (R >= 3 ? 1 : 0) + (R >= 7 ? 1 : 0); }
int32 UArenaProgressionSubsystem::GrowthCap() const { return GetRank() >= 8 ? 8 : MaxGrowthSteps; }

// ============================================================================ testing
namespace
{
	FAutoConsoleCommandWithWorldAndArgs StatsCmd(TEXT("Drogunz.Milestones"), TEXT("List every milestone with its progress. Drogunz.Milestones check: look for mistakes in the table."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
			UArenaProgressionSubsystem* P = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
			if (!P) return;
			TSet<FName> Ids;
			int32 N = 0, Shards = 0, Dup = 0, Done = 0;
			for (const FArenaTrack& T : ArenaMilestones::Tracks())
			{
				FString Line = FString::Printf(TEXT("%s: %.1f of"), *T.Title, P->TrackValue(T));
				for (const FArenaTrackTier& M : T.Tiers)
				{
					bool bHad = false;
					Ids.Add(M.Id, &bHad);
					Dup += bHad ? 1 : 0;
					++N;
					Shards += M.Shards;
					Done += P->IsClaimed(M.Id) ? 1 : 0;
					Line += FString::Printf(TEXT("  %.0f%s"), M.Value, P->IsClaimed(M.Id) ? TEXT("*") : TEXT(""));
				}
				UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *Line);
			}
			UE_LOG(LogArenaWeapons, Log, TEXT("MILESTONES %d in %d tracks, %d shards, %d done, rank %d, duplicate ids %d"), N, ArenaMilestones::Tracks().Num(), Shards, Done, P->GetRank(), Dup);
		}));

	FAutoConsoleCommandWithWorldAndArgs StatCmd(TEXT("Dev.Stat"), TEXT("Dev.Stat <index> <amount>: add to a milestone counter of the run in progress (testing)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 2) return;
			ArenaMilestones::Add(World, (EArenaStat)FMath::Clamp(FCString::Atoi(*Args[0]), 0, (int32)EArenaStat::Count - 1), FCString::Atod(*Args[1]));
		}));
}

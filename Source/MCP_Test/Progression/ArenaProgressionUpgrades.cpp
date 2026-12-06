// Progression stage 4: starting upgrades (own many, equip 3, grow per floor) and Shard Shop boosts.
// Endless only. Values are small on purpose so the 2026-12-02 balance pass still holds.
#include "ArenaProgressionSubsystem.h"
#include "MCP_Test.h"
#include "Weapons/ArenaWeaponComponent.h"
#include "Weapons/ArenaWeaponData.h"
#include "Progression/ArenaProfileSave.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/IConsoleManager.h"

namespace
{
	FProperty* Prop(const UObject* Obj, FName Name)
	{
		return Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
	}

	float GetF(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* P = Prop(Obj, Name);
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(P)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	void SetF(UObject* Obj, FName Name, float V)
	{
		FProperty* P = Prop(Obj, Name);
		if (FDoubleProperty* D = CastField<FDoubleProperty>(P)) D->SetPropertyValue_InContainer(Obj, V);
		else if (FFloatProperty* F = CastField<FFloatProperty>(P)) F->SetPropertyValue_InContainer(Obj, V);
	}

	UObject* GetO(const UObject* Obj, FName Name)
	{
		const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Prop(Obj, Name));
		return P ? P->GetObjectPropertyValue_InContainer(Obj) : nullptr;
	}

	void CallNum(UObject* Obj, FName Function, double Value)
	{
		UFunction* Fn = Obj ? Obj->FindFunction(Function) : nullptr;
		if (!Fn) return;
		uint8* Buffer = (uint8*)FMemory_Alloca(FMath::Max<int32>(Fn->ParmsSize, 1));
		FMemory::Memzero(Buffer, Fn->ParmsSize);
		for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (FIntProperty* I = CastField<FIntProperty>(*It)) { I->SetPropertyValue_InContainer(Buffer, (int32)Value); break; }
			if (FDoubleProperty* D = CastField<FDoubleProperty>(*It)) { D->SetPropertyValue_InContainer(Buffer, Value); break; }
			if (FFloatProperty* F = CastField<FFloatProperty>(*It)) { F->SetPropertyValue_InContainer(Buffer, (float)Value); break; }
		}
		Obj->ProcessEvent(Fn, Buffer);
	}

	FString Num(float V)
	{
		return FMath::IsNearlyEqual(V, FMath::RoundToFloat(V)) ? FString::FromInt(FMath::RoundToInt(V)) : FString::SanitizeFloat(FMath::RoundToFloat(V * 10.f) / 10.f);
	}
}

// ============================================================================ tables
const TArray<UArenaProgressionSubsystem::FUpgradeDef>& UArenaProgressionSubsystem::UpgradeDefs()
{
	static const TArray<FUpgradeDef> Defs = {
		{ TEXT("VITALITY"),    TEXT("More max HP."),                         8.f, 4.f,  TEXT(" max HP"),            TEXT("UpgHealth") },
		{ TEXT("FIREPOWER"),   TEXT("More damage with every weapon."),       4.f, 2.f,  TEXT("% damage"),          TEXT("UpgDamage") },
		{ TEXT("AGILITY"),     TEXT("Move faster."),                         2.f, 1.f,  TEXT("% move speed"),      TEXT("UpgSpeed") },
		{ TEXT("REFLEXES"),    TEXT("Shorter dash cooldown."),               4.f, 2.f,  TEXT("% dash cooldown"),   TEXT("UpgDash") },
		{ TEXT("RAPID HANDS"), TEXT("Fire faster with every weapon."),       3.f, 1.5f, TEXT("% fire rate"),       NAME_None },
		{ TEXT("SHARD SENSE"), TEXT("Earn more shards from every run."),     3.f, 1.f,  TEXT("% shards"),          NAME_None },
	};
	return Defs;
}

int32 UArenaProgressionSubsystem::UpgradeCost(int32 CurrentLevel)
{
	static const int32 Costs[] = { 15, 30, 50, 75, 100 };
	return CurrentLevel >= 0 && CurrentLevel < MaxUpgradeLevel ? Costs[CurrentLevel] : 0;
}

const TArray<UArenaProgressionSubsystem::FBoostDef>& UArenaProgressionSubsystem::BoostDefs()
{
	static const TArray<FBoostDef> Defs = {
		{ TEXT("REVIVE"),         TEXT("The first time you die, get back up with half HP and a shockwave."), 60 },
		{ TEXT("VETERAN"),        TEXT("Your starting weapon begins at mastery level 2."),                  40 },
		{ TEXT("ARMORY REROLL"),  TEXT("Reroll the boss armory offers once."),                              25 },
		{ TEXT("SHARD RUSH"),     TEXT("+25% shards from this run."),                                        30 },
		{ TEXT("SECOND WIND"),    TEXT("The first time you drop under 25% HP, heal 40%."),                   45 },
		{ TEXT("GIGA START"),     TEXT("Your starting weapon begins at mastery 3 with its Giga."),          120 },
		{ TEXT("ARMORY PLUS"),    TEXT("Every boss armory offers one more weapon."),                         50 },
		{ TEXT("MASTERY TOME"),   TEXT("+50% weapon mastery XP this run."),                                  50 },
		{ TEXT("IRON SKIN"),      TEXT("+25 max HP this run."),                                              40 },
		{ TEXT("OVERCLOCK"),      TEXT("+15% fire rate with every weapon this run."),                        45 },
		{ TEXT("EXECUTIONER"),    TEXT("Every hit finishes enemies left under 10% HP."),                     55 },
		{ TEXT("BOSS BOUNTY"),    TEXT("+50 shards for every boss you kill."),                               40 },
		{ TEXT("STARTER PACK"),   TEXT("Start with a second random weapon you own."),                        80 },
		{ TEXT("LUCKY VARIANT"),  TEXT("Your starting weapon gets a random special variant."),               35 },
	};
	return Defs;
}

const TArray<UArenaProgressionSubsystem::FBoostDef>& UArenaProgressionSubsystem::PerkDefs()
{
	static const TArray<FBoostDef> Defs = {
		{ TEXT("ARMORY EXPANSION"), TEXT("Every boss armory offers one more weapon. Forever."),                 300 },
		{ TEXT("MASTERY MEMORY"),   TEXT("Every weapon starts each run at mastery 1."),                         250 },
		{ TEXT("GIGA INSIGHT"),     TEXT("Giga tiers unlock one mastery level earlier (2 / 5 / 8)."),          400 },
		{ TEXT("DEEP POCKETS"),     TEXT("+20% magazine size for every weapon."),                              200 },
		{ TEXT("BLOOD PACT"),       TEXT("+1 HP for every kill."),                                              250 },
		{ TEXT("SCAVENGER"),        TEXT("+10% shards from every run."),                                        150 },
		{ TEXT("KEEN EYE"),         TEXT("+5% crit chance with every weapon."),                                 200 },
	};
	return Defs;
}

bool UArenaProgressionSubsystem::HasPerk(EArenaPerk Perk) const
{
	return Profile && Profile->PerksOwned.Contains((int32)Perk);
}

TArray<FArenaPerkInfo> UArenaProgressionSubsystem::GetPerks() const
{
	TArray<FArenaPerkInfo> Out;
	for (int32 i = 0; i < (int32)EArenaPerk::Count; ++i)
	{
		FArenaPerkInfo I;
		I.Perk = (EArenaPerk)i;
		I.Name = PerkDefs()[i].Name;
		I.Description = PerkDefs()[i].Desc;
		I.Cost = PerkDefs()[i].Cost;
		I.bOwned = HasPerk(I.Perk);
		Out.Add(I);
	}
	return Out;
}

bool UArenaProgressionSubsystem::TryBuyPerk(EArenaPerk Perk)
{
	const int32 i = (int32)Perk;
	if (!Profile || i < 0 || i >= (int32)EArenaPerk::Count || HasPerk(Perk)) return false;
	if (!SpendShards(PerkDefs()[i].Cost)) return false;
	Profile->PerksOwned.AddUnique(i);
	SaveProfile();
	return true;
}

void UArenaProgressionSubsystem::ApplyRunMods(APawn* Pawn)
{
	UArenaWeaponComponent* W = Pawn ? Pawn->FindComponentByClass<UArenaWeaponComponent>() : nullptr;
	if (!W) return;
	auto Boost = [this](EArenaBoost B) { return RunBoosts[(int32)B]; };
	FArenaRunMods M;
	if (Boost(EArenaBoost::MasteryTome)) M.XPMult = 1.5f;
	if (Boost(EArenaBoost::Executioner)) M.ExecuteFraction = 0.1f;
	if (Boost(EArenaBoost::ArmoryPlus)) M.ExtraArmoryCards += 1;
	if (HasPerk(EArenaPerk::ArmoryExpansion)) M.ExtraArmoryCards += 1;
	if (HasPerk(EArenaPerk::MasteryMemory)) M.StartMastery = 1;
	if (HasPerk(EArenaPerk::GigaInsight)) M.GigaLevelOffset = -1;
	if (HasPerk(EArenaPerk::DeepPockets)) M.MagMult = 1.2f;
	if (HasPerk(EArenaPerk::BloodPact)) M.KillHeal = 1.f;
	if (HasPerk(EArenaPerk::KeenEye)) M.CritAdd = 0.05f;
	W->SetRunMods(M);

	if (Boost(EArenaBoost::GigaStart)) W->GrantGigaStart();
	if (Boost(EArenaBoost::LuckyVariant))
	{
		const EArenaWeapon Start = W->GetActiveWeapon();
		TArray<int32> Valid;
		for (int32 v = 1; v < ArenaWeaponData::Variants().Num(); ++v)
		{
			if (ArenaWeaponData::IsVariantValid(Start, v)) Valid.Add(v);
		}
		if (Valid.Num() > 0)
		{
			W->DebugSetVariant(Valid[FMath::RandRange(0, Valid.Num() - 1)]);
			W->ShowToast(TEXT("LUCKY VARIANT"), FLinearColor(0.45f, 0.8f, 1.f));
		}
	}
	if (Boost(EArenaBoost::StarterPack))
	{
		TArray<EArenaWeapon> Owned;
		for (const FArenaWeaponUnlockInfo& I : GetWeaponUnlocks())
		{
			if (I.bUnlocked && I.Weapon != W->GetActiveWeapon()) Owned.Add(I.Weapon);
		}
		if (Owned.Num() > 0)
		{
			W->GiveWeapon(Owned[FMath::RandRange(0, Owned.Num() - 1)], 0);
			if (W->GetActiveSlotIndex() != 0) W->SwapWeapon(); // keep the chosen starting weapon in hand
		}
	}
}

// ============================================================================ data
void UArenaProgressionSubsystem::EnsureUpgradeData()
{
	if (!Profile) return;
	const int32 N = (int32)EArenaStartUpgrade::Count;
	if (Profile->UpgradeLevels.Num() < N) Profile->UpgradeLevels.SetNumZeroed(N);
	if (Profile->BoostsReady.Num() < (int32)EArenaBoost::Count) Profile->BoostsReady.SetNumZeroed((int32)EArenaBoost::Count);
	if (!Profile->bImportedUpgrades)
	{
		// Keep the old main-menu shop levels (decision 2026-12-03).
		if (UGameplayStatics::DoesSaveGameExist(TEXT("ArenaSave"), 0))
		{
			if (USaveGame* Old = UGameplayStatics::LoadGameFromSlot(TEXT("ArenaSave"), 0))
			{
				for (int32 i = 0; i < N; ++i)
				{
					const FName P = UpgradeDefs()[i].LegacyProp;
					if (!P.IsNone()) Profile->UpgradeLevels[i] = FMath::Clamp((int32)GetF(Old, P, 0.f), 0, MaxUpgradeLevel);
				}
			}
		}
		// Equip the 3 highest owned (Vitality, Firepower, Agility first on ties).
		TArray<int32> Order;
		for (int32 i = 0; i < N; ++i) if (Profile->UpgradeLevels[i] > 0) Order.Add(i);
		Order.StableSort([this](int32 A, int32 B) { return Profile->UpgradeLevels[A] > Profile->UpgradeLevels[B]; });
		Profile->EquippedUpgrades.Reset();
		for (int32 i = 0; i < Order.Num() && i < MaxEquipped; ++i) Profile->EquippedUpgrades.Add(Order[i]);
		Profile->bImportedUpgrades = true;
		SaveProfile();
	}
}

bool UArenaProgressionSubsystem::IsEquipped(EArenaStartUpgrade U) const
{
	return Profile && Profile->EquippedUpgrades.Contains((int32)U);
}

float UArenaProgressionSubsystem::UpgradeValue(EArenaStartUpgrade U, int32 Steps) const
{
	const int32 i = (int32)U;
	if (!Profile || !Profile->UpgradeLevels.IsValidIndex(i)) return 0.f;
	const int32 Level = Profile->UpgradeLevels[i];
	if (Level <= 0) return 0.f;
	const FUpgradeDef& D = UpgradeDefs()[i];
	return D.PerLevel * Level + D.PerFloor * FMath::Clamp(Steps, 0, MaxGrowthSteps);
}

TArray<FArenaUpgradeInfo> UArenaProgressionSubsystem::GetUpgrades() const
{
	TArray<FArenaUpgradeInfo> Out;
	for (int32 i = 0; i < (int32)EArenaStartUpgrade::Count; ++i)
	{
		const FUpgradeDef& D = UpgradeDefs()[i];
		FArenaUpgradeInfo I;
		I.Upgrade = (EArenaStartUpgrade)i;
		I.Name = D.Name;
		I.Description = D.Desc;
		I.Level = Profile && Profile->UpgradeLevels.IsValidIndex(i) ? Profile->UpgradeLevels[i] : 0;
		I.MaxLevel = MaxUpgradeLevel;
		I.bEquipped = IsEquipped(I.Upgrade);
		I.NextCost = UpgradeCost(I.Level);
		const int32 L = FMath::Max(1, I.Level);
		const float Start = D.PerLevel * L;
		const float Max = Start + D.PerFloor * MaxGrowthSteps;
		const FString Sign = I.Upgrade == EArenaStartUpgrade::Reflexes ? TEXT("-") : TEXT("+");
		I.ValueText = FString::Printf(TEXT("%s%s%s at the start, %s%s per floor (max %s%s)"),
			*Sign, *Num(Start), *D.Unit, *Sign, *Num(D.PerFloor), *Sign, *Num(Max));
		if (I.Level == 0) I.ValueText = TEXT("Lv 1: ") + I.ValueText;
		Out.Add(I);
	}
	return Out;
}

bool UArenaProgressionSubsystem::TryBuyUpgradeLevel(EArenaStartUpgrade U)
{
	EnsureUpgradeData();
	const int32 i = (int32)U;
	if (!Profile || !Profile->UpgradeLevels.IsValidIndex(i)) return false;
	const int32 Level = Profile->UpgradeLevels[i];
	const int32 Cost = UpgradeCost(Level);
	if (Level >= MaxUpgradeLevel || Cost <= 0 || !SpendShards(Cost)) return false;
	Profile->UpgradeLevels[i] = Level + 1;
	if (Level == 0 && Profile->EquippedUpgrades.Num() < MaxEquipped)
	{
		Profile->EquippedUpgrades.AddUnique(i); // first purchase auto-equips into a free slot
	}
	SaveProfile();
	return true;
}

int32 UArenaProgressionSubsystem::ToggleEquipUpgrade(EArenaStartUpgrade U)
{
	EnsureUpgradeData();
	const int32 i = (int32)U;
	if (!Profile || !Profile->UpgradeLevels.IsValidIndex(i) || Profile->UpgradeLevels[i] <= 0) return 0;
	if (Profile->EquippedUpgrades.Contains(i))
	{
		Profile->EquippedUpgrades.Remove(i);
		SaveProfile();
		return 2;
	}
	if (Profile->EquippedUpgrades.Num() >= MaxEquipped) return 0;
	Profile->EquippedUpgrades.Add(i);
	SaveProfile();
	return 1;
}

TArray<FArenaBoostInfo> UArenaProgressionSubsystem::GetBoosts() const
{
	TArray<FArenaBoostInfo> Out;
	for (int32 i = 0; i < (int32)EArenaBoost::Count; ++i)
	{
		FArenaBoostInfo I;
		I.Boost = (EArenaBoost)i;
		I.Name = BoostDefs()[i].Name;
		I.Description = BoostDefs()[i].Desc;
		I.Cost = BoostDefs()[i].Cost;
		I.bReady = Profile && Profile->BoostsReady.IsValidIndex(i) && Profile->BoostsReady[i] > 0;
		Out.Add(I);
	}
	return Out;
}

bool UArenaProgressionSubsystem::TryBuyBoost(EArenaBoost B)
{
	EnsureUpgradeData();
	const int32 i = (int32)B;
	if (!Profile || !Profile->BoostsReady.IsValidIndex(i) || Profile->BoostsReady[i] > 0) return false;
	if (!SpendShards(BoostDefs()[i].Cost)) return false;
	Profile->BoostsReady[i] = 1;
	SaveProfile();
	return true;
}

// ============================================================================ in a run
void UArenaProgressionSubsystem::ApplyUpgradeSteps(APawn* Pawn, int32 FromSteps, int32 ToSteps, bool bReset)
{
	ACharacter* Char = Cast<ACharacter>(Pawn);
	if (!Char) return;
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	auto Val = [this](EArenaStartUpgrade U, int32 Steps) { return IsEquipped(U) ? UpgradeValue(U, Steps) : 0.f; };

	if (bReset)
	{
		// Start of an Endless run: replace the old always-on shop bonuses with the equipped upgrades.
		SetF(Char, TEXT("MaxHealth"), 100.f);
		SetF(Char, TEXT("Health"), 100.f);
		SetF(Char, TEXT("BulletDamage"), 10.f * GetF(Char, TEXT("RushMult"), 1.f));
		SetF(Char, TEXT("DashCooldown"), 0.8f);
		SetF(Char, TEXT("FireRateBonus"), 0.f);
		SetF(Char, TEXT("FireInterval"), 0.15f);
		if (Move) Move->MaxWalkSpeed = 500.f * GetF(Char, TEXT("TerrainMult"), 1.f);
		// Shard Shop: IRON SKIN (+25 max HP) and OVERCLOCK (+15 % fire rate) for this run.
		if (RunBoosts[(int32)EArenaBoost::IronSkin])
		{
			SetF(Char, TEXT("MaxHealth"), 125.f);
			SetF(Char, TEXT("Health"), 125.f);
		}
		if (RunBoosts[(int32)EArenaBoost::Overclock])
		{
			SetF(Char, TEXT("FireRateBonus"), 0.15f);
			SetF(Char, TEXT("FireInterval"), 0.15f / 1.15f);
		}
	}

	const float dHP = Val(EArenaStartUpgrade::Vitality, ToSteps) - (bReset ? 0.f : Val(EArenaStartUpgrade::Vitality, FromSteps));
	SetF(Char, TEXT("MaxHealth"), GetF(Char, TEXT("MaxHealth"), 100.f) + dHP);
	SetF(Char, TEXT("Health"), FMath::Min(GetF(Char, TEXT("Health"), 100.f) + dHP, GetF(Char, TEXT("MaxHealth"), 100.f)));

	const float dDmg = (Val(EArenaStartUpgrade::Firepower, ToSteps) - (bReset ? 0.f : Val(EArenaStartUpgrade::Firepower, FromSteps))) / 100.f;
	SetF(Char, TEXT("BulletDamage"), GetF(Char, TEXT("BulletDamage"), 10.f) + 10.f * dDmg * GetF(Char, TEXT("RushMult"), 1.f));

	const float OldSpd = bReset ? 0.f : Val(EArenaStartUpgrade::Agility, FromSteps) / 100.f;
	const float NewSpd = Val(EArenaStartUpgrade::Agility, ToSteps) / 100.f;
	if (Move) Move->MaxWalkSpeed *= (1.f + NewSpd) / (1.f + OldSpd);

	const float OldDash = bReset ? 0.f : Val(EArenaStartUpgrade::Reflexes, FromSteps) / 100.f;
	const float NewDash = Val(EArenaStartUpgrade::Reflexes, ToSteps) / 100.f;
	SetF(Char, TEXT("DashCooldown"), FMath::Max(0.3f, GetF(Char, TEXT("DashCooldown"), 0.8f) * (1.f - NewDash) / FMath::Max(0.1f, 1.f - OldDash)));

	const float dRate = (Val(EArenaStartUpgrade::RapidHands, ToSteps) - (bReset ? 0.f : Val(EArenaStartUpgrade::RapidHands, FromSteps))) / 100.f;
	const float Bonus = GetF(Char, TEXT("FireRateBonus"), 0.f) + dRate;
	SetF(Char, TEXT("FireRateBonus"), Bonus);
	SetF(Char, TEXT("FireInterval"), 0.15f / (1.f + Bonus));

	if (UObject* Hud = GetO(Char, TEXT("HUD")))
	{
		CallNum(Hud, TEXT("SetHealthPercent"), GetF(Char, TEXT("Health"), 1.f) / FMath::Max(1.f, GetF(Char, TEXT("MaxHealth"), 100.f)));
	}
}

bool UArenaProgressionSubsystem::TryRevive(APawn* Pawn)
{
	if (!RunBoosts[(int32)EArenaBoost::Revive] || bReviveUsed || !Pawn) return false;
	bReviveUsed = true;
	UKismetSystemLibrary::K2_ClearTimer(Pawn, TEXT("ShowDeathScreen"));
	if (FBoolProperty* Dead = CastField<FBoolProperty>(Prop(Pawn, TEXT("bDead"))))
	{
		Dead->SetPropertyValue_InContainer(Pawn, false);
	}
	const float MaxHP = GetF(Pawn, TEXT("MaxHealth"), 100.f);
	SetF(Pawn, TEXT("Health"), MaxHP * 0.5f);
	// 2.5 s of invulnerability (the damage check uses Now - LastHitTime >= InvulnTime).
	SetF(Pawn, TEXT("LastHitTime"), Pawn->GetWorld()->GetTimeSeconds() + 2.f);
	if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
	{
		Pawn->EnableInput(PC);
	}
	if (UObject* Hud = GetO(Pawn, TEXT("HUD")))
	{
		CallNum(Hud, TEXT("SetHealthPercent"), 0.5);
	}
	if (UArenaWeaponComponent* W = Pawn->FindComponentByClass<UArenaWeaponComponent>())
	{
		W->Explode(Pawn->GetActorLocation(), 550.f, 40.f, W->GetActiveWeapon(), 4.f, FLinearColor(1.f, 0.8f, 0.2f));
	}
	Toast(TEXT("REVIVED!  The Shard Shop boost saved you"), FLinearColor(1.f, 0.8f, 0.2f));
	return true;
}

void UArenaProgressionSubsystem::PayEndOfRunBonus()
{
	const int32 Earned = FMath::Max(0, ReadRunShards() - RunStartShards);
	float Pct = IsEquipped(EArenaStartUpgrade::ShardSense) ? UpgradeValue(EArenaStartUpgrade::ShardSense, RunGrowthSteps) / 100.f : 0.f;
	if (RunBoosts[(int32)EArenaBoost::ShardRush]) Pct += 0.25f;
	if (HasPerk(EArenaPerk::Scavenger)) Pct += 0.1f;
	const int32 Bonus = FMath::RoundToInt(Earned * Pct);
	if (Bonus > 0)
	{
		AwardShards(Bonus, FString::Printf(TEXT("SHARD BONUS %d%%"), FMath::RoundToInt(Pct * 100.f)), FLinearColor(0.45f, 0.8f, 1.f));
	}
}

// ============================================================================ test command
namespace
{
	FAutoConsoleCommandWithWorldAndArgs GrantBoostCmd(
		TEXT("Drogunz.GrantBoost"), TEXT("Drogunz.GrantBoost <revive|veteran|reroll|rush>: make a boost ready for the next run without paying (testing)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
			UArenaProgressionSubsystem* P = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
			if (!P || Args.Num() == 0) return;
			const FString A = Args[0].ToLower();
			int32 B = A.StartsWith(TEXT("rev")) ? 0 : A.StartsWith(TEXT("vet")) ? 1 : A.StartsWith(TEXT("rer")) ? 2 : A.StartsWith(TEXT("rush")) ? 3 : -1;
			if (A.IsNumeric()) B = FCString::Atoi(*A); // any boost by index (EArenaBoost order)
			const FObjectPropertyBase* PP = CastField<FObjectPropertyBase>(P->GetClass()->FindPropertyByName(TEXT("Profile")));
			UArenaProfileSave* Save = PP ? Cast<UArenaProfileSave>(PP->GetObjectPropertyValue_InContainer(P)) : nullptr;
			if (Save && Save->BoostsReady.Num() < (int32)EArenaBoost::Count) Save->BoostsReady.SetNumZeroed((int32)EArenaBoost::Count);
			if (!Save || B < 0 || !Save->BoostsReady.IsValidIndex(B)) return;
			Save->BoostsReady[B] = 1;
			UGameplayStatics::SaveGameToSlot(Save, TEXT("DrogunzProfile"), 0);
			UE_LOG(LogArenaWeapons, Log, TEXT("Granted boost %d for the next run."), B);
		}));
}

// ============================================================================ stage 5: Tab overlay
FString UArenaProgressionSubsystem::GetRunStatusText() const
{
	if (!bRunActive) return TEXT("No run in progress");
	const int32 Secs = FMath::Max(0, (int32)Run.Seconds);
	const int32 Earned = FMath::Max(0, ReadRunShards() - RunStartShards);
	return FString::Printf(TEXT("FLOOR %d   ROOM %d   WAVE %d   %d:%02d\n%d kills  (%d elite, %d boss)   +%d shards"),
		Run.Floor, Run.Rooms, Run.Wave, Secs / 60, Secs % 60, Run.Kills, Run.EliteKills, Run.BossKills, Earned);
}

FString UArenaProgressionSubsystem::GetRunUpgradesText() const
{
	FString Out;
	int32 Shown = 0;
	for (int32 i = 0; i < (int32)EArenaStartUpgrade::Count; ++i)
	{
		const EArenaStartUpgrade U = (EArenaStartUpgrade)i;
		if (!IsEquipped(U)) continue;
		const FUpgradeDef& D = UpgradeDefs()[i];
		const int32 Level = Profile && Profile->UpgradeLevels.IsValidIndex(i) ? Profile->UpgradeLevels[i] : 0;
		const float Now = UpgradeValue(U, RunGrowthSteps);
		const float Max = UpgradeValue(U, MaxGrowthSteps);
		const TCHAR* Sign = U == EArenaStartUpgrade::Reflexes ? TEXT("-") : TEXT("+");
		Out += FString::Printf(TEXT("%s  LV%d   %s%s%s   (growth %d/%d, max %s%s)\n"),
			*D.Name.ToUpper(), Level, Sign, *FString::SanitizeFloat(FMath::RoundToFloat(Now * 10.f) / 10.f, 0), *D.Unit,
			FMath::Min(RunGrowthSteps, MaxGrowthSteps), MaxGrowthSteps, Sign, *FString::SanitizeFloat(FMath::RoundToFloat(Max * 10.f) / 10.f, 0));
		++Shown;
	}
	if (Shown == 0) Out += TEXT("No starting upgrades equipped (Upgrades tab in the hub)\n");
	TArray<FString> Boosts;
	for (int32 i = 0; i < (int32)EArenaBoost::Count; ++i)
	{
		if (!RunBoosts[i]) continue;
		FString Name = BoostDefs()[i].Name;
		if ((EArenaBoost)i == EArenaBoost::Revive) Name += bReviveUsed ? TEXT(" (used)") : TEXT(" (ready)");
		Boosts.Add(Name);
	}
	Out += Boosts.Num() > 0 ? TEXT("Boosts: ") + FString::Join(Boosts, TEXT(", ")) : FString(TEXT("Boosts: none this run"));
	TArray<FString> Perks;
	for (const FArenaPerkInfo& P : GetPerks())
	{
		if (P.bOwned) Perks.Add(P.Name);
	}
	if (Perks.Num() > 0) Out += TEXT("\nPerks: ") + FString::Join(Perks, TEXT(", "));
	return Out;
}

bool UArenaProgressionSubsystem::GetLastRun(FArenaRunRecord& OutRun) const
{
	if (!bHasLastRun) return false;
	OutRun = LastRun;
	return true;
}

// ============================================================================ test commands: perks
namespace
{
	UArenaProfileSave* TestProfile(UWorld* World, UArenaProgressionSubsystem*& OutP)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		OutP = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
		const FObjectPropertyBase* PP = OutP ? CastField<FObjectPropertyBase>(OutP->GetClass()->FindPropertyByName(TEXT("Profile"))) : nullptr;
		return PP ? Cast<UArenaProfileSave>(PP->GetObjectPropertyValue_InContainer(OutP)) : nullptr;
	}

	void SetPerk(const TArray<FString>& Args, UWorld* World, bool bOwn)
	{
		UArenaProgressionSubsystem* P = nullptr;
		UArenaProfileSave* Save = TestProfile(World, P);
		if (!Save || Args.Num() == 0) return;
		TArray<int32> Ids;
		if (Args[0].ToLower() == TEXT("all")) { for (int32 i = 0; i < (int32)EArenaPerk::Count; ++i) Ids.Add(i); }
		else Ids.Add(FCString::Atoi(*Args[0]));
		for (int32 Id : Ids)
		{
			if (bOwn) Save->PerksOwned.AddUnique(Id);
			else Save->PerksOwned.Remove(Id);
		}
		UGameplayStatics::SaveGameToSlot(Save, TEXT("DrogunzProfile"), 0);
		UE_LOG(LogArenaWeapons, Log, TEXT("Perks now: %d owned."), Save->PerksOwned.Num());
	}

	FAutoConsoleCommandWithWorldAndArgs GrantPerkCmd(TEXT("Drogunz.GrantPerk"),
		TEXT("Drogunz.GrantPerk <index|all>: own a permanent perk without paying (testing)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { SetPerk(Args, World, true); }));

	FAutoConsoleCommandWithWorldAndArgs RevokePerkCmd(TEXT("Drogunz.RevokePerk"),
		TEXT("Drogunz.RevokePerk <index|all>: remove a permanent perk (testing cleanup)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { SetPerk(Args, World, false); }));
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs DevUnlockDunesCmd(TEXT("Dev.UnlockDunes"),
		TEXT("Dev.UnlockDunes [0]: unlock THE DUNES level (0 = lock it again, for testing)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaProgressionSubsystem* P = nullptr;
			UArenaProfileSave* Save = TestProfile(World, P);
			if (!Save || !P) return;
			if (Args.Num() > 0 && Args[0] == TEXT("0"))
			{
				Save->UnlockedLevels.Remove(UArenaProgressionSubsystem::LevelDunes);
				if (Save->SelectedLevel == UArenaProgressionSubsystem::LevelDunes) Save->SelectedLevel = NAME_None;
				UGameplayStatics::SaveGameToSlot(Save, TEXT("DrogunzProfile"), 0);
				UE_LOG(LogArenaWeapons, Log, TEXT("DEV: THE DUNES locked again."));
				return;
			}
			P->GrantLevel(UArenaProgressionSubsystem::LevelDunes, false);
			P->SelectLevel(UArenaProgressionSubsystem::LevelDunes);
			UE_LOG(LogArenaWeapons, Log, TEXT("DEV: THE DUNES unlocked and selected."));
		}));
}

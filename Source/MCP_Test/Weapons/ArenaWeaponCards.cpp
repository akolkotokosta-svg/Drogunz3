// What the Endless cards (ArenaCards.h), the mastery procs of LV 11-20 and Giga Mode do. Part of
// UArenaWeaponComponent. "Power" is the damage per second of the weapon in hand: everything that fights on its
// own (meteors, drones, novas...) hits for a share of it, so it keeps up with any weapon at any depth.
#include "ArenaWeaponComponent.h"
#include "Progression/ArenaMilestones.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "ArenaCards.h"
#include "ArenaFX.h"
#include "ArenaHeroBody.h"
#include "ArenaMonster.h"
#include "ArenaWardrobe.h"
#include "ArenaWeaponData.h"
#include "Audio/DrogunzAudio.h"
#include "MCP_Test.h"

#include "Blueprint/UserWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"

namespace
{
	float PropF(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* Prop = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(Prop)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(Prop)) return F->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(Prop)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	void SetPropF(UObject* Obj, FName Name, float Value)
	{
		FProperty* Prop = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (FDoubleProperty* D = CastField<FDoubleProperty>(Prop)) D->SetPropertyValue_InContainer(Obj, Value);
		else if (FFloatProperty* F = CastField<FFloatProperty>(Prop)) F->SetPropertyValue_InContainer(Obj, Value);
	}

	bool PropB(const UObject* Obj, FName Name)
	{
		const FBoolProperty* B = Obj ? CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr;
		return B && B->GetPropertyValue_InContainer(Obj);
	}

	const FLinearColor StormColor(0.45f, 0.75f, 1.f);
	const FLinearColor FireColor(1.f, 0.4f, 0.05f);
	const FLinearColor FrostColor(0.5f, 0.85f, 1.f);
	const FLinearColor BloodColor(0.9f, 0.05f, 0.05f);
	const FLinearColor GigaColor(1.f, 0.25f, 0.85f);
	#define FX_SPELL(Name) TEXT("/Game/Free_Spells/VFX_Niagara/" #Name "." #Name)
}

// ============================================================================ the deck
int32 UArenaWeaponComponent::CardTier(EArenaCard Id) const { return CardTiers[(int32)Id]; }

float UArenaWeaponComponent::CardValue(EArenaCard Id, float V1, float V2, float V3) const
{
	const int32 T = CardTiers[(int32)Id];
	return T <= 0 ? 0.f : T == 1 ? V1 : T == 2 ? V2 : V3;
}

int32 UArenaWeaponComponent::SchoolPoints(EArenaSchool S) const
{
	int32 N = 0;
	for (int32 i = 0; i < (int32)EArenaCard::Count; ++i)
	{
		const FArenaCardDef& D = ArenaCards::Get((EArenaCard)i);
		if (D.School == S) N += ArenaCards::IsFocus((EArenaCard)i) ? CardTiers[i] : FMath::Min(CardTiers[i], 3);
	}
	return N;
}

bool UArenaWeaponComponent::SchoolBonus(EArenaSchool S, int32 Step) const { return SchoolSteps[(int32)S] > Step; }

void UArenaWeaponComponent::RecalcCards()
{
	using C = EArenaCard;
	// School bonuses first: some change the numbers below.
	for (int32 i = 0; i < (int32)EArenaSchool::Count; ++i)
	{
		const EArenaSchool S = (EArenaSchool)i;
		const int32 Points = SchoolPoints(S);
		int32 Steps = 0;
		while (Steps < ArenaCards::BonusSteps && Points >= ArenaCards::BonusPoints[Steps]) ++Steps;
		while (SchoolSteps[i] < Steps)
		{
			const int32 Step = SchoolSteps[i]++;
			Toast(FString::Printf(TEXT("%s %s: %s"), *ArenaCards::SchoolName(S), *ArenaCards::Roman(Step + 1), *ArenaCards::SchoolBonus(S, Step)), FLinearColor(1.f, 0.8f, 0.2f));
			if (S == EArenaSchool::Blood && Step == 2)
			{
				AActor* O = GetOwner();
				SetPropF(O, TEXT("MaxHealth"), PropF(O, TEXT("MaxHealth"), 100.f) + 40.f);
				Heal(40.f);
			}
			if (S == EArenaSchool::Blood && Step == 0)
			{
				AActor* O = GetOwner();
				SetPropF(O, TEXT("MaxHealth"), PropF(O, TEXT("MaxHealth"), 100.f) + 25.f);
				Heal(25.f);
			}
		}
	}

	FArenaWeaponMods M;
	const float Dmg = CardValue(C::SharpenedRounds, 0.06f, 0.14f, 0.24f) + CardValue(C::HeavyRounds, 0.10f, 0.22f, 0.36f)
		+ CardValue(C::HollowPoints, 0.15f, 0.30f, 0.50f) + CardValue(C::DeathsHand, 0.25f, 0.5f, 0.5f) + CardValue(C::GunKata, 0.20f, 0.35f, 0.35f) + CardValue(C::BloodHarvest, 0.08f, 0.16f, 0.26f)
		+ 0.04f * CardTier(C::FocusGunplay) + (SchoolBonus(EArenaSchool::Gunplay, 3) ? 0.2f : 0.f) + (SchoolBonus(EArenaSchool::Gunplay, 0) ? 0.08f : 0.f);
	M.DamageMult *= 1.f + Dmg;
	const float Rate = CardValue(C::QuickTrigger, 0.06f, 0.13f, 0.22f) + CardValue(C::RapidFire, 0.10f, 0.20f, 0.32f) + CardValue(C::BulletStorm, 0.15f, 0.28f, 0.45f)
		+ CardValue(C::GunKata, 0.10f, 0.20f, 0.20f) + CardValue(C::WarFactory, 0.08f, 0.14f, 0.20f) + (SchoolBonus(EArenaSchool::Gunplay, 2) ? 0.1f : 0.f);
	M.IntervalMult /= 1.f + Rate;
	M.MagMult *= 1.f + CardValue(C::DeepMags, 0.2f, 0.45f, 0.8f);
	M.ReloadMult *= (1.f - CardValue(C::DeepMags, 0.08f, 0.16f, 0.25f)) * (1.f - CardValue(C::Overclock, 0.10f, 0.20f, 0.32f));
	M.ChargeMult *= 1.f - CardValue(C::Overclock, 0.10f, 0.20f, 0.32f);
	M.HeatMult *= 1.f - CardValue(C::Overclock, 0.10f, 0.20f, 0.32f);
	M.BouncesAdd += CardTier(C::Ricochet);
	M.PierceAdd += CardTier(C::PiercingRounds) + (SchoolBonus(EArenaSchool::Gunplay, 3) ? 1 : 0);
	M.ProjectilesAdd += CardTier(C::TwinShot) + (CardTier(C::Hydra) > 0 ? CardTier(C::Hydra) + 1 : 0) + (SchoolBonus(EArenaSchool::Gunplay, 1) ? 1 : 0);
	M.KillBlastFraction += CardValue(C::Volatile, 0.30f, 0.45f, 0.65f);
	M.Lifesteal += CardValue(C::Vampirism, 0.2f, 0.4f, 0.7f);
	M.BleedFraction += CardValue(C::Serrated, 0.15f, 0.30f, 0.50f);
	M.KillHeal += (float)CardTier(C::Bloodlust) + CardValue(C::BloodHarvest, 1.f, 1.5f, 2.f) + (SchoolBonus(EArenaSchool::Blood, 1) ? 1.f : 0.f);
	M.RadiusMult *= 1.f + CardValue(C::Pyroclasm, 0.15f, 0.30f, 0.50f) + CardValue(C::Hellfire, 0.25f, 0.50f, 0.50f);
	M.FrostTime = FMath::Max(CardValue(C::ChillingRounds, 0.5f, 0.9f, 1.5f), CardValue(C::Permafrost, 0.8f, 1.3f, 2.f));
	M.MomentumDmg += CardValue(C::Momentum, 0.10f, 0.20f, 0.32f);
	M.CritChanceAdd += CardValue(C::Deadeye, 0.06f, 0.13f, 0.22f) + CardValue(C::KillerInstinct, 0.10f, 0.18f, 0.18f) + (SchoolBonus(EArenaSchool::Shadow, 0) ? 0.06f : 0.f) + (SchoolBonus(EArenaSchool::Shadow, 2) ? 0.08f : 0.f) + 0.02f * CardTier(C::FocusShadow);
	M.CritMultAdd += CardValue(C::Assassin, 0.5f, 1.f, 1.6f) + CardValue(C::KillerInstinct, 0.4f, 0.8f, 0.8f) + (SchoolBonus(EArenaSchool::Shadow, 1) ? 0.5f : 0.f) + (SchoolBonus(EArenaSchool::Shadow, 3) ? 1.f : 0.f) + 0.08f * CardTier(C::FocusShadow);
	M.OpenerBonus += CardValue(C::FirstBlood, 0.30f, 0.55f, 0.90f);
	M.AdrenalineRate += CardValue(C::Adrenaline, 0.20f, 0.40f, 0.65f);
	M.ExecuteFraction = CardValue(C::Executioner, 0.08f, 0.12f, 0.17f);
	M.EchoEvery = FMath::RoundToInt(CardValue(C::EchoChamber, 7.f, 5.f, 4.f));
	M.Procs.BurnHit = CardValue(C::Incendiary, 0.15f, 0.28f, 0.45f) + CardValue(C::Hellfire, 0.25f, 0.45f, 0.45f);
	M.Procs.Overkill = CardValue(C::Overkill, 0.6f, 1.f, 1.6f);
	M.Procs.Static = CardValue(C::Static, 0.10f, 0.14f, 0.18f) + CardValue(C::BallLightning, 0.08f, 0.12f, 0.16f);
	M.Procs.Freeze = CardValue(C::DeepFreeze, 0.06f, 0.10f, 0.15f) + (SchoolBonus(EArenaSchool::Frost, 2) ? 0.05f : 0.f);
	M.Procs.RingEvery = FMath::RoundToInt(CardValue(C::BulletHell, 12.f, 9.f, 6.f));
	M.Procs.bHoming = CardTier(C::BulletGod) > 0;
	CardMods = M;
	PowerTime = -1.f;
}

void UArenaWeaponComponent::ApplyPlayerCard(int32 BlueprintId)
{
	// HP, speed and dash cards live in the player Blueprint (ApplyUpgrade).
	AActor* O = GetOwner();
	UFunction* Fn = O ? O->FindFunction(TEXT("ApplyUpgrade")) : nullptr;
	if (!Fn) return;
	TArray<uint8> Buffer;
	Buffer.SetNumZeroed(FMath::Max<int32>(Fn->ParmsSize, 8));
	for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		if (const FIntProperty* I = CastField<FIntProperty>(*It)) { I->SetPropertyValue_InContainer(Buffer.GetData(), BlueprintId); break; }
	}
	O->ProcessEvent(Fn, Buffer.GetData());
}

void UArenaWeaponComponent::TakeCard(EArenaCard Id)
{
	using C = EArenaCard;
	const FArenaCardDef& D = ArenaCards::Get(Id);
	int32& Tier = CardTiers[(int32)Id];
	if (Id == C::Count || Tier >= D.MaxTier()) return;
	++Tier;
	switch (Id)
	{
	case C::ThickSkin: ApplyPlayerCard(2); break;
	case C::LightStep: ApplyPlayerCard(3); break;
	case C::FieldDressing: ApplyPlayerCard(4); break;
	case C::SecondBreath: ApplyPlayerCard(5); break;
	case C::Vitality: ApplyPlayerCard(9); break;
	case C::GhostStep: ApplyPlayerCard(10); break;
	case C::Juggernaut: ApplyPlayerCard(14); break;
	case C::Phantom: ApplyPlayerCard(18); break;
	case C::Undying: ApplyPlayerCard(19); break;
	case C::FocusBlood:
		SetPropF(GetOwner(), TEXT("MaxHealth"), PropF(GetOwner(), TEXT("MaxHealth"), 100.f) + 12.f);
		Heal(12.f);
		break;
	case C::Training: GainMastery(1); break;
	case C::GigaSpark:
	{
		GainMastery(3);
		const EArenaWeapon W = Active().Type;
		const int32 Next = GigaTierOf(W) + 1;
		if (Next <= ArenaWeaponData::MaxGigaTier && ProgressOf(W).Level >= GigaRequirement(Next))
		{
			FArenaWeaponProgress& P = ProgressOf(W);
			P.GigaTier = Next;
			P.bGiga = true;
			ResetSlotState(Active(), true);
			Toast(FString::Printf(TEXT("%s %s"), *ArenaWeaponData::GigaTierName(Next), *ArenaWeaponData::Get(W).GigaName), GigaColor);
		}
		break;
	}
	default: break;
	}
	RecalcCards();
	RefreshHelpers();
	LastHealth = -1.f; // max HP and heals must not read as damage
	UE_LOG(LogArenaWeapons, Log, TEXT("Card: %s %s"), *D.Name, *ArenaCards::Roman(Tier));
}

bool UArenaWeaponComponent::IsCardUnlocked(EArenaCard Id) const
{
	if (ArenaCards::NeedsMilestone(Id)) return RunMods.UnlockedCards.Contains((int32)Id);
	return Id != EArenaCard::FourthChoice || !RunMods.bFourthCard; // pointless with the FOURTH CARD perk
}

void UArenaWeaponComponent::TakeRandomCard(int32 Rarity)
{
	TArray<EArenaCard> Pool;
	for (int32 i = 0; i < (int32)EArenaCard::Count; ++i)
	{
		const FArenaCardDef& D = ArenaCards::Get((EArenaCard)i);
		if (D.Rarity == Rarity && !D.bRepeat && CardTiers[i] == 0 && IsCardUnlocked((EArenaCard)i)) Pool.Add((EArenaCard)i);
	}
	if (Pool.Num() == 0) return;
	const EArenaCard Id = Pool[FMath::RandRange(0, Pool.Num() - 1)];
	TakeCard(Id);
	Toast(FString::Printf(TEXT("STARTING CARD: %s"), *ArenaCards::Get(Id).Name), FLinearColor(1.f, 0.8f, 0.2f));
}

void UArenaWeaponComponent::GetBestProgress(int32& OutLevel, int32& OutTier) const
{
	for (const auto& Pair : Progress)
	{
		OutLevel = FMath::Max(OutLevel, Pair.Value.Level);
		OutTier = FMath::Max(OutTier, FMath::Max(Pair.Value.GigaTier, Pair.Value.bGiga ? 1 : 0));
	}
}

void UArenaWeaponComponent::GainMastery(int32 Levels)
{
	FArenaWeaponProgress& P = ProgressOf(Active().Type);
	const int32 Goal = FMath::Min(P.Level + Levels, ArenaWeaponData::MaxLevel);
	if (Goal > P.Level) AddXP(Active().Type, FMath::Max(0.f, ArenaWeaponData::XPForLevel(Goal) - P.XP) / FMath::Max(0.01f, MasteryXPMult()) + 1.f);
}

float UArenaWeaponComponent::MasteryXPMult() const
{
	// Enemies grow to hundreds of times their HP, and XP is damage dealt: without this a fresh weapon would be mastered in a minute.
	return RunMods.XPMult * FMath::Pow(FMath::Max(1.f, EnemyScale), -0.35f) * (1.f + 0.08f * CardTier(EArenaCard::FocusWarlord) + CardValue(EArenaCard::Student, 0.25f, 0.55f, 0.90f) + CardValue(EArenaCard::Ascension, 0.4f, 0.8f, 0.8f) + (SchoolBonus(EArenaSchool::Warlord, 0) ? 0.3f : 0.f));
}

// ============================================================================ offers
void UArenaWeaponComponent::PrepareCardOffer(UObject* CardWidget)
{
	if (!bEndlessRun || OfferWidget.Get() == CardWidget) return;
	OfferWidget = CardWidget;
	bCardTaken = false;
	bBossOffer = PropB(GetOwner(), TEXT("bBossReward"));
	if (bBossOffer) ++CardRerolls;
	RollCardOffer();
}

void UArenaWeaponComponent::RollCardOffer()
{
	CardOffer.Reset();
	++OfferSerial;
	const float Depth = PropF(GetOwner(), TEXT("Depth"), 0.f);
	const float Luck = CardValue(EArenaCard::LuckyStar, 5.f, 10.f, 16.f) + RunMods.Luck;
	const int32 Want = 3 + (RunMods.bFourthCard || CardTier(EArenaCard::FourthChoice) > 0 ? 1 : 0);

	auto Open = [this](EArenaCard Id)
	{
		const FArenaCardDef& D = ArenaCards::Get(Id);
		if (CardOffer.Contains(Id) || CardTier(Id) >= D.MaxTier() || !IsCardUnlocked(Id)) return false;
		if (ArenaCards::IsFocus(Id)) return SchoolPoints(D.School) >= ArenaCards::BonusPoints[1];
		if (D.Rarity == 4) return CardTier(D.NeedA) >= 2 && CardTier(D.NeedB) >= 2;
		if (Id == EArenaCard::Training || Id == EArenaCard::GigaSpark) return ProgressOf(Active().Type).Level < ArenaWeaponData::MaxLevel;
		return true;
	};
	auto PickOf = [&](int32 Rarity)
	{
		TArray<EArenaCard> Pool;
		TArray<float> Weight;
		float Sum = 0.f;
		for (int32 i = 0; i < (int32)EArenaCard::Count; ++i)
		{
			const EArenaCard Id = (EArenaCard)i;
			const FArenaCardDef& D = ArenaCards::Get(Id);
			if (D.Rarity != Rarity || !Open(Id)) continue;
			// Cards you own come back for their next tier, and your strongest schools come up a little more.
			float W = 1.f + 0.06f * FMath::Min(SchoolPoints(D.School), 8);
			if (CardTier(Id) > 0 && !D.bRepeat) W *= 1.7f;
			if (D.bRepeat) W *= 0.6f;
			Pool.Add(Id);
			Weight.Add(W);
			Sum += W;
		}
		float R = FMath::FRand() * Sum;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			R -= Weight[i];
			if (R <= 0.f) return Pool[i];
		}
		return Pool.Num() > 0 ? Pool.Last() : EArenaCard::Count;
	};
	for (int32 Slot = 0; Slot < Want; ++Slot)
	{
		int32 Rarity;
		const float Roll = FMath::FRand() * 100.f;
		if (bBossOffer) Rarity = Roll < 35.f + Luck ? 3 : 2;
		else
		{
			const float L = FMath::Min(2.f + 1.5f * Depth, 22.f) + Luck * 0.5f;
			const float E = FMath::Min(10.f + 2.5f * Depth, 36.f) + Luck * 0.5f;
			Rarity = Roll < L ? 3 : Roll < L + E ? 2 : Roll < L + E + 30.f ? 1 : 0;
		}
		EArenaCard Id = FMath::FRand() < (bBossOffer ? 0.5f : 0.25f) ? PickOf(4) : EArenaCard::Count; // a fusion that is ready
		for (int32 R = Rarity; R >= 0 && Id == EArenaCard::Count; --R) Id = PickOf(R);
		for (int32 R = Rarity + 1; R <= 3 && Id == EArenaCard::Count; ++R) Id = PickOf(R);
		if (Id != EArenaCard::Count) CardOffer.Add(Id);
	}
}

int32 UArenaWeaponComponent::CardRerollPrice() const { return CardRerolls > 0 ? 0 : 15 * (1 + PaidRerolls); }

bool UArenaWeaponComponent::RerollCardOffer(bool bPay)
{
	if (bCardTaken) return false;
	if (CardRerolls > 0) --CardRerolls;
	else
	{
		if (!bPay || !UArenaProgressionSubsystem::SpendInRun(this, CardRerollPrice())) return false;
		++PaidRerolls;
	}
	ArenaMilestones::Add(this, EArenaStat::Rerolls);
	RollCardOffer();
	return true;
}

bool UArenaWeaponComponent::ChooseCard(int32 Index)
{
	if (bCardTaken || !CardOffer.IsValidIndex(Index)) return false;
	bCardTaken = true;
	{
		const FArenaCardDef& D = ArenaCards::Get(CardOffer[Index]);
		ArenaMilestones::Add(this, EArenaStat::Cards);
		ArenaMilestones::Add(this, (EArenaStat)((int32)EArenaStat::School0 + (int32)D.School));
		if (D.Rarity == 3) ArenaMilestones::Add(this, EArenaStat::Legendaries);
		if (D.Rarity == 4) ArenaMilestones::Add(this, EArenaStat::Mythics);
	}
	TakeCard(CardOffer[Index]);
	// The Blueprint card widget closes itself when any card is picked; this id does nothing there.
	if (UObject* W = OfferWidget.Get())
	{
		if (UFunction* Fn = W->FindFunction(TEXT("Pick")))
		{
			TArray<uint8> Buffer;
			Buffer.SetNumZeroed(FMath::Max<int32>(Fn->ParmsSize, 8));
			for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
			{
				if (const FIntProperty* I = CastField<FIntProperty>(*It)) { I->SetPropertyValue_InContainer(Buffer.GetData(), 999); break; }
			}
			W->ProcessEvent(Fn, Buffer.GetData());
		}
	}
	return true;
}

FString UArenaWeaponComponent::DescribeDeck() const
{
	FString Out;
	for (int32 s = 0; s < (int32)EArenaSchool::Count; ++s)
	{
		const EArenaSchool S = (EArenaSchool)s;
		const int32 Points = SchoolPoints(S);
		if (Points == 0) continue;
		for (int32 i = 0; i < (int32)EArenaCard::Count; ++i)
		{
			const FArenaCardDef& D = ArenaCards::Get((EArenaCard)i);
			if (D.School != S || CardTiers[i] == 0 || D.bRepeat) continue;
			Out += FString::Printf(TEXT("%s %s: %s\n"), *D.Name, D.Tiers.Num() > 1 ? *ArenaCards::Roman(CardTiers[i]) : TEXT(""), *D.Text(CardTiers[i]).Replace(TEXT(": "), TEXT(", ")));
		}
		for (int32 Step = 0; Step < SchoolSteps[s]; ++Step)
		{
			Out += FString::Printf(TEXT("%s bonus %s: %s\n"), *ArenaCards::SchoolName(S), *ArenaCards::Roman(Step + 1), *ArenaCards::SchoolBonus(S, Step));
		}
	}
	return Out;
}

// ============================================================================ power, procs
float UArenaWeaponComponent::Power()
{
	const float T = Now();
	if (T - PowerTime > 0.5f || PowerTime < 0.f)
	{
		PowerTime = T;
		const FArenaWeaponStats St = StatsOf(Active().Type);
		float Each = FMath::Max(0.05f, St.Interval);
		if (St.Mode == EArenaFireMode::Rail) Each = FMath::Max(Each, St.ChargeTime + 0.3f);
		if (St.Mode == EArenaFireMode::Melee) Each = FMath::Max(Each, 0.45f);
		if (Active().Type == EArenaWeapon::Minigun) Each *= 0.4f;
		// The share of the time it really fires, reloads included.
		float Uptime = 0.8f;
		if (St.Mag > 0 && (St.Reload == EArenaReloadStyle::Magazine || St.Reload == EArenaReloadStyle::Manual || St.Reload == EArenaReloadStyle::PerRound))
		{
			const float Firing = St.Mag * Each;
			const float Loading = St.ReloadTime * (St.Reload == EArenaReloadStyle::PerRound ? St.Mag : 1);
			Uptime = 0.85f * Firing / FMath::Max(0.1f, Firing + Loading);
		}
		else if (St.Reload == EArenaReloadStyle::Heat && St.HeatPerShot > 0.f)
		{
			const float Firing = 100.f / St.HeatPerShot * Each;
			Uptime = FMath::Clamp(0.9f * Firing / FMath::Max(0.1f, Firing + 80.f / FMath::Max(1.f, St.CoolRate)), 0.2f, 0.8f);
		}
		PowerNow = FMath::Max(45.f, Uptime * St.Damage * FMath::Max(1, St.Pellets) * (1 + FMath::Min(St.ExtraProjectiles, St.Radius > 0.f ? 4 : 8)) / Each);
		if (T < GigaUntil) PowerNow *= 0.6f; // Giga Mode shouldn't multiply the helpers too
	}
	return PowerNow;
}

void UArenaWeaponComponent::ProcHit(AActor* Target, float Damage)
{
	++ProcDepth;
	DealHit(Target, Damage, false, Active().Type, GetOwner(), Target->GetActorLocation(), 1.f, 0.f, 0.f);
	--ProcDepth;
}

void UArenaWeaponComponent::ProcBlast(const FVector& Where, float Radius, float Damage, const FLinearColor& Color)
{
	++ProcDepth;
	++BlastDepth;
	Explode(Where, Radius, Damage, Active().Type, 1.5f, Color);
	--BlastDepth;
	--ProcDepth;
}

float UArenaWeaponComponent::LightningMult() const
{
	return 1.f + CardValue(EArenaCard::Conductor, 0.2f, 0.45f, 0.8f) + CardValue(EArenaCard::BallLightning, 0.25f, 0.5f, 0.75f) + (SchoolBonus(EArenaSchool::Storm, 1) ? 0.6f : 0.f) + (SchoolBonus(EArenaSchool::Storm, 3) ? 1.f : 0.f) + 0.12f * CardTier(EArenaCard::FocusStorm);
}

void UArenaWeaponComponent::Lightning(const FVector& From, AActor* First, float Damage, int32 Targets)
{
	Damage *= LightningMult();
	Targets += (SchoolBonus(EArenaSchool::Storm, 0) ? 1 : 0) + (SchoolBonus(EArenaSchool::Storm, 2) ? 2 : 0) + (CardTier(EArenaCard::StormKing) > 0 ? 4 : 0);
	TSet<TWeakObjectPtr<AActor>> Hit;
	FVector Cur = From;
	if (First) Hit.Add(First);
	for (int32 i = 0; i < Targets; ++i)
	{
		APawn* Next = FindNearestEnemy(Cur, 650.f, &Hit);
		if (!Next) break;
		const FVector To = Next->GetActorLocation();
		// A jagged bolt.
		const FVector Mid = (Cur + To) * 0.5f + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 20.f);
		AArenaFX::SpawnBeam(GetWorld(), Cur, Mid, 4.f, StormColor, 0.16f);
		AArenaFX::SpawnBeam(GetWorld(), Mid, To, 4.f, StormColor, 0.16f);
		Hit.Add(Next);
		Shocks.FindOrAdd(Next) = Now() + 0.45f;
		ProcHit(Next, Damage);
		Cur = To;
	}
}

void UArenaWeaponComponent::FreezeEnemy(AActor* Target, float Duration)
{
	if (!IsValid(Target) || (BossClass && Target->IsA(BossClass))) return;
	// Nobody can be kept frozen for good: 5 s of immunity, elites thaw twice as fast.
	float& Ready = FreezeReady.FindOrAdd(Target);
	if (Now() < Ready) return;
	Ready = Now() + 5.f;
	if (PropB(Target, TEXT("bElite"))) Duration *= 0.5f;
	Frozen.FindOrAdd(Target) = Now() + Duration;
	float& Until = Frosts.FindOrAdd(Target);
	Until = FMath::Max(Until, Now() + Duration);
	Target->CustomTimeDilation = 0.05f;
}

bool UArenaWeaponComponent::IsFrozen(const AActor* Target) const
{
	const float* Until = Frozen.Find(const_cast<AActor*>(Target));
	return Until && Now() < *Until;
}

float UArenaWeaponComponent::CardHitMult(AActor* Target, float HP, float MaxHP, bool bCrit, EArenaWeapon Weapon, const FArenaWeaponStats& St, const FVector& From, bool bBoss)
{
	using C = EArenaCard;
	float M = 1.f;
	const float Dist = FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation());
	if (Dist < 400.f) M += CardValue(C::Brawler, 0.15f, 0.28f, 0.45f);
	if (Dist > 800.f) M += CardValue(C::Marksman, 0.15f, 0.28f, 0.45f);
	if (bBoss || PropB(Target, TEXT("bElite"))) M += CardValue(C::GiantSlayer, 0.25f, 0.45f, 0.70f) + RunMods.BossDamage;
	if (Burns.Contains(Target)) M += CardValue(C::Kindling, 0.12f, 0.24f, 0.40f) + (SchoolBonus(EArenaSchool::Fire, 1) ? 0.2f : 0.f);
	if (Frosts.Contains(Target)) M += CardValue(C::ColdHands, 0.12f, 0.24f, 0.40f) + CardValue(C::Permafrost, 0.12f, 0.22f, 0.35f) + (SchoolBonus(EArenaSchool::Frost, 1) ? 0.2f : 0.f) + (SchoolBonus(EArenaSchool::Frost, 3) ? 0.3f : 0.f) + 0.06f * CardTier(C::FocusFrost);
	if (CardTier(C::Berserker) > 0)
	{
		const float Missing = 1.f - FMath::Clamp(PropF(GetOwner(), TEXT("Health"), 100.f) / FMath::Max(1.f, PropF(GetOwner(), TEXT("MaxHealth"), 100.f)), 0.f, 1.f);
		M += CardValue(C::Berserker, 0.3f, 0.5f, 0.8f) * Missing;
	}
	if (Now() < AmbushUntil) M += CardValue(C::Ambush, 0.35f, 0.60f, 0.95f);
	if (Now() < SwapBonusUntil) M += CardValue(C::DualWield, 0.25f, 0.45f, 0.70f);
	if (GigaTierOf(Weapon) > 0) M += CardValue(C::GigaCore, 0.15f, 0.28f, 0.45f) + (SchoolBonus(EArenaSchool::Warlord, 3) ? 0.2f : 0.f);
	M += CardValue(C::Grandmaster, 0.015f, 0.025f, 0.04f) * ProgressOf(Weapon).Level;
	if (CardTier(C::BloodGod) > 0) M += 0.01f * RageStacks;
	if (const float* Until = Marks.Find(Target)) if (Now() < *Until) M += MarkBonus;
	if (CardTier(C::AbsoluteZero) > 0 && IsFrozen(Target)) M *= 2.f;
	// Reaper: crits kill the badly hurt.
	if (bCrit && !bBoss && CardTier(C::Reaper) > 0 && HP / MaxHP < 0.3f) M = FMath::Max(M, 1000.f);
	return M;
}

void UArenaWeaponComponent::CardAfterHit(AActor* Target, const FVector& Where, float Damage, float HPBefore, bool bCrit, const FArenaWeaponStats& St, bool bKilled)
{
	if (ProcDepth > 0 || BlastDepth > 0) return;
	TGuardValue<bool> Derived(bDerivedHit, true);
	using C = EArenaCard;
	const FArenaProcs& P = St.Procs;
	const float T = Now();
	const float Real = FMath::Min(Damage, FMath::Max(HPBefore, 1.f) * 1.5f); // overkill doesn't feed procs
	if (!bKilled)
	{
		if (P.BurnHit > 0.f) ApplyBurn(Target, Real * P.BurnHit / 2.f, 2.f, Active().Type);
		if (P.Freeze > 0.f && FMath::FRand() < P.Freeze) FreezeEnemy(Target, 1.2f);
		if (P.Mark > 0.f)
		{
			MarkBonus = P.Mark;
			Marks.FindOrAdd(Target) = T + 3.f;
		}
	}
	if (P.Static > 0.f && T >= StaticReadyAt && FMath::FRand() < P.Static)
	{
		StaticReadyAt = T + 0.12f;
		Lightning(Where, bKilled ? nullptr : Target, Real * 0.6f, FMath::Max(2, CardTier(C::Static) + 1));
	}
	if (bCrit && CardTier(C::Overload) > 0 && T >= OverloadReadyAt)
	{
		OverloadReadyAt = T + 0.15f;
		const float Shock = Real * CardValue(C::Overload, 0.30f, 0.50f, 0.75f) * LightningMult();
		for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
		{
			APawn* E = Ptr.Get();
			if (!E || E == Target || E->IsActorBeingDestroyed() || FVector::Dist2D(E->GetActorLocation(), Where) > 260.f) continue;
			AArenaFX::SpawnBeam(GetWorld(), Where, E->GetActorLocation(), 3.f, StormColor, 0.12f);
			ProcHit(E, Shock);
		}
	}
	if (P.HitJump > 0.f)
	{
		TSet<TWeakObjectPtr<AActor>> Skip;
		Skip.Add(Target);
		if (APawn* Next = FindNearestEnemy(Where, 500.f, &Skip))
		{
			AArenaFX::SpawnBeam(GetWorld(), Where, Next->GetActorLocation(), 2.5f, St.Color, 0.1f);
			ProcHit(Next, Real * P.HitJump);
		}
	}
	if (bKilled && P.Overkill > 0.f && Damage - HPBefore > 1.f)
	{
		const float Spare = (Damage - HPBefore) * P.Overkill;
		TSet<TWeakObjectPtr<AActor>> Skip;
		for (int32 i = 0; i < 2; ++i)
		{
			APawn* Next = FindNearestEnemy(Where, 550.f, &Skip);
			if (!Next) break;
			Skip.Add(Next);
			AArenaFX::SpawnBeam(GetWorld(), Where, Next->GetActorLocation(), 4.f, BloodColor, 0.14f);
			ProcHit(Next, Spare);
		}
	}
}

void UArenaWeaponComponent::CardOnKill(AActor* Target, const FVector& Where, float HitDamage, EArenaWeapon Weapon)
{
	using C = EArenaCard;
	const float T = Now();
	const FArenaWeaponStats St = StatsOf(Weapon);

	ArenaMilestones::Add(this, (EArenaStat)((int32)EArenaStat::Weapon0 + FMath::Min((int32)Weapon, (int32)EArenaWeapon::Count - 1)));
	if (Wardrobe) Wardrobe->OnKill(Weapon, Where);
	EArenaMonster Monster;
	if (AArenaMonster::KindOf(Target, Monster))
	{
		static const EArenaStat Stats[] = { EArenaStat::ChaserKills, EArenaStat::SwarmKills, EArenaStat::ShooterKills, EArenaStat::ChargerKills, EArenaStat::HunterKills };
		if ((int32)Monster < (int32)UE_ARRAY_COUNT(Stats)) ArenaMilestones::Add(this, Stats[(int32)Monster]);
	}
	else if (Target) ArenaMilestones::Add(this, EArenaStat::NestKills);
	if (Burns.Contains(Target)) ArenaMilestones::Add(this, EArenaStat::BurnKills);
	if (Frosts.Contains(Target)) ArenaMilestones::Add(this, EArenaStat::FrostKills);

	// Mastery: SOUL HARVEST, FRENZY, NOVA.
	const int32 Kills = ++WeaponKills.FindOrAdd(Weapon);
	if (St.Procs.Frenzy > 0.f)
	{
		KillFrenzy = T < KillFrenzyUntil ? FMath::Min(KillFrenzy + 1, 5) : 1;
		KillFrenzyUntil = T + 4.f;
	}
	if (St.Procs.NovaKills > 0 && Kills % St.Procs.NovaKills == 0 && T >= NovaReadyAt)
	{
		NovaReadyAt = T + 1.2f;
		PendingBlasts.Add({ Where, 420.f, 1.f * Power(), Weapon, St.Color, false, 2 });
	}

	// Giga Mode: kills with a giga weapon charge it; OVERLORD and tier IV stretch it.
	const bool bElite = PropB(Target, TEXT("bElite")), bBoss = PropB(Target, TEXT("bIsBoss"));
	if (T < GigaUntil)
	{
		if (GigaTierOf(Active().Type) >= 4 || CardTier(C::Overlord) > 0) GigaUntil = FMath::Min(GigaUntil + 0.25f, GigaStart + 20.f);
	}
	else if (GigaTierOf(Active().Type) > 0)
	{
		const float Was = GigaCharge;
		const float Speed = 1.f + CardValue(C::GigaHeart, 0.25f, 0.55f, 0.90f) + CardValue(C::Ascension, 0.4f, 0.8f, 0.8f) + RunMods.GigaCharge + 0.08f * CardTier(C::FocusWarlord) + (SchoolBonus(EArenaSchool::Warlord, 1) ? 0.5f : 0.f);
		GigaCharge = FMath::Min(1.f, GigaCharge + (bBoss ? 0.5f : bElite ? 0.1f : 0.025f) * Speed);
		if (Was < 1.f && GigaCharge >= 1.f) Toast(TEXT("GIGA MODE READY  -  PRESS G"), GigaColor);
	}

	if (CardTier(C::BloodGod) > 0) { RageStacks = FMath::Min(RageStacks + 1, 60); RageUntil = T + 20.f; }
	if (CardTier(C::Missiles) > 0 && ++MissileKills >= FMath::RoundToInt(CardValue(C::Missiles, 12.f, 10.f, 8.f)))
	{
		MissileKills = 0;
		PendingMissiles += FMath::RoundToInt(CardValue(C::Missiles, 4.f, 6.f, 8.f));
	}
	if (const FBurnState* Burn = Burns.Find(Target))
	{
		const float Dps = Burn->Dps;
		if (CardTier(C::Wildfire) > 0)
		{
			TSet<TWeakObjectPtr<AActor>> Skip;
			Skip.Add(Target);
			for (int32 i = 0; i < FMath::RoundToInt(CardValue(C::Wildfire, 2.f, 3.f, 5.f)); ++i)
			{
				APawn* Next = FindNearestEnemy(Where, 450.f, &Skip);
				if (!Next) break;
				Skip.Add(Next);
				ApplyBurn(Next, FMath::Max(Dps, 0.15f * Power()) , 3.f, Weapon);
			}
		}
		if (SchoolBonus(EArenaSchool::Fire, 3) && BlastDepth < 1) PendingBlasts.Add({ Where, 220.f, 0.4f * Power(), Weapon, FireColor, false, 2 });
		if (CardTier(C::InfernoEngine) > 0 && BlastDepth < 2) PendingBlasts.Add({ Where, 240.f, 0.7f * Power(), Weapon, FireColor, false, 2 });
	}
	if (CardTier(C::Shatter) > 0 && Frosts.Contains(Target) && BlastDepth < 2)
	{
		PendingBlasts.Add({ Where, 230.f, 0.5f * Power() * CardValue(C::Shatter, 1.f, 1.5f, 2.f), Weapon, FrostColor, false, 2 });
	}
	Marks.Remove(Target);
	Frozen.Remove(Target);
}

void UArenaWeaponComponent::CardOnShot(const FArenaWeaponStats& St)
{
	if (St.Procs.RingEvery <= 0 || ++RingShots < St.Procs.RingEvery) return;
	RingShots = 0;
	// Plain bullets fly out of any weapon; rockets and orbs would be too much.
	const EArenaWeapon Type = Active().Type;
	const bool bOwn = St.Mode == EArenaFireMode::Projectile && St.Radius <= 0.f && Type != EArenaWeapon::Plasma && Type != EArenaWeapon::GrenadeLauncher;
	FArenaWeaponStats Ring = bOwn ? St : StatsOf(EArenaWeapon::Pistol);
	Ring.Radius = 0.f;
	const int32 Count = FMath::RoundToInt(FMath::Max(10.f, CardValue(EArenaCard::BulletHell, 10.f, 14.f, 18.f)));
	const float Dmg = bOwn ? St.Damage * 0.8f : 0.12f * Power();
	const FVector Origin = GetOwner()->GetActorLocation();
	for (int32 i = 0; i < Count; ++i)
	{
		SpawnProjectile(bOwn ? Type : EArenaWeapon::Pistol, Ring, Origin, FRotator(0.f, 360.f * i / Count, 0.f).Vector(), Dmg, false);
	}
}

void UArenaWeaponComponent::CardOnDash(const FVector& Start)
{
	using C = EArenaCard;
	const float T = Now();
	if (Wardrobe) Wardrobe->OnDash();
	ArenaMilestones::Add(this, EArenaStat::Dashes);
	if (CardTier(C::Ambush) > 0) AmbushUntil = T + 2.f;
	if (CardTier(C::FireTrail) > 0) TrailUntil = T + 0.3f;
	if (CardTier(C::ShadowClone) > 0) Clones.Add({ Start, T + 0.6f });
}

void UArenaWeaponComponent::CardOnHurt(float Lost)
{
	using C = EArenaCard;
	const float T = Now();
	if (CardTier(C::Barrier) > 0 && T >= BarrierReadyAt)
	{
		BarrierReadyAt = T + CardValue(C::Barrier, 16.f, 12.f, 8.f);
		Heal(Lost);
		SpawnFX(FX_SPELL(NS_Free_Spells_Shockwave), GetOwner()->GetActorLocation() - FVector(0, 0, 60), FRotator::ZeroRotator, 0.6f);
		Toast(TEXT("BARRIER"), StormColor);
		return; // nothing got through
	}
	ArenaMilestones::Add(this, EArenaStat::Hurt, Lost);
	const float Less = FMath::Min(0.6f, CardValue(C::IceArmor, 0.10f, 0.18f, 0.26f) + (SchoolBonus(EArenaSchool::Blood, 1) ? 0.1f : 0.f) + RunMods.LessHarm + 0.02f * ProgressOf(Active().Type).Spec[2]);
	if (Less > 0.f) Heal(Lost * Less);
	if (CardTier(C::BloodNova) > 0 && T >= BloodNovaReadyAt)
	{
		BloodNovaReadyAt = T + 3.f;
		ProcBlast(GetOwner()->GetActorLocation(), CardValue(C::BloodNova, 380.f, 450.f, 520.f), Power() * CardValue(C::BloodNova, 1.5f, 2.4f, 3.f), BloodColor);
	}
}

// ============================================================================ Wardens
float UArenaWeaponComponent::LimitBossDamage(AActor* Target, float Damage)
{
	if (!bEndlessRun || !BossClass || !Target || !Target->IsA(BossClass)) return Damage;
	FBossFight& B = BossFights.FindOrAdd(Target);
	const float T = Now();
	if (T < B.ShieldUntil) return 0.f;
	const float MaxHP = FMath::Max(1.f, PropF(Target, TEXT("MaxHP"), 600.f));
	// At most 8 % of its HP per second, 15 % in one go: strong builds win fast, but there is always a fight.
	B.Budget = B.Time < 0.f ? 0.15f : FMath::Min(0.15f, B.Budget + 0.08f * (T - B.Time));
	B.Time = T;
	const float Deal = FMath::Min(Damage, B.Budget * MaxHP);
	B.Budget -= Deal / MaxHP;
	return Deal;
}

void UArenaWeaponComponent::TickBosses()
{
	const float T = Now();
	for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
	{
		APawn* E = Ptr.Get();
		if (!E || E->IsActorBeingDestroyed() || !BossClass || !E->IsA(BossClass) || !Toughened.Contains(Ptr)) continue;
		FBossFight& B = BossFights.FindOrAdd(E);
		const float Left = PropF(E, TEXT("Health"), 1.f) / FMath::Max(1.f, PropF(E, TEXT("MaxHP"), 1.f));
		if (T < B.ShieldUntil && T >= B.PulseAt)
		{
			B.PulseAt = T + 0.35f;
			SpawnFX(FX_SPELL(NS_Free_Spells_Aura_Soul), E->GetActorLocation() - FVector(0, 0, 85), FRotator::ZeroRotator, 1.4f);
		}
		if (B.Phase >= 2 || Left > (B.Phase == 0 ? 0.66f : 0.33f)) continue;
		// Two thirds and one third of its HP: a short shield, help arrives, and it gets faster.
		++B.Phase;
		B.ShieldUntil = T + 1.8f;
		E->CustomTimeDilation = FMath::Min(1.9f, E->CustomTimeDilation * 1.12f);
		SpawnFX(FX_SPELL(NS_Free_Spells_Shockwave), E->GetActorLocation() - FVector(0, 0, 60), FRotator::ZeroRotator, 1.6f);
		Toast(B.Phase == 1 ? TEXT("THE WARDEN ENRAGES") : TEXT("THE WARDEN FIGHTS FOR ITS LIFE"), FLinearColor(1.f, 0.15f, 0.1f));
		AActor* Dir = RunDirector.Get();
		UFunction* Fn = Dir ? Dir->FindFunction(TEXT("SpawnEnemy")) : nullptr;
		const int32 Help = FMath::Min(3 + FMath::FloorToInt(PropF(GetOwner(), TEXT("Depth"), 0.f) / 8.f), 7);
		for (int32 i = 0; Fn && i < Help; ++i)
		{
			const FVector Where = E->GetActorLocation() + FRotator(0.f, 360.f * i / Help, 0.f).Vector() * 420.f;
			TArray<uint8> Buffer;
			Buffer.SetNumZeroed(FMath::Max<int32>(Fn->ParmsSize, 8));
			for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_ReturnParm)) continue;
				if (const FIntProperty* I = CastField<FIntProperty>(*It)) I->SetPropertyValue_InContainer(Buffer.GetData(), i % 3 == 2 ? 4 : 1); // swarmers and hunters
				else if (const FStructProperty* S = CastField<FStructProperty>(*It)) { if (S->Struct == TBaseStructure<FVector>::Get()) *S->ContainerPtrToValuePtr<FVector>(Buffer.GetData()) = Where; }
				// The two bools stay false: not elite, not counted for the wave (like the nests' spawns).
			}
			Dir->ProcessEvent(Fn, Buffer.GetData());
		}
	}
}

// ============================================================================ Giga Mode
void UArenaWeaponComponent::OnGigaPressed()
{
	const int32 Tier = GigaTierOf(Active().Type);
	if (IsPlayerDead() || GigaCharge < 1.f || Tier <= 0 || Now() < GigaUntil) return;
	GigaCharge = 0.f;
	ArenaMilestones::Add(this, EArenaStat::GigaModes);
	GigaStart = Now();
	GigaUntil = GigaStart + 4.f + Tier + CardValue(EArenaCard::WarMachine, 2.f, 4.f, 6.f) + (SchoolBonus(EArenaSchool::Warlord, 2) ? 3.f : 0.f);
	const FVector Where = GetOwner()->GetActorLocation();
	Toast(TEXT("GIGA MODE"), GigaColor);
	DrogunzAudio::UI(this, TEXT("Confirm"), 1.f);
	SpawnFX(FX_SPELL(NS_Free_Spells_Shockwave), Where - FVector(0, 0, 60), FRotator::ZeroRotator, 1.2f);
	SpawnFX(FX_SPELL(NS_Free_Spells_LevelUp), Where - FVector(0, 0, 80), FRotator::ZeroRotator, 1.f);
	if (Tier >= 2) ProcBlast(Where, 350.f + 60.f * Tier, Power() * (1.f + 0.5f * Tier), GigaColor);
	if (Tier >= 5) SetPropF(GetOwner(), TEXT("LastHitTime"), Now() + 2.f); // a moment of safety
	Active().bOverheated = false;
	Active().Heat = 0.f;
	Active().bReloading = false;
	Active().Ammo = FMath::Max(Active().Ammo, StatsOf(Active().Type).Mag);
}

// ============================================================================ helpers on the hero
void UArenaWeaponComponent::RefreshHelpers()
{
	using C = EArenaCard;
	const bool bSwarm = CardTier(C::SwarmMind) > 0;
	const int32 Extra = (SchoolBonus(EArenaSchool::Machine, 1) ? 1 : 0) + (bSwarm ? 2 : 0);
	const int32 WantBlades = CardTier(C::Blades) > 0 ? FMath::RoundToInt(CardValue(C::Blades, 2.f, 3.f, 5.f)) + Extra : 0;
	const int32 WantDrones = CardTier(C::Drone) > 0 ? CardTier(C::Drone) + Extra : 0;
	auto Make = [this](TArray<TObjectPtr<UStaticMeshComponent>>& List, int32 Want, const TCHAR* Shape, const FVector& Scale, const FLinearColor& Color)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Shape);
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_Emissive_Master.M_Emissive_Master"));
		while (List.Num() < Want && Mesh)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(GetOwner());
			M->SetStaticMesh(Mesh);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			M->SetGenerateOverlapEvents(false);
			M->SetCanEverAffectNavigation(false);
			M->SetupAttachment(GetOwner()->GetRootComponent());
			M->SetUsingAbsoluteLocation(true);
			M->SetUsingAbsoluteRotation(true);
			M->SetUsingAbsoluteScale(true);
			M->RegisterComponent();
			M->SetWorldScale3D(Scale);
			if (Mat)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, M);
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				MID->SetScalarParameterValue(TEXT("Intensity"), 3.f);
				M->SetMaterial(0, MID);
			}
			List.Add(M);
		}
	};
	Make(BladeMeshes, WantBlades, TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0.05f, 0.16f, 0.55f), FLinearColor(0.75f, 0.85f, 1.f));
	Make(DroneMeshes, WantDrones, TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0.16f, 0.16f, 0.1f), FLinearColor(1.f, 0.35f, 0.3f));
}

void UArenaWeaponComponent::TickCards(float Dt)
{
	using C = EArenaCard;
	AActor* O = GetOwner();
	const float T = Now();
	if (IsPlayerDead()) return;
	const FVector Me = O->GetActorLocation();
	auto Every = [&](float& ReadyAt, float Period) { if (T < ReadyAt) return false; ReadyAt = T + Period; return true; };
	const float MachineMult = (1.f + (SchoolBonus(EArenaSchool::Machine, 0) ? 0.3f : 0.f) + (SchoolBonus(EArenaSchool::Machine, 2) ? 0.4f : 0.f) + (SchoolBonus(EArenaSchool::Machine, 3) ? 0.6f : 0.f) + 0.12f * CardTier(C::FocusMachine)) * (CardTier(C::SwarmMind) > 0 ? 1.5f : 1.f) * (1.f + CardValue(C::WarFactory, 0.3f, 0.6f, 1.f));

	KillHealBudget = FMath::Min(10.f, KillHealBudget + 5.f * Dt);

	// Balance: the director sets HP and damage when an enemy spawns; this adds what the cards, mastery and Giga need on
	// top. A short wait lets the Blueprint finish scaling a new enemy first. Numbers: vault, "Late game balance".
	if (bEndlessRun)
	{
		const float Depth = PropF(O, TEXT("Depth"), 0.f);
		const AActor* Dir = RunDirector.Get();
		if (!Dir)
		{
			RunDirector = UGameplayStatics::GetActorOfClass(this, DirectorClass);
			Dir = RunDirector.Get();
		}
		const float Extra = FMath::Pow(1.025f, FMath::Min(Depth, 28.f)) * (1.f + 0.6f * FMath::SmoothStep(5.f, 16.f, Depth));
		EnemyScale = FMath::Max(1.f, PropF(Dir, TEXT("HPMult"), 2.2f) / 2.2f * Extra);
		const float Threat = PropF(Dir, TEXT("Threat"), Depth);
		for (const TWeakObjectPtr<APawn>& E : TArray<TWeakObjectPtr<APawn>>(Enemies))
		{
			if (!E.IsValid() || Toughened.Contains(E)) continue;
			float& Seen = NewEnemies.FindOrAdd(E);
			if (Seen <= 0.f) Seen = T;
			if (T - Seen < 0.15f) continue;
			NewEnemies.Remove(E);
			Toughened.Add(E);
			if (PropB(E.Get(), TEXT("bIsBoss")))
			{
				// A boss is worth 9 (first floor) to 14 (from floor 4) chasers of its floor.
				const float Want = 30.f * 2.2f * EnemyScale * FMath::Lerp(9.f, 14.f, FMath::Clamp((Depth - 3.f) / 12.f, 0.f, 1.f));
				const float MaxHP = PropF(E.Get(), TEXT("MaxHP"), 600.f);
				if (Want > MaxHP)
				{
					SetPropF(E.Get(), TEXT("Health"), PropF(E.Get(), TEXT("Health"), MaxHP) * Want / MaxHP);
					SetPropF(E.Get(), TEXT("MaxHP"), Want);
				}
				UE_LOG(LogArenaWeapons, Log, TEXT("Warden: %.0f HP (was %.0f), depth %.0f"), FMath::Max(Want, MaxHP), MaxHP, Depth);
				continue;
			}
			SetPropF(E.Get(), TEXT("MaxHP"), PropF(E.Get(), TEXT("MaxHP"), 30.f) * Extra);
			SetPropF(E.Get(), TEXT("Health"), PropF(E.Get(), TEXT("Health"), 30.f) * Extra);
			// Deep enemies run faster, so that they reach you without taking forever to kill.
			if (ACharacter* C = Cast<ACharacter>(E.Get())) if (UCharacterMovementComponent* Move = C->GetCharacterMovement()) Move->MaxWalkSpeed *= FMath::Lerp(1.f, 1.2f, FMath::Clamp((Depth - 8.f) / 22.f, 0.f, 1.f));
			// Hits stop growing so fast past threat 30: late danger comes from enemies that reach you, not from one-hit deaths.
			if (Threat > 30.f) SetPropF(E.Get(), TEXT("ContactDamage"), PropF(E.Get(), TEXT("ContactDamage"), 20.f) * (3.1f + 0.04f * (Threat - 30.f)) / (1.f + 0.07f * Threat));
			// Shards: kills grow to a hundred per room, so each one pays less.
			if (FIntProperty* Sh = CastField<FIntProperty>(E->GetClass()->FindPropertyByName(TEXT("ShardValue"))))
			{
				const float Pay = Sh->GetPropertyValue_InContainer(E.Get()) / (1.f + Depth / 6.f);
				Sh->SetPropertyValue_InContainer(E.Get(), FMath::FloorToInt(Pay + FMath::FRand()));
			}
		}
		TickBosses();
		if (Toughened.Num() > 400) for (auto It = Toughened.CreateIterator(); It; ++It) if (!It->IsValid()) It.RemoveCurrent();
		if (NewEnemies.Num() > 100) for (auto It = NewEnemies.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
	}

	// Getting hurt and dashing are noticed from the player Blueprint's variables.
	const float HP = PropF(O, TEXT("Health"), 100.f);
	if (LastHealth > 0.f && HP < LastHealth - 0.5f && HP > 0.f) CardOnHurt(LastHealth - HP);
	const float Dash = PropF(O, TEXT("LastDashTime"), -100.f);
	if (LastDash > -50.f && Dash > LastDash + 0.01f) CardOnDash(Me);
	LastDash = FMath::Max(Dash, -49.f);
	if (RageStacks > 0 && T > RageUntil) RageStacks = 0;

	if (RunMods.Regen > 0.f) Heal(RunMods.Regen * Dt);
	if (CardTier(C::Regeneration) > 0) Heal(CardValue(C::Regeneration, 0.4f, 0.8f, 1.3f) * Dt);

	// Fire Trail: puddles of flame dropped during the dash.
	if (T < TrailUntil && Every(TrailDropAt, 0.04f)) Flames.Add({ Me - FVector(0, 0, 70), T + (CardTier(C::FireTrail) >= 3 ? 3.5f : 2.2f) });
	if (Flames.Num() > 0 && Every(FlameTickAt, 0.25f))
	{
		Flames.RemoveAll([T](const FTimedSpot& F) { return T > F.Until; });
		for (const FTimedSpot& F : Flames)
		{
			AArenaFX::SpawnPuff(GetWorld(), F.Where, FVector(0, 0, 60), 0.35f, FireColor, 0.35f);
			for (const TWeakObjectPtr<APawn>& E : Enemies)
			{
				if (E.IsValid() && FVector::Dist2D(E->GetActorLocation(), F.Where) < 110.f) ApplyBurn(E.Get(), 0.35f * Power() * CardValue(C::FireTrail, 1.f, 1.6f, 2.f), 1.5f, Active().Type);
			}
		}
	}
	// Shadow Clone.
	for (int32 i = Clones.Num() - 1; i >= 0; --i)
	{
		if (T < Clones[i].Until) continue;
		const FVector Where = Clones[i].Where;
		Clones.RemoveAt(i);
		ProcBlast(Where, 320.f, 1.2f * Power() * CardValue(C::ShadowClone, 1.f, 1.5f, 2.f), FLinearColor(0.6f, 0.4f, 1.f));
	}
	if (CardTier(C::FlameShield) > 0 && Every(ShieldTickAt, 0.5f))
	{
		const float R = CardValue(C::FlameShield, 300.f, 400.f, 500.f);
		for (const TWeakObjectPtr<APawn>& E : Enemies)
		{
			if (E.IsValid() && FVector::Dist2D(E->GetActorLocation(), Me) < R) ApplyBurn(E.Get(), Power() * CardValue(C::FlameShield, 0.10f, 0.16f, 0.24f), 1.f, Active().Type);
		}
	}
	const bool bEnemies = Enemies.Num() > 0;
	if (bEnemies && ((CardTier(C::Meteor) > 0 && Every(MeteorAt, CardValue(C::Meteor, 6.f, 4.5f, 3.f))) || (T < GigaUntil && GigaTierOf(Active().Type) >= 5 && Every(GigaMeteorAt, 1.f))))
	{
		if (APawn* E = Enemies[FMath::RandRange(0, Enemies.Num() - 1)].Get())
		{
			const FVector At = E->GetActorLocation();
			AArenaFX::SpawnBeam(GetWorld(), At + FVector(-250, 120, 1200), At, 16.f, FireColor, 0.25f);
			ProcBlast(At, 300.f, 1.8f * Power(), FireColor);
			for (const TWeakObjectPtr<APawn>& N : Enemies) if (N.IsValid() && FVector::Dist2D(N->GetActorLocation(), At) < 300.f) ApplyBurn(N.Get(), 0.15f * Power(), 3.f, Active().Type);
		}
	}
	if (bEnemies && CardTier(C::FrostNova) > 0 && Every(NovaAt, CardValue(C::FrostNova, 8.f, 6.5f, 5.f)))
	{
		SpawnFX(FX_SPELL(NS_Free_Spells_Shockwave), Me - FVector(0, 0, 60), FRotator::ZeroRotator, 1.f);
		for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
		{
			APawn* E = Ptr.Get();
			if (!E || E->IsActorBeingDestroyed() || FVector::Dist2D(E->GetActorLocation(), Me) > 480.f) continue;
			if (CardTier(C::AbsoluteZero) > 0) FreezeEnemy(E, 2.f); else ApplyFrost(E, 2.f);
			ProcHit(E, 0.8f * Power());
		}
	}
	if (bEnemies && CardTier(C::Thunderstrike) > 0 && Every(ThunderAt, CardValue(C::Thunderstrike, 3.f, 2.2f, 1.5f)))
	{
		if (APawn* E = FindNearestEnemy(Me, 1400.f))
		{
			const FVector At = E->GetActorLocation();
			AArenaFX::SpawnBeam(GetWorld(), At + FVector(60, -40, 1100), At + FVector(-30, 30, 500), 9.f, StormColor, 0.2f);
			AArenaFX::SpawnBeam(GetWorld(), At + FVector(-30, 30, 500), At, 9.f, StormColor, 0.2f);
			Lightning(At + FVector(0, 0, 60), nullptr, 1.1f * Power(), 1);
		}
	}
	if (bEnemies && CardTier(C::Tesla) > 0 && Every(TeslaAt, 0.5f))
	{
		TSet<TWeakObjectPtr<AActor>> Hit;
		for (int32 i = 0; i < CardTier(C::Tesla); ++i)
		{
			APawn* E = FindNearestEnemy(Me, CardValue(C::Tesla, 400.f, 500.f, 600.f), &Hit);
			if (!E) break;
			Hit.Add(E);
			AArenaFX::SpawnBeam(GetWorld(), Me + FVector(0, 0, 40), E->GetActorLocation(), 3.f, StormColor, 0.12f);
			ProcHit(E, 0.14f * Power() * LightningMult());
		}
	}
	// Mines.
	if (bEnemies && CardTier(C::Mines) > 0 && Every(MineAt, CardValue(C::Mines, 5.f, 4.f, 3.f)) && MineSpots.Num() < 8)
	{
		MineSpots.Add({ Me - FVector(0, 0, 80), T + 25.f });
	}
	for (int32 i = MineSpots.Num() - 1; i >= 0; --i)
	{
		const FVector Where = MineSpots[i].Where;
		bool bBoom = T > MineSpots[i].Until;
		for (const TWeakObjectPtr<APawn>& E : Enemies) if (E.IsValid() && FVector::Dist2D(E->GetActorLocation(), Where) < 130.f) bBoom = true;
		if (!bBoom) continue;
		MineSpots.RemoveAt(i);
		ProcBlast(Where, 280.f, 1.3f * Power() * MachineMult, FireColor);
	}
	if (MineSpots.Num() > 0 && Every(MineBlinkAt, 0.3f))
	{
		for (const FTimedSpot& M : MineSpots) AArenaFX::SpawnPuff(GetWorld(), M.Where, FVector::ZeroVector, 0.25f, FLinearColor(1.f, 0.1f, 0.05f), 0.28f);
	}
	// Missiles, one after another.
	if (PendingMissiles > 0 && bEnemies && Every(MissileAt, 0.08f))
	{
		--PendingMissiles;
		FArenaWeaponStats M = StatsOf(EArenaWeapon::Pistol);
		M.Radius = 170.f;
		M.ProjSpeed = 1300.f;
		M.Range = 1800.f;
		M.Pierce = 0;
		M.Bounces = 0;
		M.ProjScale = 1.6f;
		M.Color = FLinearColor(1.f, 0.5f, 0.2f);
		bHomingShot = true;
		SpawnProjectile(EArenaWeapon::Pistol, M, Me + FVector(0, 0, 30), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector(), 0.5f * Power() * MachineMult, false);
		bHomingShot = false;
	}
	// Orbital blades.
	for (int32 i = 0; i < BladeMeshes.Num(); ++i)
	{
		UStaticMeshComponent* B = BladeMeshes[i];
		if (!B) continue;
		const float A = T * 210.f + 360.f * i / BladeMeshes.Num();
		const FVector Dir = FRotator(0.f, A, 0.f).Vector();
		B->SetWorldLocationAndRotation(Me + Dir * 165.f - FVector(0, 0, 10), FRotator(-90.f, A + 90.f, 0.f));
	}
	if (BladeMeshes.Num() > 0 && bEnemies && Every(BladeTickAt, 0.1f))
	{
		for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
		{
			APawn* E = Ptr.Get();
			if (!E || E->IsActorBeingDestroyed()) continue;
			float& Ready = BladeHits.FindOrAdd(E);
			if (T < Ready) continue;
			for (const UStaticMeshComponent* B : BladeMeshes)
			{
				if (!B || FVector::Dist2D(B->GetComponentLocation(), E->GetActorLocation()) > EnemyRadius(E) + 45.f) continue;
				Ready = T + 0.4f;
				ProcHit(E, 0.22f * Power() * MachineMult);
				break;
			}
		}
		if (BladeHits.Num() > 200) BladeHits.Reset();
	}
	// Drones.
	for (int32 i = 0; i < DroneMeshes.Num(); ++i)
	{
		UStaticMeshComponent* D = DroneMeshes[i];
		if (!D) continue;
		const float A = -T * 50.f + 360.f * i / DroneMeshes.Num();
		const FVector Goal = Me + FRotator(0.f, A, 0.f).Vector() * 105.f + FVector(0, 0, 95.f + 10.f * FMath::Sin(T * 3.f + i));
		D->SetWorldLocation(FMath::VInterpTo(D->GetComponentLocation(), Goal, Dt, 8.f));
		if (FVector::Dist(D->GetComponentLocation(), Goal) > 600.f) D->SetWorldLocation(Goal);
	}
	if (DroneMeshes.Num() > 0 && bEnemies && Every(DroneAt, 0.5f / DroneMeshes.Num()))
	{
		const UStaticMeshComponent* D = DroneMeshes[DroneTurn++ % DroneMeshes.Num()];
		if (APawn* E = D ? FindNearestEnemy(D->GetComponentLocation(), 1000.f) : nullptr)
		{
			if (HasLineOfSight(Me + FVector(0, 0, 60), E->GetActorLocation()))
			{
				AArenaFX::SpawnBeam(GetWorld(), D->GetComponentLocation(), E->GetActorLocation(), 2.5f, FLinearColor(1.f, 0.4f, 0.3f), 0.08f);
				ProcHit(E, 0.11f * Power() * MachineMult);
			}
		}
	}
	// Giga Mode glow.
	if (T < GigaUntil && Every(GigaGlowAt, 0.4f)) SpawnFX(FX_SPELL(NS_Free_Spells_Aura_Soul), Me - FVector(0, 0, 85), FRotator::ZeroRotator, 0.7f);

	LastHealth = PropF(O, TEXT("Health"), 100.f);
}

// ============================================================================ testing
void UArenaWeaponComponent::DevResetBuild(EArenaWeapon Weapon, int32 Level, int32 GigaTier)
{
	for (int32& T : CardTiers) T = 0;
	for (int32& S : SchoolSteps) S = 0;
	for (UStaticMeshComponent* M : BladeMeshes) if (M) M->DestroyComponent();
	for (UStaticMeshComponent* M : DroneMeshes) if (M) M->DestroyComponent();
	BladeMeshes.Reset();
	DroneMeshes.Reset();
	WeaponKills.Reset();
	MineSpots.Reset();
	Flames.Reset();
	Burns.Reset();
	RageStacks = KillFrenzy = PendingMissiles = 0;
	GigaCharge = 0.f;
	GigaUntil = -1.f;
	Progress.Reset();
	RecalcCards();
	Slots[1].bValid = false;
	ActiveSlot = 0;
	FArenaWeaponProgress& P = ProgressOf(Weapon);
	P.Level = Level;
	P.XP = ArenaWeaponData::XPForLevel(Level);
	P.GigaTier = GigaTier;
	P.bGiga = GigaTier > 0;
	EquipSlot(0, Weapon, 0);
}

void UArenaWeaponComponent::DevDraw(int32 Picks)
{
	for (int32 i = 0; i < Picks; ++i)
	{
		if (FIntProperty* D = CastField<FIntProperty>(GetOwner()->GetClass()->FindPropertyByName(TEXT("Depth")))) D->SetPropertyValue_InContainer(GetOwner(), i);
		bBossOffer = i % 4 == 3;
		RollCardOffer();
		// A sensible player: the rarest card, then a next tier, then the school with the most points.
		EArenaCard Best = EArenaCard::Count;
		float BestScore = -1.f;
		for (const EArenaCard Id : CardOffer)
		{
			const FArenaCardDef& C = ArenaCards::Get(Id);
			const float Score = C.Rarity * 1.f + (CardTier(Id) > 0 ? 0.7f : 0.f) + 0.1f * SchoolPoints(C.School) + FMath::FRand() * 0.8f;
			if (Score > BestScore) { BestScore = Score; Best = Id; }
		}
		if (Best != EArenaCard::Count) TakeCard(Best);
	}
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs DevCardCmd(TEXT("Dev.Card"), TEXT("Dev.Card <name without spaces> [times]: take an Endless card. Dev.Card all: one tier of every card."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaWeaponComponent* W = UArenaWeaponComponent::OfPlayer(World);
			if (!W || Args.Num() == 0) return;
			const int32 Times = Args.Num() > 1 ? FMath::Max(1, FCString::Atoi(*Args[1])) : 1;
			if (Args[0] == TEXT("all"))
			{
				for (int32 i = 0; i < (int32)EArenaCard::Count; ++i) for (int32 k = 0; k < Times; ++k) W->TakeCard((EArenaCard)i);
				return;
			}
			const EArenaCard Id = ArenaCards::FromName(Args[0]);
			if (Id == EArenaCard::Count) { UE_LOG(LogArenaWeapons, Warning, TEXT("No card named %s"), *Args[0]); return; }
			for (int32 k = 0; k < Times; ++k) W->TakeCard(Id);
		}));

	FAutoConsoleCommandWithWorldAndArgs DevOfferCmd(TEXT("Dev.Cards"), TEXT("Dev.Cards: open a card choice now (Endless)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			UArenaWeaponComponent* W = UArenaWeaponComponent::OfPlayer(World);
			if (UFunction* Fn = W ? W->GetOwner()->FindFunction(TEXT("OfferUpgrades")) : nullptr) W->GetOwner()->ProcessEvent(Fn, nullptr);
		}));

	FAutoConsoleCommandWithWorldAndArgs DevGigaCmd(TEXT("Dev.Giga"), TEXT("Dev.Giga: charge Giga Mode to full."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaWeaponComponent* W = UArenaWeaponComponent::OfPlayer(World)) W->FillGiga();
		}));
}

UArenaWeaponComponent* UArenaWeaponComponent::OfPlayer(const UWorld* World)
{
	auto In = [](const UWorld* W) -> UArenaWeaponComponent*
	{
		const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		return PC && PC->GetPawn() ? PC->GetPawn()->FindComponentByClass<UArenaWeaponComponent>() : nullptr;
	};
	if (UArenaWeaponComponent* W = In(World)) return W;
	if (GEngine)
	{
		for (const FWorldContext& C : GEngine->GetWorldContexts())
		{
			if (C.WorldType == EWorldType::PIE || C.WorldType == EWorldType::Game) if (UArenaWeaponComponent* W = In(C.World())) return W;
		}
	}
	return nullptr;
}

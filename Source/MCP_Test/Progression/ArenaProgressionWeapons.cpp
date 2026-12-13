// Progression stage 3: which weapons you can start an Endless run with.
// 3 are free, 3 unlock through milestones, 9 are bought with Shards. The boss armory still
// offers all 15 weapons during a run, so this only limits the starting choice.
#include "ArenaProgressionSubsystem.h"
#include "MCP_Test.h"
#include "Weapons/ArenaWeaponData.h"
#include "Weapons/ArenaWeaponComponent.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	FName WeaponId(EArenaWeapon W)
	{
		return FName(*StaticEnum<EArenaWeapon>()->GetNameStringByValue((int64)W));
	}

	/** Calls a Blueprint function without inputs that returns an object (BP_ArenaGameInstance.GetSave). */
	UObject* CallReturningObject(UObject* Obj, FName Function)
	{
		UFunction* Fn = Obj ? Obj->FindFunction(Function) : nullptr;
		if (!Fn) return nullptr;
		uint8* Buffer = (uint8*)FMemory_Alloca(FMath::Max<int32>(Fn->ParmsSize, 1));
		FMemory::Memzero(Buffer, Fn->ParmsSize);
		Obj->ProcessEvent(Fn, Buffer);
		for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(*It))
			{
				if (It->HasAnyPropertyFlags(CPF_ReturnParm | CPF_OutParm))
				{
					return P->GetObjectPropertyValue_InContainer(Buffer);
				}
			}
		}
		return nullptr;
	}
}

const TArray<UArenaProgressionSubsystem::FWeaponUnlockDef>& UArenaProgressionSubsystem::WeaponUnlockDefs()
{
	using W = EArenaWeapon;
	static const TArray<FWeaponUnlockDef> Defs = {
		// Free: one per family that's easy to learn.
		{ W::Pistol,          0,   NAME_None },
		{ W::AssaultRifle,    0,   NAME_None },
		{ W::Shotgun,         0,   NAME_None },
		// Milestones: rewards for pushing deeper.
		{ W::Sniper,          0,   TEXT("Boss1") },   // slay your first Warden
		{ W::Rocket,          0,   TEXT("Floor3") },  // reach floor 3
		{ W::Railgun,         0,   TEXT("Floor5") },  // reach floor 5
		// Shard shop.
		{ W::Revolver,        60,  NAME_None },
		{ W::SMG,             60,  NAME_None },
		{ W::GrenadeLauncher, 120, NAME_None },
		{ W::Laser,           120, NAME_None },
		{ W::DoubleBarrel,    150, NAME_None },
		{ W::Gloves,          150, NAME_None },
		{ W::Minigun,         200, NAME_None },
		{ W::Flamethrower,    200, NAME_None },
		{ W::Plasma,          250, NAME_None },
	};
	return Defs;
}

void UArenaProgressionSubsystem::CheckWeaponUnlocks(bool bAnnounce)
{
	if (!Profile) return;
	bool bChanged = false;
	for (const FWeaponUnlockDef& D : WeaponUnlockDefs())
	{
		const FName Id = WeaponId(D.Weapon);
		if (Profile->UnlockedWeapons.Contains(Id)) continue;
		const bool bFree = D.Cost <= 0 && D.Milestone.IsNone();
		const bool bByMilestone = !D.Milestone.IsNone() && Profile->Milestones.Contains(D.Milestone);
		if (bFree || bByMilestone)
		{
			Profile->UnlockedWeapons.Add(Id);
			bChanged = true;
			if (bAnnounce && bByMilestone)
			{
				Toast(FString::Printf(TEXT("NEW STARTING WEAPON: %s"), *ArenaWeaponData::Get(D.Weapon).Name), FLinearColor(1.f, 0.8f, 0.2f));
			}
		}
	}
	if (Profile->SelectedWeapon.IsNone() || !Profile->UnlockedWeapons.Contains(Profile->SelectedWeapon))
	{
		Profile->SelectedWeapon = WeaponId(EArenaWeapon::Pistol);
		bChanged = true;
	}
	if (bChanged)
	{
		SaveProfile();
	}
}

bool UArenaProgressionSubsystem::IsWeaponMastered(EArenaWeapon Weapon) const
{
	return Profile && Profile->MasteredWeapons.Contains(WeaponId(Weapon));
}

void UArenaProgressionSubsystem::CheckMasteredWeapons()
{
	const UArenaWeaponComponent* W = UArenaWeaponComponent::OfPlayer(RunWorld.Get());
	if (!Profile || !W) return;
	for (int32 i = 0; i < (int32)EArenaWeapon::Count; ++i)
	{
		const EArenaWeapon Type = (EArenaWeapon)i;
		if (W->MasteryOf(Type) < ArenaWeaponData::MaxLevel || IsWeaponMastered(Type)) continue;
		Profile->MasteredWeapons.Add(WeaponId(Type));
		FString Reward;
		for (const FWeaponUnlockDef& D : WeaponUnlockDefs())
		{
			if (Profile->UnlockedWeapons.Contains(WeaponId(D.Weapon))) continue;
			Profile->UnlockedWeapons.Add(WeaponId(D.Weapon));
			Reward = TEXT("Weapon: ") + ArenaWeaponData::Get(D.Weapon).Name;
			Run.Unlocks.Add(Reward);
			break;
		}
		if (Reward.IsEmpty()) // everything is unlocked already
		{
			GiveShards(60);
			Run.BonusShards += 60;
			Reward = TEXT("+60 SHARDS");
		}
		Toast(FString::Printf(TEXT("%s MASTERED   %s"), *ArenaWeaponData::Get(Type).Name, *Reward), FLinearColor(1.f, 0.8f, 0.2f));
		SaveProfile();
	}
}

bool UArenaProgressionSubsystem::SpendInRun(const UObject* Context, int32 Amount)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UArenaProgressionSubsystem* P = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
	if (!P || Amount <= 0 || !P->SpendShards(Amount)) return false;
	P->GiveShards(0); // the HUD shows the new total
	return true;
}

bool UArenaProgressionSubsystem::SpendShards(int32 Amount)
{
	UGameInstance* GI = GetGameInstance();
	UObject* Save = CallReturningObject(GI, TEXT("GetSave"));
	FIntProperty* ShardsProp = Save ? CastField<FIntProperty>(Save->GetClass()->FindPropertyByName(TEXT("Shards"))) : nullptr;
	if (!ShardsProp) return false;
	const int32 Have = ShardsProp->GetPropertyValue_InContainer(Save);
	if (Have < Amount) return false;
	ShardsProp->SetPropertyValue_InContainer(Save, Have - Amount);
	if (UFunction* SaveNow = GI->FindFunction(TEXT("SaveNow")))
	{
		GI->ProcessEvent(SaveNow, nullptr);
	}
	return true;
}

bool UArenaProgressionSubsystem::IsWeaponUnlocked(EArenaWeapon Weapon) const
{
	return Profile && Profile->UnlockedWeapons.Contains(WeaponId(Weapon));
}

bool UArenaProgressionSubsystem::TryUnlockWeapon(EArenaWeapon Weapon)
{
	if (!Profile || IsWeaponUnlocked(Weapon)) return false;
	for (const FWeaponUnlockDef& D : WeaponUnlockDefs())
	{
		if (D.Weapon == Weapon && D.Cost > 0 && SpendShards(D.Cost))
		{
			Profile->UnlockedWeapons.Add(WeaponId(Weapon));
			SaveProfile();
			UE_LOG(LogArenaWeapons, Log, TEXT("Progression: unlocked %s for %d shards."), *ArenaWeaponData::Get(Weapon).Name, D.Cost);
			return true;
		}
	}
	return false;
}

bool UArenaProgressionSubsystem::SelectStartingWeapon(EArenaWeapon Weapon)
{
	if (!IsWeaponUnlocked(Weapon)) return false;
	Profile->SelectedWeapon = WeaponId(Weapon);
	SaveProfile();
	return true;
}

EArenaWeapon UArenaProgressionSubsystem::GetSelectedWeapon() const
{
	if (Profile)
	{
		const int64 V = StaticEnum<EArenaWeapon>()->GetValueByName(Profile->SelectedWeapon);
		if (V != INDEX_NONE && V >= 0 && V < (int64)EArenaWeapon::Count)
		{
			return (EArenaWeapon)V;
		}
	}
	return EArenaWeapon::Pistol;
}

TArray<FArenaWeaponUnlockInfo> UArenaProgressionSubsystem::GetWeaponUnlocks() const
{
	TArray<FArenaWeaponUnlockInfo> Out;
	const EArenaWeapon Selected = GetSelectedWeapon();
	for (const FWeaponUnlockDef& D : WeaponUnlockDefs())
	{
		const FArenaWeaponDef& W = ArenaWeaponData::Get(D.Weapon);
		FArenaWeaponUnlockInfo I;
		I.Weapon = D.Weapon;
		I.Name = W.Name;
		I.Description = W.Desc;
		I.Strength = W.Strength;
		I.Weakness = W.Weakness;
		I.Reload = W.ReloadDesc;
		I.GigaName = W.GigaName;
		I.bUnlocked = IsWeaponUnlocked(D.Weapon);
		I.bSelected = D.Weapon == Selected;
		I.Cost = D.Cost;
		if (!D.Milestone.IsNone())
		{
			for (const FArenaMilestoneInfo& M : GetMilestones())
			{
				if (M.Id == D.Milestone) I.Requirement = M.Text;
			}
		}
		else
		{
			I.Requirement = D.Cost > 0 ? FString::Printf(TEXT("%d shards"), D.Cost) : TEXT("Free");
		}
		Out.Add(I);
	}
	return Out;
}

FString UArenaProgressionSubsystem::DebugDescribeWeapons() const
{
	FString S = FString::Printf(TEXT("shards=%d selected=%s |"), GetShards(), *ArenaWeaponData::Get(GetSelectedWeapon()).Name);
	for (const FArenaWeaponUnlockInfo& I : GetWeaponUnlocks())
	{
		S += FString::Printf(TEXT(" %s%s(%s)"), *I.Name, I.bUnlocked ? TEXT("+") : TEXT("-"), *I.Requirement);
	}
	return S;
}

namespace
{
	UArenaProgressionSubsystem* FindProgressionForWeapons(UWorld* World)
	{
		auto FromWorld = [](UWorld* W) -> UArenaProgressionSubsystem*
		{
			UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
			return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
		};
		if (UArenaProgressionSubsystem* P = FromWorld(World)) return P;
		if (GEngine)
		{
			for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
			{
				if (Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game)
				{
					if (UArenaProgressionSubsystem* P = FromWorld(Ctx.World())) return P;
				}
			}
		}
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs WeaponsCmd(
		TEXT("Drogunz.Weapons"), TEXT("List starting weapons (+ unlocked, - locked) and the selected one"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaProgressionSubsystem* P = FindProgressionForWeapons(World)) UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *P->DebugDescribeWeapons());
		}));

	FAutoConsoleCommandWithWorldAndArgs UnlockCmd(
		TEXT("Drogunz.UnlockWeapon"), TEXT("Drogunz.UnlockWeapon <name>: buy a shop weapon with Shards"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaProgressionSubsystem* P = FindProgressionForWeapons(World);
			bool bOk = false;
			const EArenaWeapon W = Args.Num() ? ArenaWeaponData::FromName(Args[0], bOk) : EArenaWeapon::Pistol;
			if (P && bOk) UE_LOG(LogArenaWeapons, Log, TEXT("Unlock %s: %s"), *Args[0], P->TryUnlockWeapon(W) ? TEXT("OK") : TEXT("refused"));
		}));

	// Undo a purchase: relock a Shard-shop weapon and give its price back.
	FAutoConsoleCommandWithWorldAndArgs RefundCmd(
		TEXT("Drogunz.RefundWeapon"), TEXT("Drogunz.RefundWeapon <name>: relock a bought weapon and refund its Shards"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaProgressionSubsystem* P = FindProgressionForWeapons(World);
			bool bOk = false;
			const EArenaWeapon W = Args.Num() ? ArenaWeaponData::FromName(Args[0], bOk) : EArenaWeapon::Pistol;
			if (!P || !bOk) return;
			int32 Cost = 0;
			for (const FArenaWeaponUnlockInfo& I : P->GetWeaponUnlocks()) if (I.Weapon == W) Cost = I.Cost;
			const FObjectPropertyBase* Prop = CastField<FObjectPropertyBase>(P->GetClass()->FindPropertyByName(TEXT("Profile")));
			UArenaProfileSave* Save = Prop ? Cast<UArenaProfileSave>(Prop->GetObjectPropertyValue_InContainer(P)) : nullptr;
			if (!Save || Cost <= 0 || !Save->UnlockedWeapons.Contains(WeaponId(W))) return;
			Save->UnlockedWeapons.Remove(WeaponId(W));
			if (Save->SelectedWeapon == WeaponId(W)) Save->SelectedWeapon = WeaponId(EArenaWeapon::Pistol);
			UGameplayStatics::SaveGameToSlot(Save, TEXT("DrogunzProfile"), 0);
			UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
			UObject* Shards = CallReturningObject(GI, TEXT("GetSave"));
			if (FIntProperty* SP = Shards ? CastField<FIntProperty>(Shards->GetClass()->FindPropertyByName(TEXT("Shards"))) : nullptr)
			{
				SP->SetPropertyValue_InContainer(Shards, SP->GetPropertyValue_InContainer(Shards) + Cost);
				if (UFunction* SaveNow = GI->FindFunction(TEXT("SaveNow"))) GI->ProcessEvent(SaveNow, nullptr);
			}
			UE_LOG(LogArenaWeapons, Log, TEXT("Refunded %s: relocked, +%d shards."), *Args[0], Cost);
		}));

	FAutoConsoleCommandWithWorldAndArgs SelectCmd(
		TEXT("Drogunz.SelectWeapon"), TEXT("Drogunz.SelectWeapon <name>: starting weapon for the next Endless run"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaProgressionSubsystem* P = FindProgressionForWeapons(World);
			bool bOk = false;
			const EArenaWeapon W = Args.Num() ? ArenaWeaponData::FromName(Args[0], bOk) : EArenaWeapon::Pistol;
			if (P && bOk) UE_LOG(LogArenaWeapons, Log, TEXT("Select %s: %s"), *Args[0], P->SelectStartingWeapon(W) ? TEXT("OK") : TEXT("refused (locked)"));
		}));
}

// Dev.Shards <delta> (2026-12-06): add or remove shards (e.g. undo shards picked up while testing).
namespace
{
	FAutoConsoleCommandWithWorldAndArgs DevShardsCmd(TEXT("Dev.Shards"),
		TEXT("Dev.Shards <delta>: add shards, or remove them with a minus (Dev.Shards -30)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
			UObject* Save = GI ? CallReturningObject(GI, TEXT("GetSave")) : nullptr;
			FIntProperty* Prop = Save ? CastField<FIntProperty>(Save->GetClass()->FindPropertyByName(TEXT("Shards"))) : nullptr;
			if (!Prop || Args.Num() == 0) return;
			const int32 Now = FMath::Max(0, Prop->GetPropertyValue_InContainer(Save) + FCString::Atoi(*Args[0]));
			Prop->SetPropertyValue_InContainer(Save, Now);
			if (UFunction* SaveNow = GI->FindFunction(TEXT("SaveNow"))) GI->ProcessEvent(SaveNow, nullptr);
			UE_LOG(LogArenaWeapons, Log, TEXT("DEV: shards now %d."), Now);
		}));
}

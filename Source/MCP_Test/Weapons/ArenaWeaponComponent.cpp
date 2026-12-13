#include "ArenaWeaponComponent.h"
#include "Progression/ArenaMilestones.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "DrogHeroAnim.h"
#include "ArenaWeaponData.h"
#include "ArenaProjectile.h"
#include "ArenaFX.h"
#include "ArenaScenery.h"
#include "ArenaTumor.h"
#include "ArenaWardrobe.h"
#include "ArenaMonster.h"
#include "Desert/ArenaDesertDresser.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ArenaWeaponVisuals.h"
#include "ArenaHeroBody.h"
#include "Audio/DrogunzAudio.h"
#include "Components/PointLightComponent.h"
#include "NiagaraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "MCP_Test.h"
#include "UI/ArenaWeaponHUD.h"
#include "Progression/ArenaProgressionSubsystem.h"
#include "Engine/GameInstance.h"
#include "UI/ArenaArmoryWidget.h"
#include "UI/ArenaEnemyBarsWidget.h"
#include "UI/ArenaRunScreens.h"
#include "UI/ArenaCombatText.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"

#include "Blueprint/UserWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

// ============================================================================ reflection helpers
// The player is a Blueprint, so its variables are read by name.
namespace
{
	float GetFloatProp(const UObject* Obj, FName Name, float Default)
	{
		if (!Obj) return Default;
		const FProperty* Prop = Obj->GetClass()->FindPropertyByName(Name);
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(Prop)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(Prop)) return F->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(Prop)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	void SetFloatProp(UObject* Obj, FName Name, float Value)
	{
		if (!Obj) return;
		FProperty* Prop = Obj->GetClass()->FindPropertyByName(Name);
		if (FDoubleProperty* D = CastField<FDoubleProperty>(Prop)) D->SetPropertyValue_InContainer(Obj, Value);
		else if (FFloatProperty* F = CastField<FFloatProperty>(Prop)) F->SetPropertyValue_InContainer(Obj, Value);
	}

	bool GetBoolProp(const UObject* Obj, FName Name)
	{
		if (!Obj) return false;
		const FBoolProperty* B = CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name));
		return B ? B->GetPropertyValue_InContainer(Obj) : false;
	}

	UObject* GetObjectProp(const UObject* Obj, FName Name)
	{
		if (!Obj) return nullptr;
		const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Name));
		return P ? P->GetObjectPropertyValue_InContainer(Obj) : nullptr;
	}

	/** Calls a Blueprint function with no parameters or one number parameter. */
	void CallBPFunction(UObject* Obj, FName Function, float Arg, bool bHasArg)
	{
		if (!Obj) return;
		UFunction* Fn = Obj->FindFunction(Function);
		if (!Fn) return;
		if (Fn->ParmsSize == 0)
		{
			Obj->ProcessEvent(Fn, nullptr);
			return;
		}
		uint8* Buffer = (uint8*)FMemory_Alloca(Fn->ParmsSize);
		FMemory::Memzero(Buffer, Fn->ParmsSize);
		for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (!bHasArg) break;
			if (FDoubleProperty* D = CastField<FDoubleProperty>(*It)) { D->SetPropertyValue_InContainer(Buffer, Arg); break; }
			if (FFloatProperty* F = CastField<FFloatProperty>(*It)) { F->SetPropertyValue_InContainer(Buffer, Arg); break; }
		}
		Obj->ProcessEvent(Fn, Buffer);
	}

	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }

	FVector RotateYaw(const FVector& V, float Degrees) { return V.RotateAngleAxis(Degrees, FVector::UpVector); }

	const FLinearColor Gold(1.f, 0.8f, 0.2f);

	// Dev-only aim override (console Arena.Aim <yaw>), for testing without a mouse.
	bool GArenaDebugAim = false;
	float GArenaDebugAimYaw = 0.f;
	const FLinearColor GigaPink(1.f, 0.25f, 0.85f);
}

// ============================================================================ setup
UArenaWeaponComponent::UArenaWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UArenaWeaponComponent::LoadClasses()
{
	EnemyClass = LoadClass<APawn>(nullptr, TEXT("/Game/Arena/Blueprints/BP_Enemy.BP_Enemy_C"));
	NestClass = LoadClass<APawn>(nullptr, TEXT("/Game/Arena/Blueprints/BP_SpawnNest.BP_SpawnNest_C"));
	BossClass = LoadClass<APawn>(nullptr, TEXT("/Game/Arena/Blueprints/BP_Boss.BP_Boss_C"));
	DirectorClass = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/Endless/BP_EndlessDirector.BP_EndlessDirector_C"));
	ImpactFX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Arena/FX/NS_ImpactSparks.NS_ImpactSparks"));
	MuzzleFX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Arena/FX/NS_MuzzleSparks.NS_MuzzleSparks"));
	if (!EnemyClass)
	{
		UE_LOG(LogArenaWeapons, Warning, TEXT("BP_Enemy not found: weapons can't find enemies."));
	}
}

void UArenaWeaponComponent::BeginPlay()
{
	Super::BeginPlay();
	GArenaDebugAim = false; // a test aim override (Arena.Aim) must never survive into a new Play session
	LoadClasses();
	// Endless: start with the weapon picked in the Loadout (progression stage 3). Arena keeps its default.
	RunDirector = DirectorClass ? UGameplayStatics::GetActorOfClass(this, DirectorClass) : nullptr;
	bEndlessRun = RunDirector.IsValid();
	if (bEndlessRun && !UGameplayStatics::GetActorOfClass(this, AArenaDesertDresser::StaticClass())) // the desert has its own storm
	{
		if (AArenaRuins* Ruins = GetWorld()->SpawnActor<AArenaRuins>()) Ruins->Director = RunDirector;
	}
	if (bEndlessRun)
	{
		const UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
		if (const UArenaProgressionSubsystem* Prog = GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr)
		{
			StartingWeapon = Prog->GetSelectedWeapon();
		}
	}
	EquipSlot(0, StartingWeapon, 0);
	ActiveSlot = 0;
}

void UArenaWeaponComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (TObjectPtr<AArenaFX>& Beam : LaserBeams)
	{
		if (Beam) Beam->Destroy();
		Beam = nullptr;
	}
	if (Hud) Hud->RemoveFromParent();
	if (Armory) Armory->RemoveFromParent();
	if (EnemyBars) EnemyBars->RemoveFromParent();
	if (RunOverlay) RunOverlay->RemoveFromParent();
	Super::EndPlay(Reason);
}

void UArenaWeaponComponent::TryBindInput()
{
	if (bInputBound) return;
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->InputComponent) return;
	UInputComponent* IC = Pawn->InputComponent;
	IC->BindAction("Reload", IE_Pressed, this, &UArenaWeaponComponent::Reload);
	IC->BindAction("SwapWeapon", IE_Pressed, this, &UArenaWeaponComponent::OnSwapPressed);
	IC->BindAction("WeaponSlot1", IE_Pressed, this, &UArenaWeaponComponent::OnSlot1Pressed);
	IC->BindAction("WeaponSlot2", IE_Pressed, this, &UArenaWeaponComponent::OnSlot2Pressed);
	IC->BindKey(EKeys::G, IE_Pressed, this, &UArenaWeaponComponent::OnGigaPressed);
	IC->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &UArenaWeaponComponent::OnGigaPressed);
	IC->BindKey(EKeys::Tab, IE_Pressed, this, &UArenaWeaponComponent::OnOverlayPressed).bExecuteWhenPaused = true;
	bInputBound = true;
}

void UArenaWeaponComponent::OnSwapPressed() { SwapWeapon(); }
void UArenaWeaponComponent::OnSlot1Pressed() { SelectSlot(0); }
void UArenaWeaponComponent::OnSlot2Pressed() { SelectSlot(1); }

float UArenaWeaponComponent::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

bool UArenaWeaponComponent::IsPlayerDead() const
{
	return GetBoolProp(GetOwner(), TEXT("bDead"));
}

// ============================================================================ progress & stats
FArenaWeaponProgress& UArenaWeaponComponent::ProgressOf(EArenaWeapon Type)
{
	return Progress.FindOrAdd(Type);
}

const FArenaWeaponProgress& UArenaWeaponComponent::ProgressOf(EArenaWeapon Type) const
{
	const FArenaWeaponProgress* P = Progress.Find(Type);
	return P ? *P : DefaultProgress;
}

FArenaWeaponMods UArenaWeaponComponent::GlobalMods() const
{
	// Cards, meta upgrades and Bloodrush all change these player variables, so every weapon
	// benefits from them. Base values: BulletDamage 10, FireInterval 0.15.
	const AActor* O = GetOwner();
	FArenaWeaponMods M;
	M.DamageMult = FMath::Max(0.1f, GetFloatProp(O, TEXT("BulletDamage"), 10.f) / 10.f);
	M.IntervalMult = FMath::Clamp(GetFloatProp(O, TEXT("FireInterval"), 0.15f) / 0.15f, 0.5f, 3.f); // fire rate capped at 2x
	M.ProjectilesAdd = FMath::Max(0, FMath::RoundToInt(GetFloatProp(O, TEXT("ProjectileCount"), 1.f)) - 1);
	M.BouncesAdd = FMath::Max(0, FMath::RoundToInt(GetFloatProp(O, TEXT("BulletBounces"), 0.f)));
	// Shard Shop boosts and permanent perks (2026-12-06)
	M.MagMult *= RunMods.MagMult;
	M.CritChanceAdd += RunMods.CritAdd;
	M.DamageMult *= RunMods.DamageMult;
	M.CritMultAdd += RunMods.CritMultAdd;
	M.ReloadMult *= RunMods.ReloadMult;
	M.RadiusMult *= RunMods.RadiusMult;
	M.KillHeal += RunMods.KillHeal;
	M.ExecuteFraction = FMath::Max(M.ExecuteFraction, RunMods.ExecuteFraction);
	M.Combine(CardMods); // Endless cards
	M.IntervalMult = FMath::Max(M.IntervalMult, 0.36f); // fire rate from cards and upgrades tops out near 2.8x
	return M;
}

FArenaWeaponStats UArenaWeaponComponent::StatsOf(EArenaWeapon Type) const
{
	FArenaWeaponStats S = ArenaWeaponData::Compute(Type, ProgressOf(Type), GlobalMods());
	S.FanAngle = GetFloatProp(GetOwner(), TEXT("SpreadAngle"), 10.f);
	if (Type < EArenaWeapon::Count) S.Damage *= 1.f + RunMods.WeaponPower[(int32)Type]; // weapon milestones

	// TWIN GIGA: both carried weapons giga -> +15 % damage; both at APEX -> kills explode.
	if (Slots[0].bValid && Slots[1].bValid && (Slots[0].Type == Type || Slots[1].Type == Type))
	{
		const int32 TA = GigaTierOf(Slots[0].Type);
		const int32 TB = GigaTierOf(Slots[1].Type);
		if (TA > 0 && TB > 0) S.Damage *= 1.15f;
		if (TA >= 3 && TB >= 3) S.KillBlastFraction += 0.3f;
	}
	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	// MOMENTUM: more damage while moving fast.
	if (S.MomentumDmg > 0.f && Char && Char->GetCharacterMovement())
	{
		const float Max = FMath::Max(1.f, Char->GetCharacterMovement()->MaxWalkSpeed);
		S.Damage *= 1.f + S.MomentumDmg * FMath::Clamp(Char->GetVelocity().Size2D() / Max, 0.f, 1.f);
	}
	// ADRENALINE: faster fire below 40 % HP.
	if (S.AdrenalineRate > 0.f)
	{
		const float HP = GetFloatProp(GetOwner(), TEXT("Health"), 100.f);
		const float MaxHP = FMath::Max(1.f, GetFloatProp(GetOwner(), TEXT("MaxHealth"), 100.f));
		if (HP / MaxHP < 0.4f) S.Interval /= 1.f + S.AdrenalineRate;
	}
	// SMG capstone LEAD STORM
	if (Type == EArenaWeapon::SMG && Now() < FrenzyUntil) S.Interval *= 0.67f;
	// Mastery SOUL HARVEST and FRENZY.
	if (S.Procs.Soul > 0.f)
	{
		const int32* Kills = WeaponKills.Find(Type);
		S.Damage *= 1.f + FMath::Min(0.45f, S.Procs.Soul * (Kills ? *Kills : 0));
	}
	if (S.Procs.Frenzy > 0.f && Now() < KillFrenzyUntil) S.Interval /= 1.f + S.Procs.Frenzy * KillFrenzy;
	// GIGA MODE.
	if (Now() < GigaUntil && Active().Type == Type)
	{
		S.Damage *= CardTier(EArenaCard::Overlord) > 0 ? 2.f : 1.5f;
		S.Interval *= 0.65f;
		S.ChargeTime *= 0.5f;
	}
	S.Interval = FMath::Max(S.Interval, 0.025f);
	return S;
}

int32 UArenaWeaponComponent::GigaTierOf(EArenaWeapon Type) const
{
	const FArenaWeaponProgress& P = ProgressOf(Type);
	return FMath::Max(P.GigaTier, P.bGiga ? 1 : 0);
}

bool UArenaWeaponComponent::IsMastered(EArenaWeapon Type) const
{
	return ProgressOf(Type).Level >= ArenaWeaponData::CapstoneLevel;
}

int32 UArenaWeaponComponent::GigaRequirement(int32 Tier) const
{
	return FMath::Max(1, ArenaWeaponData::GigaLevelFor(Tier) + RunMods.GigaLevelOffset);
}

void UArenaWeaponComponent::SetRunMods(const FArenaRunMods& Mods)
{
	RunMods = Mods;
	// MASTERY MEMORY: weapons already in hand start at the perk's mastery level too.
	for (const FArenaSlot& S : Slots)
	{
		if (!S.bValid) continue;
		FArenaWeaponProgress& P = ProgressOf(S.Type);
		if (P.Level < RunMods.StartMastery)
		{
			P.Level = RunMods.StartMastery;
			P.XP = FMath::Max(P.XP, ArenaWeaponData::XPForLevel(P.Level));
		}
	}
}

void UArenaWeaponComponent::GrantGigaStart()
{
	FArenaWeaponProgress& P = ProgressOf(Active().Type);
	P.Level = FMath::Max(P.Level, 3);
	P.XP = FMath::Max(P.XP, ArenaWeaponData::XPForLevel(P.Level));
	P.GigaTier = FMath::Max(P.GigaTier, 1);
	P.bGiga = true;
	ResetSlotState(Active(), true);
	Toast(FString::Printf(TEXT("GIGA START: %s"), *ArenaWeaponData::Get(Active().Type).GigaName), GigaPink);
}

EArenaWeapon UArenaWeaponComponent::GetActiveWeapon() const
{
	return Active().Type;
}

void UArenaWeaponComponent::ResetSlotState(FArenaSlot& S, bool bFull)
{
	const FArenaWeaponStats St = StatsOf(S.Type);
	S.Ammo = bFull ? St.Mag : S.Ammo;
	S.Heat = 0.f;
	S.bOverheated = false;
	S.bReloading = false;
	S.bActiveReloadTried = false;
	S.bBonusMag = false;
	S.Spin = 0.f;
	S.Bloom = 0.f;
	S.RechargeAccum = 0.f;
	S.ShotCounter = 0;
	S.Combo = 0;
	S.NextFireTime = Now() + 0.2f;
}

void UArenaWeaponComponent::EquipSlot(int32 Slot, EArenaWeapon Type, int32 Variant)
{
	Slot = FMath::Clamp(Slot, 0, 1);
	FArenaWeaponProgress& P = ProgressOf(Type);
	P.bEverOwned = true;
	P.Variant = Variant;
	if (P.Level < RunMods.StartMastery) // MASTERY MEMORY perk
	{
		P.Level = RunMods.StartMastery;
		P.XP = FMath::Max(P.XP, ArenaWeaponData::XPForLevel(P.Level));
	}
	FArenaSlot& S = Slots[Slot];
	S.bValid = true;
	S.Type = Type;
	ResetSlotState(S, true);
	if (Slot == ActiveSlot)
	{
		bCharging = false;
		SetMoveFactor(1.f);
	}
}

void UArenaWeaponComponent::SelectSlot(int32 Slot)
{
	if (Slot == ActiveSlot || !Slots[Slot].bValid) return;
	FArenaSlot& Old = Active();
	if (Old.bReloading && ArenaWeaponData::Get(Old.Type).Base.Reload != EArenaReloadStyle::Heat)
	{
		Old.bReloading = false; // swapping cancels a reload
	}
	bCharging = false;
	SetMoveFactor(1.f);
	for (TObjectPtr<AArenaFX>& Beam : LaserBeams)
	{
		if (Beam) Beam->SetActorHiddenInGame(true);
	}
	ActiveSlot = Slot;
	DrogunzAudio::Equip(this, Active().Type);
	SwapBonusUntil = Now() + 3.f; // card QUICK HANDS
	PowerTime = -1.f;
	Active().NextFireTime = FMath::Max(Active().NextFireTime, Now() + 0.25f);
	if (bTriggerHeld)
	{
		TriggerDownTime = Now();
	}
}

void UArenaWeaponComponent::SwapWeapon()
{
	SelectSlot(1 - ActiveSlot);
}

void UArenaWeaponComponent::GiveWeapon(EArenaWeapon Type, int32 Variant)
{
	int32 Slot = ActiveSlot;
	if (!Slots[0].bValid) Slot = 0;
	else if (!Slots[1].bValid) Slot = 1;
	EquipSlot(Slot, Type, Variant);
	if (Slot != ActiveSlot)
	{
		SelectSlot(Slot);
	}
}

// ============================================================================ tick
// Nobody leaves the room. Knockback could push an enemy over the low wall on the camera side or out of the door,
// and the wave then never ended. Every room is centred on (2000, 0).
void UArenaWeaponComponent::KeepInside()
{
	if (!bEndlessRun) return;
	const AActor* Dir = RunDirector.Get();
	const float HX = GetFloatProp(Dir, TEXT("HalfX"), 0.f), HY = GetFloatProp(Dir, TEXT("HalfY"), 0.f);
	if (HX < 400.f || HY < 400.f) return;
	auto Keep = [&](ACharacter* C, bool bDoor)
	{
		if (!C || C->IsActorBeingDestroyed() || !C->GetCapsuleComponent()) return;
		const float Rad = C->GetCapsuleComponent()->GetScaledCapsuleRadius(), Half = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector P = C->GetActorLocation();
		if (bDoor && P.X > 2000.f + HX - 150.f) return; // the hero may walk out of the exit
		const float MX = FMath::Max(100.f, HX - Rad + 2.f), MY = FMath::Max(100.f, HY - Rad + 2.f);
		FVector Q(FMath::Clamp(P.X, 2000.f - MX, 2000.f + MX), FMath::Clamp(P.Y, -MY, MY), P.Z);
		if (P.Z < -150.f || (!bDoor && P.Z > 600.f)) Q.Z = Half + 5.f; // fell through the floor, or ended up on the roof
		if (Q.Equals(P, 0.5f)) return;
		if (FVector::Dist(P, Q) > 40.f) UE_LOG(LogArenaWeapons, Log, TEXT("Brought %s back into the room from %s"), *C->GetName(), *P.ToCompactString());
		C->SetActorLocation(Q, false, nullptr, ETeleportType::TeleportPhysics);
		if (UCharacterMovementComponent* M = C->GetCharacterMovement())
		{
			if (Q.X != P.X) M->Velocity.X = 0.f;
			if (Q.Y != P.Y) M->Velocity.Y = 0.f;
			if (Q.Z != P.Z) M->Velocity.Z = 0.f;
		}
	};
	for (const TWeakObjectPtr<APawn>& E : Enemies) Keep(Cast<ACharacter>(E.Get()), false);
	Keep(Cast<ACharacter>(GetOwner()), true);
}

void UArenaWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UWorld* World = GetWorld();
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!World || !Char) return;

	// Enemy list for this frame (all BP_Enemy children: chasers, swarmers, shooters, chargers, hunters, nests, boss).
	Enemies.Reset();
	if (EnemyClass)
	{
		for (TActorIterator<APawn> It(World, EnemyClass); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				Enemies.Add(*It);
			}
		}
	}

	for (const TWeakObjectPtr<APawn>& E : Enemies)
	{
		if (!NestClass || !E.IsValid() || !E->IsA(NestClass) || TumorNests.Contains(E)) continue;
		TumorNests.Add(E);
		if (AArenaTumor* Tumor = World->SpawnActor<AArenaTumor>(E->GetActorLocation(), FRotator::ZeroRotator)) Tumor->Follow(E.Get(), Char);
	}
	for (const TWeakObjectPtr<APawn>& E : Enemies)
	{
		EArenaMonster MonsterKind;
		if (!E.IsValid() || Bodies.Contains(E) || !AArenaMonster::KindOf(E.Get(), MonsterKind)) continue;
		Bodies.Add(E);
		if (AArenaMonster* Body = World->SpawnActor<AArenaMonster>(E->GetActorLocation(), FRotator::ZeroRotator)) Body->Follow(E.Get(), MonsterKind, this);
	}
	KeepInside();
	TryBindInput();
	TickVisuals(DeltaTime);
	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	if (!Hud && PC && PC->IsLocalController())
	{
		Hud = CreateWidget<UArenaWeaponHUD>(PC, UArenaWeaponHUD::StaticClass());
		if (Hud)
		{
			Hud->AddToViewport(5);
		}
	}
	if (!EnemyBars && PC && PC->IsLocalController())
	{
		EnemyBars = CreateWidget<UArenaEnemyBarsWidget>(PC, UArenaEnemyBarsWidget::StaticClass());
		if (EnemyBars)
		{
			// A UserWidget without a root widget never ticks; give it an empty full-screen canvas.
			if (EnemyBars->WidgetTree && !EnemyBars->WidgetTree->RootWidget)
			{
				EnemyBars->WidgetTree->RootWidget = EnemyBars->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
			}
			EnemyBars->AddToViewport(3); // above WBP_HUD (boss bar chunk), below the weapon HUD
		}
	}
	if (!CombatText && PC && PC->IsLocalController())
	{
		CombatText = CreateWidget<UArenaCombatTextWidget>(PC, UArenaCombatTextWidget::StaticClass());
		if (CombatText)
		{
			if (CombatText->WidgetTree && !CombatText->WidgetTree->RootWidget)
			{
				CombatText->WidgetTree->RootWidget = CombatText->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
			}
			CombatText->SetWeapons(this);
			CombatText->SetVisibility(ESlateVisibility::HitTestInvisible);
			CombatText->AddToViewport(4); // damage numbers + player meters, above the enemy bars
		}
	}

	LifestealBudget = FMath::Min(8.f, LifestealBudget + 8.f * DeltaTime);
	TickStatus(DeltaTime);
	TickCards(DeltaTime);

	// Deferred explosions (kill blasts, inferno) so chains never recurse inside a damage loop.
	if (PendingBlasts.Num() > 0)
	{
		TArray<FPendingBlast> Blasts = MoveTemp(PendingBlasts);
		PendingBlasts.Reset();
		for (const FPendingBlast& B : Blasts)
		{
			BlastDepth = B.Depth;
			Explode(B.Center, B.Radius, B.Damage, B.Weapon, 1.5f, B.Color, B.bInferno ? 14.f : 0.f, B.bInferno ? 2.5f : 0.f);
		}
		BlastDepth = 0;
	}

	if (IsPlayerDead())
	{
		bTriggerHeld = false;
		bCharging = false;
		SetMoveFactor(1.f);
		for (TObjectPtr<AArenaFX>& Beam : LaserBeams)
		{
			if (Beam) Beam->SetActorHiddenInGame(true);
		}
		if (Hud) Hud->Refresh(BuildHudState());
		return;
	}

	// Passive refill of the holstered weapon (heat cools, railgun cells recharge).
	FArenaSlot& Other = Slots[1 - ActiveSlot];
	if (Other.bValid)
	{
		const FArenaWeaponStats OSt = StatsOf(Other.Type);
		if (OSt.Reload == EArenaReloadStyle::Heat)
		{
			Other.Heat = FMath::Max(0.f, Other.Heat - OSt.CoolRate * DeltaTime);
			if (Other.Heat <= 0.f) { Other.bOverheated = false; Other.bReloading = false; }
		}
		else if (OSt.Reload == EArenaReloadStyle::Recharge && Other.Ammo < OSt.Mag)
		{
			Other.RechargeAccum += DeltaTime;
			if (Other.RechargeAccum >= OSt.ReloadTime) { Other.RechargeAccum = 0.f; ++Other.Ammo; }
		}
		Other.Spin = FMath::Max(0.f, Other.Spin - DeltaTime);
	}

	// The hero always faces the mouse (it used to turn only while firing).
	UpdateAim(DeltaTime);

	FArenaSlot& S = Active();
	if (S.bValid)
	{
		const FArenaWeaponStats St = StatsOf(S.Type);
		TickReload(S, St, DeltaTime);
		TickFiring(S, St, DeltaTime);
	}

	TickArmoryWatch(DeltaTime);

	if (Hud)
	{
		Hud->Refresh(BuildHudState());
	}
}

bool UArenaWeaponComponent::UpdateAim(float DeltaTime)
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char) return false;
	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	FVector Dir = Char->GetActorForwardVector();
	FVector WorldLoc, WorldDir;
	if (PC && PC->DeprojectMousePositionToWorld(WorldLoc, WorldDir) && FMath::Abs(WorldDir.Z) > KINDA_SMALL_NUMBER)
	{
		// Same aim as the Blueprint: mouse ray against a flat plane at the character's height.
		const FVector Loc = Char->GetActorLocation();
		const float T = (Loc.Z - WorldLoc.Z) / WorldDir.Z;
		if (T > 0.f)
		{
			const FVector Hit = WorldLoc + WorldDir * T;
			const FVector D = Flat(Hit - Loc);
			if (D.Size() > 1.f)
			{
				Dir = D;
			}
		}
	}
	if (GArenaDebugAim)
	{
		Dir = FRotator(0.f, GArenaDebugAimYaw, 0.f).Vector();
	}
	AimDir = Flat(Dir).GetSafeNormal();
	if (AimDir.IsNearlyZero()) AimDir = FVector::ForwardVector;
	Char->SetActorRotation(AimDir.Rotation());
	if (UCharacterMovementComponent* CMC = Char->GetCharacterMovement())
	{
		CMC->bOrientRotationToMovement = false;
	}
	return true;
}

FVector UArenaWeaponComponent::MuzzleLocation() const
{
	const AActor* O = GetOwner();
	const FVector A = O->GetActorLocation();
	// Shots leave from the model's muzzle when it is in a sane place (in front, near the hero).
	if (GunMesh && GunMesh->IsVisible() && GunMesh->GetStaticMesh())
	{
		const FVector D = GunTip() - A;
		if (D.Size2D() > 30.f && D.Size2D() < 170.f && FVector::DotProduct(D.GetSafeNormal2D(), AimDir) > 0.3f)
		{
			return FVector(A.X + D.X, A.Y + D.Y, A.Z + FMath::Clamp(D.Z, -30.f, 40.f));
		}
	}
	return A + AimDir * GetFloatProp(O, TEXT("MuzzleOffset"), 75.f);
}

// ============================================================================ trigger & reload
void UArenaWeaponComponent::SetTriggerHeld(bool bHeld)
{
	if (bHeld == bTriggerHeld) return;
	bTriggerHeld = bHeld;
	if (bHeld) OnTriggerPressed();
	else OnTriggerReleased();
}

void UArenaWeaponComponent::OnTriggerPressed()
{
	TriggerDownTime = Now();
	UpdateAim(0.f);
	FArenaSlot& S = Active();
	if (!S.bValid || IsPlayerDead()) return;
	const FArenaWeaponStats St = StatsOf(S.Type);
	if (St.Mode == EArenaFireMode::Rail)
	{
		if (S.Ammo >= 1 && Now() >= S.NextFireTime)
		{
			bCharging = true;
			ChargeStart = Now();
		}
	}
	else if (St.Mode == EArenaFireMode::Melee)
	{
		bCharging = true;
		ChargeStart = Now();
	}
	else if (St.Reload == EArenaReloadStyle::Manual && S.Ammo <= 0 && !S.bReloading)
	{
		Toast(TEXT("EMPTY - PRESS R"), FLinearColor(1.f, 0.4f, 0.3f));
	}
}

void UArenaWeaponComponent::OnTriggerReleased()
{
	FArenaSlot& S = Active();
	if (S.bValid && bCharging && !IsPlayerDead())
	{
		const FArenaWeaponStats St = StatsOf(S.Type);
		if (St.Mode == EArenaFireMode::Rail)
		{
			ReleaseRail(S, St);
		}
		else if (St.Mode == EArenaFireMode::Melee)
		{
			MeleeRelease(S, St, Now() - ChargeStart);
		}
	}
	bCharging = false;
	SetMoveFactor(1.f);
}

void UArenaWeaponComponent::Reload()
{
	FArenaSlot& S = Active();
	if (!S.bValid || IsPlayerDead()) return;
	StartReload(S, StatsOf(S.Type), true);
}

void UArenaWeaponComponent::StartReload(FArenaSlot& S, const FArenaWeaponStats& St, bool bManual)
{
	const float T = Now();
	const bool bGiga = ProgressOf(S.Type).bGiga;
	switch (St.Reload)
	{
	case EArenaReloadStyle::Magazine:
	case EArenaReloadStyle::Manual:
	{
		if ((S.Type == EArenaWeapon::Pistol || S.Type == EArenaWeapon::Minigun) && bGiga) return; // bottomless
		if (S.bReloading)
		{
			// Assault rifle: active reload. Gold zone = 42-62% of the bar.
			if (bManual && S.Type == EArenaWeapon::AssaultRifle && !S.bActiveReloadTried)
			{
				S.bActiveReloadTried = true;
				const float Frac = (T - S.ReloadStart) / FMath::Max(0.01f, S.ReloadEnd - S.ReloadStart);
				if (Frac >= 0.42f && Frac <= 0.62f)
				{
					S.Ammo = St.Mag;
					S.bReloading = false;
					S.bBonusMag = true;
					ArenaMilestones::Add(this, EArenaStat::Reloads);
					ArenaMilestones::Add(this, EArenaStat::PerfectReloads);
					Toast(TEXT("PERFECT RELOAD  +25% DAMAGE"), Gold);
					FlashMeter(TEXT("PERFECT!"), FLinearColor(1.f, 0.82f, 0.18f));
					DrogunzAudio::ReloadDone(this, S.Type);
					DrogunzAudio::Play(this, TEXT("Weapons/PerfectReload"), 0.7f);
					CallOwnerFunction(TEXT("AddShake"), 4.f, true);
				}
				else
				{
					S.ReloadEnd += 0.5f;
					Toast(TEXT("JAMMED"), FLinearColor(1.f, 0.3f, 0.2f));
					FlashMeter(TEXT("JAMMED"), FLinearColor(1.f, 0.2f, 0.15f));
					DrogunzAudio::Play(this, TEXT("Weapons/Jam"), 0.8f);
				}
			}
			return;
		}
		if (S.Ammo >= St.Mag) return;
		float Time = St.ReloadTime;
		if (S.Type == EArenaWeapon::Pistol && S.Ammo > 0) Time *= 0.6f; // tactical reload
		S.bReloading = true;
		DrogunzAudio::ReloadStart(this, S.Type);
		S.bActiveReloadTried = false;
		S.bBonusMag = false;
		S.ReloadStart = T;
		S.ReloadEnd = T + Time;
		if (HeroBody) HeroBody->Reload(Time);
		break;
	}
	case EArenaReloadStyle::PerRound:
		if (S.bReloading || S.Ammo >= St.Mag) return;
		S.bReloading = true;
		DrogunzAudio::ReloadStart(this, S.Type);
		S.ReloadStart = T;
		S.ReloadEnd = T + St.ReloadTime;
		if (HeroBody) HeroBody->Reload(St.ReloadTime);
		break;
	case EArenaReloadStyle::Heat:
		// Manual vent (laser, plasma). The flamethrower just refills on its own.
		if (St.ReloadTime <= 0.f || S.bReloading || S.Heat <= 0.f) return;
		S.bReloading = true;
		DrogunzAudio::ReloadStart(this, S.Type);
		S.ReloadStart = T;
		S.ReloadEnd = T + St.ReloadTime;
		break;
	default:
		break;
	}
}

void UArenaWeaponComponent::TickReload(FArenaSlot& S, const FArenaWeaponStats& St, float Dt)
{
	const float T = Now();
	switch (St.Reload)
	{
	case EArenaReloadStyle::Magazine:
	case EArenaReloadStyle::Manual:
		if (S.bReloading && T >= S.ReloadEnd)
		{
			S.bReloading = false;
			S.Ammo = St.Mag;
			ArenaMilestones::Add(this, EArenaStat::Reloads);
			DrogunzAudio::ReloadDone(this, S.Type);
		}
		if (St.Reload == EArenaReloadStyle::Magazine && !S.bReloading && S.Ammo <= 0)
		{
			StartReload(S, St, false);
		}
		break;
	case EArenaReloadStyle::PerRound:
		if (S.bReloading && T >= S.ReloadEnd)
		{
			S.Ammo = FMath::Min(St.Mag, S.Ammo + 1);
			DrogunzAudio::ReloadStep(this, S.Type);
			if (S.Ammo >= St.Mag)
			{
				S.bReloading = false;
				ArenaMilestones::Add(this, EArenaStat::Reloads);
				DrogunzAudio::ReloadDone(this, S.Type);
			}
			else
			{
				S.ReloadStart = T;
				S.ReloadEnd = T + St.ReloadTime;
			}
		}
		// Reload as soon as you stop shooting with a partial tube, or when empty.
		if (!S.bReloading && S.Ammo < St.Mag && (S.Ammo <= 0 || (!bTriggerHeld && T - S.LastFireTime > 0.35f)))
		{
			StartReload(S, St, false);
		}
		break;
	case EArenaReloadStyle::Heat:
	{
		if (S.bReloading)
		{
			if (T >= S.ReloadEnd)
			{
				S.bReloading = false;
				ArenaMilestones::Add(this, EArenaStat::Reloads);
				DrogunzAudio::ReloadDone(this, S.Type);
				S.Heat = 0.f;
				S.bOverheated = false;
			}
			break;
		}
		const bool bIdle = T - S.LastFireTime > 0.25f || !bTriggerHeld;
		if (bIdle || S.bOverheated)
		{
			S.Heat = FMath::Max(0.f, S.Heat - St.CoolRate * Dt * (S.bOverheated ? 0.8f : 1.f));
		}
		// Flamethrower resumes at 40% fuel, the laser only once fully cooled.
		const float Resume = S.Type == EArenaWeapon::Flamethrower ? 60.f : 0.f;
		if (S.bOverheated && S.Heat <= Resume)
		{
			S.bOverheated = false;
		}
		break;
	}
	case EArenaReloadStyle::Recharge:
		if (S.Ammo < St.Mag && !bCharging)
		{
			S.RechargeAccum += Dt;
			if (S.RechargeAccum >= St.ReloadTime)
			{
				S.RechargeAccum = 0.f;
				++S.Ammo;
			}
		}
		break;
	default:
		break;
	}
}

bool UArenaWeaponComponent::HasAmmo(const FArenaSlot& S, const FArenaWeaponStats& St) const
{
	switch (St.Reload)
	{
	case EArenaReloadStyle::Magazine:
	case EArenaReloadStyle::Manual:
		return S.Ammo > 0 && !S.bReloading;
	case EArenaReloadStyle::PerRound:
		return S.Ammo > 0; // firing interrupts loading
	case EArenaReloadStyle::Heat:
		return !S.bOverheated && !S.bReloading;
	case EArenaReloadStyle::Recharge:
		return S.Ammo >= 1;
	default:
		return true;
	}
}

void UArenaWeaponComponent::ConsumeAmmo(FArenaSlot& S, const FArenaWeaponStats& St, int32 Count)
{
	const bool bGiga = ProgressOf(S.Type).bGiga;
	if (bGiga && (S.Type == EArenaWeapon::Pistol || S.Type == EArenaWeapon::Minigun)) return;
	if (Now() < GigaUntil && S.Type == Active().Type) // GIGA MODE: no ammo, no heat
	{
		S.LastFireTime = Now();
		return;
	}
	switch (St.Reload)
	{
	case EArenaReloadStyle::Magazine:
	case EArenaReloadStyle::Manual:
	case EArenaReloadStyle::PerRound:
	case EArenaReloadStyle::Recharge:
		S.Ammo = FMath::Max(0, S.Ammo - Count);
		if (St.Reload == EArenaReloadStyle::PerRound) S.bReloading = false;
		if (St.Reload == EArenaReloadStyle::Manual && S.Ammo <= 0)
		{
			Toast(TEXT("PRESS R TO RELOAD"), FLinearColor(1.f, 0.6f, 0.3f));
		}
		break;
	case EArenaReloadStyle::Heat:
		S.Heat += St.HeatPerShot * Count;
		if (S.Heat >= 100.f)
		{
			S.Heat = 100.f;
			S.bOverheated = true;
			DrogunzAudio::Play(this, TEXT("Weapons/Overheat"), 0.7f);
			FlashMeter(S.Type == EArenaWeapon::Flamethrower ? TEXT("OUT OF FUEL") : TEXT("OVERHEATED"), FLinearColor(1.f, 0.25f, 0.1f));
			if (S.Type == EArenaWeapon::Plasma)
			{
				S.bReloading = true; // forced vent
				S.ReloadStart = Now();
				S.ReloadEnd = Now() + St.ReloadTime;
			}
			Toast(S.Type == EArenaWeapon::Flamethrower ? TEXT("OUT OF FUEL") : TEXT("OVERHEATED"), FLinearColor(1.f, 0.35f, 0.2f));
		}
		break;
	default:
		break;
	}
	S.LastFireTime = Now();
}

// ============================================================================ firing
void UArenaWeaponComponent::TickFiring(FArenaSlot& S, const FArenaWeaponStats& St, float Dt)
{
	const float T = Now();
	const bool bGiga = ProgressOf(S.Type).bGiga;
	FeedbackTimer -= Dt;
	if (S.Type == EArenaWeapon::Railgun && bCharging) DrogunzAudio::KeepLoop(this, S.Type);

	switch (St.Mode)
	{
	case EArenaFireMode::Projectile:
	case EArenaFireMode::Hitscan:
	{
		float Interval = St.Interval;
		bool bCanFire = bTriggerHeld;
		if (S.Type == EArenaWeapon::Minigun)
		{
			// Barrels spin up while held and keep spinning for a moment after release.
			if (bTriggerHeld)
			{
				S.Spin = bGiga ? 1.f : FMath::Min(1.f, S.Spin + Dt / FMath::Max(0.05f, St.ChargeTime));
			}
			else
			{
				S.Spin = FMath::Max(0.f, S.Spin - Dt * 0.8f);
			}
			Interval = FMath::Lerp(St.Interval, St.Interval * 0.27f, S.Spin);
			bCanFire = bTriggerHeld && S.Spin >= 0.2f;
			SetMoveFactor(bTriggerHeld ? St.MoveMult : 1.f);
		}
		S.Bloom = bTriggerHeld ? S.Bloom : FMath::Max(0.f, S.Bloom - Dt * 2.5f);

		int32 Shots = 0;
		while (bCanFire && T >= S.NextFireTime && Shots < 3)
		{
			if (!HasAmmo(S, St))
			{
				break;
			}
			if (St.Mode == EArenaFireMode::Hitscan)
			{
				FireHitscan(S, St);
			}
			else
			{
				FireProjectileWeapon(S, St);
			}
			if (T - S.NextFireTime > Interval)
			{
				S.NextFireTime = T;
			}
			S.NextFireTime += Interval;
			++Shots;
		}
		break;
	}
	case EArenaFireMode::Beam:
		TickBeam(S, St, bTriggerHeld && HasAmmo(S, St));
		break;
	case EArenaFireMode::Cone:
	{
		int32 Shots = 0;
		while (bTriggerHeld && HasAmmo(S, St) && T >= S.NextFireTime && Shots < 3)
		{
			FireCone(S, St);
			if (T - S.NextFireTime > St.Interval) S.NextFireTime = T;
			S.NextFireTime += St.Interval;
			++Shots;
		}
		break;
	}
	case EArenaFireMode::Rail:
		if (bCharging)
		{
			SetMoveFactor(St.MoveMult);
			const float Frac = (T - ChargeStart) / FMath::Max(0.05f, St.ChargeTime);
			if (Frac >= 1.f && FeedbackTimer <= 0.f)
			{
				FeedbackTimer = 0.25f;
				CallOwnerFunction(TEXT("AddShake"), 1.5f, true); // "ready" hum
			}
		}
		break;
	case EArenaFireMode::Melee:
		if (bCharging)
		{
			SetMoveFactor(0.8f);
		}
		break;
	}
}

bool UArenaWeaponComponent::RollCrit(const FArenaWeaponStats& St) const
{
	return St.CritChance > 0.f && FMath::FRand() < St.CritChance;
}

void UArenaWeaponComponent::FireProjectileWeapon(FArenaSlot& S, const FArenaWeaponStats& St)
{
	const EArenaWeapon Type = S.Type;
	const bool bGiga = ProgressOf(Type).bGiga;
	const FVector Origin = MuzzleLocation();

	// Double barrel giga: both barrels at once.
	int32 Shells = 1;
	if (Type == EArenaWeapon::DoubleBarrel && bGiga)
	{
		Shells = FMath::Min(2, FMath::Max(1, S.Ammo));
	}
	const bool bLastRound = Type == EArenaWeapon::Revolver && S.Ammo == 1;
	ConsumeAmmo(S, St, Shells);
	++S.ShotCounter;
	const int32 Tier = GigaTierOf(Type);
	const bool bMastered = IsMastered(Type);
	// Capstones: Pistol QUICKDRAW (every 10th) and AR OVERWATCH (every 5th): a crit that pierces 2.
	const bool bForcedCrit = bMastered && ((Type == EArenaWeapon::Pistol && S.ShotCounter % 10 == 0)
		|| (Type == EArenaWeapon::AssaultRifle && S.ShotCounter % 5 == 0));
	const int32 CapPierce = bForcedCrit ? 2 : 0;
	// Revolver capstone FAN THE HAMMER: an emptied cylinder reloads instantly (every 3 s).
	if (Type == EArenaWeapon::Revolver && bMastered && S.Ammo <= 0 && Now() >= FanReadyAt)
	{
		S.Ammo = St.Mag;
		S.bReloading = false;
		FanReadyAt = Now() + 3.f;
		Toast(TEXT("FAN THE HAMMER"), St.Color);
	}
	// SMG capstone LEAD STORM: every 40th shot -> 2 s of +50 % fire rate.
	if (Type == EArenaWeapon::SMG && bMastered && S.ShotCounter % 40 == 0)
	{
		FrenzyUntil = Now() + 2.f;
		Toast(TEXT("LEAD STORM"), St.Color);
	}

	const float BaseDamage = St.Damage * (S.bBonusMag ? 1.25f : 1.f);
	const float SpreadNow = St.Spread + St.Bloom * S.Bloom;
	const int32 Fans = 1 + FMath::Min(St.ExtraProjectiles, St.Radius > 0.f ? 4 : 8); // explosives fan less, for the frame rate
	for (int32 F = 0; F < Fans; ++F)
	{
		const float FanYaw = (F - (Fans - 1) * 0.5f) * St.FanAngle;
		// At most 40 pellets a shot; the ones left out add their damage to the rest.
		const int32 AllPellets = St.Pellets * Shells;
		const int32 Pellets = FMath::Min(AllPellets, 40);
		const float PelletScale = float(AllPellets) / FMath::Max(1, Pellets);
		for (int32 P = 0; P < Pellets; ++P)
		{
			const bool bCrit = RollCrit(St) || bLastRound || bForcedCrit;
			const float Dmg = BaseDamage * PelletScale * (bCrit ? St.CritMult : 1.f);
			const float Yaw = FanYaw + FMath::FRandRange(-SpreadNow * 0.5f, SpreadNow * 0.5f);
			const float SpeedScale = Pellets > 1 ? FMath::FRandRange(0.85f, 1.1f) : 1.f;
			SpawnProjectile(Type, St, Origin, RotateYaw(AimDir, Yaw), Dmg, bCrit, CapPierce, SpeedScale);
		}
	}

	// ---- Per-weapon extras ----
	// Pistol giga BOTTOMLESS FAN: every 6th / 4th / 3rd shot fans 5 / 7 / 9 bullets (tier I / II / III).
	if (Type == EArenaWeapon::Pistol && bGiga)
	{
		const int32 Every = Tier >= 3 ? 3 : (Tier == 2 ? 4 : 6);
		const int32 Count = Tier >= 3 ? 9 : (Tier == 2 ? 7 : 5);
		if (S.ShotCounter % Every == 0)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				SpawnProjectile(Type, St, Origin, RotateYaw(AimDir, (i - (Count - 1) * 0.5f) * 8.f), BaseDamage * 0.6f, false, Tier >= 3 ? 1 : 0);
			}
		}
	}
	// AR giga UNDERBARREL: a grenade every 8th / 5th / 3rd shot (APEX grenades hit 50 % harder).
	if (Type == EArenaWeapon::AssaultRifle && bGiga && S.ShotCounter % (Tier >= 3 ? 3 : (Tier == 2 ? 5 : 8)) == 0)
	{
		FArenaWeaponStats G = StatsOf(EArenaWeapon::GrenadeLauncher);
		G.Damage = St.Damage * 4.f * (Tier >= 3 ? 1.5f : 1.f);
		G.Radius = 220.f;
		SpawnProjectile(EArenaWeapon::GrenadeLauncher, G, Origin, AimDir, G.Damage, false);
	}
	// ECHO (mastery mechanic): every Nth shot fires a free extra one.
	if (St.EchoEvery > 0 && S.ShotCounter % St.EchoEvery == 0)
	{
		SpawnProjectile(Type, St, Origin, RotateYaw(AimDir, FMath::FRandRange(-4.f, 4.f)), BaseDamage, false, 0, 0.95f);
	}
	// Minigun capstone BRASS STORM: +1 bullet at full spin.
	if (Type == EArenaWeapon::Minigun && bMastered && S.Spin >= 0.99f)
	{
		SpawnProjectile(Type, St, Origin, RotateYaw(AimDir, FMath::FRandRange(-SpreadNow, SpreadNow)), BaseDamage, false);
	}
	if (Type == EArenaWeapon::DoubleBarrel)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			Char->LaunchCharacter(-AimDir * 650.f * Shells, true, false); // recoil jump
			// Capstone SHOCK SHELL: every shot also blasts a shockwave around you.
			if (bMastered)
			{
				Explode(Char->GetActorLocation(), 320.f, St.Damage * 0.6f, Type, 3.f, St.Color);
			}
		}
	}
	S.Bloom = FMath::Min(1.f, S.Bloom + 0.08f);
	FireFeedback(St);
}

void UArenaWeaponComponent::SpawnProjectile(EArenaWeapon Type, const FArenaWeaponStats& St, const FVector& Origin, const FVector& Dir,
	float Damage, bool bCrit, int32 ExtraPierce, float SpeedScale)
{
	UWorld* World = GetWorld();
	if (!World) return;
	const bool bGiga = ProgressOf(Type).bGiga;
	FActorSpawnParameters Params;
	Params.Owner = GetOwner();
	Params.Instigator = Cast<APawn>(GetOwner());
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AArenaProjectile* P = World->SpawnActor<AArenaProjectile>(AArenaProjectile::StaticClass(), Origin, Dir.Rotation(), Params);
	if (!P) return;

	P->Weapon = this;
	P->WeaponType = Type;
	P->Damage = Damage;
	P->bCrit = bCrit;
	P->PierceLeft = St.Pierce + ExtraPierce + ((bCrit && Type == EArenaWeapon::Revolver) ? 2 : 0);
	P->BouncesLeft = St.Bounces;
	P->Radius = St.Radius;
	P->Knockback = St.Knockback;
	P->Fuse = St.Fuse;
	P->Color = St.Color;
	P->BurnDps = St.BurnDps;
	P->BurnTime = St.BurnTime;
	P->HitRadius = 10.f * St.ProjScale;

	float Speed = St.ProjSpeed * SpeedScale;
	FVector Velocity = Dir * Speed;
	float Lifetime = St.Range / FMath::Max(100.f, Speed);
	switch (Type)
	{
	case EArenaWeapon::GrenadeLauncher:
		P->ClusterCount = bGiga ? 3 + 2 * FMath::Min(GigaTierOf(Type), 5) : 0; // 5 / 7 / 9 / 11 / 13
		P->bSticky = true;
		P->BouncesLeft = 0;
		Velocity = Dir * Speed * FMath::Cos(FMath::DegreesToRadians(22.f)) + FVector::UpVector * Speed * FMath::Sin(FMath::DegreesToRadians(22.f));
		Lifetime = St.Fuse + 1.f;
		break;
	case EArenaWeapon::Rocket:
		P->ClusterCount = bGiga ? 2 + 2 * FMath::Min(GigaTierOf(Type), 3) : 0; // 4 / 6 / 8
		break;
	case EArenaWeapon::Plasma:
		P->PassDamageFraction = 0.5f;
		P->bSingularity = bGiga;
		if (GigaTierOf(Type) >= 3) { P->PullRadius = 720.f; P->PullStrength = 430.f; }
		if (IsMastered(Type)) // capstone EVENT HORIZON: the orb explodes when it fades
		{
			P->Radius = 220.f;
			P->bDetonateOnEnemy = false;
		}
		P->HitRadius = 35.f;
		P->PierceLeft = 999;
		break;
	case EArenaWeapon::SMG:
		P->bHoming = bGiga;
		break;
	default:
		break;
	}
	if (bHomingShot || (St.Procs.bHoming && Type != EArenaWeapon::GrenadeLauncher && Type != EArenaWeapon::Plasma)) P->bHoming = true;
	P->Launch(Velocity, St.Gravity, Lifetime, St.ProjScale * (bCrit ? 1.25f : 1.f));
	AttachTrail(P, Type, St.Color, bCrit ? 1.25f : 1.f);
}

void UArenaWeaponComponent::FireHitscan(FArenaSlot& S, const FArenaWeaponStats& St)
{
	const bool bGiga = ProgressOf(S.Type).bGiga;
	ConsumeAmmo(S, St, 1);
	ShotKills = 0;
	const FVector Origin = MuzzleLocation();
	const int32 Fans = 1 + St.ExtraProjectiles;
	for (int32 F = 0; F < Fans; ++F)
	{
		const FVector Dir = RotateYaw(AimDir, (F - (Fans - 1) * 0.5f) * St.FanAngle);
		TArray<FVector> Path;
		TArray<FShotHit> Hits;
		TraceShot(Origin, Dir, St.Range, 18.f, bGiga, St.Pierce + 1, St.Bounces, true, Path, Hits);
		for (const FShotHit& H : Hits)
		{
			APawn* Enemy = H.Enemy.Get();
			if (!Enemy) continue; // an explosion got there first
			// "First blood": double damage to an enemy that hasn't been hurt yet.
			const float HP = GetFloatProp(Enemy, TEXT("Health"), 0.f);
			const float MaxHP = GetFloatProp(Enemy, TEXT("MaxHP"), HP);
			const bool bFresh = HP > 0.f && HP >= MaxHP - 0.5f;
			const float Dmg = St.Damage * (bFresh ? 2.f : 1.f) * (S.bBonusMag ? 1.25f : 1.f) * FMath::Pow(0.85f, (float)H.Bounce);
			DealHit(Enemy, Dmg, bFresh, S.Type, GetOwner(), Path[FMath::Min(H.Bounce, Path.Num() - 1)], St.Knockback, 0.f, 0.f);
		}
		// One line per straight piece, exactly where the shot went.
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			AArenaFX::SpawnBeam(GetWorld(), Path[i - 1], Path[i], bGiga ? 6.f : 3.f, St.Color, 0.2f + 0.06f * i);
			SpawnImpact(Path[i], (Path[i - 1] - Path[i]).GetSafeNormal(), 1.2f, S.Type);
		}
	}
	// Sniper capstone HEADHUNTER: a kill refunds the round and resets the cooldown.
	if (S.Type == EArenaWeapon::Sniper && IsMastered(S.Type) && ShotKills > 0)
	{
		S.Ammo = FMath::Min(St.Mag, S.Ammo + 1);
		S.NextFireTime = Now() - St.Interval;
		Toast(TEXT("HEADHUNTER"), St.Color);
	}
	FireFeedback(St);
}

void UArenaWeaponComponent::TickBeam(FArenaSlot& S, const FArenaWeaponStats& St, bool bFiringNow)
{
	const bool bGiga = ProgressOf(S.Type).bGiga;
	const int32 NumBeams = FMath::Clamp((bGiga ? 3 : 1) + St.ExtraProjectiles, 1, 3);
	UWorld* World = GetWorld();
	if (bFiringNow) DrogunzAudio::KeepLoop(this, EArenaWeapon::Laser);
	if (!bFiringNow)
	{
		BeamStart = -1.f;
		for (TObjectPtr<AArenaFX>& Beam : LaserBeams)
		{
			if (Beam) Beam->SetActorHiddenInGame(true);
		}
		return;
	}
	BeamFrame = GFrameCounter;
	if (BeamStart < 0.f) BeamStart = Now();
	// Laser capstone FOCUS: damage ramps to x1.5 over 2 s of continuous fire.
	const float Focus = IsMastered(S.Type) ? 1.f + 0.5f * FMath::Clamp((Now() - BeamStart) / 2.f, 0.f, 1.f) : 1.f;

	const float T = Now();
	const bool bDamageTick = T >= S.NextFireTime;
	if (bDamageTick)
	{
		S.NextFireTime = T + St.Interval;
	}
	const FVector Origin = MuzzleLocation();
	// A steady, slightly pulsing beam. (The asset pack's beam, muzzle and hit effects lagged behind and stayed where
	// the beam had been a moment ago, so a sweep threw light all over the room.)
	const float Width = 6.f * (1.f + 0.12f * FMath::Sin(T * 38.f));
	int32 Used = 0;
	for (int32 B = 0; B < NumBeams; ++B)
	{
		const float Yaw = NumBeams > 1 ? (B - (NumBeams - 1) * 0.5f) * 14.f : 0.f;
		const FVector Dir = RotateYaw(AimDir, Yaw);
		TArray<FVector> Path;
		TArray<FShotHit> Hits;
		TraceShot(Origin, Dir, St.Range, 22.f, false, MAX_int32, St.Bounces, false, Path, Hits);
		for (int32 i = 1; i < Path.Num(); ++i, ++Used)
		{
			if (!LaserBeams.IsValidIndex(Used)) LaserBeams.Add(nullptr);
			if (!LaserBeams[Used] && World)
			{
				FActorSpawnParameters P;
				P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				LaserBeams[Used] = World->SpawnActor<AArenaFX>(AArenaFX::StaticClass(), FTransform(Origin), P);
			}
			if (AArenaFX* Beam = LaserBeams[Used])
			{
				Beam->SetBeam(Path[i - 1], Path[i], Width * FMath::Pow(0.85f, float(i - 1)));
				Beam->SetColor(St.Color, 45.f);
				Beam->SetActorHiddenInGame(false);
			}
			if (bDamageTick) // a few sparks where it burns into something
			{
				const FVector Back = (Path[i - 1] - Path[i]).GetSafeNormal();
				AArenaFX::SpawnPuff(World, Path[i] + Back * 4.f, Back * 140.f + FMath::VRand() * 110.f, 9.f, St.Color, 0.16f);
			}
		}
		if (bDamageTick)
		{
			AArenaFX::SpawnPuff(World, Origin, AimDir * 30.f, 8.f, St.Color, 0.07f);
			for (const FShotHit& H : Hits)
			{
				APawn* Enemy = H.Enemy.Get();
				if (!Enemy) continue;
				const bool bCrit = RollCrit(St);
				DealHit(Enemy, St.Damage * Focus * (bCrit ? St.CritMult : 1.f) * FMath::Pow(0.85f, (float)H.Bounce), bCrit, S.Type, GetOwner(), Origin, 0.f, 0.f, 0.f);
			}
		}
	}
	for (int32 i = Used; i < LaserBeams.Num(); ++i) if (LaserBeams[i]) LaserBeams[i]->SetActorHiddenInGame(true);
	if (bDamageTick)
	{
		ConsumeAmmo(S, St, 1);
		if (FeedbackTimer <= 0.f)
		{
			FeedbackTimer = 0.25f;
			FireFeedback(St, false); // no muzzle flash of its own
			KickHero();
		}
	}
}

void UArenaWeaponComponent::FireCone(FArenaSlot& S, const FArenaWeaponStats& St)
{
	ConsumeAmmo(S, St, 1);
	DrogunzAudio::KeepLoop(this, EArenaWeapon::Flamethrower);
	FlameUntil = Now() + 0.2f;
	const FVector Origin = MuzzleLocation();
	const FVector Base = GetOwner()->GetActorLocation();
	const float CosHalf = FMath::Cos(FMath::DegreesToRadians(St.Spread));
	for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
	{
		APawn* Enemy = Ptr.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed()) continue;
		const FVector To = Flat(Enemy->GetActorLocation() - Base);
		const float Dist = To.Size();
		const float R = EnemyRadius(Enemy);
		if (Dist > St.Range + R) continue;
		const bool bClose = Dist < R + 60.f;
		if (!bClose && FVector::DotProduct(To / FMath::Max(Dist, 1.f), AimDir) < CosHalf - R / FMath::Max(Dist, 1.f)) continue;
		if (!HasLineOfSight(Origin, Enemy->GetActorLocation())) continue;
		DealHit(Enemy, St.Damage, false, S.Type, Enemy, Origin, 0.f, St.BurnDps, St.BurnTime);
	}
	if (FeedbackTimer <= 0.f)
	{
		FeedbackTimer = 0.3f;
		FireFeedback(St, true);
	}
}

void UArenaWeaponComponent::ReleaseRail(FArenaSlot& S, const FArenaWeaponStats& St)
{
	if (S.Ammo < 1) return;
	const float T = Now();
	const bool bGiga = ProgressOf(S.Type).bGiga;
	const float Frac = FMath::Clamp((T - ChargeStart) / FMath::Max(0.05f, St.ChargeTime), 0.f, 1.f);
	const bool bFull = Frac >= 0.999f;
	const float Dmg = St.Damage * FMath::Lerp(0.15f, 1.f, Frac);
	UpdateAim(0.f);
	const FVector Origin = MuzzleLocation();
	const int32 Rails = FMath::Clamp(((bGiga && bFull) ? 2 + GigaTierOf(S.Type) : 1) + St.ExtraProjectiles, 1, 5); // 3 / 4 / 5
	const FVector Side = FVector::CrossProduct(AimDir, FVector::UpVector);
	for (int32 R = 0; R < Rails; ++R)
	{
		const FVector Start = Origin + Side * ((R - (Rails - 1) * 0.5f) * 70.f);
		TArray<FVector> Path;
		TArray<FShotHit> Hits;
		TraceShot(Start, AimDir, St.Range, 26.f, bFull, MAX_int32, St.Bounces, true, Path, Hits);
		for (const FShotHit& H : Hits)
		{
			if (APawn* Enemy = H.Enemy.Get()) DealHit(Enemy, Dmg * FMath::Pow(0.85f, (float)H.Bounce), bFull, S.Type, GetOwner(), Path[FMath::Min(H.Bounce, Path.Num() - 1)], St.Knockback * (0.5f + Frac), 0.f, 0.f);
		}
		// Railgun capstone OVERCHARGE: a full-charge rail arcs to 3 more enemies.
		if (bFull && R == 0 && IsMastered(S.Type) && Hits.Num() > 0 && Hits[0].Enemy.IsValid() && BlastDepth == 0)
		{
			BlastDepth = 3;
			ChainCrit(Hits[0].Enemy.Get(), Dmg * 0.6f, S.Type, 3, Hits[0].Enemy->GetActorLocation());
			BlastDepth = 0;
		}
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			AArenaFX::SpawnBeam(GetWorld(), Path[i - 1], Path[i], 4.f + 12.f * Frac, St.Color, 0.32f);
			SpawnImpact(Path[i], (Path[i - 1] - Path[i]).GetSafeNormal(), 1.f + Frac, S.Type);
		}
	}
	ConsumeAmmo(S, St, 1);
	S.RechargeAccum = 0.f;
	S.NextFireTime = T + St.Interval;
	FArenaWeaponStats Feel = St;
	Feel.Shake = St.Shake * (0.3f + Frac);
	FireFeedback(Feel);
	if (bFull)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			Char->LaunchCharacter(-AimDir * 400.f, true, false);
		}
	}
}

void UArenaWeaponComponent::MeleeRelease(FArenaSlot& S, const FArenaWeaponStats& St, float HeldTime)
{
	const float T = Now();
	if (T < S.NextFireTime) return;
	const bool bGiga = ProgressOf(S.Type).bGiga;
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	UpdateAim(0.f);
	const float LungeThreshold = FMath::Max(0.22f, St.ChargeTime * 0.35f);

	if (HeldTime >= St.ChargeTime)
	{
		// Ground slam
		const FVector Center = Char ? Char->GetActorLocation() : MuzzleLocation();
		Explode(Center, St.Radius, St.Damage * 4.5f, S.Type, St.Knockback * 2.f, St.Color);
		CallOwnerFunction(TEXT("HitStop"), 0.06f, true);
		S.NextFireTime = T + 0.6f;
		S.Combo = 0;
		Toast(TEXT("GROUND SLAM"), St.Color);
	}
	else if (HeldTime >= LungeThreshold)
	{
		// Charged lunge punch
		if (Char) Char->LaunchCharacter(AimDir * 1500.f, true, false);
		const bool bCrit = RollCrit(St);
		MeleeArc(St, St.Damage * 3.5f * (bCrit ? St.CritMult : 1.f), St.Range * 1.7f, 55.f, St.Knockback * 2.f, bCrit);
		S.NextFireTime = T + 0.45f;
		S.Combo = 0;
	}
	else
	{
		// Jab combo: 1, 2, finisher
		S.Combo = (T - S.LastComboTime < 0.9f) ? (S.Combo % 3) + 1 : 1;
		S.LastComboTime = T;
		const bool bFinisher = S.Combo == 3;
		const bool bCrit = RollCrit(St);
		const float Dmg = St.Damage * (bFinisher ? 2.2f : 1.f) * (bCrit ? St.CritMult : 1.f);
		if (Char) Char->LaunchCharacter(AimDir * (bFinisher ? 600.f : 350.f), true, false);
		MeleeArc(St, Dmg, St.Range * (bFinisher ? 1.15f : 1.f), St.Spread, St.Knockback * (bFinisher ? 2.f : 1.f), bCrit);
		if (bFinisher && IsMastered(S.Type))
		{
			Heal(10.f); // capstone BERSERKER
		}
		if (bFinisher && bGiga && Char)
		{
			Explode(Char->GetActorLocation() + AimDir * 150.f, 260.f, St.Damage * 1.5f, S.Type, St.Knockback * 1.5f, GigaPink);
		}
		S.NextFireTime = T + St.Interval;
	}
	if (UDrogHeroAnim* Anim = HeroAnim()) Anim->Kick(HeldTime >= St.ChargeTime);
	ConsumeAmmo(S, St, 0);
	FireFeedback(St);
}

void UArenaWeaponComponent::MeleeArc(const FArenaWeaponStats& St, float Damage, float Range, float HalfAngleDeg, float Knock, bool bCrit)
{
	const AActor* O = GetOwner();
	const FVector Base = O->GetActorLocation();
	const float CosHalf = FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
	int32 Landed = 0;
	for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
	{
		APawn* Enemy = Ptr.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed()) continue;
		const FVector To = Flat(Enemy->GetActorLocation() - Base);
		const float Dist = To.Size();
		const float R = EnemyRadius(Enemy);
		if (Dist > Range + R) continue;
		if (Dist > R + 40.f && FVector::DotProduct(To / FMath::Max(Dist, 1.f), AimDir) < CosHalf) continue;
		DealHit(Enemy, Damage, bCrit, EArenaWeapon::Gloves, const_cast<AActor*>(O), Base, Knock, 0.f, 0.f);
		++Landed;
	}
	if (Landed > 0)
	{
		SpawnImpact(Base + AimDir * Range * 0.6f, -AimDir, bCrit ? 1.4f : 1.f, EArenaWeapon::Gloves);
		CallOwnerFunction(TEXT("HitStop"), 0.035f, true);
	}
}

// ============================================================================ hit detection
float UArenaWeaponComponent::EnemyRadius(const APawn* Enemy)
{
	if (const ACharacter* C = Cast<ACharacter>(Enemy))
	{
		if (const UCapsuleComponent* Cap = C->GetCapsuleComponent())
		{
			return Cap->GetScaledCapsuleRadius();
		}
	}
	return 40.f;
}

APawn* UArenaWeaponComponent::FindNearestEnemy(const FVector& From, float MaxDist, const TSet<TWeakObjectPtr<AActor>>* Exclude) const
{
	APawn* Best = nullptr;
	float BestDist = MaxDist;
	for (const TWeakObjectPtr<APawn>& Ptr : Enemies)
	{
		APawn* Enemy = Ptr.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed()) continue;
		if (Exclude && Exclude->Contains(TWeakObjectPtr<AActor>(Enemy))) continue;
		const float D = FVector::Dist2D(From, Enemy->GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Best = Enemy;
		}
	}
	return Best;
}

void UArenaWeaponComponent::PullEnemies(const FVector& Center, float Radius, float Strength)
{
	for (const TWeakObjectPtr<APawn>& Ptr : Enemies)
	{
		ACharacter* C = Cast<ACharacter>(Ptr.Get());
		if (!C || C->IsActorBeingDestroyed() || (BossClass && C->IsA(BossClass))) continue;
		const FVector To = Flat(Center - C->GetActorLocation());
		const float D = To.Size();
		if (D < Radius && D > 30.f)
		{
			C->LaunchCharacter(To / D * Strength, true, false);
		}
	}
}

bool UArenaWeaponComponent::HasLineOfSight(const FVector& From, const FVector& To) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaWeaponLOS), false, GetOwner());
	return !GetWorld()->LineTraceSingleByObjectType(Hit, From, FVector(To.X, To.Y, From.Z),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

void UArenaWeaponComponent::TraceShot(const FVector& Start, const FVector& Dir, float Range, float Width, bool bThroughWalls, int32 MaxHits, int32 Bounces,
	bool bSeek, TArray<FVector>& OutPoints, TArray<FShotHit>& OutHits) const
{
	FVector From = Start;
	FVector D = Flat(Dir).GetSafeNormal();
	float Left = Range;
	TSet<TWeakObjectPtr<AActor>> Done;
	OutPoints.Add(From);
	for (int32 Bounce = 0; ; ++Bounce)
	{
		// The wall ahead. A shot that goes through walls turns at the last enemy on its line, or at the far wall if it hit nobody.
		float Dist = Left;
		FVector Normal = FVector::ZeroVector;
		TArray<FHitResult> Walls;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaWeaponLine), false, GetOwner());
		const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		if (bThroughWalls)
		{
			if (Bounces > 0) GetWorld()->LineTraceMultiByObjectType(Walls, From, From + D * Left, Objects, Params);
		}
		else
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, From, From + D * Left, Objects, Params)) Walls.Add(Hit);
		}
		for (const FHitResult& W : Walls)
		{
			if (W.bStartPenetrating || (Normal != FVector::ZeroVector && W.Distance <= Dist)) continue;
			Dist = W.Distance;
			Normal = Flat(W.ImpactNormal).GetSafeNormal();
		}

		TArray<APawn*> Line;
		FVector End;
		LineHits(From, D, Dist, Width, true, Line, End);
		const FVector FullEnd = End;
		APawn* Stopped = nullptr;
		APawn* LastHit = nullptr;
		for (APawn* E : Line)
		{
			if (Done.Contains(E)) continue;
			Done.Add(E);
			LastHit = E;
			OutHits.Add({ E, Bounce });
			if (OutHits.Num() >= MaxHits + Bounce) // every bounce is worth one more enemy
			{
				Stopped = E;
				break;
			}
		}
		const bool bPierced = !Stopped;
		if (bPierced && bThroughWalls && bSeek && Bounce < Bounces) Stopped = LastHit;
		if (Stopped)
		{
			End = Stopped->GetActorLocation();
			End.Z = From.Z;
		}
		OutPoints.Add(End);
		Left -= FVector::Dist2D(From, End);
		const bool bWall = !Stopped && !Normal.IsNearlyZero();
		if (Bounce >= Bounces || Left < 60.f || (!bWall && !(bSeek && Stopped))) return;

		const FVector Next = bWall ? End + Normal * 8.f : End;
		FVector Out = bWall ? (D - 2.f * FVector::DotProduct(D, Normal) * Normal).GetSafeNormal() : D;
		if (bSeek)
		{
			// Nearest enemy the shot has not hit yet and can see from here.
			float Best = FMath::Min(Left, 2200.f);
			APawn* Target = nullptr;
			for (const TWeakObjectPtr<APawn>& Ptr : Enemies)
			{
				APawn* E = Ptr.Get();
				if (!E || E->IsActorBeingDestroyed() || Done.Contains(E)) continue;
				const FVector To = Flat(E->GetActorLocation() - Next);
				const float Len = To.Size();
				if (Len >= Best || Len < 1.f || (bWall && FVector::DotProduct(To / Len, Normal) < 0.05f)) continue;
				if (!bThroughWalls && !HasLineOfSight(Next, E->GetActorLocation())) continue;
				Best = Len;
				Target = E;
			}
			if (Target) Out = Flat(Target->GetActorLocation() - Next).GetSafeNormal();
			else if (!bWall) // nobody left to jump to: a shot with pierce to spare just flies on
			{
				if (bPierced) OutPoints.Last() = FullEnd;
				return;
			}
		}
		From = Next;
		D = Out;
	}
}

void UArenaWeaponComponent::LineHits(const FVector& Start, const FVector& Dir, float Range, float Width, bool bThroughWalls,
	TArray<APawn*>& OutHits, FVector& OutEnd) const
{
	float MaxDist = Range;
	if (!bThroughWalls)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaWeaponLine), false, GetOwner());
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, Start + Dir * Range, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			MaxDist = Hit.Distance;
		}
	}
	OutEnd = Start + Dir * MaxDist;

	TArray<TPair<float, APawn*>> Found;
	const FVector D2 = Flat(Dir).GetSafeNormal();
	for (const TWeakObjectPtr<APawn>& Ptr : Enemies)
	{
		APawn* Enemy = Ptr.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed()) continue;
		const FVector Rel = Flat(Enemy->GetActorLocation() - Start);
		const float Along = FVector::DotProduct(Rel, D2);
		const float R = EnemyRadius(Enemy);
		if (Along < -R || Along > MaxDist + R) continue;
		const float Perp = (Rel - D2 * Along).Size();
		if (Perp <= R + Width)
		{
			Found.Emplace(Along, Enemy);
		}
	}
	Found.Sort([](const TPair<float, APawn*>& A, const TPair<float, APawn*>& B) { return A.Key < B.Key; });
	for (const TPair<float, APawn*>& F : Found)
	{
		OutHits.Add(F.Value);
	}
}

// ============================================================================ damage
void UArenaWeaponComponent::DealHit(AActor* Target, float Damage, bool bCrit, EArenaWeapon Weapon, AActor* Causer, const FVector& From,
	float Knockback, float BurnDps, float BurnTime)
{
	if (!IsValid(Target) || Target->IsActorBeingDestroyed() || Damage <= 0.f) return;
	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const FArenaWeaponStats St = StatsOf(Weapon);
	const bool bGiga = ProgressOf(Weapon).bGiga;
	const FVector Where = Target->GetActorLocation();
	DrogunzAudio::Hit(this, Where, bCrit, Weapon);
	// Mastery XP = damage that actually landed (no overkill), so explosives don't level instantly.
	const float HPBefore = GetFloatProp(Target, TEXT("Health"), Damage);
	const float MaxHP = FMath::Max(1.f, GetFloatProp(Target, TEXT("MaxHP"), HPBefore));
	const bool bBossTarget = BossClass && Target->IsA(BossClass);
	// OPENER: bonus damage to unhurt enemies.
	if (St.OpenerBonus > 0.f && HPBefore >= MaxHP - 0.5f) Damage *= 1.f + St.OpenerBonus;
	// Shotgun capstone POINT BLANK: +60 % within 3.5 m.
	if (Weapon == EArenaWeapon::Shotgun && IsMastered(Weapon) && FVector::Dist2D(From, Where) < 350.f) Damage *= 1.6f;
	// Endless cards, marks, school bonuses.
	if (BlastDepth == 0 && !bDerivedHit) Damage *= CardHitMult(Target, HPBefore, MaxHP, bCrit, Weapon, St, From, bBossTarget);
	// EXECUTE: a hit that leaves a (non-boss) enemy under the threshold finishes it.
	if (St.ExecuteFraction > 0.f && !bBossTarget && HPBefore - Damage > 0.f && (HPBefore - Damage) / MaxHP < St.ExecuteFraction)
	{
		Damage = HPBefore + 1.f;
	}
	Damage = LimitBossDamage(Target, Damage);
	if (Damage <= 0.f) return;
	// Gloves capstone BERSERKER: every hit heals.
	if (Weapon == EArenaWeapon::Gloves && IsMastered(Weapon)) Heal(2.f);

	const bool bExecuted = St.ExecuteFraction > 0.f && Damage > HPBefore && HPBefore - Damage <= 0.f && Damage - HPBefore <= 1.01f;
	UGameplayStatics::ApplyDamage(Target, Damage, OwnerPawn ? OwnerPawn->GetController() : nullptr,
		Causer ? Causer : GetOwner(), UDamageType::StaticClass());
	{
		EArenaDamageKind Kind = EArenaDamageKind::Normal;
		const EArenaWeaponFamily Fam = ArenaWeaponData::Get(Weapon).Family;
		if (bExecuted) Kind = EArenaDamageKind::Execute;
		else if (bCrit) Kind = EArenaDamageKind::Crit;
		else if (Weapon == EArenaWeapon::Flamethrower) Kind = EArenaDamageKind::Fire;
		else if (St.FrostTime > 0.f) Kind = EArenaDamageKind::Frost;
		else if (Fam == EArenaWeaponFamily::Energy) Kind = EArenaDamageKind::Energy;
		else if (Fam == EArenaWeaponFamily::Explosive) Kind = EArenaDamageKind::Explosive;
		AddDamageNumber(Target, Damage, Kind);
	}
	const float Landed = FMath::Clamp(HPBefore, 0.f, Damage);
	AddXP(Weapon, Landed);
	ArenaMilestones::Add(this, EArenaStat::Damage, Landed);
	ArenaMilestones::Max(this, EArenaStat::BigHit, Landed);
	if (bCrit) ArenaMilestones::Add(this, EArenaStat::Crits);
	if (St.Lifesteal > 0.f)
	{
		const float Amount = FMath::Min(St.Lifesteal, LifestealBudget);
		LifestealBudget -= Amount;
		Heal(Amount);
	}

	const bool bKilled = !IsValid(Target) || Target->IsActorBeingDestroyed();
	if (bKilled)
	{
		++ShotKills;
		if (bCrit) ArenaMilestones::Add(this, EArenaStat::CritKills);
		if (St.KillHeal > 0.f)
		{
			const float Amount = FMath::Min(St.KillHeal, KillHealBudget); // about 5 HP a second, whatever dies at once
			KillHealBudget -= Amount;
			Heal(Amount);
		}
		OnKill(Target, Where, Damage, Weapon);
	}
	else
	{
		ACharacter* C = Cast<ACharacter>(Target);
		const bool bBoss = BossClass && Target->IsA(BossClass);
		if (C && !bBoss && Knockback > 1.05f)
		{
			const FVector Dir = Flat(Where - From).GetSafeNormal();
			C->LaunchCharacter(Dir * 260.f * (Knockback - 1.f), true, false);
		}
		if (BurnDps > 0.f)
		{
			ApplyBurn(Target, BurnDps, BurnTime, Weapon);
		}
		if (St.BleedFraction > 0.f)
		{
			ApplyBurn(Target, Damage * St.BleedFraction / 2.f, 2.f, Weapon);
			Bleeds.FindOrAdd(Target) = Now() + 2.f;
		}
		if (St.FrostTime > 0.f)
		{
			ApplyFrost(Target, St.FrostTime);
		}
	}

	CardAfterHit(Target, Where, Damage, HPBefore, bCrit, St, bKilled);

	// Revolver giga: crits arc to 2 / 3 / 5 more enemies (tier I / II / III).
	if (bCrit && bGiga && Weapon == EArenaWeapon::Revolver && BlastDepth == 0)
	{
		const int32 Tier = GigaTierOf(Weapon);
		BlastDepth = 3; // stop the arcs from arcing again
		ChainCrit(Target, Damage * 0.25f, Weapon, Tier >= 3 ? 5 : (Tier == 2 ? 3 : 2), Where);
		BlastDepth = 0;
	}
	// CHAIN (mastery mechanic): crits arc to N enemies for 60 %.
	else if (bCrit && St.ChainOnCrit > 0 && BlastDepth == 0)
	{
		BlastDepth = 3;
		ChainCrit(Target, Damage * 0.6f, Weapon, St.ChainOnCrit, Where);
		BlastDepth = 0;
	}
}

void UArenaWeaponComponent::ChainCrit(AActor* From, float Damage, EArenaWeapon Weapon, int32 Jumps, const FVector& StartLoc)
{
	TSet<TWeakObjectPtr<AActor>> Hit;
	Hit.Add(From);
	FVector Cur = StartLoc;
	for (int32 J = 0; J < Jumps; ++J)
	{
		APawn* Next = FindNearestEnemy(Cur, 650.f, &Hit);
		if (!Next) break;
		const FVector NextLoc = Next->GetActorLocation();
		AArenaFX::SpawnBeam(GetWorld(), Cur, NextLoc, 3.f, Gold, 0.15f);
		Hit.Add(Next);
		DealHit(Next, Damage, false, Weapon, GetOwner(), Cur, 1.f, 0.f, 0.f);
		Cur = NextLoc;
	}
}

void UArenaWeaponComponent::Explode(const FVector& Center, float Radius, float Damage, EArenaWeapon Weapon, float Knockback,
	const FLinearColor& Color, float BurnDps, float BurnTime)
{
	UWorld* World = GetWorld();
	if (!World || Radius <= 0.f) return;
	DrogunzAudio::Explosion(this, Center, Radius);
	// Rocket capstone GRAVITY SHELL: pull enemies in first. Grenade capstone STICKY FIRE: blasts burn.
	if (Weapon == EArenaWeapon::Rocket && IsMastered(Weapon) && BlastDepth == 0)
	{
		PullEnemies(Center, Radius * 1.8f, 900.f);
	}
	if (Weapon == EArenaWeapon::GrenadeLauncher && IsMastered(Weapon) && BurnDps <= 0.f)
	{
		BurnDps = 20.f;
		BurnTime = 3.f;
	}
	// The blast actor is the damage causer, so BP_Enemy's own knockback pushes away from the blast.
	// It is never drawn: the Niagara explosion is the visual (the ball used to cover it).
	AArenaFX* Blast = AArenaFX::SpawnBlast(World, Center, Radius, Color, 0.28f);
	if (Blast) Blast->SetActorHiddenInGame(true);
	ExplosionFX(Weapon, Center, Radius, Color);
	for (const TWeakObjectPtr<APawn>& Ptr : TArray<TWeakObjectPtr<APawn>>(Enemies))
	{
		APawn* Enemy = Ptr.Get();
		if (!Enemy || Enemy->IsActorBeingDestroyed()) continue;
		const float D = FVector::Dist2D(Center, Enemy->GetActorLocation()) - EnemyRadius(Enemy);
		if (D > Radius) continue;
		const float Falloff = FMath::Lerp(1.f, 0.5f, FMath::Clamp(D / Radius, 0.f, 1.f));
		DealHit(Enemy, Damage * Falloff, false, Weapon, Blast ? (AActor*)Blast : GetOwner(), Center, Knockback, BurnDps, BurnTime);
		if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed()) ArenaMilestones::Add(this, EArenaStat::BlastKills);
	}
	CallOwnerFunction(TEXT("AddShake"), FMath::Clamp(Radius / 30.f, 3.f, 14.f), true);
}

void UArenaWeaponComponent::SpawnCluster(EArenaWeapon Weapon, const FVector& Center, int32 Count, float Damage, float Radius, const FLinearColor& Color)
{
	UWorld* World = GetWorld();
	if (!World) return;
	const float Offset = FMath::FRandRange(0.f, 360.f);
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Dir = RotateYaw(FVector::ForwardVector, Offset + i * 360.f / Count);
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AArenaProjectile* P = World->SpawnActor<AArenaProjectile>(AArenaProjectile::StaticClass(), Center + FVector(0, 0, 20), Dir.Rotation(), Params);
		if (!P) continue;
		P->Weapon = this;
		P->WeaponType = Weapon;
		P->Damage = Damage;
		P->Radius = Radius;
		P->Knockback = 1.5f;
		P->Color = Color;
		P->HitRadius = 12.f;
		if (Weapon == EArenaWeapon::GrenadeLauncher)
		{
			P->Fuse = FMath::FRandRange(0.45f, 0.75f);
			if (GigaTierOf(Weapon) >= 4) // ASCENDED: the bomblets hunt
			{
				P->Fuse = 1.1f;
				P->bHoming = true;
				P->Launch(Dir * 750.f, 0.f, 2.f, 0.8f);
				continue;
			}
			const FVector Vel = Dir * 450.f + FVector::UpVector * 520.f;
			P->Launch(Vel, 1.f, 2.f, 0.8f);
		}
		else
		{
			P->Fuse = FMath::FRandRange(0.3f, 0.45f);
			P->Launch(Dir * 1100.f, 0.f, 1.f, 0.9f);
		}
	}
}

void UArenaWeaponComponent::SpawnImpact(const FVector& Where, const FVector& Normal, float Scale, EArenaWeapon Type)
{
	if (Type == EArenaWeapon::Count) Type = Active().Type;
	for (const TWeakObjectPtr<APawn>& E : TumorNests) // the tumor bleeds and wobbles instead; a full-size flash would hide it
	{
		if (E.IsValid() && FVector::Dist2D(E->GetActorLocation(), Where) < 150.f) return;
	}
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(Type);
	UNiagaraSystem* Sparks = Cast<UNiagaraSystem>(ImpactFX);
	if (Sparks && (!V.Impact || Type == EArenaWeapon::Flamethrower)) // one impact effect per hit, never both
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sparks, Where, Normal.Rotation(), FVector(Scale));
	}
	if (V.Impact && Type != EArenaWeapon::Flamethrower) // the flamethrower's "impact" is the burning-enemy fire loop
	{
		const FLinearColor C = StatsOf(Type).Color * 4.f;
		SpawnFX(V.Impact, Where, Normal.Rotation(), 0.6f * V.ImpactScale * FMath::Min(Scale, 2.f), V.bImpactColor ? &C : nullptr);
	}
}

void UArenaWeaponComponent::OnKill(AActor* Target, const FVector& Where, float HitDamage, EArenaWeapon Weapon)
{
	CardOnKill(Target, Where, HitDamage, Weapon);
	const FArenaWeaponStats St = StatsOf(Weapon);
	// Kill blasts don't set off kill blasts, and overkill doesn't make them stronger.
	if (St.KillBlastFraction > 0.f && BlastDepth < 1)
	{
		const bool bSniper = Weapon == EArenaWeapon::Sniper && ProgressOf(Weapon).bGiga;
		PendingBlasts.Add({ Where, bSniper ? 250.f : 200.f, FMath::Min(HitDamage, FMath::Max(50.f, GetFloatProp(Target, TEXT("MaxHP"), HitDamage))) * FMath::Min(St.KillBlastFraction, 0.8f), Weapon, St.Color, false, BlastDepth + 1 });
	}
	if (const FBurnState* Burn = Burns.Find(Target))
	{
		if (Burn->bInferno && BlastDepth < 2)
		{
			PendingBlasts.Add({ Where, GigaTierOf(EArenaWeapon::Flamethrower) >= 2 ? 340.f : 260.f, (GigaTierOf(EArenaWeapon::Flamethrower) >= 2 ? 37.f : 25.f) * GlobalMods().DamageMult, EArenaWeapon::Flamethrower, FLinearColor(1.f, 0.4f, 0.05f), true, BlastDepth + 1 });
		}
		Burns.Remove(Target);
	}
	Frosts.Remove(Target);
	Bleeds.Remove(Target);
	Shocks.Remove(Target);
}

void UArenaWeaponComponent::AddXP(EArenaWeapon Weapon, float Amount)
{
	// Only weapons you carry learn (side effects such as underbarrel grenades teach the weapon in hand).
	if (!(Slots[0].bValid && Slots[0].Type == Weapon) && !(Slots[1].bValid && Slots[1].Type == Weapon)) Weapon = Active().Type;
	FArenaWeaponProgress& P = ProgressOf(Weapon);
	P.XP += Amount * MasteryXPMult();
	while (P.Level < ArenaWeaponData::MaxLevel && P.XP >= ArenaWeaponData::XPForLevel(P.Level + 1))
	{
		++P.Level;
		const FArenaWeaponDef& D = ArenaWeaponData::Get(Weapon);
		if (D.Mastery.IsValidIndex(P.Level - 1))
		{
			Toast(FString::Printf(TEXT("%s MASTERY %d: %s"), *D.Name, P.Level, *D.Mastery[P.Level - 1].Text), Gold);
		}
		const int32 NextTier = GigaTierOf(Weapon) + 1;
		if (NextTier <= ArenaWeaponData::MaxGigaTier && P.Level == GigaRequirement(NextTier))
		{
			Toast(FString::Printf(TEXT("%s %s UNLOCKS AT THE NEXT ARMORY"), *ArenaWeaponData::GigaTierName(NextTier), *D.GigaName), GigaPink);
		}
	}
	// Past mastery 20 every further stretch of XP is a star: +3 % damage with the weapon, no limit.
	if (P.Level >= ArenaWeaponData::MaxLevel)
	{
		if (P.NextStar <= 0.f) P.NextStar = FMath::Max(P.XP, ArenaWeaponData::XPForLevel(ArenaWeaponData::MaxLevel)) + 180000.f;
		while (P.XP >= P.NextStar)
		{
			++P.Stars;
			P.NextStar += 180000.f * FMath::Pow(1.15f, (float)P.Stars);
			Toast(FString::Printf(TEXT("%s MASTERY STAR %d: +3%% damage"), *ArenaWeaponData::Get(Weapon).Name, P.Stars), Gold);
		}
	}
}

// ============================================================================ status effects
void UArenaWeaponComponent::ApplyBurn(AActor* Target, float Dps, float Duration, EArenaWeapon Weapon)
{
	Dps *= 1.f + (SchoolBonus(EArenaSchool::Fire, 0) ? 0.5f : 0.f) + (SchoolBonus(EArenaSchool::Fire, 2) ? 0.5f : 0.f) + 0.12f * CardTier(EArenaCard::FocusFire);
	FBurnState& B = Burns.FindOrAdd(Target);
	B.Dps = FMath::Max(B.Dps, Dps);
	B.Until = FMath::Max(B.Until, Now() + Duration);
	B.Weapon = Weapon;
	B.bInferno = B.bInferno || (Weapon == EArenaWeapon::Flamethrower && ProgressOf(Weapon).bGiga);
	B.LastLocation = Target->GetActorLocation();
}

void UArenaWeaponComponent::ApplyFrost(AActor* Target, float Duration)
{
	if (BossClass && Target->IsA(BossClass)) return; // the boss uses time dilation for its tempo
	if (IsFrozen(Target)) return;
	if (SchoolBonus(EArenaSchool::Frost, 0)) Duration *= 2.f;
	Frosts.FindOrAdd(Target) = Now() + Duration;
	// Slows fade with depth: they were a permanent crawl for everything on the screen.
	const float Deep = FMath::Clamp((GetFloatProp(GetOwner(), TEXT("Depth"), 0.f) - 8.f) / 24.f, 0.f, 1.f);
	Target->CustomTimeDilation = FMath::Lerp(0.65f, 0.8f, Deep);
}

FArenaStatus UArenaWeaponComponent::StatusOf(const AActor* Target) const
{
	FArenaStatus S;
	const float T = Now();
	const TWeakObjectPtr<AActor> Key(const_cast<AActor*>(Target));
	auto Left = [&](const TMap<TWeakObjectPtr<AActor>, float>& Map) { const float* V = Map.Find(Key); return V ? *V - T : 0.f; };
	S.FrozenLeft = FMath::Max(0.f, Left(Frozen));
	S.bFrozen = S.FrozenLeft > 0.f;
	S.bSlowed = !S.bFrozen && Left(Frosts) > 0.f;
	S.bBleeding = Left(Bleeds) > 0.f;
	S.bMarked = Left(Marks) > 0.f;
	S.bShocked = Left(Shocks) > 0.f;
	const FBurnState* B = Burns.Find(Key);
	S.bBurning = B && T < B->Until && (!S.bBleeding || B->Weapon == EArenaWeapon::Flamethrower); // bleeding uses the same damage ticks
	return S;
}

void UArenaWeaponComponent::TickStatus(float Dt)
{
	const float T = Now();
	for (auto It = Frosts.CreateIterator(); It; ++It)
	{
		AActor* A = It.Key().Get();
		if (!A || A->IsActorBeingDestroyed())
		{
			It.RemoveCurrent();
		}
		else if (T >= It.Value())
		{
			A->CustomTimeDilation = 1.f;
			It.RemoveCurrent();
		}
	}

	StatusTimer -= Dt;
	if (StatusTimer > 0.f) return;
	const float Step = 0.25f;
	StatusTimer = Step;

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	TArray<TPair<TWeakObjectPtr<AActor>, FBurnState>> Snapshot;
	for (const auto& Pair : Burns) Snapshot.Emplace(Pair.Key, Pair.Value);
	for (const auto& Pair : Snapshot)
	{
		AActor* A = Pair.Key.Get();
		const FBurnState& B = Pair.Value;
		if (!A || A->IsActorBeingDestroyed())
		{
			// Died to something else (slide tackle, contact...): inferno still pops.
			if (B.bInferno)
			{
				PendingBlasts.Add({ B.LastLocation, GigaTierOf(EArenaWeapon::Flamethrower) >= 2 ? 340.f : 260.f, (GigaTierOf(EArenaWeapon::Flamethrower) >= 2 ? 37.f : 25.f) * GlobalMods().DamageMult, EArenaWeapon::Flamethrower, FLinearColor(1.f, 0.4f, 0.05f), true, 1 });
			}
			Burns.Remove(Pair.Key);
			continue;
		}
		if (T > B.Until)
		{
			Burns.Remove(Pair.Key);
			continue;
		}
		const FVector Loc = A->GetActorLocation();
		if (FBurnState* Live = Burns.Find(Pair.Key)) Live->LastLocation = Loc;
		const float Tick = LimitBossDamage(A, B.Dps * Step);
		if (Tick <= 0.f) continue;
		// The enemy is its own damage causer, so ticks don't knock it around.
		UGameplayStatics::ApplyDamage(A, Tick, OwnerPawn ? OwnerPawn->GetController() : nullptr, A, UDamageType::StaticClass());
		AddDamageNumber(A, Tick, EArenaDamageKind::DoT);
		AddXP(B.Weapon, B.Dps * Step);
		if (!IsValid(A) || A->IsActorBeingDestroyed())
		{
			OnKill(A, Loc, B.Dps * Step, B.Weapon);
			continue;
		}
		// Flamethrower capstone WILDFIRE: the fire jumps to a neighbour that isn't burning yet.
		if (B.Weapon == EArenaWeapon::Flamethrower && IsMastered(EArenaWeapon::Flamethrower))
		{
			TSet<TWeakObjectPtr<AActor>> Skip;
			for (const auto& Other : Burns) Skip.Add(Other.Key);
			if (APawn* Next = FindNearestEnemy(Loc, 260.f, &Skip))
			{
				ApplyBurn(Next, B.Dps * 0.8f, 2.5f, EArenaWeapon::Flamethrower);
			}
		}
	}
}

// ============================================================================ feedback
void UArenaWeaponComponent::CallOwnerFunction(FName Function, float Arg, bool bHasArg) const
{
	CallBPFunction(GetOwner(), Function, Arg, bHasArg);
}

namespace
{
	/** The Blueprint muzzle light was tuned for the prototype: it hangs on the hidden old gun and floods the
	 *  floor white. Put it at the real muzzle and keep it a short glow. */
	void TameMuzzleLight(const AActor* Owner, const FVector& Tip)
	{
		if (!Owner) return;
		TInlineComponentArray<UPointLightComponent*> Lights(Owner);
		for (UPointLightComponent* L : Lights)
		{
			if (L->GetFName() != TEXT("MuzzleLight")) continue;
			L->SetWorldLocation(Tip + FVector(0.f, 0.f, 30.f));
			L->SetIntensity(L->Intensity * 0.05f);
		}
	}
}

void UArenaWeaponComponent::FireFeedback(const FArenaWeaponStats& St, bool bAnim)
{
	CallOwnerFunction(TEXT("MuzzleFlash"));
	TameMuzzleLight(GetOwner(), GunTip());
	CallOwnerFunction(TEXT("AddShake"), St.Shake, true);
	DrogunzAudio::Shot(this, Active().Type);
	if (Wardrobe) Wardrobe->OnShot(Active().Type, GunMesh, GunTip(), AimDir);
	CardOnShot(St);
	if (bAnim)
	{
		ShotFX(Active().Type, St.Color); // per-weapon muzzle effect and firing animation (replaces the BP FireFeel)
	}
}

float UArenaWeaponComponent::GetHealthNow() const
{
	return GetFloatProp(GetOwner(), TEXT("Health"), 100.f);
}

void UArenaWeaponComponent::Heal(float Amount)
{
	AActor* O = GetOwner();
	if (Amount <= 0.f || IsPlayerDead()) return;
	const float MaxHP = GetFloatProp(O, TEXT("MaxHealth"), 100.f);
	const float Was = GetFloatProp(O, TEXT("Health"), MaxHP);
	const float HP = FMath::Min(MaxHP, Was + Amount);
	if (HP > Was) ArenaMilestones::Add(this, EArenaStat::Healed, HP - Was);
	SetFloatProp(O, TEXT("Health"), HP);
	CallBPFunction(GetObjectProp(O, TEXT("HUD")), TEXT("SetHealthPercent"), HP / FMath::Max(1.f, MaxHP), true);
}

void UArenaWeaponComponent::SetMoveFactor(float Factor)
{
	if (FMath::IsNearlyEqual(Factor, MoveFactor)) return;
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (Char && Char->GetCharacterMovement())
	{
		// Rescale instead of overwrite, so terrain and upgrade speed changes survive.
		Char->GetCharacterMovement()->MaxWalkSpeed *= Factor / MoveFactor;
	}
	MoveFactor = Factor;
}

void UArenaWeaponComponent::Toast(const FString& Text, const FLinearColor& Color)
{
	if (Hud)
	{
		Hud->ShowToast(Text, Color);
	}
	UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *Text);
}

// ============================================================================ HUD
UArenaWeaponComponent::FHudState UArenaWeaponComponent::BuildHudState() const
{
	FHudState H;
	const FArenaSlot& S = Active();
	if (!S.bValid) return H;
	const FArenaWeaponDef& D = ArenaWeaponData::Get(S.Type);
	const FArenaWeaponProgress& P = ProgressOf(S.Type);
	const FArenaWeaponStats St = StatsOf(S.Type);
	const float T = Now();

	H.Name = D.Name;
	H.Color = St.Color;
	if (ArenaWeaponData::Variants().IsValidIndex(P.Variant) && P.Variant != 0)
	{
		H.Variant = ArenaWeaponData::Variants()[P.Variant].Name;
		H.VariantColor = ArenaWeaponData::Variants()[P.Variant].Color;
	}
	H.Level = P.Level;
	H.bGiga = P.bGiga;
	H.GigaTier = GigaTierOf(S.Type);
	if (P.Level >= ArenaWeaponData::MaxLevel)
	{
		const float Span = 180000.f * FMath::Pow(1.15f, (float)P.Stars);
		H.LevelProgress = P.NextStar > 0.f ? FMath::Clamp(1.f - (P.NextStar - P.XP) / Span, 0.f, 1.f) : 0.f; // towards the next star
	}
	else
	{
		const float A = ArenaWeaponData::XPForLevel(P.Level);
		const float B = ArenaWeaponData::XPForLevel(P.Level + 1);
		H.LevelProgress = FMath::Clamp((P.XP - A) / FMath::Max(1.f, B - A), 0.f, 1.f);
	}

	const bool bBottomless = P.bGiga && (S.Type == EArenaWeapon::Pistol || S.Type == EArenaWeapon::Minigun);
	H.BarColor = St.Color;
	switch (St.Reload)
	{
	case EArenaReloadStyle::Magazine:
	case EArenaReloadStyle::Manual:
	case EArenaReloadStyle::PerRound:
		H.AmmoText = bBottomless ? TEXT("INFINITE") : FString::Printf(TEXT("%d / %d"), S.Ammo, St.Mag);
		if (S.bReloading)
		{
			const float Frac = FMath::Clamp((T - S.ReloadStart) / FMath::Max(0.01f, S.ReloadEnd - S.ReloadStart), 0.f, 1.f);
			if (St.Reload == EArenaReloadStyle::PerRound)
			{
				H.Bar = (S.Ammo + Frac) / FMath::Max(1, St.Mag);
				H.BarLabel = TEXT("LOADING");
			}
			else
			{
				H.Bar = Frac;
				H.BarLabel = TEXT("RELOADING");
				if (S.Type == EArenaWeapon::AssaultRifle && !S.bActiveReloadTried)
				{
					H.BarLabel = TEXT("RELOADING - PRESS R IN THE GOLD ZONE");
					if (Frac >= 0.42f && Frac <= 0.62f) H.BarColor = Gold;
				}
			}
		}
		else
		{
			H.Bar = bBottomless ? 1.f : (float)S.Ammo / FMath::Max(1, St.Mag);
			if (S.bBonusMag) { H.BarLabel = TEXT("PERFECT MAG +25%"); H.BarColor = Gold; }
		}
		if (St.Reload == EArenaReloadStyle::Manual && S.Ammo <= 0 && !S.bReloading)
		{
			H.Prompt = TEXT("PRESS R TO RELOAD");
		}
		break;
	case EArenaReloadStyle::Heat:
		if (S.Type == EArenaWeapon::Flamethrower)
		{
			H.AmmoText = FString::Printf(TEXT("FUEL %d%%"), FMath::RoundToInt(100.f - S.Heat));
			H.Bar = 1.f - S.Heat / 100.f;
			H.BarLabel = S.bOverheated ? TEXT("REFUELING") : TEXT("");
		}
		else
		{
			H.AmmoText = FString::Printf(TEXT("HEAT %d%%"), FMath::RoundToInt(S.Heat));
			H.Bar = S.Heat / 100.f;
			H.BarLabel = S.bReloading ? TEXT("VENTING") : (S.bOverheated ? TEXT("OVERHEATED") : TEXT("R TO VENT"));
		}
		if (S.bOverheated || S.bReloading) H.BarColor = FLinearColor(1.f, 0.2f, 0.1f);
		break;
	case EArenaReloadStyle::Recharge:
		H.AmmoText = FString::Printf(TEXT("CELLS %d / %d"), S.Ammo, St.Mag);
		if (bCharging)
		{
			H.Bar = FMath::Clamp((T - ChargeStart) / FMath::Max(0.05f, St.ChargeTime), 0.f, 1.f);
			H.BarLabel = H.Bar >= 1.f ? TEXT("FULL CHARGE - PIERCES WALLS") : TEXT("CHARGING");
			if (H.Bar >= 1.f) H.BarColor = FLinearColor::White;
		}
		else
		{
			H.Bar = S.Ammo >= St.Mag ? 1.f : S.RechargeAccum / FMath::Max(0.05f, St.ReloadTime);
			H.BarLabel = S.Ammo >= St.Mag ? TEXT("") : TEXT("RECHARGING");
		}
		break;
	case EArenaReloadStyle::None:
		H.AmmoText = S.Combo > 0 && T - S.LastComboTime < 0.9f ? FString::Printf(TEXT("COMBO %d"), S.Combo) : TEXT("FISTS");
		if (bCharging)
		{
			const float Held = T - ChargeStart;
			H.Bar = FMath::Clamp(Held / FMath::Max(0.05f, St.ChargeTime), 0.f, 1.f);
			H.BarLabel = H.Bar >= 1.f ? TEXT("RELEASE: GROUND SLAM") : (Held >= FMath::Max(0.22f, St.ChargeTime * 0.35f) ? TEXT("RELEASE: LUNGE") : TEXT(""));
			if (H.Bar >= 1.f) H.BarColor = GigaPink;
		}
		break;
	}
	if (S.Type == EArenaWeapon::Minigun && !S.bReloading)
	{
		H.Bar = S.Spin;
		H.BarLabel = S.Spin >= 0.99f ? TEXT("MAX SPIN") : TEXT("SPIN");
	}

	// ---- Meter under the player: only while something is happening ----
	H.MeterFrac = H.Bar;
	H.MeterColor = FLinearColor(0.92f, 0.92f, 0.92f);
	switch (St.Reload)
	{
	case EArenaReloadStyle::Magazine:
	case EArenaReloadStyle::Manual:
	case EArenaReloadStyle::PerRound:
		if (S.bReloading)
		{
			H.bMeter = true;
			H.MeterLabel = St.Reload == EArenaReloadStyle::PerRound ? FString::Printf(TEXT("LOADING  %d / %d"), S.Ammo, St.Mag) : TEXT("RELOAD");
			if (S.Type == EArenaWeapon::AssaultRifle && !S.bActiveReloadTried)
			{
				H.ZoneStart = 0.42f;
				H.ZoneEnd = 0.62f;
				H.MeterLabel = TEXT("R IN THE GOLD ZONE");
				if (H.Bar >= 0.42f && H.Bar <= 0.62f) H.MeterColor = Gold;
			}
		}
		break;
	case EArenaReloadStyle::Heat:
		if (S.Heat > 1.f || S.bReloading)
		{
			H.bMeter = true;
			H.MeterFrac = S.Heat / 100.f;
			H.MeterLabel = S.Type == EArenaWeapon::Flamethrower ? (S.bOverheated ? TEXT("REFUELING") : TEXT("FUEL USED"))
				: (S.bReloading ? TEXT("VENTING") : (S.bOverheated ? TEXT("OVERHEATED") : TEXT("HEAT")));
			// White -> orange -> red as it heats up.
			const float Hf = S.Heat / 100.f;
			H.MeterColor = (S.bOverheated || S.bReloading) ? FLinearColor(1.f, 0.15f, 0.1f)
				: FLinearColor::LerpUsingHSV(FLinearColor(0.92f, 0.92f, 0.92f), FLinearColor(1.f, 0.35f, 0.1f), FMath::Clamp((Hf - 0.4f) / 0.5f, 0.f, 1.f));
		}
		break;
	case EArenaReloadStyle::Recharge:
		if (bCharging || S.Ammo < St.Mag)
		{
			H.bMeter = true;
			H.MeterLabel = bCharging ? (H.Bar >= 1.f ? TEXT("READY") : TEXT("CHARGING")) : FString::Printf(TEXT("CELL %d / %d"), S.Ammo, St.Mag);
			if (bCharging && H.Bar >= 1.f) H.MeterColor = FLinearColor(0.35f, 1.f, 0.95f);
		}
		break;
	case EArenaReloadStyle::None:
		if (bCharging)
		{
			H.bMeter = true;
			H.MeterLabel = H.Bar >= 1.f ? TEXT("GROUND SLAM") : TEXT("CHARGE");
			if (H.Bar >= 1.f) H.MeterColor = FLinearColor(1.f, 0.82f, 0.18f);
		}
		break;
	}
	if (S.Type == EArenaWeapon::Minigun && !S.bReloading && S.Spin > 0.02f)
	{
		H.bMeter = true;
		H.MeterFrac = S.Spin;
		H.MeterLabel = S.Spin >= 0.99f ? TEXT("MAX SPIN") : TEXT("SPIN");
	}
	if (T - FlashTime < 1.f)
	{
		H.Flash = FlashText;
		H.FlashColor = FlashColor;
		H.FlashAge = T - FlashTime;
	}

	const FArenaSlot& O = Slots[1 - ActiveSlot];
	if (O.bValid)
	{
		H.OtherSlot = FString::Printf(TEXT("[Q] %s  LV %d"), *ArenaWeaponData::Get(O.Type).Name, ProgressOf(O.Type).Level);
	}
	else
	{
		H.OtherSlot = TEXT("[Q] EMPTY - beat a boss for a 2nd weapon");
	}
	if (H.Prompt.IsEmpty() && GigaTierOf(Active().Type) > 0)
	{
		if (Now() < GigaUntil) H.Prompt = FString::Printf(TEXT("GIGA MODE  %.1f s"), GigaUntil - Now());
		else H.Prompt = GigaCharge >= 1.f ? FString(TEXT("[G] GIGA MODE READY")) : FString::Printf(TEXT("GIGA MODE  %d%%"), FMath::FloorToInt(GigaCharge * 100.f));
	}
	return H;
}

// ============================================================================ armory
void UArenaWeaponComponent::TickArmoryWatch(float Dt)
{
	UWorld* World = GetWorld();
	if (!bArmoryAfterBoss || !DirectorClass || !BossClass || Armory) return;
	if (!UGameplayStatics::GetActorOfClass(World, DirectorClass)) return; // Endless only

	bool bBossAlive = false;
	for (TActorIterator<APawn> It(World, BossClass); It; ++It)
	{
		if (!It->IsActorBeingDestroyed()) { bBossAlive = true; break; }
	}
	UObject* Cards = GetObjectProp(GetOwner(), TEXT("Cards"));
	if (bBossAlive)
	{
		bBossSeen = true;
		bBossDown = false;
		CardsAtBossDeath = Cards;
		return;
	}
	if (!bBossSeen) return;
	if (!bBossDown)
	{
		bBossDown = true;
		BossDownTime = 0.f;
		QuietTime = 0.f;
		CardsAtBossDeath = Cards;
	}
	BossDownTime += Dt;

	// Wait for the boss reward cards: a new card widget appears, gets picked and closes.
	UUserWidget* CardWidget = Cast<UUserWidget>(Cards);
	const bool bNewCards = Cards && Cards != CardsAtBossDeath.Get();
	const bool bCardsOpen = CardWidget && CardWidget->IsInViewport();
	if (bCardsOpen)
	{
		QuietTime = 0.f;
		return;
	}
	if (bNewCards || BossDownTime > 10.f)
	{
		QuietTime += Dt;
		if (QuietTime > 0.5f)
		{
			bBossSeen = false;
			bBossDown = false;
			OpenArmory();
		}
	}
}

int32 UArenaWeaponComponent::RollVariant(EArenaWeapon Type) const
{
	const int32 Num = ArenaWeaponData::Variants().Num();
	for (int32 Try = 0; Try < 20; ++Try)
	{
		const int32 V = FMath::RandRange(1, Num - 1);
		if (ArenaWeaponData::IsVariantValid(Type, V)) return V;
	}
	return 0;
}

FArenaArmoryOffer UArenaWeaponComponent::MakeWeaponOffer(EArenaWeapon Type) const
{
	const FArenaWeaponDef& D = ArenaWeaponData::Get(Type);
	FArenaArmoryOffer O;
	O.Kind = FArenaArmoryOffer::EKind::NewWeapon;
	O.Type = Type;
	O.Variant = RollVariant(Type);
	const FArenaVariantDef& V = ArenaWeaponData::Variants()[O.Variant];
	O.Title = D.Name;
	O.Subtitle = FString::Printf(TEXT("%s: %s"), *V.Name, *V.Desc);
	O.Body = FString::Printf(TEXT("%s\n\n+ %s\n- %s\n\nReload: %s"), *D.Desc, *D.Strength, *D.Weakness, *D.ReloadDesc);
	const FArenaWeaponProgress& P = ProgressOf(Type);
	if (P.bEverOwned)
	{
		O.Status = FString::Printf(TEXT("RECLAIM - keeps mastery LV %d%s"), P.Level, P.bGiga ? TEXT(" + GIGA") : TEXT(""));
	}
	else
	{
		O.Status = TEXT("NEW WEAPON");
	}
	O.Color = D.Base.Color;
	O.AccentColor = V.Color;
	return O;
}

void UArenaWeaponComponent::BuildOffers()
{
	Offers.Reset();
	TSet<EArenaWeapon> Held;
	for (const FArenaSlot& S : Slots)
	{
		if (S.bValid) Held.Add(S.Type);
	}

	// What the weapons in hand can become comes first; new weapons fill the rest, and there is always a way to keep both.
	TArray<FArenaArmoryOffer> Better;
	auto AddSpec = [&](EArenaWeapon W, int32 Spec)
	{
		FArenaArmoryOffer O;
		O.Kind = FArenaArmoryOffer::EKind::Spec;
		O.Type = W;
		O.Spec = Spec;
		const int32 Rank = ProgressOf(W).Spec[Spec] + 1;
		O.Title = ArenaWeaponData::SpecName(Spec);
		O.Subtitle = FString::Printf(TEXT("Specialize your %s"), *ArenaWeaponData::Get(W).Name);
		O.Body = ArenaWeaponData::SpecText(Spec, Rank);
		O.Status = Spec == 3 ? FString::Printf(TEXT("RANK %d"), Rank) : FString::Printf(TEXT("RANK %d / %d"), Rank, ArenaWeaponData::MaxSpecRank);
		O.Color = Gold;
		O.AccentColor = ArenaWeaponData::Get(W).Base.Color;
		Better.Add(O);
	};
	TArray<TPair<EArenaWeapon, int32>> Specs;
	for (const EArenaWeapon W : Held)
	{
		const FArenaWeaponProgress& P = ProgressOf(W);
		if (P.Level < ArenaWeaponData::MaxLevel) continue;
		bool bAny = false;
		for (int32 i = 0; i < 3; ++i) if (P.Spec[i] < ArenaWeaponData::MaxSpecRank) { Specs.Emplace(W, i); bAny = true; }
		if (!bAny) Specs.Emplace(W, 3);
	}
	for (int32 n = 0; n < 2 && Specs.Num() > 0; ++n)
	{
		const int32 i = FMath::RandRange(0, Specs.Num() - 1);
		AddSpec(Specs[i].Key, Specs[i].Value);
		Specs.RemoveAt(i);
	}
	bool bUpgrade = false;
	for (const EArenaWeapon W : Held)
	{
		const FArenaWeaponProgress& P = ProgressOf(W);
		bUpgrade |= P.Level < ArenaWeaponData::MaxLevel || (GigaTierOf(W) < ArenaWeaponData::MaxGigaTier && P.Level >= GigaRequirement(GigaTierOf(W) + 1));
	}
	const int32 Weapons = FMath::Clamp(4 - Better.Num() - (bUpgrade ? 1 : 0), 1, 3);

	// One weapon per family where possible, so the choices play differently.
	TMap<EArenaWeaponFamily, TArray<EArenaWeapon>> ByFamily;
	for (int32 i = 0; i < (int32)EArenaWeapon::Count; ++i)
	{
		const EArenaWeapon W = (EArenaWeapon)i;
		if (!Held.Contains(W))
		{
			ByFamily.FindOrAdd(ArenaWeaponData::Get(W).Family).Add(W);
		}
	}
	TArray<EArenaWeaponFamily> Families;
	ByFamily.GetKeys(Families);
	for (int32 i = Families.Num() - 1; i > 0; --i)
	{
		Families.Swap(i, FMath::RandRange(0, i));
	}
	TArray<EArenaWeapon> Picked;
	for (EArenaWeaponFamily F : Families)
	{
		if (Picked.Num() >= Weapons) break;
		const TArray<EArenaWeapon>& List = ByFamily[F];
		Picked.Add(List[FMath::RandRange(0, List.Num() - 1)]);
	}
	for (const EArenaWeapon W : Picked)
	{
		Offers.Add(MakeWeaponOffer(W));
	}

	// 4th card: giga for a held weapon at mastery 3+, otherwise empower a held weapon.
	TArray<EArenaWeapon> GigaReady;
	TArray<EArenaWeapon> CanEmpower;
	for (const EArenaWeapon W : Held)
	{
		const FArenaWeaponProgress& P = ProgressOf(W);
		const int32 NextTier = GigaTierOf(W) + 1;
		if (NextTier <= ArenaWeaponData::MaxGigaTier && P.Level >= GigaRequirement(NextTier)) GigaReady.Add(W);
		if (P.Level < ArenaWeaponData::MaxLevel) CanEmpower.Add(W);
	}
	if (GigaReady.Num() > 0)
	{
		const EArenaWeapon W = GigaReady[FMath::RandRange(0, GigaReady.Num() - 1)];
		const FArenaWeaponDef& D = ArenaWeaponData::Get(W);
		FArenaArmoryOffer O;
		O.Kind = FArenaArmoryOffer::EKind::Giga;
		O.Type = W;
		const int32 NextTier = GigaTierOf(W) + 1;
		O.Title = FString::Printf(TEXT("%s: %s"), *ArenaWeaponData::GigaTierName(NextTier), *D.GigaName);
		O.Subtitle = NextTier == 1 ? FString::Printf(TEXT("Transforms your %s"), *D.Name)
			: FString::Printf(TEXT("Powers up your giga %s"), *D.Name);
		O.Body = NextTier == 1 ? D.GigaDesc : D.GigaTierDesc[NextTier - 2];
		O.Status = FString::Printf(TEXT("GIGA TIER %d / %d"), NextTier, ArenaWeaponData::MaxGigaTier);
		O.Color = GigaPink;
		O.AccentColor = Gold;
		Offers.Add(O);
	}
	else if (CanEmpower.Num() > 0)
	{
		const EArenaWeapon W = CanEmpower[FMath::RandRange(0, CanEmpower.Num() - 1)];
		const FArenaWeaponDef& D = ArenaWeaponData::Get(W);
		const FArenaWeaponProgress& P = ProgressOf(W);
		FArenaArmoryOffer O;
		O.Kind = FArenaArmoryOffer::EKind::Empower;
		O.Type = W;
		O.Title = FString::Printf(TEXT("EMPOWER %s"), *D.Name);
		O.Subtitle = FString::Printf(TEXT("Mastery LV %d -> %d"), P.Level, P.Level + 1);
		O.Body = FString::Printf(TEXT("Keep your loadout and unlock:\n\n%s"), *D.Mastery[P.Level].Text);
		O.Status = TEXT("UPGRADE");
		O.Color = Gold;
		O.AccentColor = D.Base.Color;
		Offers.Add(O);
	}
	Offers.Append(Better);
	if (Offers.Num() < 5)
	{
		FArenaArmoryOffer O;
		O.Kind = FArenaArmoryOffer::EKind::Keep;
		O.Type = Active().Type;
		O.Title = TEXT("STAND YOUR GROUND");
		O.Subtitle = TEXT("Keep your weapons");
		O.Body = TEXT("Heal 50% of max HP and gain 2 card rerolls.");
		O.Status = TEXT("NO CHANGE");
		O.Color = Gold;
		O.AccentColor = Gold;
		Offers.Add(O);
	}
}

void UArenaWeaponComponent::OpenArmory()
{
	if (Armory || IsPlayerDead()) return;
	DrogunzAudio::UI(this, TEXT("Card"), 0.7f);
	APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC) return;
	BuildOffers();
	if (Offers.Num() == 0) return;

	CallOwnerFunction(TEXT("StopFire"));
	SetTriggerHeld(false);
	Armory = CreateWidget<UArenaArmoryWidget>(PC, UArenaArmoryWidget::StaticClass());
	if (!Armory) return;
	Armory->Setup(this);
	Armory->AddToViewport(50);
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
	UGameplayStatics::SetGamePaused(this, true);
}

bool UArenaWeaponComponent::NeedsReplaceChoice(int32 OfferIndex) const
{
	return Offers.IsValidIndex(OfferIndex) && Offers[OfferIndex].Kind == FArenaArmoryOffer::EKind::NewWeapon
		&& Slots[0].bValid && Slots[1].bValid;
}

FString UArenaWeaponComponent::SlotLabel(int32 Slot) const
{
	const FArenaSlot& S = Slots[FMath::Clamp(Slot, 0, 1)];
	if (!S.bValid) return TEXT("EMPTY");
	const FArenaWeaponProgress& P = ProgressOf(S.Type);
	return FString::Printf(TEXT("DROP %s\nmastery LV %d%s\n(upgrades are kept)"), *ArenaWeaponData::Get(S.Type).Name, P.Level,
		GigaTierOf(S.Type) > 0 ? *(TEXT(" + ") + ArenaWeaponData::GigaTierName(GigaTierOf(S.Type))) : TEXT(""));
}

void UArenaWeaponComponent::ChooseOffer(int32 OfferIndex, int32 ReplaceSlot)
{
	if (!Offers.IsValidIndex(OfferIndex)) { CloseArmory(); return; }
	ArenaMilestones::Add(this, EArenaStat::Armory);
	DrogunzAudio::UI(this, TEXT("Confirm"), 0.8f);
	DrogunzAudio::Equip(this, Offers[OfferIndex].Type);
	const FArenaArmoryOffer O = Offers[OfferIndex];
	const FArenaWeaponDef& D = ArenaWeaponData::Get(O.Type);
	FArenaWeaponProgress& P = ProgressOf(O.Type);
	switch (O.Kind)
	{
	case FArenaArmoryOffer::EKind::NewWeapon:
	{
		int32 Slot = !Slots[0].bValid ? 0 : (!Slots[1].bValid ? 1 : FMath::Clamp(ReplaceSlot, 0, 1));
		EquipSlot(Slot, O.Type, O.Variant);
		ActiveSlot = Slot;
		Toast(FString::Printf(TEXT("%s %s ACQUIRED"), *ArenaWeaponData::Variants()[O.Variant].Name, *D.Name), D.Base.Color);
		break;
	}
	case FArenaArmoryOffer::EKind::Empower:
		if (P.Level < ArenaWeaponData::MaxLevel)
		{
			P.Level += 1;
			P.XP = FMath::Max(P.XP, ArenaWeaponData::XPForLevel(P.Level));
			Toast(FString::Printf(TEXT("%s MASTERY %d: %s"), *D.Name, P.Level, *D.Mastery[P.Level - 1].Text), Gold);
		}
		break;
	case FArenaArmoryOffer::EKind::Spec:
		++P.Spec[FMath::Clamp(O.Spec, 0, 3)];
		Toast(FString::Printf(TEXT("%s: %s RANK %d"), *D.Name, *ArenaWeaponData::SpecName(O.Spec), P.Spec[FMath::Clamp(O.Spec, 0, 3)]), Gold);
		break;
	case FArenaArmoryOffer::EKind::Keep:
		Heal(0.5f * GetFloatProp(GetOwner(), TEXT("MaxHealth"), 100.f));
		CardRerolls += 2;
		break;
	case FArenaArmoryOffer::EKind::Giga:
		P.GigaTier = FMath::Clamp(GigaTierOf(O.Type) + 1, 1, ArenaWeaponData::MaxGigaTier);
		P.bGiga = true;
		for (FArenaSlot& S : Slots)
		{
			if (S.bValid && S.Type == O.Type) ResetSlotState(S, true);
		}
		Toast(FString::Printf(TEXT("%s %s"), *ArenaWeaponData::GigaTierName(P.GigaTier), *D.GigaName), GigaPink);
		break;
	}
	CloseArmory();
}

void UArenaWeaponComponent::CloseArmory()
{
	if (Armory)
	{
		Armory->RemoveFromParent();
		Armory = nullptr;
	}
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr)
	{
		// Game + UI, no lock, cursor visible: same fix as the upgrade cards (see vault note).
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
	UGameplayStatics::SetGamePaused(this, false);
}

// ============================================================================ progression helpers
bool UArenaWeaponComponent::RerollArmory(bool bPay)
{
	if (ArmoryRerolls > 0) --ArmoryRerolls;
	else
	{
		if (!bPay || !UArenaProgressionSubsystem::SpendInRun(this, ArmoryRerollPrice())) return false;
		++PaidArmory;
	}
	BuildOffers();
	return true;
}

FString UArenaWeaponComponent::DescribeStartingWeapon() const
{
	return ArenaWeaponData::Get(StartingWeapon).Name;
}

FString UArenaWeaponComponent::DescribeLoadout() const
{
	TArray<FString> Parts;
	for (const FArenaSlot& S : Slots)
	{
		if (!S.bValid) continue;
		const FArenaWeaponProgress& P = ProgressOf(S.Type);
		Parts.Add(FString::Printf(TEXT("%s LV%d%s"), *ArenaWeaponData::Get(S.Type).Name, P.Level, P.bGiga ? TEXT(" GIGA") : TEXT("")));
	}
	return FString::Join(Parts, TEXT(" + "));
}

// ============================================================================ Tab overlay (stage 5)
void UArenaWeaponComponent::OnOverlayPressed()
{
	// Tab opens the run info and pauses the game; Tab again closes it.
	if (RunOverlay && RunOverlay->GetVisibility() != ESlateVisibility::Collapsed)
	{
		OnOverlayReleased();
		return;
	}
	if (!bEndlessRun || IsPlayerDead() || UGameplayStatics::IsGamePaused(this)) return; // cards, armory, pause menu
	APlayerController* PC = Cast<APlayerController>(Cast<APawn>(GetOwner())->GetController());
	if (!PC) return;
	CallOwnerFunction(TEXT("StopFire"));
	SetTriggerHeld(false);
	if (!RunOverlay)
	{
		UClass* Cls = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Arena/UI/Run/WBP_RunOverlay.WBP_RunOverlay_C"));
		if (!Cls) return;
		RunOverlay = CreateWidget<UUserWidget>(PC, Cls);
		if (!RunOverlay) return;
		RunOverlay->AddToViewport(20);
	}
	if (UArenaRunOverlayWidget* O = Cast<UArenaRunOverlayWidget>(RunOverlay)) O->Refresh();
	RunOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	UGameplayStatics::SetGamePaused(this, true);
}

void UArenaWeaponComponent::OnOverlayReleased()
{
	if (RunOverlay) RunOverlay->SetVisibility(ESlateVisibility::Collapsed);
	UGameplayStatics::SetGamePaused(this, false);
}

bool UArenaWeaponComponent::GetSlotWeapon(int32 Slot, EArenaWeapon& OutType) const
{
	if (Slot < 0 || Slot > 1 || !Slots[Slot].bValid) return false;
	OutType = Slots[Slot].Type;
	return true;
}

FString UArenaWeaponComponent::DescribeSlotDetails(int32 Slot) const
{
	if (Slot < 0 || Slot > 1 || !Slots[Slot].bValid) return TEXT("Empty slot\nPick a weapon in the armory after a boss.");
	const FArenaSlot& S = Slots[Slot];
	const FArenaWeaponDef& D = ArenaWeaponData::Get(S.Type);
	const FArenaWeaponProgress& P = ProgressOf(S.Type);
	const FArenaWeaponStats St = StatsOf(S.Type);
	FString Out;
	const FArenaVariantDef& Var = ArenaWeaponData::Variants()[FMath::Clamp(P.Variant, 0, ArenaWeaponData::Variants().Num() - 1)];
	Out += FString::Printf(TEXT("Variant: %s%s\n"), *Var.Name, Var.Desc.IsEmpty() ? TEXT("") : *(TEXT("  -  ") + Var.Desc));
	if (P.Level >= ArenaWeaponData::MaxLevel)
	{
		Out += FString::Printf(TEXT("Mastery LV%d   (%d stars)\n"), P.Level, P.Stars);
		for (int32 i = 0; i < ArenaWeaponData::SpecCount; ++i) if (P.Spec[i] > 0) Out += FString::Printf(TEXT("%s: rank %d\n"), *ArenaWeaponData::SpecName(i), P.Spec[i]);
	}
	else
	{
		const float From = ArenaWeaponData::XPForLevel(P.Level);
		const float To = ArenaWeaponData::XPForLevel(P.Level + 1);
		const int32 Pct = FMath::Clamp(FMath::RoundToInt(100.f * (P.XP - From) / FMath::Max(1.f, To - From)), 0, 100);
		Out += FString::Printf(TEXT("Mastery LV%d / %d   (%d%% to LV%d)\n"), P.Level, ArenaWeaponData::MaxLevel, Pct, P.Level + 1);
	}
	const int32 Tier = GigaTierOf(S.Type);
	if (Tier > 0)
	{
		Out += FString::Printf(TEXT("%s: %s  -  %s\n"), *ArenaWeaponData::GigaTierName(Tier), *D.GigaName,
			Tier == 1 ? *D.GigaDesc : *D.GigaTierDesc[Tier - 2]);
	}
	else
	{
		Out += FString::Printf(TEXT("Giga (needs mastery %d): %s\n"), GigaRequirement(1), *D.GigaName);
	}
	if (Tier > 0 && Tier < ArenaWeaponData::MaxGigaTier)
	{
		Out += FString::Printf(TEXT("Next: %s at mastery %d\n"), *ArenaWeaponData::GigaTierName(Tier + 1), GigaRequirement(Tier + 1));
	}
	if (P.Level < ArenaWeaponData::MaxLevel && D.Mastery.IsValidIndex(P.Level))
	{
		Out += FString::Printf(TEXT("Next mastery: %s\n"), *D.Mastery[P.Level].Text);
	}
	TArray<FString> Mech;
	if (St.ExecuteFraction > 0.f) Mech.Add(FString::Printf(TEXT("execute <%.0f%%"), St.ExecuteFraction * 100.f));
	if (St.EchoEvery > 0) Mech.Add(FString::Printf(TEXT("echo every %d"), St.EchoEvery));
	if (St.OpenerBonus > 0.f) Mech.Add(FString::Printf(TEXT("opener +%.0f%%"), St.OpenerBonus * 100.f));
	if (St.ChainOnCrit > 0) Mech.Add(FString::Printf(TEXT("crit chain %d"), St.ChainOnCrit));
	if (St.MomentumDmg > 0.f) Mech.Add(FString::Printf(TEXT("momentum +%.0f%%"), St.MomentumDmg * 100.f));
	if (St.AdrenalineRate > 0.f) Mech.Add(FString::Printf(TEXT("adrenaline +%.0f%%"), St.AdrenalineRate * 100.f));
	if (St.KillHeal > 0.f) Mech.Add(FString::Printf(TEXT("+%.0f HP per kill"), St.KillHeal));
	if (St.BleedFraction > 0.f) Mech.Add(FString::Printf(TEXT("bleed %.0f%%"), St.BleedFraction * 100.f));
	if (St.FrostTime > 0.f) Mech.Add(FString::Printf(TEXT("frost %.1fs"), St.FrostTime));
	if (St.KillBlastFraction > 0.f) Mech.Add(FString::Printf(TEXT("kill blast %.0f%%"), St.KillBlastFraction * 100.f));
	if (IsMastered(S.Type)) Mech.Add(D.CapstoneName);
	if (Mech.Num() > 0) Out += TEXT("Mechanics: ") + FString::Join(Mech, TEXT(", ")) + TEXT("\n");
	Out += FString::Printf(TEXT("\nDamage %.0f%s   %.1f shots/s\n"), St.Damage,
		St.Pellets > 1 ? *FString::Printf(TEXT(" x%d"), St.Pellets) : TEXT(""), 1.f / FMath::Max(0.01f, St.Interval));
	if (St.Mag > 0)
	{
		Out += FString::Printf(TEXT("Magazine %d   reload %.1fs   range %.0fm\n"), St.Mag, St.ReloadTime, St.Range / 100.f);
	}
	else
	{
		Out += FString::Printf(TEXT("%s   range %.0fm\n"), St.HeatPerShot > 0.f ? TEXT("Heat / fuel: no reload, refills on its own") : TEXT("No ammo"), St.Range / 100.f);
	}
	Out += FString::Printf(TEXT("Crit %.0f%% x%.1f"), St.CritChance * 100.f, St.CritMult);
	if (St.Radius > 0.f) Out += FString::Printf(TEXT("   blast %.1fm"), St.Radius / 100.f);
	if (St.Pierce > 0) Out += FString::Printf(TEXT("   pierce %d"), St.Pierce);
	if (St.Bounces > 0) Out += FString::Printf(TEXT("   bounce %d"), St.Bounces);
	if (St.ExtraProjectiles > 0) Out += FString::Printf(TEXT("   +%d shots"), St.ExtraProjectiles);
	if (St.BurnDps > 0.f) Out += FString::Printf(TEXT("   burn %.0f/s"), St.BurnDps);
	return Out;
}

FString UArenaWeaponComponent::DescribeCards() const
{
	const AActor* O = GetOwner();
	const ACharacter* Char = Cast<ACharacter>(O);
	const FArenaWeaponMods M = GlobalMods();
	const float Dmg = M.DamageMult;
	const float Rate = 1.f / FMath::Max(0.05f, M.IntervalMult);
	const int32 Proj = 1 + M.ProjectilesAdd;
	const int32 Bounce = M.BouncesAdd;
	FString Out;
	Out += FString::Printf(TEXT("Damage  x%.2f\n"), Dmg);
	Out += FString::Printf(TEXT("Fire rate  x%.2f%s\n"), Rate, M.IntervalMult <= 0.361f ? TEXT(" (max)") : TEXT(""));
	Out += FString::Printf(TEXT("Projectiles  %d\n"), FMath::Max(1, Proj));
	Out += FString::Printf(TEXT("Bounces  %d\n"), FMath::Max(0, Bounce));
	if (M.PierceAdd > 0) Out += FString::Printf(TEXT("Pierce  +%d\n"), M.PierceAdd);
	if (M.CritChanceAdd > 0.f) Out += FString::Printf(TEXT("Crit chance  +%.0f%%\n"), M.CritChanceAdd * 100.f);
	Out += FString::Printf(TEXT("Health  %.0f / %.0f\n"), GetFloatProp(O, TEXT("Health"), 0.f), GetFloatProp(O, TEXT("MaxHealth"), 100.f));
	if (Char && Char->GetCharacterMovement())
	{
		Out += FString::Printf(TEXT("Move speed  %.0f\n"), Char->GetCharacterMovement()->MaxWalkSpeed);
	}
	Out += FString::Printf(TEXT("Dash cooldown  %.2fs"), GetFloatProp(O, TEXT("DashCooldown"), 0.8f));
	return Out;
}

// ============================================================================ debug
void UArenaWeaponComponent::DebugSetLevel(int32 Level)
{
	FArenaWeaponProgress& P = ProgressOf(Active().Type);
	P.Level = FMath::Clamp(Level, 0, ArenaWeaponData::MaxLevel);
	P.XP = ArenaWeaponData::XPForLevel(P.Level);
}

void UArenaWeaponComponent::DebugToggleGiga()
{
	FArenaWeaponProgress& P = ProgressOf(Active().Type);
	P.GigaTier = (GigaTierOf(Active().Type) + 1) % (ArenaWeaponData::MaxGigaTier + 1); // 0 -> I -> II -> III -> 0
	P.bGiga = P.GigaTier > 0;
	ResetSlotState(Active(), true);
}

void UArenaWeaponComponent::DebugSetVariant(int32 Variant)
{
	ProgressOf(Active().Type).Variant = FMath::Clamp(Variant, 0, ArenaWeaponData::Variants().Num() - 1);
	ResetSlotState(Active(), true);
}

FString UArenaWeaponComponent::DebugDescribe() const
{
	FString Out;
	for (int32 i = 0; i < 2; ++i)
	{
		const FArenaSlot& S = Slots[i];
		if (!S.bValid) { Out += FString::Printf(TEXT("[%d] empty\n"), i); continue; }
		const FArenaWeaponProgress& P = ProgressOf(S.Type);
		const FArenaWeaponStats St = StatsOf(S.Type);
		Out += FString::Printf(TEXT("[%d]%s %s var=%s lv=%d xp=%.0f giga=%d ammo=%d heat=%.0f dmg=%.1f int=%.3f mag=%d\n"),
			i, i == ActiveSlot ? TEXT("*") : TEXT(" "), *ArenaWeaponData::Get(S.Type).Name,
			*ArenaWeaponData::Variants()[P.Variant].Name, P.Level, P.XP, P.bGiga ? 1 : 0, S.Ammo, S.Heat, St.Damage, St.Interval, St.Mag);
	}
	Out += FString::Printf(TEXT("enemies=%d burns=%d"), Enemies.Num(), Burns.Num());
	return Out;
}

// ============================================================================ console commands
namespace
{
	UArenaWeaponComponent* FindWeaponsIn(UWorld* World)
	{
		if (!World) return nullptr;
		APlayerController* PC = World->GetFirstPlayerController();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		return Pawn ? Pawn->FindComponentByClass<UArenaWeaponComponent>() : nullptr;
	}

	UArenaWeaponComponent* FindWeapons(UWorld* World)
	{
		if (UArenaWeaponComponent* W = FindWeaponsIn(World)) return W;
		// Typed in the editor's Output Log during Play: the given world is the editor world,
		// so look through the game / PIE worlds instead.
		if (GEngine)
		{
			for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
			{
				if (Ctx.WorldType == EWorldType::PIE || Ctx.WorldType == EWorldType::Game)
				{
					if (UArenaWeaponComponent* W = FindWeaponsIn(Ctx.World())) return W;
				}
			}
		}
		UE_LOG(LogArenaWeapons, Warning, TEXT("No player with a weapon component found."));
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs GiveWeaponCmd(
		TEXT("Arena.GiveWeapon"),
		TEXT("Arena.GiveWeapon <name or 0-14> [variant 0-12]: equip a weapon"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UArenaWeaponComponent* W = FindWeapons(World);
			if (!W || Args.Num() == 0) return;
			bool bOk = false;
			const EArenaWeapon Type = ArenaWeaponData::FromName(Args[0], bOk);
			if (!bOk) { UE_LOG(LogArenaWeapons, Warning, TEXT("Unknown weapon %s"), *Args[0]); return; }
			W->GiveWeapon(Type, Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0);
			UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *W->DebugDescribe());
		}));

	FAutoConsoleCommandWithWorldAndArgs ArmoryCmd(
		TEXT("Arena.Armory"), TEXT("Open the weapon armory"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaWeaponComponent* W = FindWeapons(World)) W->OpenArmory();
		}));

	FAutoConsoleCommandWithWorldAndArgs LevelCmd(
		TEXT("Arena.WeaponLevel"), TEXT("Arena.WeaponLevel <0-5>: set mastery of the active weapon"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UArenaWeaponComponent* W = FindWeapons(World)) { W->DebugSetLevel(Args.Num() ? FCString::Atoi(*Args[0]) : 5); UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *W->DebugDescribe()); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GigaCmd(
		TEXT("Arena.Giga"), TEXT("Toggle the giga modifier on the active weapon"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaWeaponComponent* W = FindWeapons(World)) { W->DebugToggleGiga(); UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *W->DebugDescribe()); }
		}));

	FAutoConsoleCommandWithWorldAndArgs VariantCmd(
		TEXT("Arena.Variant"), TEXT("Arena.Variant <0-12>: set the variant of the active weapon"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UArenaWeaponComponent* W = FindWeapons(World)) { W->DebugSetVariant(Args.Num() ? FCString::Atoi(*Args[0]) : 0); UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *W->DebugDescribe()); }
		}));

	FAutoConsoleCommandWithWorldAndArgs FireCmd(
		TEXT("Arena.Fire"), TEXT("Arena.Fire <1|0>: hold or release the trigger (testing)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UArenaWeaponComponent* W = FindWeapons(World)) W->SetTriggerHeld(Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs AimCmd(
		TEXT("Arena.Aim"), TEXT("Arena.Aim <yaw|off>: aim at a fixed yaw instead of the mouse (testing)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
		{
			GArenaDebugAim = Args.Num() > 0 && Args[0] != TEXT("off");
			GArenaDebugAimYaw = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.f;
		}));

	FAutoConsoleCommandWithWorldAndArgs WeaponsCmd(
		TEXT("Arena.Weapons"), TEXT("Print the weapon slots"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UArenaWeaponComponent* W = FindWeapons(World)) UE_LOG(LogArenaWeapons, Log, TEXT("%s"), *W->DebugDescribe());
		}));
}

// ============================================================================ developer commands (2026-12-06)
// For bug hunting, in the editor and in packaged Development builds (open the console with ~):
//   Dev.NextWave    clear the current wave now (enemies removed quietly: no kills, no shards)
//   Dev.ResetWave   remove the enemies and restart the current wave from zero
//   Dev.God [0|1]   invulnerability on / off (no argument = toggle); turning it on heals to full
//   Dev.ResetPos    put the player back in the middle of the current room
//   Dev.Help        list these
namespace
{
	AActor* FindDirector(UWorld* World)
	{
		UClass* Cls = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/Endless/BP_EndlessDirector.BP_EndlessDirector_C"));
		return (World && Cls) ? UGameplayStatics::GetActorOfClass(World, Cls) : nullptr;
	}

	void SetIntProp(UObject* Obj, FName Name, int32 Value)
	{
		if (FIntProperty* P = Obj ? CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr)
		{
			P->SetPropertyValue_InContainer(Obj, Value);
		}
	}

	int32 GetIntProp(const UObject* Obj, FName Name)
	{
		const FIntProperty* P = Obj ? CastField<FIntProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr;
		return P ? P->GetPropertyValue_InContainer(Obj) : 0;
	}

	void SetBoolProp(UObject* Obj, FName Name, bool bValue)
	{
		if (FBoolProperty* P = Obj ? CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr)
		{
			P->SetPropertyValue_InContainer(Obj, bValue);
		}
	}

	/** Removes every enemy without killing it (the run doesn't count kills or pay shards for these). */
	int32 RemoveEnemies(UWorld* World)
	{
		UClass* EnemyCls = LoadClass<APawn>(nullptr, TEXT("/Game/Arena/Blueprints/BP_Enemy.BP_Enemy_C"));
		int32 N = 0;
		if (!World || !EnemyCls) return 0;
		for (TActorIterator<APawn> It(World, EnemyCls); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				It->Destroy();
				++N;
			}
		}
		return N;
	}

	void DevToast(UWorld* World, const FString& Text)
	{
		UE_LOG(LogArenaWeapons, Log, TEXT("DEV: %s"), *Text);
		if (UArenaWeaponComponent* W = FindWeapons(World)) W->ShowToast(TEXT("DEV: ") + Text, FLinearColor::White);
	}

	/** The game world: the given one, or the Play-in-Editor world when typed in the editor's console. */
	UWorld* GameWorld(UWorld* World)
	{
		if (UArenaWeaponComponent* W = FindWeapons(World)) return W->GetWorld();
		return World;
	}

	FAutoConsoleCommandWithWorldAndArgs DevNextWaveCmd(TEXT("Dev.NextWave"),
		TEXT("Clear the current wave now (enemies removed quietly: no kills, no shards)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* InWorld)
		{
			UWorld* World = GameWorld(InWorld);
			AActor* Dir = FindDirector(World);
			if (!Dir) { UE_LOG(LogArenaWeapons, Warning, TEXT("DEV: no Endless director in this level.")); return; }
			// Nothing left to spawn: the director's own SpawnTick sees an empty, fully spawned wave and runs
			// OnWaveCleared (next wave, upgrade cards, boss reward, room change: the normal flow).
			// Spawn markers already placed still drop enemies for a moment, so keep clearing every frame
			// until the director reports the wave cleared (at most 4 s).
			TWeakObjectPtr<AActor> WeakDir = Dir;
			TWeakObjectPtr<UWorld> WeakWorld = World;
			const double Until = FPlatformTime::Seconds() + 4.0;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakDir, WeakWorld, Until](float)
			{
				AActor* D = WeakDir.Get();
				UWorld* Wd = WeakWorld.Get();
				if (!D || !Wd || FPlatformTime::Seconds() > Until) return false;
				RemoveEnemies(Wd);
				SetIntProp(D, TEXT("Pending"), 0);
				SetIntProp(D, TEXT("Spawned"), FMath::Max(GetIntProp(D, TEXT("Spawned")), GetIntProp(D, TEXT("ToSpawn"))));
				const FBoolProperty* B = CastField<FBoolProperty>(D->GetClass()->FindPropertyByName(TEXT("bBetweenWaves")));
				return !(B && B->GetPropertyValue_InContainer(D)); // stop once the wave counts as cleared
			}));
			DevToast(World, TEXT("NEXT WAVE"));
		}));

	FAutoConsoleCommandWithWorldAndArgs DevResetWaveCmd(TEXT("Dev.ResetWave"),
		TEXT("Remove the enemies and restart the current wave from zero."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* InWorld)
		{
			UWorld* World = GameWorld(InWorld);
			AActor* Dir = FindDirector(World);
			if (!Dir) { UE_LOG(LogArenaWeapons, Warning, TEXT("DEV: no Endless director in this level.")); return; }
			RemoveEnemies(World);
			SetIntProp(Dir, TEXT("Pending"), 0);
			SetIntProp(Dir, TEXT("Spawned"), 0);
			SetBoolProp(Dir, TEXT("bBetweenWaves"), false);
			DevToast(World, FString::Printf(TEXT("WAVE %d RESTARTED"), GetIntProp(Dir, TEXT("Wave"))));
		}));

	FAutoConsoleCommandWithWorldAndArgs DevGodCmd(TEXT("Dev.God"),
		TEXT("Dev.God [0|1]: invulnerability on / off (no argument = toggle). Turning it on heals to full."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* InWorld)
		{
			UArenaWeaponComponent* W = FindWeapons(InWorld);
			AActor* Player = W ? W->GetOwner() : nullptr;
			if (!Player) return;
			// The player Blueprint ignores damage while (Now - LastHitTime) < InvulnTime.
			const bool bWasOn = GetFloatProp(Player, TEXT("InvulnTime"), 0.6f) > 1000.f;
			const bool bOn = Args.Num() > 0 ? Args[0] != TEXT("0") : !bWasOn;
			if (bOn)
			{
				SetFloatProp(Player, TEXT("InvulnTime"), 1.0e7f);
				SetFloatProp(Player, TEXT("LastHitTime"), Player->GetWorld()->GetTimeSeconds());
				SetFloatProp(Player, TEXT("Health"), GetFloatProp(Player, TEXT("MaxHealth"), 100.f));
			}
			else
			{
				SetFloatProp(Player, TEXT("InvulnTime"), 0.6f);
				SetFloatProp(Player, TEXT("LastHitTime"), -100.f);
			}
			DevToast(Player->GetWorld(), bOn ? TEXT("GOD MODE ON") : TEXT("GOD MODE OFF"));
		}));

	FAutoConsoleCommandWithWorldAndArgs DevResetPosCmd(TEXT("Dev.ResetPos"),
		TEXT("Put the player back in the middle of the current room."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* InWorld)
		{
			UArenaWeaponComponent* W = FindWeapons(InWorld);
			ACharacter* Player = W ? Cast<ACharacter>(W->GetOwner()) : nullptr;
			if (!Player) return;
			UWorld* World = Player->GetWorld();
			FVector Target = Player->GetActorLocation();
			bool bFound = false;
			if (AActor* Dir = FindDirector(World))
			{
				if (const FStructProperty* P = CastField<FStructProperty>(Dir->GetClass()->FindPropertyByName(TEXT("RoomCenter"))))
				{
					if (P->Struct == TBaseStructure<FVector>::Get())
					{
						Target = *P->ContainerPtrToValuePtr<FVector>(Dir);
						bFound = true;
					}
				}
			}
			if (!bFound)
			{
				if (AActor* Start = UGameplayStatics::GetActorOfClass(World, APlayerStart::StaticClass()))
				{
					Target = Start->GetActorLocation();
					bFound = true;
				}
			}
			if (!bFound) return;
			// Stand on the floor: trace down for it, then keep the capsule half height above it.
			const float Half = Player->GetCapsuleComponent() ? Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
			FHitResult Hit;
			FCollisionQueryParams Q(TEXT("DevResetPos"), false, Player);
			// Start just above floor level (the arena has an invisible ceiling blocker higher up).
			if (World->LineTraceSingleByChannel(Hit, Target + FVector(0, 0, 150.f), Target - FVector(0, 0, 3000.f), ECC_WorldStatic, Q))
			{
				Target.Z = Hit.ImpactPoint.Z;
			}
			Target.Z += Half + 5.f;
			Player->TeleportTo(Target, Player->GetActorRotation(), false, true);
			if (Player->GetCharacterMovement()) Player->GetCharacterMovement()->StopMovementImmediately();
			DevToast(World, TEXT("POSITION RESET"));
		}));

	FAutoConsoleCommandWithWorldAndArgs DevHelpCmd(TEXT("Dev.Help"), TEXT("List the developer commands."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld*)
		{
			UE_LOG(LogArenaWeapons, Display, TEXT("Dev.NextWave | Dev.ResetWave | Dev.God [0|1] | Dev.ResetPos | Dev.MaxHP <n>   (also: Arena.GiveWeapon <name>, Arena.WeaponLevel <0-10>, Arena.Giga, Arena.Armory)"));
		}));
}

// ============================================================================ damage numbers (HUD overhaul)
void UArenaWeaponComponent::AddDamageNumber(AActor* Target, float Amount, EArenaDamageKind Kind)
{
	if (CombatText && Target)
	{
		CombatText->AddNumber(Target, Target->GetActorLocation() + FVector(0, 0, 90.f), Amount, Kind);
	}
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs DevMaxHPCmd(TEXT("Dev.MaxHP"),
		TEXT("Dev.MaxHP <amount>: set max HP and heal to full (testing the HP bar, balance)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* InWorld)
		{
			UArenaWeaponComponent* W = FindWeapons(InWorld);
			AActor* Player = W ? W->GetOwner() : nullptr;
			if (!Player || Args.Num() == 0) return;
			const float Max = FMath::Clamp(FCString::Atof(*Args[0]), 1.f, 9999.f);
			SetFloatProp(Player, TEXT("MaxHealth"), Max);
			SetFloatProp(Player, TEXT("Health"), Max);
			DevToast(Player->GetWorld(), FString::Printf(TEXT("MAX HP %d"), FMath::RoundToInt(Max)));
		}));
}

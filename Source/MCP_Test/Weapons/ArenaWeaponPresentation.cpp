// Stage 5 graphics: how each weapon looks in the hand, how the hero moves when firing, and the
// Niagara effects of shots, beams, projectiles, impacts and explosions. Gameplay stays in
// ArenaWeaponComponent.cpp; this file only presents it. The look of each weapon is a row in
// ArenaWeaponVisuals.cpp.
//
// The model rides on hand_r with its handle (ArenaWeaponVisuals Grip) in the palm. UArenaHeroBody then
// poses the arms: gun level along the aim, and the free hand on two-handed weapons.
// Drogunz.GunPitch/Yaw/Roll and Drogunz.GunX/Y/Z nudge that grip live for tuning.

#include "ArenaWeaponComponent.h"
#include "ArenaWeaponData.h"
#include "ArenaFX.h"
#include "ArenaScenery.h"
#include "ArenaWardrobe.h"
#include "ArenaWeaponVisuals.h"
#include "ArenaHeroBody.h"
#include "DrogHeroAnim.h"
#include "ArenaProjectile.h"
#include "MCP_Test.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
	float GGunPitch = 0.f, GGunYaw = 0.f, GGunRoll = 0.f;
	float GGunX = 0.f, GGunY = 0.f, GGunZ = 0.f;
	FAutoConsoleVariableRef CVarGunPitch(TEXT("Drogunz.GunPitch"), GGunPitch, TEXT("Extra pitch of the held weapon model (degrees, model space)."));
	FAutoConsoleVariableRef CVarGunYaw(TEXT("Drogunz.GunYaw"), GGunYaw, TEXT("Extra yaw of the held weapon model (degrees, model space)."));
	FAutoConsoleVariableRef CVarGunRoll(TEXT("Drogunz.GunRoll"), GGunRoll, TEXT("Extra roll of the held weapon model (degrees, model space)."));
	FAutoConsoleVariableRef CVarGunX(TEXT("Drogunz.GunX"), GGunX, TEXT("Grip offset of the held weapon model (cm, grip-bone space)."));
	FAutoConsoleVariableRef CVarGunY(TEXT("Drogunz.GunY"), GGunY, TEXT("Grip offset of the held weapon model (cm, grip-bone space)."));
	FAutoConsoleVariableRef CVarGunZ(TEXT("Drogunz.GunZ"), GGunZ, TEXT("Grip offset of the held weapon model (cm, grip-bone space)."));

	const FName UpperBodySlot(TEXT("UpperBody"));

	/** Loads an asset by path once; a missing path is remembered so it isn't searched every shot. */
	template <class T>
	T* LoadCached(const TCHAR* Path)
	{
		if (!Path) return nullptr;
		static TMap<FString, TWeakObjectPtr<UObject>> Cache;
		static TSet<FString> Missing;
		const FString Key(Path);
		if (Missing.Contains(Key)) return nullptr;
		if (TWeakObjectPtr<UObject>* Found = Cache.Find(Key))
		{
			if (Found->IsValid()) return Cast<T>(Found->Get());
		}
		T* Obj = LoadObject<T>(nullptr, Path);
		if (!Obj)
		{
			Missing.Add(Key);
			UE_LOG(LogArenaWeapons, Warning, TEXT("Weapon visuals: asset not found: %s"), Path);
			return nullptr;
		}
		Obj->AddToRoot(); // effect assets stay loaded for the whole session (a handful of small assets)
		Cache.Add(Key, Obj);
		return Obj;
	}

	/** Effect colours are HDR: weapon colours are boosted so they glow. */
	FLinearColor Glow(const FLinearColor& C, float Boost = 4.f)
	{
		return FLinearColor(C.R * Boost, C.G * Boost, C.B * Boost, 1.f);
	}

	void ColorFX(UNiagaraComponent* C, const FLinearColor& Color)
	{
		if (!C) return;
		C->SetVariableLinearColor(TEXT("Color"), Color);
		C->SetVariableLinearColor(TEXT("ColorSmoke"), FLinearColor(Color.R * 0.3f, Color.G * 0.3f, Color.B * 0.3f, 1.f));
	}
}

// ============================================================================ model in the hand
void UArenaWeaponComponent::RefreshWeaponModel()
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Skel = Char ? Char->GetMesh() : nullptr;
	if (!Skel || !Skel->GetSkeletalMeshAsset()) return;
	const FArenaSlot& S = Active();
	const EArenaWeapon Type = S.bValid ? S.Type : EArenaWeapon::Pistol;
	ShownWeapon = Type;
	AppliedTune = FString::Printf(TEXT("%g %g %g %g %g %g"), GGunPitch, GGunYaw, GGunRoll, GGunX, GGunY, GGunZ);
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(Type);

	if (!bGunBoneHidden)
	{
		bGunBoneHidden = true;
		// The hero: his own skeleton and animations, whatever the player Blueprint holds.
		if (USkeletalMesh* Hero = LoadCached<USkeletalMesh>(TEXT("/Game/Arena/Characters/Drogunz/SK_Drogunz.SK_Drogunz")))
		{
			Skel->EmptyOverrideMaterials();
			Skel->SetSkeletalMesh(Hero);
			Skel->SetAnimInstanceClass(UDrogHeroAnim::StaticClass());
			Skel->SetRelativeScale3D(FVector(1.02f)); // as tall as the hero before him
		}
	}
	UDrogHeroAnim* Anim = HeroAnim();
	if (Anim) Anim->SetWeapon(Type);
	else
	{
		// The Revenant's own gun: its material slots get an invisible material. (Hiding the bone would
		// scale weapon_l to zero, and the new model rides on that bone.)
		if (UMaterialInterface* Invisible = LoadCached<UMaterialInterface>(TEXT("/Game/Arena/FX/M_Invisible.M_Invisible")))
		{
			const TArray<FName> SlotNames = Skel->GetMaterialSlotNames();
			for (int32 i = 0; i < SlotNames.Num(); ++i)
			{
				const FString N = SlotNames[i].ToString();
				if (N.Contains(TEXT("Weapon")) || N.Contains(TEXT("GlowGun"))) Skel->SetMaterial(i, Invisible);
			}
		}
	}
	const FName HandBone = Anim ? FName(TEXT("weapon_r")) : FName(TEXT("hand_r"));

	if (!GunMesh)
	{
		GunMesh = NewObject<UStaticMeshComponent>(Char, TEXT("DrogunzWeaponModel"));
		GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GunMesh->SetGenerateOverlapEvents(false);
		GunMesh->SetCanEverAffectNavigation(false);
		GunMesh->CastShadow = true;
		GunMesh->SetupAttachment(Skel, HandBone);
		GunMesh->RegisterComponent();
	}

	if (!HeroBody && !Anim)
	{
		HeroBody = NewObject<UArenaHeroBody>(Char, TEXT("DrogunzHeroBody"));
		HeroBody->SetupAttachment(Skel);
		HeroBody->RegisterComponent();
		HeroBody->Setup(Skel);
	}

	UStaticMesh* SM = LoadCached<UStaticMesh>(V.Mesh);
	GunMesh->SetStaticMesh(SM);
	GunMesh->EmptyOverrideMaterials();
	GunMesh->SetVisibility(SM != nullptr, true);

	// The new hero carries gun and magazine on their own bones, the fists wear gloves.
	if (Anim)
	{
		if (!MagMesh)
		{
			MagMesh = NewObject<UStaticMeshComponent>(Char, TEXT("DrogunzMagazine"));
			MagMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			MagMesh->SetGenerateOverlapEvents(false);
			MagMesh->SetCanEverAffectNavigation(false);
			MagMesh->CastShadow = false;
			MagMesh->SetupAttachment(Skel, TEXT("weapon_mag"));
			MagMesh->RegisterComponent();
		}
		UStaticMesh* Mag = LoadCached<UStaticMesh>(V.Mag);
		MagMesh->SetStaticMesh(Mag);
		MagMesh->SetVisibility(Mag != nullptr);
		const bool bGloves = Type == EArenaWeapon::Gloves;
		if (bGloves && !GloveMesh)
		{
			if (USkeletalMesh* G = LoadCached<USkeletalMesh>(TEXT("/Game/Arena/Characters/Drogunz/SK_DrogunzGloves.SK_DrogunzGloves")))
			{
				GloveMesh = NewObject<USkeletalMeshComponent>(Char, TEXT("DrogunzGloves"));
				GloveMesh->SetSkeletalMesh(G);
				GloveMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				GloveMesh->SetupAttachment(Skel);
				GloveMesh->RegisterComponent();
				GloveMesh->SetLeaderPoseComponent(Skel); // no animation of its own to pay for
			}
		}
		if (GloveMesh) GloveMesh->SetVisibility(bGloves);
		if (Skel->GetNumMaterials() > 1)
		{
			// Slot 1 is the bare hands.
			UMaterialInterface* Skin = Skel->GetSkeletalMeshAsset()->GetMaterials()[1].MaterialInterface;
			UMaterialInterface* Invisible = LoadCached<UMaterialInterface>(TEXT("/Game/Arena/FX/M_Invisible.M_Invisible"));
			Skel->SetMaterial(1, bGloves && Invisible ? Invisible : Skin);
		}
		if (SM)
		{
			GunTipLocal = FVector(0.f, V.Tip.X, V.Tip.Y);
			GunMesh->AttachToComponent(Skel, FAttachmentTransformRules::KeepRelativeTransform, HandBone);
			GunMesh->SetRelativeTransform(FTransform::Identity);
		}
	}
	if (SM && !Anim)
	{
		// The handle sits in the palm of hand_r: barrel along the hand, top towards the index finger.
		const UArenaHeroBody::FHand HandBasis = UArenaHeroBody::HandBasis(Skel, TEXT("r"));
		const FQuat Align = HandBasis.GunRot * FRotator(GGunPitch, GGunYaw, GGunRoll).Quaternion(); // model +Y = barrel, +Z = up
		const float CompScale = FMath::Max(0.01f, Skel->GetComponentScale().X);
		const float Scale = V.Length / FMath::Max(1.f, SM->GetBoundingBox().GetSize().Y) / CompScale;
		GunTipLocal = FVector(0.f, V.Tip.X, V.Tip.Y);
		const FVector GripLocal(0.f, V.Grip.X, V.Grip.Y);
		const FVector Offset = HandBasis.Palm - Align.RotateVector(GripLocal * Scale) + FVector(GGunX, GGunY, GGunZ);
		GunMesh->AttachToComponent(Skel, FAttachmentTransformRules::KeepRelativeTransform, HandBone);
		GunMesh->SetRelativeTransform(FTransform(Align, Offset, FVector(Scale)));
		// Where the palm goes, from the middle of the shoulders (ahead, right, up), in skeleton units.
		const float Rear = (V.Grip.X - SM->GetBoundingBox().Min.Y) * Scale; // how far the model reaches back behind the grip
		const float AxisUp = (V.Tip.Y - V.Grip.Y) * Scale;
		FVector Hold;
		if (!V.bTwoHanded) Hold = FVector(58.f, 8.f, -6.f);
		else if (V.bShoulder) Hold = FVector(7.f + Rear, 10.f, -4.f - AxisUp);
		else if (Type == EArenaWeapon::Rocket) Hold = FVector(26.f, V.Side, V.Raise); // the tube lies on the shoulder
		else Hold = FVector(V.Side > 15.f ? 34.f : FMath::Clamp(27.f + Rear, 34.f, 46.f), V.Side, V.Raise);
		if (HeroBody) HeroBody->SetGrip(GunMesh, V.bTwoHanded, V.bShoulder, (FVector(0.f, V.Fore.X, V.Fore.Y) - GripLocal) * Scale, Hold);
	}
	else if (HeroBody) HeroBody->SetGrip(nullptr, false, false, FVector::ZeroVector, FVector::ZeroVector);
	if (SM)
	{

		// Stylized look: a glowing rim in the weapon's colour (overlay material, fresnel), so every
		// gun reads clearly against the dark floor and matches its shots.
		GunMesh->SetOverlayMaterial(nullptr);
		UMaterialInterface* GlowBase = LoadCached<UMaterialInterface>(TEXT("/Game/Arena/FX/M_WeaponGlow.M_WeaponGlow"));
		if (GlowBase)
		{
			UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(GlowBase, GunMesh);
			const FLinearColor C = StatsOf(Type).Color;
			Glow->SetVectorParameterValue(TEXT("Color"), C);
			if (Anim) // detailed models: a faint rim, or the outline swallows them
			{
				for (const TCHAR* P : { TEXT("Intensity"), TEXT("Base") })
				{
					float Was = 0.f;
					if (GlowBase->GetScalarParameterValue(FName(P), Was)) Glow->SetScalarParameterValue(P, Was * 0.14f);
				}
			}
			// Strength (Intensity, Base) comes from M_WeaponGlow's defaults so it can be tuned in the editor.
			GunMesh->SetOverlayMaterial(Glow);
		}
	}

	// Energy fists (Melee Gloves): an aura on each hand.
	for (int32 H = 0; H < 2; ++H)
	{
		if (FistAura[H])
		{
			FistAura[H]->DestroyComponent();
			FistAura[H] = nullptr;
		}
	}
	if (Type == EArenaWeapon::Gloves)
	{
		if (UNiagaraSystem* Sys = LoadCached<UNiagaraSystem>(V.Muzzle))
		{
			const FName Hands[2] = { TEXT("hand_l"), TEXT("hand_r") };
			for (int32 H = 0; H < 2; ++H)
			{
				FistAura[H] = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Skel, Hands[H], FVector::ZeroVector, FRotator::ZeroRotator,
					FVector(V.MuzzleScale), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None);
			}
		}
	}
}

UDrogHeroAnim* UArenaWeaponComponent::HeroAnim() const
{
	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	return Char && Char->GetMesh() ? Cast<UDrogHeroAnim>(Char->GetMesh()->GetAnimInstance()) : nullptr;
}

FVector UArenaWeaponComponent::GunTip() const
{
	if (GunMesh && GunMesh->IsVisible() && GunMesh->GetStaticMesh())
	{
		return GunMesh->GetComponentTransform().TransformPosition(GunTipLocal);
	}
	if (Active().Type == EArenaWeapon::Gloves)
	{
		if (const ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			return Char->GetMesh()->GetSocketLocation(TEXT("hand_r"));
		}
	}
	const AActor* O = GetOwner();
	return O ? O->GetActorLocation() + AimDir * 75.f : FVector::ZeroVector;
}

// ============================================================================ animation
void UArenaWeaponComponent::PlayAnim(const TCHAR* Path, float Rate, float BlendIn)
{
	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Char && Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequenceBase* Seq = LoadCached<UAnimSequenceBase>(Path);
	if (!Anim || !Seq) return;
	Anim->PlaySlotAnimationAsDynamicMontage(Seq, UpperBodySlot, BlendIn, 0.15f, Rate, 1, -1.f, 0.f);
}

// ============================================================================ effects
UNiagaraComponent* UArenaWeaponComponent::SpawnFX(const TCHAR* Path, const FVector& Where, const FRotator& Rot, float Scale,
	const FLinearColor* Color)
{
	UNiagaraSystem* Sys = LoadCached<UNiagaraSystem>(Path);
	if (!Sys || !GetWorld()) return nullptr;
	// Several pack effects loop forever (the laser-pack hits, fire loops), so every one-shot effect gets a
	// hard lifetime and is destroyed when it runs out. A cap keeps fast weapons from flooding the screen:
	// when it is reached the oldest effect goes first.
	static constexpr int32 MaxLiveFX = 90;
	while (TimedFX.Num() >= MaxLiveFX)
	{
		if (TimedFX[0]) TimedFX[0]->DestroyComponent();
		TimedFX.RemoveAt(0);
		TimedFXEnd.RemoveAt(0);
	}
	UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, Where, Rot, FVector(Scale), true, true,
		ENCPoolMethod::None);
	if (!C) return nullptr;
	if (Color) ColorFX(C, *Color);
	const FString P(Path);
	const bool bBig = P.Contains(TEXT("EXP")) || P.Contains(TEXT("Explosion")) || P.Contains(TEXT("Shockwave"));
	const bool bSmoke = P.Contains(TEXT("Smoke")) || P.Contains(TEXT("Sonicboom"));
	TimedFX.Add(C);
	TimedFXEnd.Add(Now() + (bBig ? 2.2f : bSmoke ? 1.2f : 0.45f));
	return C;
}

void UArenaWeaponComponent::ShotFX(EArenaWeapon Type, const FLinearColor& Color, float Scale)
{
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(Type);
	const FVector Tip = GunTip();
	const FRotator Rot = AimDir.Rotation();
	const FLinearColor C = Glow(Color);
	if (Type == EArenaWeapon::Flamethrower)
	{
		FlameUntil = FMath::Max(FlameUntil, Now() + 0.2f);
	}
	else if (Type != EArenaWeapon::Gloves)
	{
		SpawnFX(V.Muzzle, Tip, Rot, V.MuzzleScale * Scale, V.bMuzzleColor ? &C : nullptr);
		SpawnFX(V.Smoke, Tip, Rot, V.MuzzleScale * 0.8f * Scale);
	}
	// Fast weapons re-trigger the recoil at most ~8 times a second so it reads as a kick, not a freeze.
	if (HeroBody) HeroBody->Kick(V.Kick);
	UDrogHeroAnim* Anim = HeroAnim();
	if (Anim && Type != EArenaWeapon::Gloves) Anim->Kick();
	const float T = Now();
	// Guns kick through UArenaHeroBody; the Revenant's gunslinger animations are only for the fists.
	if (!Anim && Type == EArenaWeapon::Gloves && V.FireAnim && T - LastFireAnim > 0.12f)
	{
		LastFireAnim = T;
		PlayAnim(V.FireAnim, V.AnimRate, 0.04f);
	}
}

void UArenaWeaponComponent::BeamFX(EArenaWeapon Type, const FVector& Start, const FVector& End, const FLinearColor& Color, float Width, float Life)
{
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(Type);
	const float W = FMath::Max(0.05f, V.BeamWidth * Width);
	const FLinearColor C = Glow(Color);
	UNiagaraComponent* Beam = SpawnFX(V.Beam, Start, FRotator::ZeroRotator, W, &C);
	if (!Beam) return;
	Beam->SetVariableVec3(TEXT("LaserEnd"), (End - Start) / W);
	TimedFXEnd.Last() = Now() + Life; // SpawnFX already tracks it
}

void UArenaWeaponComponent::KickHero()
{
	if (UDrogHeroAnim* Anim = HeroAnim()) Anim->Kick();
}

void UArenaWeaponComponent::ExplosionFX(EArenaWeapon Type, const FVector& Center, float Radius, const FLinearColor& Color)
{
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(Type);
	const FArenaWeaponVisual& Fallback = ArenaWeaponVisuals::Get(EArenaWeapon::GrenadeLauncher);
	const TCHAR* Path = V.Explosion ? V.Explosion : Fallback.Explosion;
	const float Base = V.Explosion ? V.ExplosionScale : Fallback.ExplosionScale;
	const FLinearColor C = Glow(Color);
	SpawnFX(Path, Center, FRotator::ZeroRotator, Base * FMath::Clamp(Radius / 250.f, 0.4f, 2.5f), V.bExplosionColor ? &C : nullptr);
}

void UArenaWeaponComponent::AttachTrail(AArenaProjectile* Projectile, EArenaWeapon Type, const FLinearColor& Color, float Scale)
{
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(Type);
	UNiagaraSystem* Sys = LoadCached<UNiagaraSystem>(V.Trail);
	if (!Projectile || !Sys) return;
	UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Projectile->GetRootComponent(), NAME_None, FVector::ZeroVector,
		FRotator::ZeroRotator, FVector(V.TrailScale * Scale), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
	if (C && V.bTrailColor) ColorFX(C, Glow(Color));
}

void UArenaWeaponComponent::SetFlame(bool bOn, float Dt)
{
	if (!Flame)
	{
		if (!bOn || !GetWorld()) return;
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Flame = GetWorld()->SpawnActor<AArenaFlame>(AArenaFlame::StaticClass(), FTransform(GunTip()), P);
		if (!Flame) return;
	}
	const FArenaWeaponStats St = StatsOf(EArenaWeapon::Flamethrower);
	const FVector Tip = GunTip();
	// The damage cone starts at the hero, the fire at the nozzle.
	Flame->Feed(Dt, bOn, Tip, AimDir, FMath::Max(150.f, St.Range - FVector::Dist2D(Tip, GetOwner()->GetActorLocation())), St.Spread);
}

// ============================================================================ per frame
void UArenaWeaponComponent::TickVisuals(float Dt)
{
	const FArenaSlot& S = Active();
	const FString Tune = FString::Printf(TEXT("%g %g %g %g %g %g"), GGunPitch, GGunYaw, GGunRoll, GGunX, GGunY, GGunZ);
	if (S.bValid && (S.Type != ShownWeapon || Tune != AppliedTune))
	{
		RefreshWeaponModel();
	}
	if (!Wardrobe)
	{
		ACharacter* Char = Cast<ACharacter>(GetOwner());
		if (Char && Char->GetMesh() && Char->GetMesh()->GetSkeletalMeshAsset())
		{
			Wardrobe = NewObject<UArenaWardrobe>(Char, TEXT("DrogunzWardrobe"));
			Wardrobe->SetupAttachment(Char->GetMesh());
			Wardrobe->RegisterComponent();
			Wardrobe->Setup(Char->GetMesh());
		}
	}
	else if (S.bValid) Wardrobe->ShowGun(S.Type, GunMesh);
	if (UDrogHeroAnim* Anim = HeroAnim())
	{
		Anim->bDead = IsPlayerDead();
		const bool bRound = StatsOf(S.Type).Reload == EArenaReloadStyle::PerRound;
		Anim->SetReload(S.bValid && S.bReloading && !IsPlayerDead(), (Now() - S.ReloadStart) / FMath::Max(0.05f, S.ReloadEnd - S.ReloadStart), bRound);
		const float HP = GetHealthNow();
		if (SeenHealth >= 0.f && HP < SeenHealth - 1.f) Anim->Hit();
		SeenHealth = HP;
	}
	if (HeroBody) { HeroBody->bRelaxed = IsPlayerDead(); HeroBody->Aim = AimDir; }
	const float T = Now();
	SetFlame(!IsPlayerDead() && S.Type == EArenaWeapon::Flamethrower && T < FlameUntil, Dt);

	if (BeamFrame + 1 < GFrameCounter)
	{
		for (TObjectPtr<AArenaFX>& Beam : LaserBeams) if (Beam && !Beam->IsHidden()) Beam->SetActorHiddenInGame(true);
	}
	for (int32 i = TimedFX.Num() - 1; i >= 0; --i)
	{
		if (!TimedFX[i] || T >= TimedFXEnd[i])
		{
			if (TimedFX[i]) TimedFX[i]->DestroyComponent();
			TimedFX.RemoveAt(i);
			TimedFXEnd.RemoveAt(i);
		}
	}

	// Burning enemies carry a small fire while their burn lasts.
	const FArenaWeaponVisual& Fire = ArenaWeaponVisuals::Get(EArenaWeapon::Flamethrower);
	for (const auto& Pair : Burns)
	{
		AActor* A = Pair.Key.Get();
		if (!A || A->IsActorBeingDestroyed() || BurnFX.Contains(Pair.Key)) continue;
		if (UNiagaraSystem* Sys = LoadCached<UNiagaraSystem>(Fire.Impact))
		{
			UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, A->GetRootComponent(), NAME_None, FVector(0, 0, -20.f),
				FRotator::ZeroRotator, FVector(Fire.ImpactScale), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
			BurnFX.Add(Pair.Key, C);
		}
	}
	for (auto It = BurnFX.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !Burns.Contains(It.Key()))
		{
			if (UNiagaraComponent* C = It.Value().Get()) C->DestroyComponent();
			It.RemoveCurrent();
		}
	}
}

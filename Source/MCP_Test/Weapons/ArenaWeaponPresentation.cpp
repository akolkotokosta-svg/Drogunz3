// Stage 5 graphics: how each weapon looks in the hand, how the hero moves when firing, and the
// Niagara effects of shots, beams, projectiles, impacts and explosions. Gameplay stays in
// ArenaWeaponComponent.cpp; this file only presents it. The look of each weapon is a row in
// ArenaWeaponVisuals.cpp.
//
// The model sits where the Revenant's own gun was: the hero's built-in gun (bone weapon_l and its
// children) is hidden, and the static mesh is attached to weapon_l's parent (hand_l) with weapon_l's
// reference-pose offset, turned so the model's barrel (+Y) points along the old gun's barrel bone.
// Drogunz.GunPitch/Yaw/Roll and Drogunz.GunX/Y/Z nudge that grip live for tuning.

#include "ArenaWeaponComponent.h"
#include "ArenaWeaponData.h"
#include "ArenaWeaponVisuals.h"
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

	const FName GunBone(TEXT("weapon_l"));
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

	/** Component-space reference pose of a bone. */
	FTransform RefPoseCS(const FReferenceSkeleton& Ref, int32 Index)
	{
		FTransform T = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			T = T * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
		}
		return T;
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

	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 GunIdx = Ref.FindBoneIndex(GunBone);
	if (GunIdx == INDEX_NONE)
	{
		UE_LOG(LogArenaWeapons, Warning, TEXT("Weapon visuals: the hero has no %s bone; weapon models are off."), *GunBone.ToString());
		return;
	}
	if (!bGunBoneHidden)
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
		bGunBoneHidden = true;
	}
	// Paragon animations carry weapon_l into the hand, so the model rides on that bone.
	const FName HandBone = GunBone;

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

	UStaticMesh* SM = LoadCached<UStaticMesh>(V.Mesh);
	GunMesh->SetStaticMesh(SM);
	GunMesh->EmptyOverrideMaterials();
	// The two realistic Fab models (RPG7, flamethrower) come with untextured materials, so they get the
	// stylized two-tone paint in the weapon's colour and match the retro blasters. The RPG7 file also
	// holds a loose spare rocket on its own slot, which is hidden.
	if (SM && (Type == EArenaWeapon::Rocket || Type == EArenaWeapon::Flamethrower))
	{
		UMaterialInterface* BodyBase = LoadCached<UMaterialInterface>(TEXT("/Game/Arena/FX/M_WeaponBody.M_WeaponBody"));
		UMaterialInterface* Invisible = LoadCached<UMaterialInterface>(TEXT("/Game/Arena/FX/M_Invisible.M_Invisible"));
		UMaterialInstanceDynamic* Body = BodyBase ? UMaterialInstanceDynamic::Create(BodyBase, GunMesh) : nullptr;
		if (Body) Body->SetVectorParameterValue(TEXT("Color"), StatsOf(Type).Color);
		const TArray<FName> ModelSlots = GunMesh->GetMaterialSlotNames();
		for (int32 i = 0; i < ModelSlots.Num(); ++i)
		{
			const bool bSpareRocket = ModelSlots[i].ToString().Contains(TEXT("Rocket"));
			if (bSpareRocket && Invisible) GunMesh->SetMaterial(i, Invisible);
			else if (Body) GunMesh->SetMaterial(i, Body);
		}
	}
	GunMesh->SetVisibility(SM != nullptr, true);

	if (SM)
	{
		// Old gun: barrel direction and "down" (towards the trigger) in weapon_l space.
		const FTransform GunCS = RefPoseCS(Ref, GunIdx);
		FVector Barrel = FVector::ForwardVector;
		const int32 BarrelIdx = Ref.FindBoneIndex(TEXT("gun_barrel"));
		if (BarrelIdx != INDEX_NONE)
		{
			Barrel = GunCS.InverseTransformPositionNoScale(RefPoseCS(Ref, BarrelIdx).GetLocation()).GetSafeNormal();
			if (Barrel.IsNearlyZero()) Barrel = FVector::ForwardVector;
		}
		FVector Up = FVector::UpVector;
		const int32 TriggerIdx = Ref.FindBoneIndex(TEXT("gun_trigger"));
		if (TriggerIdx != INDEX_NONE)
		{
			const FVector Trig = GunCS.InverseTransformPositionNoScale(RefPoseCS(Ref, TriggerIdx).GetLocation());
			const FVector Down = (Trig - Barrel * FVector::DotProduct(Trig, Barrel)).GetSafeNormal();
			// The trigger bone sits on the side the gun's top faces (checked in Play: the other way was upside down).
			if (!Down.IsNearlyZero()) Up = Down;
		}
		if (FMath::Abs(FVector::DotProduct(Up, Barrel)) > 0.95f) Up = FVector::CrossProduct(Barrel, FVector::RightVector).GetSafeNormal();

		FQuat Align = FRotationMatrix::MakeFromYZ(Barrel, Up).ToQuat(); // model +Y = barrel, model +Z = up
		const bool bBackwards = Type == EArenaWeapon::Flamethrower;      // this model's nozzle points along -Y
		if (bBackwards) Align = Align * FQuat(FVector::UpVector, PI);
		Align = Align * FRotator(GGunPitch, GGunYaw, GGunRoll).Quaternion();

		const FBox Box = SM->GetBoundingBox();
		const float CompScale = FMath::Max(0.01f, Skel->GetComponentScale().X);
		// 30 % over life size so the model reads from the top-down camera.
		const float Scale = 1.3f * V.Length / FMath::Max(1.f, Box.GetSize().Y) / CompScale;
		const FVector Center = Box.GetCenter();
		GunTipLocal = FVector(Center.X, bBackwards ? Box.Min.Y : Box.Max.Y, Center.Z + Box.GetExtent().Z * 0.25f);

		// The flamethrower model's pivot sits ahead of its grip: pull it back into the hand.
		const FVector GripShift = bBackwards ? -Barrel * (22.f / CompScale) : FVector::ZeroVector;
		const FTransform ModelInGun(Align, FVector(GGunX, GGunY, GGunZ) + GripShift, FVector(Scale));
		GunMesh->AttachToComponent(Skel, FAttachmentTransformRules::KeepRelativeTransform, HandBone);
		GunMesh->SetRelativeTransform(ModelInGun);

		// Stylized look: a glowing rim in the weapon's colour (overlay material, fresnel), so every
		// gun reads clearly against the dark floor and matches its shots.
		// (Not on the RPG7: the overlay would also outline its hidden spare rocket.)
		GunMesh->SetOverlayMaterial(nullptr);
		UMaterialInterface* GlowBase = Type == EArenaWeapon::Rocket ? nullptr
			: LoadCached<UMaterialInterface>(TEXT("/Game/Arena/FX/M_WeaponGlow.M_WeaponGlow"));
		if (GlowBase)
		{
			UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(GlowBase, GunMesh);
			const FLinearColor C = StatsOf(Type).Color;
			Glow->SetVectorParameterValue(TEXT("Color"), C);
			// Strength (Intensity, Base) comes from M_WeaponGlow's defaults so it can be tuned in the editor.
			GunMesh->SetOverlayMaterial(Glow);
		}
		UE_LOG(LogArenaWeapons, Log, TEXT("Weapon model %s: scale %.3f barrel %s up %s"),
			*SM->GetName(), Scale, *Barrel.ToCompactString(), *Up.ToCompactString());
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

	// Flamethrower: one persistent fire stream at the nozzle, switched on while firing.
	if (FlameStream)
	{
		FlameStream->DestroyComponent();
		FlameStream = nullptr;
	}
	if (Type == EArenaWeapon::Flamethrower && SM)
	{
		if (UNiagaraSystem* Sys = LoadCached<UNiagaraSystem>(V.Muzzle))
		{
			FlameStream = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, GunMesh, NAME_None, GunTipLocal, FRotator::ZeroRotator,
				FVector(1.f), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None, false);
			if (FlameStream)
			{
				// World-aligned, fixed size: the Direction parameter is then the aim direction whatever the system's space.
				FlameStream->SetUsingAbsoluteRotation(true);
				FlameStream->SetUsingAbsoluteScale(true);
				FlameStream->SetWorldRotation(FRotator::ZeroRotator);
				FlameStream->SetWorldScale3D(FVector(V.MuzzleScale));
				FlameStream->Deactivate();
			}
		}
	}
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
	const float T = Now();
	if (V.FireAnim && T - LastFireAnim > 0.12f)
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

bool UArenaWeaponComponent::LaserFX(int32 Index, bool bOn, const FVector& Start, const FVector& End, const FLinearColor& Color)
{
	if (Index < 0 || Index >= 3) return false;
	TObjectPtr<UNiagaraComponent>& L = LaserNS[Index];
	if (!bOn)
	{
		if (L && L->IsActive()) L->Deactivate();
		return false;
	}
	const FArenaWeaponVisual& V = ArenaWeaponVisuals::Get(EArenaWeapon::Laser);
	if (!L)
	{
		UNiagaraSystem* Sys = LoadCached<UNiagaraSystem>(V.Beam);
		if (!Sys) return false;
		L = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, Start, FRotator::ZeroRotator, FVector(V.BeamWidth), false, true,
			ENCPoolMethod::None);
		if (!L) return false;
	}
	const float W = FMath::Max(0.05f, V.BeamWidth);
	L->SetWorldLocation(Start);
	L->SetVariableVec3(TEXT("LaserEnd"), (End - Start) / W);
	ColorFX(L, Glow(Color));
	if (!L->IsActive()) L->Activate(true);
	LaserSeen[Index] = Now();
	return true;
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

void UArenaWeaponComponent::SetFlame(bool bOn)
{
	if (!FlameStream) return;
	if (bOn)
	{
		FlameStream->SetVariableVec3(TEXT("Direction"), AimDir + FVector(0.f, 0.f, 0.12f));
		if (!FlameStream->IsActive()) FlameStream->Activate(true);
	}
	else if (FlameStream->IsActive())
	{
		FlameStream->Deactivate();
	}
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
	const float T = Now();
	SetFlame(!IsPlayerDead() && S.Type == EArenaWeapon::Flamethrower && T < FlameUntil);

	for (int32 i = 0; i < 3; ++i)
	{
		if (LaserNS[i] && T - LaserSeen[i] > 0.05f) LaserFX(i, false, FVector::ZeroVector, FVector::ZeroVector, FLinearColor::White);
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

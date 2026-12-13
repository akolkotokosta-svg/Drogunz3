#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ArenaWeaponTypes.h"
#include "DrogHeroAnim.generated.h"

class UAnimSequence;

/** What the worker thread needs to build one pose. */
struct FDrogHeroPose
{
	struct FClip
	{
		const UAnimSequence* Seq = nullptr;
		float Time = 0.f, Weight = 0.f;
		bool bLoop = false;
	};
	FClip Idle;         // the weapon's stance, whole body
	FClip Over[3];      // equip, fire, reload on top of it
	FClip Move[5];      // run forward, right, back, left, dash: legs and hips
	FClip Hit;          // added to the spine
	FClip Full;         // death: everything
	float MoveAlpha = 0.f;
	float HipYaw = 0.f; // degrees, the chest stays on the aim
};

USTRUCT()
struct FDrogHeroAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FDrogHeroAnimProxy() {}
	FDrogHeroAnimProxy(UAnimInstance* In) : FAnimInstanceProxy(In) {}
	virtual bool Evaluate(FPoseContext& Output) override;
	FDrogHeroPose S;
};

/**
 * The hero's animation, without an Animation Blueprint: weapon stance with equip / fire / reload on the upper
 * body, run cycles on the legs, hits and death. The pose is blended on a worker thread. Clips are loaded for
 * the weapons that are picked up, not all 72 at once.
 */
UCLASS(Transient, NotBlueprintable)
class UDrogHeroAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float Dt) override;

	void SetWeapon(EArenaWeapon Type);
	/** A shot (or a running beam). Slam: the gloves' ground slam. */
	void Kick(bool bSlam = false);
	/** Alpha 0..1 through the reload (of one round, for weapons loaded round by round). */
	void SetReload(bool bOn, float Alpha, bool bPerRound);
	void Hit() { HitTime = 0.f; }
	bool bDead = false;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FDrogHeroAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* P) override { delete static_cast<FDrogHeroAnimProxy*>(P); }

private:
	UAnimSequence* Clip(const FString& Name);
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UAnimSequence>> Clips;

	FDrogHeroPose S;
	EArenaWeapon Weapon = EArenaWeapon::Count;
	bool bLoopFire = false, bReload = false, bPunchLeft = false, bReady = false, bStepping = false;
	float IdleTime = 0.f, EquipTime = 99.f, FireTime = 99.f, SinceKick = 99.f, ReloadAlpha = 0.f, HitTime = 99.f, DeadTime = 0.f, DashTime = 99.f;
	float Phase = 0.f, HipYaw = 0.f, LastYaw = 0.f, MoveAlpha = 0.f;
	float MoveW[4] = { 1.f, 0.f, 0.f, 0.f };
	int32 MoveDir = 0;
};

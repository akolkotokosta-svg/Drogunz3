#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "GameFramework/Actor.h"
#include "ArenaMonster.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UArenaWeaponComponent;

/** What is being done to an enemy right now. */
struct FArenaStatus
{
	bool bSlowed = false, bFrozen = false, bBurning = false, bBleeding = false, bMarked = false, bShocked = false;
	float FrozenLeft = 0.f;
};

USTRUCT()
struct FArenaMonsterProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FArenaMonsterProxy() {}
	FArenaMonsterProxy(UAnimInstance* In) : FAnimInstanceProxy(In) {}
	virtual bool Evaluate(FPoseContext& Output) override;
	struct FBone { FQuat Turn = FQuat::Identity, Rest = FQuat::Identity, RestParent = FQuat::Identity; FVector Move = FVector::ZeroVector; float ParentScale = 1.f, Scale = 1.f; };
	TArray<FBone> Bones; // by reference skeleton index
};

/** Poses a monster from code: turns and moves bones, given in the body's own axes (X forward, Y right, Z up), on top of the sculpted pose. */
UCLASS(Transient, NotBlueprintable)
class UArenaMonsterAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float Dt) override;
	void Clear();
	/** Pitch + = nose up (a hanging leg swings forward), Yaw + = right, Roll + = right side down. Adds up. */
	void Turn(FName Bone, float Pitch, float Yaw = 0.f, float Roll = 0.f);
	void Move(FName Bone, const FVector& By);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FArenaMonsterProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* P) override { delete static_cast<FArenaMonsterProxy*>(P); }

private:
	TArray<FArenaMonsterProxy::FBone> Bones;
	TMap<FName, int32> Names;
};

enum class EArenaMonster : uint8 { Ripper, Skitter, Watcher, Juggernaut, Stalker, Warden };

/**
 * The body of an enemy. The Blueprint still runs the enemy (movement, attacks, damage); its own model is hidden and this one
 * follows it, animated in code from what the enemy is doing: walking, winding up, striking, being hit, slowed, frozen, burning...
 */
UCLASS()
class AArenaMonster : public AActor
{
	GENERATED_BODY()
public:
	AArenaMonster();
	static bool KindOf(const AActor* Enemy, EArenaMonster& Out);
	void Follow(APawn* InEnemy, EArenaMonster InKind, UArenaWeaponComponent* InWeapons);
	virtual void Tick(float Dt) override;

private:
	void Die();
	void TickDead(float Dt);
	void Pose();
	void PoseRipper();
	void PoseSkitter();
	void PoseWatcher();
	void PoseJuggernaut();
	void PoseStalker();
	void PoseWarden();
	void ShowStatus(const FArenaStatus& S, float Dt);
	void Puff(const FVector& At, const FVector& V, float Size, const FLinearColor& C, float Life);
	UStaticMeshComponent* Sign(int32 Kind, const FLinearColor& C, float Power);
	FVector Mid(float Up = 0.5f) const { return GetActorLocation() + FVector(0.f, 0.f, Height * Size * Up); }
	UArenaMonsterAnim* Anim() const;
	void T(FName B, float P, float Y = 0.f, float R = 0.f) { if (A) A->Turn(B, P, Y, R); }
	/** Both sides. Yaw and roll are given for the right side and mirrored. */
	void Both(const TCHAR* B, float P, float Y = 0.f, float R = 0.f);

	TWeakObjectPtr<APawn> Enemy;
	TWeakObjectPtr<UArenaWeaponComponent> Weapons;
	EArenaMonster Kind = EArenaMonster::Ripper;
	UArenaMonsterAnim* A = nullptr; // only valid while posing
	float Size = 1.f, Height = 170.f, Born = 0.f, DeadAt = -1.f, GroundZ = 0.f;
	float Clock = 0.f, Gait = 0.f, Run = 0.f, Speed = 0.f, Yaw = 0.f, Bank = 0.f, Seed = 0.f;
	float Wind = 0.f, Strike = 99.f, LastAttack = -1.f, LastHealth = -1.f, MaxHealth = 1.f, Charge = 0.f, Dazed = 0.f;
	float Event = 99.f, LastEvent = -1.f, Event2 = 99.f, LastEvent2 = -1.f; // shots, charges, the boss's attacks
	float Hit = 0.f, Frost = 0.f, Burn = 0.f, Shock = 0.f, PuffAt = 0.f, StepAt = 0.f;
	FVector HitDir = FVector::ForwardVector;
	bool bElite = false, bWasFrozen = false, bRage = false, bBurntDeath = false;
	int32 State = 0;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Mat;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ice;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> IceMat;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SlowRing;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> MarkRing;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> EliteRing;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lane;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stars;
};

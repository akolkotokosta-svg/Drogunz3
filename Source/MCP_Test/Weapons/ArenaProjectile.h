// Player weapon projectile. One class covers bullets, pellets, rockets, grenades and plasma orbs;
// the weapon component sets its behaviour flags right after spawning.
//
// Collision: the sphere only blocks WorldStatic (walls, cover, floor), like BP_Projectile.
// Enemies are found by a swept distance test against the weapon component's enemy list, so
// pierce works the same on every enemy type, whatever their collision profile.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArenaWeaponTypes.h"
#include "ArenaProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UArenaWeaponComponent;

UCLASS(NotBlueprintable)
class MCP_TEST_API AArenaProjectile : public AActor
{
	GENERATED_BODY()

public:
	AArenaProjectile();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Core;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Tracer;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> Movement;

	// ---- Set by the weapon component before Launch() ----
	TWeakObjectPtr<UArenaWeaponComponent> Weapon;
	EArenaWeapon WeaponType = EArenaWeapon::Pistol;
	float Damage = 10.f;
	bool bCrit = false;
	int32 PierceLeft = 0;
	int32 BouncesLeft = 0;
	float Radius = 0.f;         // > 0: explodes
	float Knockback = 1.f;
	float Fuse = 0.f;           // > 0: explodes after this many seconds (grenades)
	bool bDetonateOnEnemy = true;
	float PassDamageFraction = 0.f; // plasma: damage dealt to enemies it passes through
	bool bHoming = false;
	bool bSingularity = false;
	bool bSticky = false;       // grenades: stick to the first enemy, blow there
	float PullRadius = 480.f, PullStrength = 330.f;
	int32 ClusterCount = 0;     // bomblets / mini-rockets on explode
	float BurnDps = 0.f;
	float BurnTime = 0.f;
	float HitRadius = 14.f;
	FLinearColor Color = FLinearColor(0.3f, 0.85f, 1.f);

	void Launch(const FVector& Velocity, float Gravity, float Lifetime, float VisualScale);

	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity);

	UFUNCTION()
	void OnStop(const FHitResult& Hit);

	void HitEnemy(APawn* Enemy, const FVector& Where);
	void Finish(const FVector& Where, bool bExplode);
	void Explode(const FVector& Where);

	FVector LastLocation = FVector::ZeroVector;
	TSet<TWeakObjectPtr<AActor>> AlreadyHit;
	void Stick(APawn* Enemy);
	TWeakObjectPtr<APawn> StuckTo;
	FVector StuckOffset = FVector::ZeroVector;
	bool bStuck = false;
	float Age = 0.f;
	float Lifetime = 1.f;
	float PullTimer = 0.f;
	bool bFinished = false;
};

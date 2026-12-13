#include "ArenaProjectile.h"
#include "ArenaWeaponComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	template <typename T>
	T* LoadCached(TWeakObjectPtr<T>& Cache, const TCHAR* Path)
	{
		if (!Cache.IsValid())
		{
			Cache = LoadObject<T>(nullptr, Path);
		}
		return Cache.Get();
	}
}

AArenaProjectile::AArenaProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(10.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetGenerateOverlapEvents(false);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	Core->SetupAttachment(Collision);
	Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Core->SetGenerateOverlapEvents(false);
	Core->SetCastShadow(false);
	Core->SetCanEverAffectNavigation(false);

	Tracer = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tracer"));
	Tracer->SetupAttachment(Collision);
	Tracer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tracer->SetGenerateOverlapEvents(false);
	Tracer->SetCastShadow(false);
	Tracer->SetCanEverAffectNavigation(false);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 0.f;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bShouldBounce = false;
	Movement->Bounciness = 0.45f;
	Movement->Friction = 0.35f;
	Movement->bAutoActivate = true;
}

void AArenaProjectile::Launch(const FVector& Velocity, float Gravity, float InLifetime, float VisualScale)
{
	static TWeakObjectPtr<UStaticMesh> SphereCache;
	static TWeakObjectPtr<UStaticMesh> SheetCache;
	static TWeakObjectPtr<UMaterialInterface> EmissiveCache;
	static TWeakObjectPtr<UMaterialInterface> TracerCache;

	Lifetime = InLifetime;
	LastLocation = GetActorLocation();

	if (AActor* MyOwner = GetOwner())
	{
		Collision->IgnoreActorWhenMoving(MyOwner, true);
		// Sweep the first frame from the shooter's centre, so enemies inside the muzzle
		// offset (point blank) still get hit.
		const FVector O = MyOwner->GetActorLocation();
		if (FVector::Dist2D(O, LastLocation) < 150.f) // not for cluster bomblets spawned far away
		{
			LastLocation = FVector(O.X, O.Y, LastLocation.Z);
		}
	}

	// Visuals: emissive core + stretched tracer sheet, same look as BP_Projectile.
	const bool bOrb = Radius > 0.f || PassDamageFraction > 0.f;
	Core->SetStaticMesh(LoadCached(SphereCache, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Core->SetRelativeScale3D(WeaponType == EArenaWeapon::Rocket
		? FVector(0.2f, 0.05f, 0.05f) * VisualScale // a slim rocket, not a ball
		: FVector(0.12f * VisualScale));
	if (UMaterialInterface* Mat = LoadCached(EmissiveCache, TEXT("/Game/Arena/Materials/M_Emissive_Master.M_Emissive_Master")))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetVectorParameterValue(TEXT("Color"), bCrit ? FLinearColor(1.f, 0.85f, 0.2f) : Color);
		MID->SetScalarParameterValue(TEXT("Intensity"), bOrb ? 35.f : 25.f);
		Core->SetMaterial(0, MID);
	}
	const bool bShowTracer = Gravity <= 0.f && PassDamageFraction <= 0.f;
	Tracer->SetVisibility(bShowTracer);
	if (bShowTracer)
	{
		Tracer->SetStaticMesh(LoadCached(SheetCache, TEXT("/Game/Arena/FX/Fog/SM_FogSheet.SM_FogSheet")));
		const float Len = bCrit ? 1.8f : 1.1f;
		Tracer->SetRelativeLocation(FVector(-55.f * VisualScale * Len / 1.1f, 0.f, 0.f));
		Tracer->SetRelativeScale3D(FVector(Len * VisualScale, 0.1f * VisualScale, 1.f));
		if (UMaterialInterface* TMat = LoadCached(TracerCache, TEXT("/Game/Arena/FX/M_Tracer.M_Tracer")))
		{
			UMaterialInstanceDynamic* TMID = UMaterialInstanceDynamic::Create(TMat, this);
			const FLinearColor C = bCrit ? FLinearColor(1.f, 0.85f, 0.2f) : Color;
			TMID->SetVectorParameterValue(TEXT("TracerColor"), C * 4.f);
			Tracer->SetMaterial(0, TMID);
		}
	}

	Movement->ProjectileGravityScale = Gravity;
	Movement->bShouldBounce = BouncesLeft > 0 || Fuse > 0.f;
	Movement->Velocity = Velocity;
	Movement->InitialSpeed = Velocity.Size();
	Movement->OnProjectileBounce.AddDynamic(this, &AArenaProjectile::OnBounce);
	Movement->OnProjectileStop.AddDynamic(this, &AArenaProjectile::OnStop);
	if (bHoming)
	{
		Movement->bIsHomingProjectile = true;
		Movement->HomingAccelerationMagnitude = 7000.f;
		Movement->MaxSpeed = Velocity.Size();
	}
}

void AArenaProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFinished)
	{
		return;
	}
	Age += DeltaSeconds;
	if (bStuck)
	{
		APawn* E = StuckTo.Get();
		const bool bGone = !E || E->IsActorBeingDestroyed();
		if (!bGone) SetActorLocation(E->GetActorLocation() + StuckOffset);
		if (bGone || Age >= Fuse) Finish(GetActorLocation(), true);
		return;
	}
	const FVector Now = GetActorLocation();

	UArenaWeaponComponent* W = Weapon.Get();
	if (W)
	{
		// Swept 2D test from last frame's position to this one, so fast bullets can't skip enemies.
		const FVector A(LastLocation.X, LastLocation.Y, 0.f);
		const FVector B(Now.X, Now.Y, 0.f);
		for (const TWeakObjectPtr<APawn>& EnemyPtr : W->GetEnemies())
		{
			APawn* Enemy = EnemyPtr.Get();
			if (!Enemy || Enemy->IsActorBeingDestroyed() || AlreadyHit.Contains(Enemy))
			{
				continue;
			}
			const FVector E = Enemy->GetActorLocation();
			if (FMath::Abs(E.Z - Now.Z) > 260.f)
			{
				continue; // grenade high in its arc
			}
			const float Dist = FMath::PointDistToSegment(FVector(E.X, E.Y, 0.f), A, B);
			if (Dist <= UArenaWeaponComponent::EnemyRadius(Enemy) + HitRadius)
			{
				HitEnemy(Enemy, FVector(E.X, E.Y, Now.Z));
				if (bFinished)
				{
					return;
				}
			}
		}

		if (bHoming && !Movement->HomingTargetComponent.IsValid())
		{
			if (APawn* Target = W->FindNearestEnemy(Now, 900.f, &AlreadyHit))
			{
				Movement->HomingTargetComponent = Target->GetRootComponent();
			}
		}

		if (bSingularity)
		{
			PullTimer -= DeltaSeconds;
			if (PullTimer <= 0.f)
			{
				PullTimer = 0.1f;
				W->PullEnemies(Now, PullRadius, PullStrength);
			}
		}
	}
	LastLocation = Now;

	if (Fuse > 0.f && Age >= Fuse)
	{
		Finish(Now, true);
		return;
	}
	if (Age >= Lifetime)
	{
		Finish(Now, Radius > 0.f);
	}
}

void AArenaProjectile::HitEnemy(APawn* Enemy, const FVector& Where)
{
	AlreadyHit.Add(Enemy);
	UArenaWeaponComponent* W = Weapon.Get();
	if (!W)
	{
		return;
	}
	if (PassDamageFraction > 0.f)
	{
		// Plasma: scorch everything it passes through, explode later.
		W->DealHit(Enemy, Damage * PassDamageFraction, false, WeaponType, this, LastLocation, Knockback * 0.3f, BurnDps, BurnTime);
		return;
	}
	if (bSticky && Fuse > 0.f)
	{
		Stick(Enemy);
		return;
	}
	if (Radius > 0.f && bDetonateOnEnemy)
	{
		Finish(Where, true);
		return;
	}
	W->DealHit(Enemy, Damage, bCrit, WeaponType, this, LastLocation, Knockback, BurnDps, BurnTime);
	if (PierceLeft > 0)
	{
		--PierceLeft;
		return;
	}
	Finish(Where, false);
}

void AArenaProjectile::Stick(APawn* Enemy)
{
	bStuck = true;
	StuckTo = Enemy;
	StuckOffset = (GetActorLocation() - Enemy->GetActorLocation()).GetClampedToMaxSize(70.f);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Age = FMath::Max(Age, Fuse - 0.7f); // at most 0.7 s on the target
}

void AArenaProjectile::OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	if (bFinished)
	{
		return;
	}
	if (UArenaWeaponComponent* W = Weapon.Get())
	{
		W->SpawnImpact(Hit.ImpactPoint, Hit.ImpactNormal, 0.6f, WeaponType);
	}
	if (Fuse > 0.f)
	{
		return; // grenades bounce until the fuse runs out
	}
	--BouncesLeft;
	if (BouncesLeft < 0)
	{
		Finish(Hit.ImpactPoint + Hit.ImpactNormal * 10.f, Radius > 0.f);
	}
}

void AArenaProjectile::OnStop(const FHitResult& Hit)
{
	if (bFinished || Fuse > 0.f)
	{
		return;
	}
	Finish(Hit.ImpactPoint + Hit.ImpactNormal * 10.f, Radius > 0.f);
}

void AArenaProjectile::Finish(const FVector& Where, bool bExplode)
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	if (bExplode)
	{
		Explode(Where);
	}
	else if (UArenaWeaponComponent* W = Weapon.Get())
	{
		W->SpawnImpact(Where, -GetActorForwardVector(), 1.f, WeaponType);
	}
	Destroy();
}

void AArenaProjectile::Explode(const FVector& Where)
{
	UArenaWeaponComponent* W = Weapon.Get();
	if (!W)
	{
		return;
	}
	APawn* Target = bStuck ? StuckTo.Get() : nullptr;
	if (Target && !Target->IsActorBeingDestroyed())
	{
		// The target takes a direct hit on top of the blast, harder for every other grenade on it.
		int32 Others = 0;
		const bool bTogether = W->GigaTierNow(WeaponType) >= 5;
		for (TActorIterator<AArenaProjectile> It(GetWorld()); It; ++It)
		{
			if (*It == this || !It->bStuck || It->bFinished || It->StuckTo.Get() != Target) continue;
			++Others;
			if (bTogether) It->Age = It->Fuse;
		}
		const float Burst = (0.75f + 0.12f * FMath::Min(Others, 5)) * (bTogether ? 1.5f : 1.f);
		W->DealHit(Target, Damage * Burst, false, WeaponType, this, Where, 1.f, 0.f, 0.f);
	}
	// Grenades put their damage into the target they stick to; the crowd around it gets less than from an orb.
	W->Explode(Where, Radius, Damage * (bSticky ? 0.65f : 1.f), WeaponType, Knockback, Color, BurnDps, BurnTime);
	if (ClusterCount > 0)
	{
		W->SpawnCluster(WeaponType, Where, ClusterCount, Damage * (WeaponType == EArenaWeapon::GrenadeLauncher ? 0.06f : 0.18f), Radius * 0.55f, Color);
	}
}

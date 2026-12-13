#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "ArenaHeroBody.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * What the hero's animations don't provide: the second hand on two-handed weapons (arm IK after the
 * pose is final) and the long hair (Verlet chains drawn as tapered locks). Created by the weapon component.
 */
UCLASS()
class UArenaHeroBody : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UArenaHeroBody(const FObjectInitializer& Init);

	void Setup(USkeletalMeshComponent* InSkel);
	/** Lets go of the gun with the free hand (the hero is dead). */
	bool bRelaxed = false;
	/** How a gun sits in a hand, in that hand bone's space (from the reference pose). */
	struct FHand
	{
		FVector Fingers, IndexSide, PalmDir, Palm;
		FQuat GunRot; // model +Y along the fingers, +Z to the index side
	};
	static FHand HandBasis(const USkeletalMeshComponent* InSkel, const TCHAR* Side);

	/** Fore: from the grip to the free hand's hold, gun axes, skeleton units. Hold: palm from the middle of the shoulders (ahead, right, up). */
	void SetGrip(UStaticMeshComponent* InGun, bool bInTwoHanded, bool bInShoulder, const FVector& InFore, const FVector& InHold);
	void Kick(float Strength) { KickNow = FMath::Min(KickNow + Strength, FMath::Max(1.f, Strength)); }
	void Reload(float Seconds) { ReloadTime = ReloadLeft = FMath::Max(0.3f, Seconds); }

	/** Aim direction in the world (flat). */
	FVector Aim = FVector::ForwardVector;

	virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn) override;

private:
	struct FLock
	{
		FVector RootLocal;  // head-bone space
		FVector RestLocal;  // rest direction, head-bone space
		float SegLen = 5.f;
		float Radius = 2.f;
		FColor Color;
		TArray<FVector> P, Prev;
	};

	void SolveArm(const TCHAR* Side, const FVector& TargetCS, const FQuat* HandRotCS, float Alpha, const FVector& PoleCS);
	void ApplyLocomotion(float Dt);
	void RotateSubtree(const TCHAR* Bone, const FQuat& Q);
	void CurlFingers(const TCHAR* Side, float Curl, float Alpha);
	void ApplyGrip(float Dt);
	void BuildHair();
	void SimulateHair(float Dt);
	void DrawHair();

	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Skel;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Gun;
	FVector Fore = FVector::ZeroVector;
	FVector Hold = FVector::ZeroVector;
	float KickNow = 0.f, ReloadTime = 1.f, ReloadLeft = 0.f;
	bool bTwoHanded = false, bShoulder = false;
	float GripAlpha = 0.f;  // a gun is held
	float TwoAlpha = 0.f;   // ... with both hands
	float Draw = 0.f;       // 1 = just switched weapon, falls to 0

	// Legs and torso: idle and four jogs, played in step from one shared phase.
	UPROPERTY(Transient) TArray<TObjectPtr<class UAnimSequence>> Moves; // idle, forward, right, back, left
	float MoveW[4] = { 1.f, 0.f, 0.f, 0.f };
	int32 MoveDir = 0;
	float MoveAlpha = 0.f, Phase = 0.f, IdleTime = 0.f;
	float HipYaw = 0.f, LastYaw = 0.f;
	float BodyAlpha = 1.f;
	bool bStepping = false, bMoveReady = false;

	TArray<FLock> Locks;
	TArray<FVector> Verts, Normals;
	float Accum = 0.f;
	bool bHairReady = false;
};

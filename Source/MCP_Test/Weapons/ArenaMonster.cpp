#include "ArenaMonster.h"
#include "ArenaFX.h"
#include "ArenaWeaponComponent.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// ============================================================================ bones
bool FArenaMonsterProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& BC = Output.Pose.GetBoneContainer();
	for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
	{
		const int32 M = BC.MakeMeshPoseIndex(I).GetInt();
		if (!Bones.IsValidIndex(M)) continue;
		const FBone& B = Bones[M];
		FTransform& X = Output.Pose[I];
		X.SetRotation((X.GetRotation() * (B.Rest.Inverse() * B.Turn * B.Rest)).GetNormalized());
		X.AddToTranslation(B.RestParent.Inverse().RotateVector(B.Move) / B.ParentScale);
	}
	return true;
}

void UArenaMonsterAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Bones.Reset();
	Names.Reset();
	const USkeletalMeshComponent* C = GetSkelMeshComponent();
	const USkeletalMesh* SM = C ? C->GetSkeletalMeshAsset() : nullptr;
	if (!SM) return;
	const FReferenceSkeleton& Ref = SM->GetRefSkeleton();
	Bones.SetNum(Ref.GetNum());
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const int32 P = Ref.GetParentIndex(i);
		Bones[i].RestParent = P >= 0 ? Bones[P].Rest : FQuat::Identity;
		Bones[i].Rest = Bones[i].RestParent * Ref.GetRefBonePose()[i].GetRotation();
		Bones[i].ParentScale = P >= 0 ? Bones[P].Scale : 1.f; // the import leaves a factor of 100 on the first bone
		Bones[i].Scale = Bones[i].ParentScale * FMath::Max(0.0001f, (float)Ref.GetRefBonePose()[i].GetScale3D().X);
		Names.Add(Ref.GetBoneName(i), i);
	}
}

void UArenaMonsterAnim::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt);
	GetProxyOnGameThread<FArenaMonsterProxy>().Bones = Bones;
}

void UArenaMonsterAnim::Clear()
{
	for (FArenaMonsterProxy::FBone& B : Bones)
	{
		B.Turn = FQuat::Identity;
		B.Move = FVector::ZeroVector;
	}
}

void UArenaMonsterAnim::Turn(FName Bone, float Pitch, float Yaw, float Roll)
{
	if (const int32* i = Names.Find(Bone)) Bones[*i].Turn = FRotator(Pitch, Yaw, Roll).Quaternion() * Bones[*i].Turn;
}

void UArenaMonsterAnim::Move(FName Bone, const FVector& By)
{
	if (const int32* i = Names.Find(Bone)) Bones[*i].Move += By;
}

// ============================================================================ helpers
namespace
{
	float Num(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(P)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}
	bool Flag(const UObject* Obj, FName Name)
	{
		const FBoolProperty* B = Obj ? CastField<FBoolProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr;
		return B && B->GetPropertyValue_InContainer(Obj);
	}
	FVector Vec(const UObject* Obj, FName Name, const FVector& Default)
	{
		const FStructProperty* S = Obj ? CastField<FStructProperty>(Obj->GetClass()->FindPropertyByName(Name)) : nullptr;
		return S && S->Struct == TBaseStructure<FVector>::Get() ? *S->ContainerPtrToValuePtr<FVector>(Obj) : Default;
	}

	struct FLook { const TCHAR* Mesh; float Scale, Height, Stride, TurnSpeed; FLinearColor Flesh, Bone, Glow; };
	const FLook Looks[] = {
		{ TEXT("Ripper"),     0.92f, 165.f, 150.f, 9.f,  FLinearColor(0.17f, 0.016f, 0.012f), FLinearColor(0.25f, 0.21f, 0.16f), FLinearColor(1.f, 0.035f, 0.02f) },
		{ TEXT("Skitter"),    1.25f, 75.f,  110.f, 13.f, FLinearColor(0.05f, 0.035f, 0.02f),  FLinearColor(0.10f, 0.08f, 0.06f), FLinearColor(1.f, 0.62f, 0.02f) },
		{ TEXT("Watcher"),    1.0f,  150.f, 200.f, 7.f,  FLinearColor(0.13f, 0.02f, 0.06f),   FLinearColor(0.50f, 0.44f, 0.42f), FLinearColor(1.f, 0.03f, 0.75f) },
		{ TEXT("Juggernaut"), 0.95f,  145.f, 190.f, 6.f,  FLinearColor(0.10f, 0.025f, 0.012f), FLinearColor(0.20f, 0.17f, 0.14f), FLinearColor(1.f, 0.24f, 0.01f) },
		{ TEXT("Stalker"),    1.f, 120.f, 210.f, 12.f, FLinearColor(0.27f, 0.25f, 0.26f),   FLinearColor(0.40f, 0.37f, 0.36f), FLinearColor(0.42f, 0.06f, 1.f) },
		{ TEXT("Warden"),     0.95f, 230.f, 230.f, 4.f,  FLinearColor(0.07f, 0.008f, 0.008f), FLinearColor(0.17f, 0.14f, 0.11f), FLinearColor(1.f, 0.07f, 0.01f) },
	};
	const FLook& LookOf(EArenaMonster K) { return Looks[(int32)K]; }

	TArray<TWeakObjectPtr<AActor>> GHusks; // bodies on the floor, oldest first
	constexpr int32 MaxHusks = 22;
	uint64 GPuffFrame = 0;
	int32 GPuffs = 0;

	float Sn(float X) { return FMath::Sin(X); }
	float Up(float X) { return FMath::Max(0.f, FMath::Sin(X)); }
	/** 0 at the start, 1 at Peak seconds, back to 0 at End. */
	float Swing(float T, float Peak, float End) { return T < Peak ? FMath::Square(T / Peak) : T < End ? 1.f - FMath::SmoothStep(Peak, End, T) : 0.f; }
	FName Part(const TCHAR* Base, int32 i, const TCHAR* Tail = TEXT("")) { return FName(*FString::Printf(TEXT("%s%d%s"), Base, i, Tail)); }
}

AArenaMonster::AArenaMonster()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	RootComponent = Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetBoundsScale(1.6f);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Tags.Add(TEXT("Gen"));
}

bool AArenaMonster::KindOf(const AActor* E, EArenaMonster& Out)
{
	const FString N = E ? E->GetClass()->GetName() : FString();
	if (N.Contains(TEXT("Nest"))) return false;
	Out = N.Contains(TEXT("Boss")) ? EArenaMonster::Warden : N.Contains(TEXT("Swarm")) ? EArenaMonster::Skitter : N.Contains(TEXT("Shooter")) ? EArenaMonster::Watcher
		: N.Contains(TEXT("Charger")) ? EArenaMonster::Juggernaut : N.Contains(TEXT("Hunter")) ? EArenaMonster::Stalker : EArenaMonster::Ripper;
	return true;
}

void AArenaMonster::Follow(APawn* InEnemy, EArenaMonster InKind, UArenaWeaponComponent* InWeapons)
{
	Enemy = InEnemy;
	Kind = InKind;
	Weapons = InWeapons;
	const FLook& L = LookOf(Kind);
	Height = L.Height;
	Born = GetWorld()->GetTimeSeconds();
	Seed = FMath::FRandRange(0.f, 10.f);
	Gait = Seed;
	Yaw = InEnemy->GetActorRotation().Yaw;
	LastAttack = Num(InEnemy, TEXT("LastAttackTime"), -1.f);
	if (USkeletalMesh* SM = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Arena/FX/Monsters/SK_%s.SK_%s"), L.Mesh, L.Mesh)))
	{
		Mesh->SetSkeletalMeshAsset(SM);
		Mesh->SetAnimInstanceClass(UArenaMonsterAnim::StaticClass());
	}
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/FX/Monsters/M_Monster.M_Monster")))
	{
		Mat = UMaterialInstanceDynamic::Create(M, this);
		for (int32 i = 0; i < FMath::Max(1, Mesh->GetNumMaterials()); ++i) Mesh->SetMaterial(i, Mat);
		Mat->SetVectorParameterValue(TEXT("Flesh"), L.Flesh);
		Mat->SetVectorParameterValue(TEXT("Bone"), L.Bone);
		Mat->SetVectorParameterValue(TEXT("Glow"), L.Glow);
		// The dark ones need an outline against a dark floor.
		Mat->SetScalarParameterValue(TEXT("Rim"), Kind == EArenaMonster::Stalker || Kind == EArenaMonster::Warden ? 0.15f : 0.3f);
		Mat->SetScalarParameterValue(TEXT("GlowPower"), Kind == EArenaMonster::Warden ? 1.1f : 0.8f);
	}
	SetActorScale3D(FVector(0.05f));
}

UArenaMonsterAnim* AArenaMonster::Anim() const
{
	return Cast<UArenaMonsterAnim>(Mesh->GetAnimInstance());
}

void AArenaMonster::Both(const TCHAR* B, float P, float Y, float R)
{
	T(*FString::Printf(TEXT("%s_r"), B), P, Y, R);
	T(*FString::Printf(TEXT("%s_l"), B), P, -Y, -R);
}

void AArenaMonster::Puff(const FVector& At, const FVector& V, float InSize, const FLinearColor& C, float Life)
{
	// A ceiling for the whole screen, so a hundred burning enemies don't cost more than ten.
	if (GPuffFrame != GFrameCounter)
	{
		GPuffFrame = GFrameCounter;
		GPuffs = 0;
	}
	if (++GPuffs > 24) return;
	AArenaFX::SpawnPuff(GetWorld(), At, V, InSize, C, Life);
}

UStaticMeshComponent* AArenaMonster::Sign(int32 InKind, const FLinearColor& C, float Power)
{
	UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
	P->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCanEverAffectNavigation(false);
	P->SetCastShadow(false);
	P->SetupAttachment(RootComponent);
	P->SetUsingAbsoluteLocation(true);
	P->SetUsingAbsoluteRotation(true);
	P->SetUsingAbsoluteScale(true);
	P->RegisterComponent();
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/FX/Monsters/M_Sign.M_Sign")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, this);
		D->SetScalarParameterValue(TEXT("Kind"), (float)InKind);
		D->SetVectorParameterValue(TEXT("Color"), C);
		D->SetScalarParameterValue(TEXT("Power"), Power);
		P->SetMaterial(0, D);
	}
	return P;
}

// ============================================================================ every frame
void AArenaMonster::Tick(float Dt)
{
	Super::Tick(Dt);
	if (DeadAt >= 0.f)
	{
		TickDead(Dt);
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	APawn* E = Enemy.Get();
	ACharacter* C = Cast<ACharacter>(E);
	if (!C || E->IsActorBeingDestroyed())
	{
		Die();
		return;
	}

	// Follow the enemy: its own model is hidden.
	if (C->GetMesh()) C->GetMesh()->SetVisibility(false, true);
	const FLook& L = LookOf(Kind);
	const bool bBoss = Kind == EArenaMonster::Warden;
	const float Real = FMath::Min(Dt, 0.05f);
	const float D = Real * FMath::Clamp((float)E->CustomTimeDilation, bBoss ? 0.5f : 0.f, 1.6f); // a slowed enemy moves slower, a frozen one not at all
	Clock += D;
	const FVector Loc = C->GetActorLocation();
	const FVector Vel(C->GetVelocity().X, C->GetVelocity().Y, 0.f);
	Speed = Vel.Size();
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector ToHero = Hero ? (Hero->GetActorLocation() - Loc) * FVector(1, 1, 0) : FVector::ForwardVector;
	const float Dist = ToHero.Size();

	// What it is doing.
	const float Reach = Num(E, TEXT("ContactRange"), 130.f);
	const float Attack = Num(E, TEXT("LastAttackTime"), -1.f);
	if (Attack > LastAttack + 0.01f)
	{
		LastAttack = Attack;
		Strike = 0.f;
	}
	Strike += D;
	Event += D;
	Event2 += D;
	const bool bReady = Now > LastAttack + Num(E, TEXT("AttackCooldown"), 1.f) - 0.35f;
	Wind = FMath::FInterpTo(Wind, bReady && Strike > 0.45f ? FMath::Clamp(1.f - (Dist - Reach) / (Reach * 1.1f), 0.f, 1.f) : 0.f, D, 9.f);
	float WantCharge = 0.f;
	float FaceYaw = Speed > 30.f && Dist > Reach * 2.6f ? Vel.Rotation().Yaw : ToHero.Rotation().Yaw;
	if (Kind == EArenaMonster::Watcher)
	{
		const float Shot = Num(E, TEXT("LastShotTime"), -1.f);
		if (Shot > LastEvent + 0.01f)
		{
			if (LastEvent >= 0.f) Event = 0.f;
			LastEvent = Shot;
		}
		WantCharge = FMath::Clamp(1.f - (Shot + Num(E, TEXT("ShotCooldown"), 2.2f) - Now) / 0.75f, 0.f, 1.f) * (Dist > 1100.f ? 0.3f : 1.f);
		FaceYaw = ToHero.Rotation().Yaw;
	}
	else if (Kind == EArenaMonster::Juggernaut)
	{
		const int32 Was = State;
		State = (int32)Num(E, TEXT("State"), 0.f);
		if (State == 1 && Was != 1) Event = 0.f;
		if (State == 2 && Was != 2) Event2 = 0.f;
		if (State == 1) WantCharge = FMath::Clamp(Event / FMath::Max(0.1f, Num(E, TEXT("WindupTime"), 0.6f)), 0.f, 1.f);
		if (State == 2) WantCharge = 1.f;
		Dazed = FMath::FInterpTo(Dazed, State == 0 && Now < Num(E, TEXT("CooldownUntil"), 0.f) && Event2 < 2.6f ? 1.f : 0.f, D, 8.f);
		const FVector Aim = Vec(E, TEXT("ChargeDir"), ToHero);
		if (State >= 1 && !Aim.IsNearlyZero()) FaceYaw = Aim.Rotation().Yaw;
		if (State == 1) // the lane it is about to run down
		{
			if (!Lane) Lane = Sign(2, FLinearColor(1.f, 0.16f, 0.01f), 0.45f);
			const float Len = FMath::Max(300.f, Num(E, TEXT("ChargeSpeed"), 1700.f) * Num(E, TEXT("ChargeTime"), 0.55f));
			Lane->SetWorldLocationAndRotation(GetActorLocation() + FRotator(0.f, FaceYaw, 0.f).Vector() * Len * 0.5f + FVector(0, 0, 4.f), FRotator(0.f, FaceYaw, 0.f));
			Lane->SetWorldScale3D(FVector(Len / 100.f, 1.5f, 1.f));
			if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Lane->GetMaterial(0))) M->SetScalarParameterValue(TEXT("Fill"), WantCharge);
		}
		if (Lane) Lane->SetVisibility(State == 1);
		if (State == 2 && Now > StepAt)
		{
			StepAt = Now + 0.05f;
			Puff(Loc - FVector(0, 0, 70.f) + FMath::VRand() * 30.f, -Vel * 0.12f + FVector(0, 0, 90.f), 26.f, FLinearColor(0.0012f, 0.0011f, 0.001f), 0.45f);
		}
	}
	else if (bBoss)
	{
		const float Burst = Num(E, TEXT("LastBurst"), -1.f), Fan = Num(E, TEXT("LastAim"), -1.f);
		if (Burst > LastEvent + 0.01f)
		{
			if (LastEvent >= 0.f) Event = 0.f;
			LastEvent = Burst;
		}
		if (Fan > LastEvent2 + 0.01f)
		{
			if (LastEvent2 >= 0.f) Event2 = 0.f;
			LastEvent2 = Fan;
		}
		WantCharge = FMath::Clamp(1.f - (Burst + Num(E, TEXT("BurstCooldown"), 3.f) - Now) / 0.9f, 0.f, 1.f);
		bRage = Flag(E, TEXT("Enraged")) || Flag(E, TEXT("bEnraged"));
		FaceYaw = ToHero.Rotation().Yaw;
	}
	else
	{
		WantCharge = Wind * 0.8f;
	}
	Charge = WantCharge > Charge ? WantCharge : FMath::FInterpTo(Charge, WantCharge, D, 8.f);

	// Hits.
	const float HP = Num(E, TEXT("Health"), 1.f);
	MaxHealth = FMath::Max3(1.f, HP, Num(E, TEXT("MaxHP"), HP));
	if (LastHealth >= 0.f && HP < LastHealth - 0.01f)
	{
		Hit = FMath::Max(Hit, 0.4f + 0.6f * FMath::Clamp((LastHealth - HP) / MaxHealth * 5.f, 0.2f, 1.f) * (bBoss ? 0.2f : 1.f));
		HitDir = -ToHero.GetSafeNormal();
	}
	LastHealth = HP;
	Hit = FMath::FInterpTo(Hit, 0.f, Real, 7.f);

	// Where it stands and which way it looks.
	const float OldYaw = Yaw;
	Yaw += FMath::FindDeltaAngleDegrees(Yaw, FaceYaw) * FMath::Clamp(D * L.TurnSpeed, 0.f, 1.f);
	Bank = FMath::FInterpTo(Bank, D > 0.001f ? FMath::Clamp((Yaw - OldYaw) / D * 0.06f, -22.f, 22.f) : 0.f, D, 6.f);
	const float Grow = FMath::InterpEaseOut(0.15f, 1.f, FMath::Clamp((Now - Born) / 0.4f, 0.f, 1.f), 3.f);
	Size = (bBoss ? 1.55f : E->GetActorScale3D().X) * L.Scale * Grow;
	Run = FMath::FInterpTo(Run, FMath::Clamp(Speed / 220.f, 0.f, 1.f), D, 10.f);
	Gait += D * Speed / (L.Stride * FMath::Max(0.3f, Size)) * 2.f * PI;
	const float Give = bBoss ? 0.25f : 1.f;
	const FVector Feet(Loc.X, Loc.Y, Loc.Z - C->GetSimpleCollisionHalfHeight());
	GroundZ = Feet.Z;
	const FVector Shake = (Shock > 0.05f ? FMath::VRand() * 5.f * Shock : FVector::ZeroVector) + HitDir * Hit * 9.f * Give;
	const FVector HitAxis = FVector::CrossProduct(FVector::UpVector, HitDir).GetSafeNormal();
	const FQuat Lean(HitAxis.IsNearlyZero() ? FVector::RightVector : HitAxis, FMath::DegreesToRadians(10.f * Hit * Give));
	SetActorLocationAndRotation(Feet + Shake, Lean * FRotator(0.f, Yaw, 0.f).Quaternion());
	const float Sq = 0.07f * Hit * Give;
	SetActorScale3D(FVector(1.f + Sq, 1.f + Sq, 1.f - Sq) * Size);

	ShowStatus(Weapons.IsValid() ? Weapons->StatusOf(E) : FArenaStatus(), Real);
	Pose();

	if (!bElite && Flag(E, TEXT("bElite")))
	{
		bElite = true;
		if (Mat)
		{
			Mat->SetVectorParameterValue(TEXT("Bone"), FLinearColor(0.55f, 0.36f, 0.06f));
			Mat->SetScalarParameterValue(TEXT("Rim"), 0.4f);
			Mat->SetScalarParameterValue(TEXT("GlowPower"), 1.6f);
		}
		EliteRing = Sign(0, FLinearColor(1.f, 0.5f, 0.02f), 0.22f);
	}
	if (EliteRing)
	{
		EliteRing->SetWorldLocation(Feet + FVector(0, 0, 3.f));
		EliteRing->SetWorldScale3D(FVector(1.7f * FMath::Max(0.8f, Size)));
	}
	if (Mat)
	{
		Mat->SetScalarParameterValue(TEXT("Hit"), Hit);
		Mat->SetScalarParameterValue(TEXT("Charge"), bRage ? FMath::Max(Charge, 0.25f) : Charge);
		Mat->SetScalarParameterValue(TEXT("Frost"), Frost);
		Mat->SetScalarParameterValue(TEXT("Burn"), Burn);
		Mat->SetScalarParameterValue(TEXT("Shock"), Shock);
	}
}

// ============================================================================ status effects
void AArenaMonster::ShowStatus(const FArenaStatus& St, float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Feet(GetActorLocation().X, GetActorLocation().Y, GroundZ);
	const float Wide = Kind == EArenaMonster::Warden ? 2.6f : Kind == EArenaMonster::Juggernaut ? 1.9f : Kind == EArenaMonster::Skitter ? 1.7f : 1.25f;

	// SLOWED: ice climbs up the body and a frost ring turns on the floor. FROZEN: a block of crystals.
	Frost = FMath::FInterpTo(Frost, St.bFrozen ? 1.f : St.bSlowed ? 0.58f : 0.f, Dt, St.bFrozen ? 20.f : 7.f);
	const bool bCold = St.bSlowed || St.bFrozen;
	if (bCold)
	{
		if (!SlowRing) SlowRing = Sign(3, FLinearColor(0.03f, 0.5f, 0.8f), 0.9f);
		SlowRing->SetWorldLocation(Feet + FVector(0, 0, 5.f));
		SlowRing->SetWorldScale3D(FVector(Wide * FMath::Max(0.7f, Size) * 1.15f));
	}
	if (SlowRing) SlowRing->SetVisibility(bCold);
	if (St.bFrozen && !Ice)
	{
		Ice = NewObject<UStaticMeshComponent>(this);
		Ice->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Arena/FX/Monsters/SM_Ice.SM_Ice")));
		Ice->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ice->SetCastShadow(false);
		Ice->SetupAttachment(RootComponent);
		Ice->RegisterComponent();
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/FX/Monsters/M_Ice.M_Ice")))
		{
			IceMat = UMaterialInstanceDynamic::Create(M, this);
			Ice->SetMaterial(0, IceMat);
		}
	}
	if (Ice)
	{
		Ice->SetVisibility(St.bFrozen);
		const float Last = FMath::Clamp(1.f - St.FrozenLeft / 0.4f, 0.f, 1.f); // it rattles before it gives
		Ice->SetRelativeScale3D(FVector(Wide * 0.95f, Wide * 0.95f, Height / 180.f));
		Ice->SetRelativeRotation(FRotator(Sn(Now * 70.f) * 3.f * Last, 0.f, Sn(Now * 83.f) * 3.f * Last));
		if (IceMat) IceMat->SetScalarParameterValue(TEXT("Crack"), Last);
	}
	if (bWasFrozen && !St.bFrozen)
	{
		for (int32 i = 0; i < 12; ++i) Puff(Mid() + FMath::VRand() * 30.f * Size, FMath::VRand() * 340.f + FVector(0, 0, 120.f), FMath::FRandRange(5.f, 13.f), FLinearColor(0.001f, 0.022f, 0.036f), 0.4f);
	}
	bWasFrozen = St.bFrozen;

	// BURNING: embers under charred skin and flames. SHOCKED: sparks and twitching. BLEEDING: drops.
	Burn = FMath::FInterpTo(Burn, St.bBurning ? 1.f : 0.f, Dt, 6.f);
	Shock = St.bShocked ? 1.f : FMath::FInterpTo(Shock, 0.f, Dt, 10.f);
	if (Now > PuffAt)
	{
		PuffAt = Now + FMath::FRandRange(0.07f, 0.13f);
		const FVector At = Mid(FMath::FRandRange(0.35f, 0.9f)) + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), 0.f) * Size;
		if (St.bBurning) Puff(At, FVector(0, 0, FMath::FRandRange(120.f, 220.f)), FMath::FRandRange(9.f, 20.f), FMath::RandBool() ? FLinearColor(0.10f, 0.02f, 0.f) : FLinearColor(0.14f, 0.05f, 0.f), 0.35f);
		if (St.bBleeding || LastHealth < 0.3f * MaxHealth) Puff(At, FVector(FMath::FRandRange(-50.f, 50.f), FMath::FRandRange(-50.f, 50.f), -150.f), FMath::FRandRange(4.f, 8.f), FLinearColor(0.05f, 0.f, 0.f), 0.35f);
		if (St.bSlowed) Puff(Feet + FMath::VRand() * FVector(45, 45, 0) * Size + FVector(0, 0, 10), FVector(0, 0, 45.f), 6.f, FLinearColor(0.001f, 0.02f, 0.032f), 0.5f);
		if (St.bShocked)
		{
			const FVector P = Mid(FMath::FRandRange(0.2f, 1.f));
			AArenaFX::SpawnBeam(GetWorld(), P, P + FMath::VRand() * 45.f * Size, 2.5f, FLinearColor(0.2f, 0.6f, 1.f), 0.1f);
		}
	}

	// MARKED: a target above the head.
	if (St.bMarked)
	{
		if (!MarkRing) MarkRing = Sign(1, FLinearColor(1.f, 0.03f, 0.02f), 1.f);
		MarkRing->SetWorldLocationAndRotation(Feet + FVector(-12.f, 0.f, Height * Size + 45.f), FRotator(32.f, 0.f, 0.f));
		MarkRing->SetWorldScale3D(FVector(0.62f));
	}
	if (MarkRing) MarkRing->SetVisibility(St.bMarked);

	// DAZED (a charger after its charge): lights circle its head.
	if (Dazed > 0.1f && Stars.Num() == 0)
	{
		for (int32 i = 0; i < 4; ++i) Stars.Add(Sign(0, FLinearColor(1.f, 0.65f, 0.05f), 1.5f));
	}
	for (int32 i = 0; i < Stars.Num(); ++i)
	{
		Stars[i]->SetVisibility(Dazed > 0.1f);
		const float An = Now * 6.f + i * PI * 0.5f;
		const FVector Head = Feet + GetActorForwardVector() * 70.f * Size + FVector(0, 0, Height * Size * 0.95f);
		Stars[i]->SetWorldLocationAndRotation(Head + FVector(FMath::Cos(An), Sn(An), 0.15f * Sn(An * 2.f)) * 42.f * Size, FRotator(32.f, 0.f, 0.f));
		Stars[i]->SetWorldScale3D(FVector(0.17f));
	}
}

// ============================================================================ death
void AArenaMonster::Die()
{
	DeadAt = GetWorld()->GetTimeSeconds();
	bBurntDeath = Burn > 0.4f;
	for (UStaticMeshComponent* P : { SlowRing.Get(), MarkRing.Get(), EliteRing.Get(), Lane.Get(), Ice.Get() }) if (P) P->SetVisibility(false);
	for (UStaticMeshComponent* P : Stars) P->SetVisibility(false);
	const FVector At = Mid();
	const int32 Bits = Kind == EArenaMonster::Skitter ? 6 : Kind == EArenaMonster::Warden ? 22 : 12;
	const FLinearColor Color = bWasFrozen ? FLinearColor(0.001f, 0.022f, 0.036f) : bBurntDeath ? FLinearColor(0.10f, 0.015f, 0.f) : FLinearColor(0.045f, 0.f, 0.f);
	for (int32 i = 0; i < Bits; ++i)
	{
		FVector V = FMath::VRand();
		V.Z = FMath::Abs(V.Z) + 0.2f;
		Puff(At + FMath::VRand() * 25.f * Size, V * FMath::FRandRange(180.f, 560.f), FMath::FRandRange(6.f, 18.f) * FMath::Sqrt(Size), Color, FMath::FRandRange(0.3f, 0.6f));
	}
	if (Kind == EArenaMonster::Skitter && !bWasFrozen) // the sac bursts
	{
		for (int32 i = 0; i < 6; ++i) Puff(At, FMath::VRand() * 260.f + FVector(0, 0, 160.f), FMath::FRandRange(7.f, 14.f), FLinearColor(0.10f, 0.055f, 0.f), 0.4f);
	}
	if (bWasFrozen) // breaks like glass, nothing is left
	{
		Destroy();
		return;
	}
	GHusks.RemoveAll([](const TWeakObjectPtr<AActor>& H) { return !H.IsValid(); });
	while (GHusks.Num() >= MaxHusks)
	{
		GHusks[0]->Destroy();
		GHusks.RemoveAt(0);
	}
	GHusks.Add(this);
}

void AArenaMonster::TickDead(float Dt)
{
	const float Age = GetWorld()->GetTimeSeconds() - DeadAt;
	const bool bBoss = Kind == EArenaMonster::Warden, bSpider = Kind == EArenaMonster::Skitter;
	// Thrown back, it folds up and goes dark; after a while it sinks into the floor.
	const float Fall = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / (bBoss ? 1.4f : 0.4f), 0.f, 1.f), 2.5f);
	const float Stay = bBoss ? 12.f : 4.f;
	FVector P = GetActorLocation();
	if (Age < 0.6f && !bBoss) P += HitDir * 260.f * FMath::Square(1.f - Age / 0.6f) * FMath::Min(Dt, 0.05f);
	const bool bFourLegs = Kind == EArenaMonster::Juggernaut || Kind == EArenaMonster::Stalker;
	P.Z = GroundZ + (bSpider ? 62.f : bFourLegs ? 22.f : 12.f) * Size * Fall - 40.f * FMath::Max(0.f, Age - Stay);
	// Beasts drop on their side, spiders on their back, the rest the way the shot pushed them.
	FVector Axis = FVector::CrossProduct(FVector::UpVector, HitDir).GetSafeNormal();
	if (bFourLegs) Axis = FRotator(0.f, Yaw, 0.f).Vector();
	if (Axis.IsNearlyZero()) Axis = FVector::RightVector;
	const float Tip = bSpider ? 165.f : bFourLegs ? 78.f : 84.f;
	SetActorLocationAndRotation(P, FQuat(Axis, FMath::DegreesToRadians(Tip * Fall)) * FRotator(0.f, Yaw, 0.f).Quaternion());
	SetActorScale3D(FVector(Size * (1.f - 0.12f * Fall)));

	A = Anim();
	if (A && Age < 1.6f)
	{
		A->Clear();
		const float W = Sn(Age * 34.f) * FMath::Max(0.f, 1.f - Age / 0.9f); // last twitches
		for (const TCHAR* B : { TEXT("arm"), TEXT("farm"), TEXT("thigh"), TEXT("arm2") }) Both(B, 35.f * Fall + 14.f * W, 8.f * W, -12.f * Fall);
		for (const TCHAR* B : { TEXT("fore"), TEXT("ffore"), TEXT("shin"), TEXT("fore2") }) Both(B, -48.f * Fall);
		T(TEXT("head"), -28.f * Fall + 10.f * W);
		T(TEXT("jaw"), -24.f * Fall);
		T(TEXT("spine"), -16.f * Fall);
		T(TEXT("lidt"), -26.f * Fall);
		T(TEXT("lidb"), 26.f * Fall);
		for (int32 i = 0; i < 4 && bSpider; ++i)
		{
			Both(*FString::Printf(TEXT("leg%d"), i), 0.f, 0.f, -30.f * Fall + 12.f * Sn(Age * 40.f + i) * (1.f - Age / 1.6f));
			Both(*FString::Printf(TEXT("leg%db"), i), 0.f, 0.f, 75.f * Fall);
		}
		for (int32 i = 0; i < 4; ++i) T(Part(TEXT("tail"), i), 12.f * Fall);
		for (int32 i = 0; i < 8; ++i) T(Part(TEXT("ten"), i), 40.f * Fall + 20.f * W);
	}
	A = nullptr;
	if (Mat)
	{
		Mat->SetScalarParameterValue(TEXT("Hit"), FMath::Max(0.f, 1.f - Age * 5.f));
		Mat->SetScalarParameterValue(TEXT("Charge"), 0.f);
		Mat->SetScalarParameterValue(TEXT("Shock"), 0.f);
		Mat->SetScalarParameterValue(TEXT("Burn"), bBurntDeath ? FMath::Max(0.f, 1.f - Age * 0.5f) : 0.f);
		Mat->SetScalarParameterValue(TEXT("Frost"), FMath::Max(0.f, Frost - Age));
		Mat->SetScalarParameterValue(TEXT("Dead"), FMath::Clamp(Age * 1.4f, 0.f, bBurntDeath ? 1.f : 0.9f));
	}
	if (Age > Stay + 2.5f) Destroy();
}

// ============================================================================ animation
void AArenaMonster::Pose()
{
	A = Anim();
	if (!A) return;
	A->Clear();
	switch (Kind)
	{
	case EArenaMonster::Ripper: PoseRipper(); break;
	case EArenaMonster::Skitter: PoseSkitter(); break;
	case EArenaMonster::Watcher: PoseWatcher(); break;
	case EArenaMonster::Juggernaut: PoseJuggernaut(); break;
	case EArenaMonster::Stalker: PoseStalker(); break;
	case EArenaMonster::Warden: PoseWarden(); break;
	}
	// On fire it thrashes about; a hit snaps the head back.
	if (Burn > 0.3f && Kind != EArenaMonster::Warden)
	{
		T(TEXT("spine"), 5.f * Sn(Clock * 17.f), 13.f * Sn(Clock * 21.f));
		T(TEXT("head"), 10.f * Sn(Clock * 25.f), 18.f * Sn(Clock * 19.f));
	}
	T(TEXT("chest"), 12.f * Hit);
	T(TEXT("head"), 16.f * Hit, 14.f * Hit * Sn(Seed * 7.f));
	T(TEXT("jaw"), -22.f * Hit);
	A = nullptr;
}

/** Chaser: a flayed runner with blades for arms. */
void AArenaMonster::PoseRipper()
{
	const float P = Gait, Sw = Swing(Strike, 0.1f, 0.45f), W = Wind * (1.f - Sw), Breath = Sn(Clock * 3.2f);
	A->Move(TEXT("pelvis"), FVector(10.f * Sw, 0.f, Run * 6.f * FMath::Abs(Sn(P)) - 8.f * W - 6.f * Sw));
	T(TEXT("root"), 0.f, 0.f, Bank * 0.6f);
	T(TEXT("pelvis"), -8.f - 16.f * Run - 14.f * Sw + 8.f * W);
	T(TEXT("thigh_l"), 8.f + 40.f * Run * Sn(P));
	T(TEXT("thigh_r"), 8.f - 40.f * Run * Sn(P));
	T(TEXT("shin_l"), -8.f - 42.f * Run * Up(P + 1.9f));
	T(TEXT("shin_r"), -8.f - 42.f * Run * Up(P + 1.9f + PI));
	T(TEXT("foot_l"), 18.f * Run * Sn(P + 2.f));
	T(TEXT("foot_r"), -18.f * Run * Sn(P + 2.f));
	T(TEXT("spine"), 2.f * Breath, 11.f * Run * Sn(P));
	// The blades swing with the run, rise high before a strike and come down hard.
	T(TEXT("chest"), 18.f * W - 34.f * Sw, -6.f * Run * Sn(P));
	Both(TEXT("arm"), 92.f * W - 10.f * Sw - 14.f * Run + 4.f * Breath, -18.f * Sw, -20.f * W);
	T(TEXT("arm_l"), -20.f * Run * Sn(P));
	T(TEXT("arm_r"), 20.f * Run * Sn(P));
	Both(TEXT("fore"), 38.f * W - 25.f * Sw);
	Both(TEXT("blade"), 30.f * W - 18.f * Sw, -14.f * Sw);
	T(TEXT("neck"), 10.f + 14.f * Run);
	T(TEXT("head"), 8.f * W + 4.f * Breath, 8.f * Sn(Clock * 1.3f + Seed), 6.f * Sn(Clock * 0.9f + Seed));
	T(TEXT("jaw"), -8.f - 26.f * W - 18.f * Sw);
}

/** Swarmer: a spider with a toxic sac. */
void AArenaMonster::PoseSkitter()
{
	const float Sw = Swing(Strike, 0.08f, 0.35f), W = Wind * (1.f - Sw);
	A->Move(TEXT("body"), FVector(26.f * Sw - 8.f * W, 0.f, 3.f * Sn(Clock * 5.f + Seed) + 3.f * Run * FMath::Abs(Sn(Gait * 2.f))));
	T(TEXT("body"), 24.f * W - 16.f * Sw, 5.f * Run * Sn(Gait), Bank * 0.5f + 4.f * Run * Sn(Gait));
	for (int32 i = 0; i < 4; ++i)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float Sg = Side ? 1.f : -1.f, P = Gait * 1.6f + ((i + Side) % 2) * PI;
			const float Rear = i == 0 ? W : 0.f; // the front legs rear up before a bite
			const float Lift = Run * 20.f * Up(P) + 46.f * Rear + 2.f * Sn(Clock * 4.f + i + Side);
			T(Part(TEXT("leg"), i, Side ? TEXT("_r") : TEXT("_l")), 0.f, -Sg * (Run * 20.f * FMath::Cos(P) - 18.f * Rear + (i == 0 ? 20.f * Sw : 0.f)), -Sg * Lift);
			T(Part(TEXT("leg"), i, Side ? TEXT("b_r") : TEXT("b_l")), 0.f, 0.f, Sg * (Run * 12.f * Up(P) - 18.f * Rear));
		}
	}
	T(TEXT("abdomen"), 5.f * Sn(Clock * 6.f + Seed) - 8.f * Run + 14.f * W, -Bank * 0.8f + 9.f * Run * Sn(Gait));
	T(TEXT("head"), 6.f * Sn(Clock * 8.f), 10.f * Sn(Clock * 2.1f + Seed));
	Both(TEXT("mand"), 0.f, 10.f + 10.f * Sn(Clock * 9.f) + 26.f * W - 24.f * Sw);
}

/** Shooter: a floating eye. */
void AArenaMonster::PoseWatcher()
{
	const float Fire = Swing(Event, 0.04f, 0.5f), Float = Sn(Clock * 2.1f + Seed);
	A->Move(TEXT("eye"), FVector(-34.f * Fire + 8.f * Charge, Charge > 0.6f ? Sn(Clock * 60.f) * 2.f * Charge : 0.f, 9.f * Float + 10.f * Charge));
	// It looks up a little, so the pupil is seen from above.
	T(TEXT("eye"), 30.f + 4.f * Float - 8.f * Charge + 18.f * Fire, 5.f * Sn(Clock * 1.1f + Seed) * (1.f - Charge), Bank * 0.5f);
	// Squints while it charges, snaps wide open as it fires, blinks now and then.
	const float Blink = FMath::Fmod(Clock + Seed, 3.1f) < 0.16f && Charge < 0.2f ? 1.f : 0.f;
	const float Lid = -14.f + 16.f * Charge + 30.f * Blink - 30.f * Fire;
	T(TEXT("lidt"), -Lid);
	T(TEXT("lidb"), Lid);
	for (int32 i = 0; i < 8; ++i)
	{
		const float P = Clock * 2.6f + i * 0.9f + Seed, An = 0.5f + i * (2.f * PI - 1.f) / 7.f;
		const float Flare = 26.f * Charge - 34.f * Fire;
		const float Pi2 = 11.f * Sn(P) - 26.f * Run + Flare * FMath::Cos(An), Ro = 9.f * Sn(P * 0.8f + 1.f) + Flare * Sn(An);
		T(Part(TEXT("ten"), i), Pi2 - 22.f, 0.f, Ro);
		T(Part(TEXT("ten"), i, TEXT("b")), Pi2 * 0.8f + 9.f * Sn(P - 0.9f), 0.f, Ro * 0.8f);
		T(Part(TEXT("ten"), i, TEXT("c")), Pi2 * 0.8f + 13.f * Sn(P - 1.8f), 0.f, Ro);
	}
}

/** Charger: an armoured bull. */
void AArenaMonster::PoseJuggernaut()
{
	const float P = Gait, Sw = Swing(Strike, 0.12f, 0.5f), Breath = Sn(Clock * 2.6f);
	const float Wd = State == 1 ? Charge : 0.f, Go = State == 2 ? 1.f : 0.f, Trot = Run * (1.f - Go);
	A->Move(TEXT("pelvis"), FVector(-22.f * Wd, 0.f, Trot * 4.f * FMath::Abs(Sn(P)) - 8.f * Wd + Go * 8.f * Sn(P)));
	T(TEXT("root"), 0.f, 0.f, Bank * 0.5f);
	T(TEXT("pelvis"), 3.f * Trot * Sn(P * 2.f) + Go * 10.f * Sn(P) + 6.f * Wd, 0.f, 3.f * Trot * Sn(P));
	// Trot: diagonal pairs. Charge: a gallop, front pair against hind pair. Wind-up: it scrapes the ground.
	const float Fl = Trot * 30.f * Sn(P) + Go * 52.f * Sn(P), Fr = -Trot * 30.f * Sn(P) + Go * 52.f * Sn(P + 0.5f);
	const float Hl = -Trot * 28.f * Sn(P) - Go * 46.f * Sn(P), Hr = Trot * 28.f * Sn(P) - Go * 46.f * Sn(P + 0.5f);
	const float Paw = Wd > 0.05f ? Up(Clock * 16.f) : 0.f;
	T(TEXT("farm_l"), Fl + 34.f * Paw - 10.f * Wd);
	T(TEXT("farm_r"), Fr - 16.f * Wd);
	T(TEXT("ffore_l"), -FMath::Max(0.f, Fl) * 0.8f - 46.f * Paw);
	T(TEXT("ffore_r"), -FMath::Max(0.f, Fr) * 0.8f + 6.f * Wd);
	T(TEXT("thigh_l"), Hl - 8.f * Wd);
	T(TEXT("thigh_r"), Hr - 8.f * Wd);
	T(TEXT("shin_l"), -FMath::Max(0.f, Hl) * 0.7f);
	T(TEXT("shin_r"), -FMath::Max(0.f, Hr) * 0.7f);
	T(TEXT("chest"), 2.f * Breath - 12.f * Wd - 8.f * Go + 10.f * Sw, 4.f * Trot * Sn(P), 10.f * Dazed * Sn(Clock * 4.f));
	// Head down for the charge, a hook upwards for a blow, rolling about when dazed.
	T(TEXT("head"), 6.f - 34.f * Wd - 26.f * Go + 46.f * Sw + 4.f * Breath - 14.f * Dazed, 24.f * Dazed * Sn(Clock * 5.f) + 6.f * Sn(Clock * 1.1f + Seed) * (1.f - Wd), 18.f * Dazed * FMath::Cos(Clock * 5.f));
	T(TEXT("jaw"), -6.f - 22.f * Go - 14.f * Dazed - 10.f * Wd);
	T(TEXT("tail"), -24.f * Go - 10.f * Wd, 20.f * Sn(Clock * (Wd > 0.f ? 11.f : 3.f)));
	if (Wd > 0.2f && FMath::FRand() < 0.2f) // snorts
	{
		Puff(GetActorLocation() + GetActorForwardVector() * 115.f * Size + FVector(0, 0, 60.f * Size), GetActorForwardVector() * 160.f + FVector(0, 0, 40.f), 12.f, FLinearColor(0.0018f, 0.0017f, 0.0016f), 0.35f);
	}
}

/** Hunter: a pale cat with a scythe on its tail. */
void AArenaMonster::PoseStalker()
{
	const float P = Gait, Sw = Swing(Strike, 0.09f, 0.5f), W = Wind * (1.f - Sw), Flex = Run * Sn(P);
	A->Move(TEXT("pelvis"), FVector(16.f * Sw, 0.f, 7.f * Run * Sn(P + 0.8f) - 16.f * W));
	T(TEXT("root"), 0.f, 0.f, Bank * 1.3f);
	T(TEXT("pelvis"), 9.f * Flex + 6.f * W, -Bank * 0.4f);
	T(TEXT("spine"), -16.f * Flex, Bank * 0.5f);
	T(TEXT("chest"), 9.f * Flex - 8.f * W, Bank * 0.5f);
	// A bounding run: the hind legs reach under the body as the front legs land.
	T(TEXT("farm_l"), 12.f + 50.f * Run * Sn(P) + 22.f * W);
	T(TEXT("farm_r"), 12.f + 50.f * Run * Sn(P - 0.6f) + 22.f * W);
	T(TEXT("ffore_l"), -44.f * Run * Up(P + 1.2f) - 26.f * W);
	T(TEXT("ffore_r"), -44.f * Run * Up(P + 0.6f) - 26.f * W);
	T(TEXT("thigh_l"), -52.f * Run * Sn(P) + 18.f * W);
	T(TEXT("thigh_r"), -52.f * Run * Sn(P - 0.5f) + 18.f * W);
	T(TEXT("shin_l"), -34.f * Run * Up(P + 2.6f) - 20.f * W);
	T(TEXT("shin_r"), -34.f * Run * Up(P + 2.1f) - 20.f * W);
	T(TEXT("neck"), -14.f * Run + 12.f * W);
	T(TEXT("head"), 8.f - 6.f * W, 9.f * Sn(Clock * 1.7f + Seed));
	T(TEXT("jaw"), -6.f - 22.f * W - 22.f * Sw);
	// The tail streams behind on the run, coils up over the back, then stabs past the head.
	for (int32 i = 0; i < 4; ++i)
	{
		T(Part(TEXT("tail"), i), 13.f * Run * (1.f - W) - W * 12.f - Sw * 34.f + 4.f * Sn(Clock * 2.4f - i * 0.7f), -Bank * 0.7f + 9.f * Sn(Clock * 2.f - i * 0.8f + Seed) * (1.f - Sw));
	}
}

/** Boss. */
void AArenaMonster::PoseWarden()
{
	const float P = Gait, Burst = Swing(Event, 0.1f, 0.8f), Fan = Swing(Event2, 0.07f, 0.45f), Sw = Swing(Strike, 0.12f, 0.6f), Breath = Sn(Clock * 2.f);
	const float Intro = FMath::Clamp(1.f - (GetWorld()->GetTimeSeconds() - Born - 0.8f) / 0.8f, 0.f, 1.f);
	const float Roar = FMath::Max(Intro, Charge * (1.f - Burst));
	A->Move(TEXT("pelvis"), FVector(0.f, 4.f * Run * Sn(P), 5.f * Run * FMath::Abs(Sn(P)) - 12.f * Burst - 6.f * Roar));
	T(TEXT("pelvis"), -5.f * Run, 5.f * Run * Sn(P), 4.f * Run * Sn(P));
	T(TEXT("thigh_l"), 30.f * Run * Sn(P));
	T(TEXT("thigh_r"), -30.f * Run * Sn(P));
	T(TEXT("shin_l"), -34.f * Run * Up(P + 1.8f));
	T(TEXT("shin_r"), -34.f * Run * Up(P + 1.8f + PI));
	T(TEXT("spine"), 3.f * Breath + 12.f * Roar - 18.f * Burst - 14.f * Sw, -6.f * Run * Sn(P));
	T(TEXT("chest"), 3.f * Breath + 14.f * Roar - 20.f * Burst - 8.f * Sw);
	// Great arms: hang and swing, rise wide before the ring of fire, slam down as it goes off.
	Both(TEXT("arm"), 6.f * Breath + 18.f * Roar + 62.f * Sw - 12.f * Burst, 12.f * Roar, -84.f * Roar + 14.f * Burst);
	T(TEXT("arm_l"), -16.f * Run * Sn(P));
	T(TEXT("arm_r"), 16.f * Run * Sn(P));
	Both(TEXT("fore"), 10.f + 34.f * Roar - 20.f * Burst + 20.f * Sw, 0.f, -18.f * Roar);
	Both(TEXT("hand"), 24.f * Roar - 20.f * Burst);
	// Small arms: pull back, then throw the aimed shots.
	const float Cock = FMath::Clamp(Event2 - 0.6f, 0.f, 1.f) * (1.f - Fan);
	Both(TEXT("arm2"), -14.f * Cock + 36.f * Fan + 4.f * Sn(Clock * 3.f), 14.f * Cock - 10.f * Fan);
	Both(TEXT("fore2"), 26.f * Cock - 10.f * Fan, 18.f * Cock);
	T(TEXT("neck"), 4.f + 10.f * Roar - 10.f * Burst);
	T(TEXT("head"), 4.f * Breath + 18.f * Roar - 12.f * Burst, 6.f * Sn(Clock * 0.8f), bRage ? 5.f * Sn(Clock * 13.f) : 0.f);
	T(TEXT("jaw"), -6.f - 30.f * Roar - 22.f * Burst - 14.f * Fan - (bRage ? 8.f : 0.f));
}

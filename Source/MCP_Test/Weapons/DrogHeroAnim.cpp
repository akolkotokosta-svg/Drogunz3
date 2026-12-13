#include "DrogHeroAnim.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "GameFramework/Pawn.h"

namespace
{
	const TCHAR* HeroAnimDir = TEXT("/Game/Arena/Characters/Drogunz/Anims/");
	const TCHAR* HeroWeaponNames[] = { TEXT("Pistol"), TEXT("Revolver"), TEXT("SMG"), TEXT("AssaultRifle"), TEXT("Shotgun"), TEXT("DoubleBarrel"), TEXT("Sniper"), TEXT("Minigun"),
		TEXT("Laser"), TEXT("Rocket"), TEXT("GrenadeLauncher"), TEXT("Flamethrower"), TEXT("Railgun"), TEXT("Plasma"), TEXT("Gloves") };
	constexpr float HeroDashSpeed = 850.f;
	constexpr float HeroFrame = 1.f / 30.f;

	void Sample(const FDrogHeroPose::FClip& C, FPoseContext& Out)
	{
		FAnimationPoseData Data(Out);
		C.Seq->GetAnimationPose(Data, FAnimExtractContext(double(C.Time), false, {}, C.bLoop));
	}

	void Blend(FPoseContext& Out, const FDrogHeroPose::FClip& C, float Weight)
	{
		if (!C.Seq || Weight < 0.005f) return;
		FPoseContext T(Out);
		Sample(C, T);
		for (const FCompactPoseBoneIndex I : Out.Pose.ForEachBoneIndex()) Out.Pose[I].BlendWith(T.Pose[I], FMath::Min(1.f, Weight));
	}

	FCompactPoseBoneIndex Find(const FBoneContainer& Bones, const TCHAR* Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(Name);
		return Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	}
}

// ============================================================================ worker thread
bool FDrogHeroAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!S.Idle.Seq)
	{
		Output.ResetToRefPose();
		return true;
	}
	if (S.Full.Seq && S.Full.Weight > 0.995f)
	{
		Sample(S.Full, Output);
		return true;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Pelvis = Find(Bones, TEXT("pelvis")), Spine = Find(Bones, TEXT("spine_01"));

	// 1. The weapon.
	Sample(S.Idle, Output);
	for (const FDrogHeroPose::FClip& C : S.Over) Blend(Output, C, C.Weight);

	// 2. The legs, under a chest that keeps its direction.
	if (Pelvis.IsValid() && Spine.IsValid())
	{
		const FQuat WeaponPelvis = Output.Pose[Pelvis].GetRotation();
		if (S.MoveAlpha > 0.005f)
		{
			FPoseContext Legs(Output);
			float Sum = 0.f;
			for (const FDrogHeroPose::FClip& C : S.Move)
			{
				if (!C.Seq || C.Weight < 0.005f) continue;
				Sum += C.Weight;
				if (Sum <= C.Weight + KINDA_SMALL_NUMBER) Sample(C, Legs);
				else Blend(Legs, C, C.Weight / Sum);
			}
			if (Sum > 0.f)
			{
				TArray<bool, TInlineAllocator<96>> Upper;
				Upper.SetNumZeroed(Output.Pose.GetNumBones());
				for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
				{
					const FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(I);
					Upper[I.GetInt()] = I == Spine || (P.IsValid() && Upper[P.GetInt()]);
					if (!Upper[I.GetInt()]) Output.Pose[I].BlendWith(Legs.Pose[I], S.MoveAlpha);
				}
			}
		}
		FTransform& P = Output.Pose[Pelvis];
		P.SetRotation((FQuat(FVector::UpVector, FMath::DegreesToRadians(S.HipYaw)) * P.GetRotation()).GetNormalized());
		FTransform& C = Output.Pose[Spine];
		C.SetRotation((P.GetRotation().Inverse() * WeaponPelvis * C.GetRotation()).GetNormalized());
	}

	// 3. A hit shakes the spine.
	if (S.Hit.Seq && S.Hit.Weight > 0.005f)
	{
		FPoseContext A(Output), B(Output);
		FDrogHeroPose::FClip Start = S.Hit;
		Start.Time = 0.f;
		Sample(S.Hit, A);
		Sample(Start, B);
		for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("neck_01"), TEXT("head") })
		{
			const FCompactPoseBoneIndex I = Find(Bones, Name);
			if (!I.IsValid()) continue;
			const FQuat D = FQuat::Slerp(FQuat::Identity, B.Pose[I].GetRotation().Inverse() * A.Pose[I].GetRotation(), S.Hit.Weight);
			Output.Pose[I].SetRotation((Output.Pose[I].GetRotation() * D).GetNormalized());
		}
	}

	Blend(Output, S.Full, S.Full.Weight);
	Output.Pose.NormalizeRotations();
	return true;
}

// ============================================================================ game thread
UAnimSequence* UDrogHeroAnim::Clip(const FString& Name)
{
	if (const TObjectPtr<UAnimSequence>* Found = Clips.Find(Name)) return *Found;
	UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%sA_%s.A_%s"), HeroAnimDir, *Name, *Name));
	Clips.Add(Name, A);
	return A;
}

void UDrogHeroAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	for (const TCHAR* N : { TEXT("Body_Run_Fwd"), TEXT("Body_Run_Right"), TEXT("Body_Run_Bwd"), TEXT("Body_Run_Left"), TEXT("Body_Dash"), TEXT("Body_Hit_Front"), TEXT("Body_Death_Back") }) Clip(N);
	if (Weapon == EArenaWeapon::Count) S.Idle.Seq = Clip(TEXT("Body_Idle"));
}

void UDrogHeroAnim::SetWeapon(EArenaWeapon Type)
{
	if (Type == Weapon || Type >= EArenaWeapon::Count) return;
	Weapon = Type;
	const FString Base = FString::Printf(TEXT("%02d_%s_"), (int32)Type + 1, HeroWeaponNames[(int32)Type]);
	S.Idle.Seq = Clip(Base + TEXT("Idle"));
	S.Idle.bLoop = true;
	S.Over[0].Seq = Clip(Base + TEXT("Equip"));
	S.Over[1].Seq = Type == EArenaWeapon::Gloves ? Clip(Base + TEXT("Jab")) : Clip(Base + TEXT("Fire"));
	S.Over[2].Seq = Type == EArenaWeapon::Gloves ? nullptr : Clip(Base + TEXT("Reload"));
	if (Type == EArenaWeapon::Gloves)
	{
		Clip(Base + TEXT("Cross"));
		Clip(Base + TEXT("GroundSlam"));
	}
	bLoopFire = Type == EArenaWeapon::SMG || Type == EArenaWeapon::AssaultRifle || Type == EArenaWeapon::Minigun || Type == EArenaWeapon::Laser || Type == EArenaWeapon::Flamethrower;
	S.Over[1].bLoop = bLoopFire;
	for (FDrogHeroPose::FClip& C : S.Over) C.Weight = 0.f;
	EquipTime = 0.f;
	FireTime = SinceKick = 99.f;
	bReload = false;
}

void UDrogHeroAnim::Kick(bool bSlam)
{
	if (Weapon == EArenaWeapon::Gloves)
	{
		bPunchLeft = !bPunchLeft;
		S.Over[1].Seq = Clip(bSlam ? TEXT("15_Gloves_GroundSlam") : bPunchLeft ? TEXT("15_Gloves_Jab") : TEXT("15_Gloves_Cross"));
	}
	if (!bLoopFire || SinceKick > 0.3f) FireTime = Weapon == EArenaWeapon::Railgun ? 15.f * HeroFrame : 0.f; // the railgun's clip starts with its charge-up
	if (Weapon == EArenaWeapon::Gloves) FireTime = bSlam ? 9.f * HeroFrame : 2.f * HeroFrame;                      // the blow lands now
	SinceKick = 0.f;
}

void UDrogHeroAnim::SetReload(bool bOn, float Alpha, bool bPerRound)
{
	bReload = bOn && S.Over[2].Seq;
	if (!bReload) return;
	Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
	if (!bPerRound)
	{
		S.Over[2].Time = Alpha * S.Over[2].Seq->GetPlayLength();
		return;
	}
	// One round at a time: from the belt to the gun and back, over and over.
	float A = 16.f, B = 38.f;
	if (Weapon == EArenaWeapon::Revolver) { A = 38.f; B = 59.f; }
	else if (Weapon == EArenaWeapon::Shotgun) { A = 20.f; B = 41.f; }
	else if (Weapon == EArenaWeapon::Rocket) { A = 28.f; B = 60.f; }
	S.Over[2].Time = HeroFrame * (Alpha < 0.65f ? FMath::Lerp(A, B, Alpha / 0.65f) : FMath::Lerp(B, A, (Alpha - 0.65f) / 0.35f));
}

void UDrogHeroAnim::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt);
	const APawn* Pawn = TryGetPawnOwner();
	if (!Pawn) return;

	// ---- weapon
	IdleTime += Dt;
	EquipTime += Dt;
	SinceKick += Dt;
	if (S.Idle.Seq) S.Idle.Time = FMath::Fmod(IdleTime, S.Idle.Seq->GetPlayLength());
	FDrogHeroPose::FClip& Equip = S.Over[0];
	FDrogHeroPose::FClip& Fire = S.Over[1];
	FDrogHeroPose::FClip& Load = S.Over[2];
	if (Equip.Seq)
	{
		const float Len = Equip.Seq->GetPlayLength(), T = EquipTime * 1.7f;
		Equip.Time = FMath::Min(T, Len);
		Equip.Weight = T >= Len ? 0.f : FMath::Clamp((Len - T) / 0.15f, 0.f, 1.f);
	}
	if (Fire.Seq)
	{
		const float Len = Fire.Seq->GetPlayLength();
		FireTime += Dt;
		if (bLoopFire)
		{
			Fire.Time = FMath::Fmod(FireTime, Len);
			Fire.Weight = FMath::FInterpTo(Fire.Weight, SinceKick < 0.18f ? 1.f : 0.f, Dt, 18.f);
		}
		else
		{
			Fire.Time = FMath::Min(FireTime, Len);
			Fire.Weight = FireTime >= Len ? 0.f : FMath::Clamp((Len - FireTime) / 0.12f, 0.f, 1.f);
		}
	}
	Load.Weight = FMath::FInterpConstantTo(Load.Weight, bReload ? 1.f : 0.f, Dt, 7.f);

	// ---- legs: the nearest run plays, the hips turn by what is left. Standing, the feet stay planted until
	// the aim has turned far enough, then step round.
	const float Yaw = Pawn->GetActorRotation().Yaw;
	if (!bReady) { bReady = true; LastYaw = Yaw; }
	const float Turned = FRotator::NormalizeAxis(Yaw - LastYaw);
	LastYaw = Yaw;
	const FVector Vel = Pawn->GetVelocity();
	const float Speed = Vel.Size2D();
	const bool bMoving = Speed > 40.f, bDash = Speed > HeroDashSpeed;
	DashTime = bDash ? (DashTime > 0.5f ? 0.f : DashTime + Dt) : DashTime + Dt;
	HipYaw = FRotator::NormalizeAxis(HipYaw - Turned);
	if (bMoving)
	{
		const float Way = FRotator::NormalizeAxis(Vel.Rotation().Yaw - Yaw);
		if (FMath::Abs(FRotator::NormalizeAxis(Way - MoveDir * 90.f)) > 55.f) MoveDir = FMath::RoundToInt(FRotator::ClampAxis(Way) / 90.f) % 4;
		const float Rest = bDash ? FMath::Clamp(Way, -90.f, 90.f) : FRotator::NormalizeAxis(Way - MoveDir * 90.f);
		HipYaw += FRotator::NormalizeAxis(Rest - HipYaw) * (1.f - FMath::Exp(-14.f * Dt));
		bStepping = false;
	}
	else
	{
		if (FMath::Abs(HipYaw) > 35.f) bStepping = true;
		if (bStepping)
		{
			HipYaw = FMath::FInterpTo(HipYaw, 0.f, Dt, 9.f);
			if (FMath::Abs(HipYaw) < 4.f) bStepping = false;
		}
	}
	HipYaw = FMath::Clamp(HipYaw, -70.f, 70.f);

	// Ground speed of each run at this size (cm/s), so the feet do not slide.
	static const float Ground[4] = { 400.f, 300.f, 220.f, 300.f };
	static const TCHAR* Runs[4] = { TEXT("Body_Run_Fwd"), TEXT("Body_Run_Right"), TEXT("Body_Run_Bwd"), TEXT("Body_Run_Left") };
	const float Want = bMoving ? FMath::Clamp(Speed / 220.f, 0.4f, 1.f) : bStepping ? 0.3f : 0.f;
	MoveAlpha += (Want - MoveAlpha) * (1.f - FMath::Exp(-13.f * Dt));
	float Rate = 0.f, Total = 0.f;
	for (int32 D = 0; D < 4; ++D)
	{
		UAnimSequence* R = Clip(Runs[D]);
		MoveW[D] = FMath::FInterpConstantTo(MoveW[D], D == MoveDir ? 1.f : 0.f, Dt, 6.f);
		S.Move[D].Seq = R;
		S.Move[D].bLoop = true;
		if (!R) continue;
		Rate += MoveW[D] * (bMoving ? FMath::Clamp(Speed / Ground[D], 0.6f, 1.75f) : 1.f) / R->GetPlayLength();
		Total += MoveW[D];
	}
	Phase = FMath::Frac(Phase + Dt * Rate / FMath::Max(0.01f, Total));
	FDrogHeroPose::FClip& Dash = S.Move[4];
	Dash.Seq = Clip(TEXT("Body_Dash"));
	Dash.Weight = FMath::FInterpConstantTo(Dash.Weight, bDash ? 1.f : 0.f, Dt, 10.f);
	Dash.Time = FMath::Clamp(3.f * HeroFrame + DashTime * 1.2f, 0.f, 9.f * HeroFrame);
	for (int32 D = 0; D < 4; ++D)
	{
		S.Move[D].Weight = MoveW[D] / FMath::Max(0.01f, Total) * (1.f - Dash.Weight);
		if (S.Move[D].Seq) S.Move[D].Time = Phase * S.Move[D].Seq->GetPlayLength();
	}
	S.MoveAlpha = MoveAlpha;
	S.HipYaw = HipYaw;

	// ---- hit, death
	HitTime += Dt;
	S.Hit.Seq = Clip(TEXT("Body_Hit_Front"));
	const float HitLen = S.Hit.Seq ? S.Hit.Seq->GetPlayLength() : 0.f;
	S.Hit.Time = FMath::Min(HitTime, HitLen);
	S.Hit.Weight = HitTime < HitLen ? 0.8f : 0.f;
	DeadTime = bDead ? DeadTime + Dt : 0.f;
	S.Full.Seq = Clip(TEXT("Body_Death_Back"));
	S.Full.Time = S.Full.Seq ? FMath::Min(DeadTime, S.Full.Seq->GetPlayLength() - 0.001f) : 0.f;
	S.Full.Weight = FMath::FInterpConstantTo(S.Full.Weight, bDead ? 1.f : 0.f, Dt, 8.f);

	GetProxyOnGameThread<FDrogHeroAnimProxy>().S = S;
}

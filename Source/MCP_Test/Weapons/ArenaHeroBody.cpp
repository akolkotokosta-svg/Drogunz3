#include "ArenaHeroBody.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 HairNodes = 10;
	constexpr int32 HairSides = 5;
	constexpr float HairStep = 1.f / 90.f;

	FTransform HeroRefCS(const FReferenceSkeleton& Ref, int32 I)
	{
		FTransform T = FTransform::Identity;
		for (; I != INDEX_NONE; I = Ref.GetParentIndex(I)) T = T * Ref.GetRefBonePose()[I];
		return T;
	}

	FVector PushOutOfCapsule(const FVector& P, const FVector& A, const FVector& B, float R)
	{
		const FVector C = FMath::ClosestPointOnSegment(P, A, B);
		const FVector D = P - C;
		const float L = D.Size();
		return (L < R && L > 0.01f) ? C + D * (R / L) : P;
	}
}

UArenaHeroBody::UArenaHeroBody(const FObjectInitializer& Init) : Super(Init)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // the pose of this frame is final by then
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UArenaHeroBody::Setup(USkeletalMeshComponent* InSkel)
{
	Skel = InSkel;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetWorldTransform(FTransform::Identity);
	AddTickPrerequisiteComponent(InSkel);
	for (const TCHAR* Name : { TEXT("Idle"), TEXT("Jog_Fwd"), TEXT("Jog_Right"), TEXT("Jog_Bwd"), TEXT("Jog_Left") })
	{
		Moves.Add(LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/ParagonRevenant/Characters/Heroes/Revenant/Animations/%s.%s"), Name, Name)));
	}
	// Only the new hero is modelled for this hair (the Revenant mesh wears a hat).
	if (Skel && Skel->GetSkeletalMeshAsset() && Skel->GetSkeletalMeshAsset()->GetName().StartsWith(TEXT("SK_Hero"))) BuildHair();
}

UArenaHeroBody::FHand UArenaHeroBody::HandBasis(const USkeletalMeshComponent* InSkel, const TCHAR* Side)
{
	FHand R;
	R.Fingers = FVector::ForwardVector; R.IndexSide = FVector::RightVector; R.PalmDir = FVector::UpVector;
	R.Palm = FVector::ZeroVector; R.GunRot = FQuat::Identity;
	const FReferenceSkeleton& Ref = InSkel->GetSkeletalMeshAsset()->GetRefSkeleton();
	auto Bone = [&](const TCHAR* Name) { return Ref.FindBoneIndex(*FString::Printf(TEXT("%s_%s"), Name, Side)); };
	const int32 H = Bone(TEXT("hand")), M = Bone(TEXT("middle_01")), In = Bone(TEXT("index_01")), Pi = Bone(TEXT("pinky_01"));
	if (H == INDEX_NONE || M == INDEX_NONE || In == INDEX_NONE || Pi == INDEX_NONE) return R;
	const FTransform Hand = HeroRefCS(Ref, H);
	R.Fingers = Hand.InverseTransformPositionNoScale(HeroRefCS(Ref, M).GetLocation()).GetSafeNormal();
	R.IndexSide = Hand.InverseTransformVectorNoScale(HeroRefCS(Ref, In).GetLocation() - HeroRefCS(Ref, Pi).GetLocation());
	R.IndexSide = (R.IndexSide - R.Fingers * (R.IndexSide | R.Fingers)).GetSafeNormal();
	R.PalmDir = (R.Fingers ^ R.IndexSide).GetSafeNormal();
	// In the reference pose the palms face the body.
	const FVector Inwards = Hand.InverseTransformVectorNoScale(FVector(-FMath::Sign(Hand.GetLocation().X), 0.f, 0.f));
	if ((R.PalmDir | Inwards) < 0.f) R.PalmDir *= -1.f;
	R.Palm = R.Fingers * 8.5f + R.PalmDir * 3.8f;
	R.GunRot = FRotationMatrix::MakeFromYZ(R.Fingers, R.IndexSide).ToQuat();
	return R;
}

void UArenaHeroBody::SetGrip(UStaticMeshComponent* InGun, bool bInTwoHanded, bool bInShoulder, const FVector& InFore, const FVector& InHold)
{
	Gun = InGun;
	bTwoHanded = bInTwoHanded && InGun;
	bShoulder = bInShoulder && bTwoHanded;
	Fore = InFore;
	Hold = InHold;
	ReloadLeft = KickNow = 0.f;
	Draw = 1.f;
}

void UArenaHeroBody::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, TickType, Fn);
	if (!Skel || !Skel->GetSkeletalMeshAsset()) return;
	ApplyLocomotion(Dt);
	ApplyGrip(Dt);
	if (Locks.Num() > 0)
	{
		SimulateHair(Dt);
		DrawHair();
	}
}

// ============================================================================ two-handed grip
// Component-space transforms are edited in place after the animation finished: the renderer and the
// attached gun read them from there.
void UArenaHeroBody::SolveArm(const TCHAR* Side, const FVector& TargetCS, const FQuat* HandRotCS, float Alpha, const FVector& PoleCS)
{
	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 U = Ref.FindBoneIndex(*FString::Printf(TEXT("upperarm_%s"), Side));
	const int32 L = Ref.FindBoneIndex(*FString::Printf(TEXT("lowerarm_%s"), Side));
	const int32 H = Ref.FindBoneIndex(*FString::Printf(TEXT("hand_%s"), Side));
	TArray<FTransform>& CS = const_cast<TArray<FTransform>&>(Skel->GetComponentSpaceTransforms());
	if (U == INDEX_NONE || L == INDEX_NONE || H == INDEX_NONE || CS.Num() < Ref.GetNum()) return;

	const FTransform OldU = CS[U], OldL = CS[L], OldH = CS[H];
	const FVector A = OldU.GetLocation(), B = OldL.GetLocation(), C = OldH.GetLocation();
	const float LenU = FVector::Dist(A, B), LenL = FVector::Dist(B, C);
	const FVector Target = FMath::Lerp(C, TargetCS, Alpha);
	const FVector Dir = (Target - A).GetSafeNormal();
	const float Dist = FMath::Clamp(FVector::Dist(A, Target), FMath::Abs(LenU - LenL) + 1.f, (LenU + LenL) * 0.995f);
	// The elbow bends towards the animated elbow, pulled towards the pole.
	const FVector Bend = ((B - A) + PoleCS * (LenU * Alpha));
	FVector Side2 = (Bend - Dir * FVector::DotProduct(Bend, Dir)).GetSafeNormal();
	if (Side2.IsNearlyZero()) Side2 = -FVector::UpVector;
	const float Cos = FMath::Clamp((LenU * LenU + Dist * Dist - LenL * LenL) / (2.f * LenU * Dist), -1.f, 1.f);
	const FVector NewB = A + Dir * (LenU * Cos) + Side2 * (LenU * FMath::Sqrt(1.f - Cos * Cos));
	const FVector NewC = A + Dir * Dist;

	FTransform NewU = OldU, NewL = OldL, NewH = OldH;
	NewU.SetRotation((FQuat::FindBetweenVectors(B - A, NewB - A) * OldU.GetRotation()).GetNormalized());
	NewL.SetLocation(NewB);
	NewL.SetRotation((FQuat::FindBetweenVectors(C - B, NewC - NewB) * OldL.GetRotation()).GetNormalized());
	NewH.SetLocation(NewC);
	if (HandRotCS) NewH.SetRotation(FQuat::Slerp(OldH.GetRotation(), *HandRotCS, Alpha).GetNormalized());

	for (int32 I = U; I < Ref.GetNum(); ++I)
	{
		int32 Anc = I;
		while (Anc != INDEX_NONE && Anc != U && Anc != L && Anc != H) Anc = Ref.GetParentIndex(Anc);
		if (Anc == INDEX_NONE) continue;
		if (I == U) CS[I] = NewU;
		else if (I == L) CS[I] = NewL;
		else if (I == H) CS[I] = NewH;
		else CS[I] = CS[I].GetRelativeTransform(Anc == U ? OldU : Anc == L ? OldL : OldH) * (Anc == U ? NewU : Anc == L ? NewL : NewH);
	}
}

void UArenaHeroBody::RotateSubtree(const TCHAR* Bone, const FQuat& Q)
{
	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Root = Ref.FindBoneIndex(Bone);
	TArray<FTransform>& CS = const_cast<TArray<FTransform>&>(Skel->GetComponentSpaceTransforms());
	if (Root == INDEX_NONE || CS.Num() < Ref.GetNum()) return;
	const FVector Pivot = CS[Root].GetLocation();
	for (int32 I = Root; I < Ref.GetNum(); ++I)
	{
		int32 Anc = I;
		while (Anc > Root) Anc = Ref.GetParentIndex(Anc);
		if (Anc != Root) continue;
		CS[I].SetLocation(Pivot + Q.RotateVector(CS[I].GetLocation() - Pivot));
		CS[I].SetRotation((Q * CS[I].GetRotation()).GetNormalized());
	}
}

void UArenaHeroBody::CurlFingers(const TCHAR* Side, float Curl, float Alpha)
{
	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<FTransform>& CS = const_cast<TArray<FTransform>&>(Skel->GetComponentSpaceTransforms());
	const int32 H = Ref.FindBoneIndex(*FString::Printf(TEXT("hand_%s"), Side));
	if (H == INDEX_NONE || CS.Num() < Ref.GetNum()) return;
	const FHand Hand = HandBasis(Skel, Side);
	const FQuat HandRot = CS[H].GetRotation();
	const FVector Axis = HandRot.RotateVector((Hand.Fingers ^ Hand.PalmDir).GetSafeNormal());
	static const TCHAR* Names[] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb") };
	static const float Angles[3] = { 62.f, 72.f, 45.f };
	for (int32 F = 0; F < 5; ++F)
	{
		FTransform Parent = CS[H];
		for (int32 K = 0; K < 3; ++K)
		{
			const int32 I = Ref.FindBoneIndex(*FString::Printf(TEXT("%s_0%d_%s"), Names[F], K + 1, Side));
			if (I == INDEX_NONE) break;
			FTransform T = Ref.GetRefBonePose()[I] * Parent;
			const float Deg = F == 4 ? 22.f * Curl : Angles[K] * Curl;
			T.SetRotation((FQuat(Axis, FMath::DegreesToRadians(Deg)) * T.GetRotation()).GetNormalized());
			FTransform Out;
			Out.Blend(CS[I], T, Alpha);
			CS[I] = Out;
			Parent = T;
		}
	}
}

// ============================================================================ legs
// The hero faces the mouse and runs any way. One of the four jogs plays for the nearest direction and the
// hips turn by what is left, while the chest keeps facing the aim. Standing, the feet stay planted until
// the aim has turned far enough, then step round.
void UArenaHeroBody::ApplyLocomotion(float Dt)
{
	const AActor* Owner = GetOwner();
	const USkeleton* Skeleton = Skel->GetSkeletalMeshAsset()->GetSkeleton();
	if (bRelaxed || !Owner || !Skeleton || Moves.Num() != 5 || Moves.Contains(nullptr)) return;
	TArray<FTransform>& CS = const_cast<TArray<FTransform>&>(Skel->GetComponentSpaceTransforms());
	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	if (CS.Num() < Ref.GetNum()) return;

	const float Yaw = Aim.Rotation().Yaw;
	if (!bMoveReady) { bMoveReady = true; LastYaw = Yaw; }
	const float Turned = FRotator::NormalizeAxis(Yaw - LastYaw);
	LastYaw = Yaw;
	const FVector Vel = Owner->GetVelocity();
	const float Speed = Vel.Size2D();
	const bool bMoving = Speed > 40.f;
	const UAnimInstance* Anim = Skel->GetAnimInstance();
	const bool bDash = Anim && Anim->IsSlotActive(TEXT("DefaultSlot")); // a full-body animation (the dash)

	// Hips.
	HipYaw = FRotator::NormalizeAxis(HipYaw - Turned); // the feet stay where they are in the world
	if (bMoving)
	{
		const float Dir = FRotator::NormalizeAxis(Vel.Rotation().Yaw - Yaw);
		if (FMath::Abs(FRotator::NormalizeAxis(Dir - MoveDir * 90.f)) > 55.f) MoveDir = FMath::RoundToInt(FRotator::ClampAxis(Dir) / 90.f) % 4;
		const float Rest = bDash ? FMath::Clamp(Dir, -90.f, 90.f) : FRotator::NormalizeAxis(Dir - MoveDir * 90.f);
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

	// Weights and the shared phase. (Ground speed of each jog at this hero's size, cm/s.)
	static const float Ground[4] = { 440.f, 440.f, 380.f, 480.f };
	const float WantMove = bMoving ? FMath::Clamp(Speed / 260.f, 0.35f, 1.f) : bStepping ? 0.3f : 0.f;
	MoveAlpha += (WantMove - MoveAlpha) * (1.f - FMath::Exp(-12.f * Dt));
	float Rate = 0.f, Total = 0.f;
	for (int32 D = 0; D < 4; ++D)
	{
		MoveW[D] = FMath::FInterpConstantTo(MoveW[D], D == MoveDir ? 1.f : 0.f, Dt, 6.f);
		Rate += MoveW[D] * (bMoving ? FMath::Clamp(Speed / Ground[D], 0.5f, 1.7f) : 1.f) / Moves[D + 1]->GetPlayLength();
		Total += MoveW[D];
	}
	Phase = FMath::Frac(Phase + Dt * Rate / FMath::Max(0.01f, Total));
	IdleTime += Dt;
	BodyAlpha = FMath::FInterpConstantTo(BodyAlpha, bDash ? 0.f : 1.f, Dt, 9.f);

	// Sample and blend, in parent space. The fists keep their animated upper body.
	if (BodyAlpha > 0.f)
	{
		static const TCHAR* Lower[] = { TEXT("pelvis"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l"), TEXT("calf_twist_01_l"), TEXT("thigh_twist_01_l"), TEXT("thigh_twist_02_l"),
			TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r"), TEXT("calf_twist_01_r"), TEXT("thigh_twist_01_r"), TEXT("thigh_twist_02_r"),
			TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("neck_01"), TEXT("neck_02"), TEXT("head") };
		const int32 Count = Gun ? UE_ARRAY_COUNT(Lower) : 15;
		TArray<FTransform, TInlineAllocator<160>> Local;
		Local.SetNumUninitialized(Ref.GetNum());
		for (int32 I = 0; I < Ref.GetNum(); ++I)
		{
			const int32 P = Ref.GetParentIndex(I);
			Local[I] = P == INDEX_NONE ? CS[I] : CS[I].GetRelativeTransform(CS[P]);
		}
		float W[5] = { 1.f - MoveAlpha, 0.f, 0.f, 0.f, 0.f };
		for (int32 D = 0; D < 4; ++D) W[D + 1] = MoveAlpha * MoveW[D] / FMath::Max(0.01f, Total);
		for (int32 B = 0; B < Count; ++B)
		{
			const int32 I = Ref.FindBoneIndex(Lower[B]);
			const int32 SkelIdx = Skeleton->GetReferenceSkeleton().FindBoneIndex(Lower[B]);
			if (I == INDEX_NONE || SkelIdx == INDEX_NONE) continue;
			FVector Loc = FVector::ZeroVector;
			FQuat Rot(0.f, 0.f, 0.f, 0.f), First = FQuat::Identity;
			bool bFirst = true;
			for (int32 M = 0; M < 5; ++M)
			{
				if (W[M] < 0.005f) continue;
				const float Len = Moves[M]->GetPlayLength();
				FTransform T;
				Moves[M]->GetBoneTransform(T, FSkeletonPoseBoneIndex(SkelIdx), FAnimExtractContext(double(M == 0 ? FMath::Fmod(IdleTime, Len) : Phase * Len)), false);
				FQuat Q = T.GetRotation();
				if (bFirst) { First = Q; bFirst = false; }
				if ((Q | First) < 0.f) Q *= -1.f;
				Rot += Q * W[M];
				Loc += T.GetLocation() * W[M];
			}
			Rot.Normalize();
			FTransform Out;
			Out.Blend(Local[I], FTransform(Rot, Loc, Local[I].GetScale3D()), BodyAlpha);
			Local[I] = Out;
		}
		for (int32 I = 0; I < Ref.GetNum(); ++I)
		{
			const int32 P = Ref.GetParentIndex(I);
			CS[I] = P == INDEX_NONE ? Local[I] : Local[I] * CS[P];
		}
	}

	const FQuat Hips(FVector::UpVector, FMath::DegreesToRadians(HipYaw));
	const FQuat Back(FVector::UpVector, FMath::DegreesToRadians(-HipYaw / 3.f));
	RotateSubtree(TEXT("pelvis"), Hips);
	RotateSubtree(TEXT("spine_01"), Back);
	RotateSubtree(TEXT("spine_02"), Back);
	RotateSubtree(TEXT("spine_03"), Back);
	Skel->UpdateChildTransforms();
	Skel->MarkRenderDynamicDataDirty();
}

// ============================================================================ arms
void UArenaHeroBody::ApplyGrip(float Dt)
{
	GripAlpha = FMath::FInterpConstantTo(GripAlpha, Gun && !bRelaxed ? 1.f : 0.f, Dt, 6.f);
	TwoAlpha = FMath::FInterpConstantTo(TwoAlpha, bTwoHanded ? 1.f : 0.f, Dt, 6.f);
	KickNow *= FMath::Exp(-11.f * Dt);
	Draw *= FMath::Exp(-9.f * Dt);
	ReloadLeft = FMath::Max(0.f, ReloadLeft - Dt);
	if (!Gun || GripAlpha <= 0.f) return;
	const float Alpha = FMath::SmoothStep(0.f, 1.f, GripAlpha);
	const float Two = FMath::SmoothStep(0.f, 1.f, TwoAlpha);
	const FTransform ToWorld = Skel->GetComponentTransform();
	const FVector Up = FVector::UpVector;
	FVector Fwd = ToWorld.InverseTransformVectorNoScale(Aim).GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) Fwd = FVector(0.f, 1.f, 0.f);
	const FVector Right = Up ^ Fwd;
	auto At = [this](const TCHAR* Bone) { return Skel->GetSocketTransform(Bone, RTS_Component).GetLocation(); };

	const float ReloadT = ReloadLeft > 0.f ? 1.f - ReloadLeft / ReloadTime : 1.f;
	const float Dip = FMath::Max(FMath::Sin(ReloadT * PI), 0.f);
	const float Touch = FMath::SmoothStep(0.05f, 0.15f, ReloadT) * (1.f - FMath::SmoothStep(0.9f, 1.f, ReloadT));
	const float Duel = (1.f - Two) * (1.f - Touch); // the one-handed stance: side on, arm out, free arm back for balance
	const float PitchDeg = KickNow * FMath::Lerp(4.f, 10.f, Duel) - Dip * 20.f - Draw * 45.f;
	const FVector Barrel = FQuat(Right, FMath::DegreesToRadians(-PitchDeg)).RotateVector(Fwd);
	const FQuat Cant(Barrel, FMath::DegreesToRadians(14.f * Duel)); // a handgun tips inwards a little
	const FQuat GunRot = FRotationMatrix::MakeFromYZ(Barrel, Cant.RotateVector(Up)).ToQuat();
	const FHand HandL = HandBasis(Skel, TEXT("l")), HandR = HandBasis(Skel, TEXT("r"));
	const FQuat GunHandRot = GunRot * HandR.GunRot.Inverse();

	// 1. The chest turns: bladed behind a long gun (right shoulder back), the other way behind a handgun. The head
	//    keeps its direction, and leans to the sights of a shouldered gun.
	const FVector Shoulders = (At(TEXT("upperarm_r")) - At(TEXT("upperarm_l"))).GetSafeNormal2D();
	const FVector Want = (Right + Fwd * FMath::Lerp(-0.05f + Duel * 0.6f, -0.45f, Two)).GetSafeNormal();
	const float Yaw = FMath::Clamp(FMath::Atan2((Shoulders ^ Want).Z, Shoulders | Want), -1.3f, 1.3f) * Alpha;
	const FQuat Third(Up, Yaw / 3.f);
	RotateSubtree(TEXT("spine_01"), Third);
	RotateSubtree(TEXT("spine_02"), Third);
	RotateSubtree(TEXT("spine_03"), Third);
	RotateSubtree(TEXT("neck_01"), FQuat(Up, -Yaw));
	const FQuat Proud(Right, FMath::DegreesToRadians(-(5.f + KickNow * 3.f) * Duel * Alpha)); // leans back, chest out
	RotateSubtree(TEXT("spine_02"), Proud);
	RotateSubtree(TEXT("neck_01"), Proud.Inverse());
	if (bShoulder) RotateSubtree(TEXT("neck_01"), FQuat((Up ^ Right).GetSafeNormal(), FMath::DegreesToRadians(9.f * Alpha)));

	// 2. The gun, placed from the shoulders.
	const FVector Mid = (At(TEXT("upperarm_l")) + At(TEXT("upperarm_r"))) * 0.5f;
	FVector Palm = Mid + Fwd * (Hold.X - KickNow * 4.f - Draw * 10.f) + Right * Hold.Y + Up * (Hold.Z - Dip * 6.f - Draw * 22.f);

	if (!bTwoHanded)
	{
		// Arm's length from the right shoulder, towards the middle; drawn in to reload.
		const FVector Sh = At(TEXT("upperarm_r")), El = At(TEXT("lowerarm_r"));
		const float ArmLen = FVector::Dist(Sh, El) + FVector::Dist(El, At(TEXT("hand_r")));
		const FVector Out = (Fwd - Right * 0.1f + Up * (0.02f + KickNow * 0.1f)).GetSafeNormal();
		const FVector Wrist = Sh + Out * (ArmLen * 0.955f - KickNow * 7.f - Draw * 16.f) + Up * (FMath::Sin(IdleTime * 1.8f) * 0.6f - Draw * 26.f);
		Palm = FMath::Lerp(Wrist + GunHandRot.RotateVector(HandR.Palm), Palm - Fwd * 18.f - Up * 6.f, Touch);
	}

	// The free hand under the gun: fingers across, index side to the muzzle, so the palm faces up.
	FVector Across = Right + Up * 0.25f;
	Across = (Across - Barrel * (Across | Barrel)).GetSafeNormal();
	const FQuat Local = FRotationMatrix::MakeFromXY(HandL.Fingers, HandL.IndexSide).ToQuat();
	const FQuat HoldRot = FRotationMatrix::MakeFromXY(Across, Barrel).ToQuat() * Local.Inverse();
	const FVector ForeCS = bTwoHanded ? GunRot.RotateVector(Fore) : -Up * 6.f; // a handgun is only touched to reload it
	const FVector WristFromPalm = HoldRot.RotateVector(HandL.Palm);
	if (bTwoHanded)
	{
		const float Reach = 69.f;
		const FVector ToWrist = Palm + ForeCS - WristFromPalm - At(TEXT("upperarm_l"));
		if (ToWrist.Size() > Reach)
		{
			const float Ahead = ToWrist | Fwd;
			const float Side2 = (ToWrist - Fwd * Ahead).SizeSquared();
			Palm -= Fwd * FMath::Clamp(Ahead - FMath::Sqrt(FMath::Max(0.f, Reach * Reach - Side2)), 0.f, 12.f);
		}
	}
	// Read before the arms move: a relaxed arm swings against the legs.
	const float Swing = FMath::Clamp((At(TEXT("foot_r")) - At(TEXT("foot_l"))) | Fwd, -70.f, 70.f) * 0.3f * MoveAlpha;

	SolveArm(TEXT("r"), Palm - GunHandRot.RotateVector(HandR.Palm), &GunHandRot, Alpha, -Up * 1.1f + Right * 0.7f);
	CurlFingers(TEXT("r"), 1.f, Alpha);

	// 3. The other hand: on the gun, hanging beside a handgun, or fetching a magazine from the belt.
	const float Fetch = FMath::SmoothStep(0.15f, 0.4f, ReloadT) * (1.f - FMath::SmoothStep(0.6f, 0.9f, ReloadT));
	const FVector Belt = At(TEXT("pelvis")) - Right * 20.f + Fwd * 10.f + Up * 12.f;
	// Beside a handgun the free arm is thrown low and back, opposite the gun, as a clenched fist.
	const FVector ShL = At(TEXT("upperarm_l")), ElL = At(TEXT("lowerarm_l"));
	const float ArmL = FVector::Dist(ShL, ElL) + FVector::Dist(ElL, At(TEXT("hand_l")));
	const FVector Low = (-Up * 0.88f - Right * 0.4f - Fwd * 0.22f).GetSafeNormal();
	const FVector Relaxed = ShL + Low * (ArmL * (0.95f - MoveAlpha * 0.08f)) + Fwd * Swing;
	const FVector OnGun = Palm + ForeCS - WristFromPalm;
	const float Held = FMath::Max(Two, Touch);
	const FVector Wrist = FMath::Lerp(FMath::Lerp(Relaxed, OnGun, Held), Belt, Fetch);
	const FQuat HangRot = FRotationMatrix::MakeFromXY((Low + Fwd * 0.3f).GetSafeNormal(), Fwd).ToQuat() * Local.Inverse();
	const FQuat FreeRot = FQuat::Slerp(HangRot, HoldRot, Held * (1.f - Fetch));
	const FVector Pole = FMath::Lerp(-Fwd * 1.5f, -Up * 1.2f - Right * 0.5f, Held);
	SolveArm(TEXT("l"), Wrist, &FreeRot, Alpha, Pole);
	CurlFingers(TEXT("l"), FMath::Lerp(0.6f, 1.f, Duel), Alpha);

	Skel->UpdateChildTransforms();
	Skel->MarkRenderDynamicDataDirty();
}

// ============================================================================ hair
void UArenaHeroBody::BuildHair()
{
	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Head = Ref.FindBoneIndex(TEXT("head"));
	if (Head == INDEX_NONE) return;
	const FTransform HeadRef = HeroRefCS(Ref, Head);
	FRandomStream Rand(7);

	// Roots cover the back of the head around the hair tie (reference pose: the hero faces +Y).
	constexpr int32 Rows = 5, Cols = 9;
	for (int32 R = 0; R < Rows; ++R)
	{
		for (int32 C = 0; C < Cols; ++C)
		{
			const float U = (C + 0.5f + (R % 2) * 0.35f - 0.15f) / Cols * 2.f - 1.f; // -1..1 across
			FLock& K = Locks.AddDefaulted_GetRef();
			const FVector Root(U * 8.f, -14.5f + FMath::Abs(U) * 3.5f, 204.5f - R * 3.4f);
			const FVector Rest = FVector(U * 0.12f, -0.5f, -1.f + R * 0.05f).GetSafeNormal();
			K.RootLocal = HeadRef.InverseTransformPosition(Root);
			K.RestLocal = HeadRef.InverseTransformVectorNoScale(Rest);
			K.SegLen = (Rand.FRandRange(44.f, 60.f) - FMath::Abs(U) * 8.f) / (HairNodes - 1);
			K.Radius = Rand.FRandRange(1.7f, 2.4f);
			const float Shade = Rand.FRandRange(0.75f, 1.3f);
			K.Color = FLinearColor(0.085f * Shade, 0.058f * Shade, 0.04f * Shade).ToFColor(false);
			K.P.SetNumZeroed(HairNodes);
			K.Prev.SetNumZeroed(HairNodes);
		}
	}

	const int32 Ring = HairSides;
	Verts.SetNumZeroed(Locks.Num() * HairNodes * Ring);
	Normals.SetNumZeroed(Verts.Num());
	TArray<int32> Tris;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	for (int32 L = 0; L < Locks.Num(); ++L)
	{
		const int32 Base = L * HairNodes * Ring;
		for (int32 N = 0; N < HairNodes; ++N)
		{
			for (int32 S = 0; S < Ring; ++S)
			{
				UVs.Add(FVector2D(float(S) / Ring, float(N) / (HairNodes - 1)));
				Colors.Add(Locks[L].Color);
				if (N + 1 == HairNodes) continue;
				const int32 A = Base + N * Ring + S, B = Base + N * Ring + (S + 1) % Ring;
				Tris.Append({ A, A + Ring, B, B, A + Ring, B + Ring });
			}
		}
	}
	CreateMeshSection(0, Verts, Tris, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Characters/Hero/New/M_HeroHair.M_HeroHair")))
	{
		SetMaterial(0, Mat);
	}
}

void UArenaHeroBody::SimulateHair(float Dt)
{
	const FTransform Head = Skel->GetSocketTransform(TEXT("head"));
	const float Scale = Skel->GetComponentScale().X;
	const FVector NewRoot = Head.TransformPosition(Locks[0].RootLocal);
	if (!bHairReady || FVector::DistSquared(NewRoot, Locks[0].P[0]) > FMath::Square(250.f))
	{
		// First frame, or a teleport: hang it straight.
		for (FLock& K : Locks)
		{
			const FVector Root = Head.TransformPosition(K.RootLocal);
			const FVector Dir = Head.TransformVectorNoScale(K.RestLocal);
			for (int32 N = 0; N < HairNodes; ++N) K.P[N] = K.Prev[N] = Root + Dir * (K.SegLen * Scale * N);
		}
		bHairReady = true;
		Accum = 0.f;
	}

	// Body shapes the hair slides over.
	const FVector Neck = Skel->GetSocketLocation(TEXT("neck_01"));
	const FVector Belly = Skel->GetSocketLocation(TEXT("spine_01"));
	const FVector ArmL = Skel->GetSocketLocation(TEXT("upperarm_l")), ArmR = Skel->GetSocketLocation(TEXT("upperarm_r"));
	const FVector HeadPos = Head.GetLocation();
	// The back: a plane behind the spine, square to the shoulders.
	const FVector BackUp = (Neck - Belly).GetSafeNormal();
	const FVector Lateral = (ArmR - ArmL).GetSafeNormal();
	const FVector BackDir = FVector::CrossProduct(BackUp, Lateral).GetSafeNormal() *
		(FVector::DotProduct(FVector::CrossProduct(BackUp, Lateral), Head.TransformVectorNoScale(Locks[0].RestLocal)) < 0.f ? -1.f : 1.f);
	const FVector Skull = HeadPos + (HeadPos - Neck).GetSafeNormal() * (13.f * Scale);

	Accum = FMath::Min(Accum + Dt, HairStep * 6.f);
	const int32 Steps = FMath::FloorToInt(Accum / HairStep);
	Accum -= Steps * HairStep;
	const float Time = GetWorld()->GetTimeSeconds();
	TArray<FVector, TInlineAllocator<48>> From;
	for (const FLock& K : Locks) From.Add(K.P[0]);

	for (int32 Step = 1; Step <= Steps; ++Step)
	{
		const float T = float(Step) / Steps;
		// The locks hold together as one mane: none strays far from the middle of the bunch.
		for (int32 N = 2; N < HairNodes; ++N)
		{
			FVector Mean = FVector::ZeroVector;
			for (const FLock& K : Locks) Mean += K.P[N];
			Mean /= Locks.Num();
			const float Spread = (9.f - N * 0.35f) * Scale;
			for (FLock& K : Locks)
			{
				const FVector Off = K.P[N] - Mean;
				K.P[N] = FMath::Lerp(K.P[N], Mean + Off.GetClampedToMaxSize(Spread), 0.25f);
			}
		}
		for (int32 L = 0; L < Locks.Num(); ++L)
		{
			FLock& K = Locks[L];
			const FVector Root = FMath::Lerp(From[L], Head.TransformPosition(K.RootLocal), T);
			const FVector Rest = Head.TransformVectorNoScale(K.RestLocal);
			const FVector Wind(FMath::Sin(Time * 1.7f + L * 0.4f) * 60.f, FMath::Cos(Time * 1.3f + L * 0.7f) * 60.f, 0.f);
			const float Seg = K.SegLen * Scale;
			for (int32 N = 1; N < HairNodes; ++N)
			{
				const FVector Vel = (K.P[N] - K.Prev[N]) * 0.955f;
				K.Prev[N] = K.P[N];
				K.P[N] += Vel + (FVector(0.f, 0.f, -1300.f) + Wind) * (HairStep * HairStep);
			}
			K.P[0] = K.Prev[0] = Root;
			for (int32 It = 0; It < 3; ++It)
			{
				for (int32 N = 1; N < HairNodes; ++N)
				{
					// Near the root the lock keeps its styled direction.
					const float Stiff = N == 1 ? 0.5f : N == 2 ? 0.12f : N == 3 ? 0.03f : 0.f;
					if (Stiff > 0.f) K.P[N] = FMath::Lerp(K.P[N], K.P[N - 1] + Rest * Seg, Stiff);
					const FVector D = K.P[N] - K.P[N - 1];
					const float Len = FMath::Max(D.Size(), 0.01f);
					if (N == 1) K.P[N] = K.P[0] + D * (Seg / Len);
					else
					{
						const FVector Fix = D * ((Len - Seg) / Len * 0.5f);
						K.P[N - 1] += N - 1 == 0 ? FVector::ZeroVector : Fix;
						K.P[N] -= Fix;
					}
					K.P[N] = PushOutOfCapsule(K.P[N], Skull, Skull, 11.5f * Scale);
					const FVector Rel = K.P[N] - Neck;
					if (FVector::DotProduct(Rel, BackUp) < 4.f * Scale)
					{
						const float Depth = 12.f * Scale - FVector::DotProduct(Rel, BackDir);
						if (Depth > 0.f) K.P[N] += BackDir * Depth;
					}
				}
			}
			// Hard length limit, root to tip, so a dash can't stretch it.
			for (int32 N = 1; N < HairNodes; ++N)
			{
				K.P[N] = K.P[N - 1] + (K.P[N] - K.P[N - 1]).GetClampedToMaxSize(Seg * 1.05f);
			}
		}
	}
	if (Steps == 0)
	{
		for (FLock& K : Locks) K.P[0] = K.Prev[0] = Head.TransformPosition(K.RootLocal);
	}
}

void UArenaHeroBody::DrawHair()
{
	const float Scale = Skel->GetComponentScale().X;
	const FVector Origin = Skel->GetSocketLocation(TEXT("head"));
	SetWorldLocation(Origin);
	int32 V = 0;
	for (const FLock& K : Locks)
	{
		for (int32 N = 0; N < HairNodes; ++N)
		{
			const FVector D = (K.P[FMath::Min(N + 1, HairNodes - 1)] - K.P[FMath::Max(N - 1, 0)]).GetSafeNormal();
			FVector X = FVector::CrossProduct(D, FVector(0.31f, 0.95f, 0.f)).GetSafeNormal();
			if (X.IsNearlyZero()) X = FVector::ForwardVector;
			const FVector Y = FVector::CrossProduct(D, X);
			const float T = float(N) / (HairNodes - 1);
			const float R = Scale * K.Radius * FMath::Max(0.04f, (0.8f + 0.4f * FMath::Sin(T * PI)) * (1.f - T * T * T));
			for (int32 S = 0; S < HairSides; ++S, ++V)
			{
				const float A = 2.f * PI * S / HairSides;
				Normals[V] = X * FMath::Cos(A) + Y * FMath::Sin(A);
				Verts[V] = K.P[N] + Normals[V] * R - Origin;
			}
		}
	}
	UpdateMeshSection(0, Verts, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

#include "ArenaWardrobe.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Progression/ArenaProgressionSubsystem.h"

// The hero's reference pose: he faces +Y, his left is +X, +Z is up.
namespace
{
	constexpr float StepTime = 1.f / 90.f;
	constexpr int32 MaxSparks = 420;
	const FName HeadBone(TEXT("head")), ChestBone(TEXT("spine_03")), HipBone(TEXT("pelvis")), NeckBone(TEXT("neck_01"));
	const FVector SkullCenter(0.f, -2.3f, 172.5f);

	FColor Pack(const FLinearColor& C, float Glow)
	{
		FLinearColor L = C.GetClamped();
		L.A = FMath::Clamp(Glow, 0.f, 1.f);
		return L.ToFColor(false);
	}

	FVector PushOut(const FVector& P, const FVector& A, const FVector& B, float R)
	{
		const FVector D = P - FMath::ClosestPointOnSegment(P, A, B);
		const float L = D.Size();
		return L < R && L > 0.01f ? P + D * ((R - L) / L) : P;
	}

	UMaterialInterface* Mat(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Arena/FX/Cosmetics/%s.%s"), Name, Name));
	}

	UArenaProgressionSubsystem* Progress(const UObject* Ctx)
	{
		const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
		UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UArenaProgressionSubsystem>() : nullptr;
	}
}

// ============================================================================ what is worn
UArenaWardrobe::UArenaWardrobe(const FObjectInitializer& Init) : Super(Init)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // the pose of this frame is final by then
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetBoundsScale(3.f);
}

void UArenaWardrobe::Setup(USkeletalMeshComponent* InSkel)
{
	Skel = InSkel;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetWorldTransform(FTransform::Identity);
	AddTickPrerequisiteComponent(InSkel);
	Sparks = NewObject<UInstancedStaticMeshComponent>(GetOwner());
	Sparks->SetupAttachment(this);
	Sparks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sparks->SetCanEverAffectNavigation(false);
	Sparks->SetCastShadow(false);
	Sparks->SetBoundsScale(6.f);
	Sparks->NumCustomDataFloats = 5;
	Sparks->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Sparks->SetMaterial(0, Mat(TEXT("M_Sparkle")));
	Sparks->RegisterComponent();
}

FTransform UArenaWardrobe::RefCS(FName Bone) const
{
	const FReferenceSkeleton& Ref = Skel->GetSkeletalMeshAsset()->GetRefSkeleton();
	FTransform T = FTransform::Identity;
	for (int32 i = Ref.FindBoneIndex(Bone); i != INDEX_NONE; i = Ref.GetParentIndex(i)) T = T * Ref.GetRefBonePose()[i];
	return T;
}

int32 UArenaWardrobe::GunStep(EArenaWeapon W) const
{
	const UArenaProgressionSubsystem* P = Progress(this);
	return P ? P->GunStyle(W) : 0;
}

UArenaWardrobe::FChain& UArenaWardrobe::Chain(FName Bone, const FVector& At, const FVector& Dir, int32 N, float Length, float R0, float R1)
{
	const FTransform Ref = RefCS(Bone);
	FChain& K = Chains.AddDefaulted_GetRef();
	K.Bone = Bone;
	K.Root = Ref.InverseTransformPosition(At);
	K.Dir = Ref.InverseTransformVectorNoScale(Dir.GetSafeNormal());
	K.Seg = Length / (N - 1);
	K.R0 = R0;
	K.R1 = R1;
	K.Phase = Chains.Num() * 1.7f;
	K.P.SetNumZeroed(N);
	K.Prev.SetNumZeroed(N);
	return K;
}

/** A sheet that hangs from an arc around the body: Angle to either side of the spine. */
UArenaWardrobe::FCloth& UArenaWardrobe::Cloth(FName Bone, int32 W, int32 H, float Angle, const FVector& Center, float RX, float RY, float Length, float Flare)
{
	const FTransform Ref = RefCS(Bone);
	FCloth& K = Cloths.AddDefaulted_GetRef();
	K.Bone = Bone;
	K.W = W;
	K.H = H;
	K.SegH = Length / (H - 1);
	K.Flare = Flare;
	for (int32 c = 0; c < W; ++c)
	{
		const float A = FMath::Lerp(-Angle, Angle, float(c) / (W - 1));
		const FVector O(FMath::Sin(A), -FMath::Cos(A), 0.f);
		K.Pin.Add(Ref.InverseTransformPosition(Center + O * FVector(RX, RY, 0.f)));
		K.Out.Add(Ref.InverseTransformVectorNoScale(O));
		K.Cut.Add(H - 1);
	}
	for (int32 r = 0; r < H; ++r) K.RowW.Add(2.f * Angle * (0.5f * (RX + RY) + Flare * r / (H - 1)) / (W - 1));
	K.P.SetNumZeroed(W * H);
	K.Prev.SetNumZeroed(W * H);
	return K;
}

void UArenaWardrobe::AddPiece(const FArenaCosmetic& C)
{
	const bool bTumor = C.Look == EArenaLook::Tumor;
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, bTumor ? TEXT("/Game/Arena/FX/Tumor/SM_Tumor.SM_Tumor") : *FString::Printf(TEXT("/Game/Arena/FX/Cosmetics/SM_%s.SM_%s"), *C.Mesh, *C.Mesh));
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, bTumor ? TEXT("/Game/Arena/FX/Tumor/M_Tumor.M_Tumor") : TEXT("/Game/Arena/FX/Monsters/M_Monster.M_Monster"));
	if (!SM || !M) return;
	const FName Bone = C.Wear == EArenaWear::Back ? ChestBone : HeadBone;
	UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(GetOwner());
	P->SetStaticMesh(SM);
	P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCanEverAffectNavigation(false);
	P->SetupAttachment(Skel, Bone);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, this);
	if (bTumor)
	{
		TumorMat = D;
		const FTransform Ref = RefCS(Bone);
		P->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZX(FVector(0.f, -1.f, 0.1f), FVector(0.f, 0.f, -1.f)).ToQuat(), FVector(0.f, -15.f, 130.f), FVector(0.17f)).GetRelativeTransform(Ref));
	}
	else
	{
		D->SetVectorParameterValue(TEXT("Flesh"), C.Base);
		D->SetVectorParameterValue(TEXT("Bone"), C.Trim);
		D->SetVectorParameterValue(TEXT("Glow"), C.Glow);
		D->SetScalarParameterValue(TEXT("GlowPower"), 0.6f);
		D->SetScalarParameterValue(TEXT("Rim"), 0.04f);
		const FTransform Ref = RefCS(Bone);
		// Sculpted facing +X around the bone.
		P->SetRelativeTransform(FTransform(FRotator(0.f, 90.f, 0.f), Ref.GetLocation()).GetRelativeTransform(Ref));
	}
	P->SetMaterial(0, D);
	P->RegisterComponent();
	Pieces.Add(P);
}

void UArenaWardrobe::AddHair(const FArenaCosmetic& C)
{
	FRandomStream R(C.Variant * 31 + 7);
	// A point on the scalp: Around 0 = forehead, PI = nape; Up 0 = brow line, PI/2 = crown.
	auto Scalp = [](float Around, float Up) { return FVector(FMath::Sin(Around) * FMath::Cos(Up) * 12.2f, FMath::Cos(Around) * FMath::Cos(Up) * 13.2f, FMath::Sin(Up) * 12.4f); };
	auto Lock = [&](const FVector& N, const FVector& Dir, int32 Nodes, float Len, float R0, float R1) -> FChain&
	{
		FChain& K = Chain(HeadBone, SkullCenter + N, Dir, Nodes, Len, R0, R1);
		const float Shade = R.FRandRange(0.7f, 1.25f);
		K.C0 = C.Base * Shade;
		K.C1 = C.Trim * Shade;
		return K;
	};
	if (C.Variant == 1) // mohawk
	{
		for (int32 i = 0; i < 17; ++i)
		{
			const float T = i / 16.f, A = FMath::Lerp(0.45f, PI + 0.1f, T);
			const FVector N(R.FRandRange(-1.f, 1.f), FMath::Cos(A) * 13.2f, FMath::Sin(A) * 12.4f + 1.f);
			FChain& K = Lock(N, N + FVector(R.FRandRange(-1.f, 1.f), -2.f, 4.f), 7, 21.f + 9.f * FMath::Sin(T * PI), 3.f, 0.5f);
			K.Stiff = 0.5f;
			K.Gravity = -200.f;
			K.Glow = 0.35f;
		}
		return;
	}
	const int32 Count = C.Variant == 2 ? 30 : C.Variant == 4 ? 15 : C.Variant == 3 ? 36 : 46;
	for (int32 i = 0; i < Count; ++i)
	{
		const float U = (i + 0.5f) / Count;
		float Around = FMath::Fmod(i * 2.39996f, 2.f * PI);
		float Up = FMath::Asin(FMath::Lerp(0.2f, 0.97f, U));
		if (FMath::Abs(FMath::FindDeltaAngleRadians(0.f, Around)) < 1.0f) Around += PI; // the face stays free
		const FVector N = Scalp(Around, Up);
		FVector Dir = N.GetSafeNormal() + FVector(0.f, -0.45f, -0.55f);
		switch (C.Variant)
		{
		case 2: { FChain& K = Lock(N, Dir, 10, R.FRandRange(40.f, 54.f), 2.5f, 1.5f); K.Stiff = 0.05f; break; }
		case 3: { FChain& K = Lock(N, N.GetSafeNormal() + FVector(0, -0.4f, 1.f), 8, R.FRandRange(22.f, 40.f), 3.2f, 0.1f); K.Gravity = 620.f; K.Wriggle = 900.f; K.Stiff = 0.05f; K.Glow = 0.95f; break; }
		case 4: { FChain& K = Lock(N, N.GetSafeNormal() + FVector(0, -0.15f, 0.1f), 12, R.FRandRange(38.f, 54.f), 2.6f, 1.9f); K.Gravity = -60.f; K.Wriggle = 1500.f; K.Stiff = 0.12f; K.bHead = true; K.Glow = 0.3f; break; }
		case 5: { FChain& K = Lock(N, Dir, 12, R.FRandRange(60.f, 84.f), 1.8f, 0.1f); K.Gravity = 30.f; K.Wriggle = 320.f; K.Stiff = 0.04f; K.Glow = 0.5f; break; }
		default: { FChain& K = Lock(N, Dir, 12, R.FRandRange(50.f, 72.f), 1.9f, 0.15f); K.Stiff = 0.04f; K.Glow = C.Glow.R > 0.5f ? 0.15f : 0.f; break; }
		}
	}
}

void UArenaWardrobe::AddCloth(const FArenaCosmetic& C)
{
	FRandomStream R(11);
	auto Paint = [&](FCloth& K, float Glow) { K.C0 = C.Base; K.C1 = C.Trim; K.Glow = Glow; };
	const float Hem = C.Glow.GetLuminance() > 0.05f ? 0.8f : 0.f;
	switch (C.Variant)
	{
	case 0: // a robe: a long full skirt and a mantle over the shoulders
		{
			FCloth& Skirt = Cloth(HipBone, 39, 16, 2.85f, FVector(0.f, -2.f, 108.f), 25.f, 21.f, 100.f, 46.f);
			Skirt.Bell = 38.f;
			Paint(Skirt, Hem);
		}
		Paint(Cloth(ChestBone, 27, 11, 1.95f, FVector(0.f, -2.5f, 151.f), 20.f, 14.f, 56.f, 24.f), Hem);
		break;
	case 1:
		Paint(Cloth(ChestBone, 29, 22, 1.75f, FVector(0.f, -2.5f, 152.f), 20.f, 14.f, 146.f, 52.f), Hem);
		break;
	case 2:
	{
		FCloth& K = Cloth(ChestBone, 31, 22, 1.8f, FVector(0.f, -2.5f, 152.f), 20.f, 14.f, 140.f, 60.f);
		Paint(K, Hem);
		for (int32 c = 0; c < K.W; ++c) K.Cut[c] = FMath::RoundToInt((K.H - 1) * R.FRandRange(c % 3 == 0 ? 0.5f : 0.72f, 1.f));
		break;
	}
	case 3: // drags on the floor
		Paint(Cloth(ChestBone, 33, 28, 1.7f, FVector(0.f, -2.5f, 152.f), 19.f, 14.f, 218.f, 82.f), Hem);
		{
			FCloth& K = Cloth(ChestBone, 27, 7, 2.2f, FVector(0.f, -2.f, 153.5f), 18.f, 13.f, 28.f, 15.f);
			K.C0 = C.Trim * 0.6f;
			K.C1 = C.Trim;
			K.Glow = 0.1f;
		}
		break;
	default: // a scarf: round the neck, two long ends
		Paint(Cloth(NeckBone, 17, 4, 3.0f, FVector(0.f, -3.5f, 158.f), 10.5f, 10.5f, 10.f, 3.f), 0.f);
		Paint(Cloth(NeckBone, 4, 19, 0.28f, FVector(-4.f, -2.f, 155.f), 14.f, 14.f, 118.f, 3.f), 0.f);
		Paint(Cloth(NeckBone, 4, 17, 0.28f, FVector(5.f, -2.f, 155.f), 14.f, 14.f, 96.f, 3.f), 0.f);
		break;
	}
}

void UArenaWardrobe::AddBack(const FArenaCosmetic& C)
{
	FRandomStream R(5);
	if (C.Look == EArenaLook::Tentacles)
	{
		const int32 N = C.Variant ? 10 : 7;
		for (int32 i = 0; i < N; ++i)
		{
			const float A = (i + 0.5f) / N * 2.f * PI;
			const FVector D(FMath::Cos(A), -0.9f, FMath::Sin(A) * 0.9f + 0.25f);
			FChain& K = Chain(ChestBone, FVector(FMath::Cos(A) * 8.f, -15.f, 130.f + FMath::Sin(A) * 10.f), D, 15, (C.Variant ? 145.f : 112.f) * R.FRandRange(0.85f, 1.1f), C.Variant ? 6.2f : 5.4f, 0.8f);
			K.Gravity = -110.f;
			K.Wriggle = 1100.f;
			K.Stiff = 0.1f;
			K.C0 = C.Base;
			K.C1 = C.Variant ? FMath::Lerp(C.Trim, C.Glow, 0.6f) : C.Glow;
			K.Glow = 0.9f;
		}
	}
	else if (C.Look == EArenaLook::Tails)
	{
		for (int32 i = 0; i < 9; ++i)
		{
			const float A = FMath::Lerp(-1.45f, 1.45f, i / 8.f);
			FChain& K = Chain(HipBone, FVector(FMath::Sin(A) * 5.f, -13.f, 95.f), FVector(FMath::Sin(A) * 1.3f, -0.9f, FMath::Cos(A) * 1.1f), 13, 100.f + 18.f * FMath::Cos(A), 2.5f, 0.4f);
			K.Bulge = 3.4f;
			K.Gravity = -60.f;
			K.Wriggle = 330.f;
			K.Stiff = 0.12f;
			K.C0 = C.Base;
			K.C1 = C.Trim;
			K.Glow = 0.8f;
		}
	}
	else if (C.Look == EArenaLook::Chains)
	{
		for (int32 i = 0; i < 6; ++i)
		{
			const float X = (i - 2.5f) * 6.f;
			FChain& K = Chain(i % 2 ? ChestBone : HipBone, i % 2 ? FVector(X, -14.f, 138.f) : FVector(X, -13.f, 100.f), FVector(X * 0.02f, -0.5f, -1.f), 16, i % 2 ? 120.f : 92.f, 2.2f, 2.2f);
			K.Gravity = -1500.f;
			K.Stiff = 0.f;
			K.bBeads = true;
			K.C0 = C.Base;
			K.C1 = C.Trim;
			K.Glow = 0.7f;
		}
	}
	else if (C.Look == EArenaLook::SpiderArms || C.Look == EArenaLook::BladeArms)
	{
		LegLook = &C;
		bBlades = C.Look == EArenaLook::BladeArms;
		const int32 Pairs = bBlades ? 1 : C.Variant ? 4 : 3;
		const FTransform Ref = RefCS(ChestBone);
		for (int32 i = 0; i < Pairs; ++i)
		{
			for (int32 s = -1; s <= 1; s += 2)
			{
				FLeg& G = Legs.AddDefaulted_GetRef();
				G.Root = Ref.InverseTransformPosition(FVector(-s * 6.f, -15.f, 140.f - i * 7.f)); // the hero's right is -X
				G.Angle = s * (Pairs == 1 ? 60.f : FMath::Lerp(42.f, 148.f, float(i) / (Pairs - 1)));
				G.Reach = C.Variant ? 135.f : 118.f;
			}
		}
	}
	else if (C.Look == EArenaLook::Wings)
	{
		WingLook = &C;
		WingP.Reset();
	}
}

void UArenaWardrobe::Rebuild(const TArray<const FArenaCosmetic*>& Items)
{
	for (UStaticMeshComponent* P : Pieces) if (P) P->DestroyComponent();
	Pieces.Reset();
	Chains.Reset();
	Cloths.Reset();
	Legs.Reset();
	LegLook = WingLook = nullptr;
	TumorMat = nullptr;
	for (const FArenaCosmetic*& W : Worn) W = nullptr;
	const FArenaCosmetic* Skin = nullptr;
	for (const FArenaCosmetic* C : Items)
	{
		Worn[(int32)C->Wear] = C;
		switch (C->Look)
		{
		case EArenaLook::Mesh: case EArenaLook::Tumor: AddPiece(*C); break;
		case EArenaLook::Hair: AddHair(*C); break;
		case EArenaLook::Cloth: AddCloth(*C); break;
		case EArenaLook::Skin: Skin = C; break;
		case EArenaLook::Sparks: break;
		default: AddBack(*C); break;
		}
	}
	if (Skin)
	{
		if (UMaterialInterface* M = Mat(TEXT("M_Skin")))
		{
			SkinMat = UMaterialInstanceDynamic::Create(M, this);
			SkinMat->SetScalarParameterValue(TEXT("Kind"), (float)Skin->Variant);
			SkinMat->SetVectorParameterValue(TEXT("Color"), Skin->Glow);
			SkinMat->SetVectorParameterValue(TEXT("Color2"), Skin->Base);
			Skel->SetOverlayMaterial(SkinMat);
		}
	}
	else if (SkinMat)
	{
		Skel->SetOverlayMaterial(nullptr);
		SkinMat = nullptr;
	}
	bTopo = true;
	bReady = false;
	ClearAllMeshSections();
}

// ============================================================================ every frame
void UArenaWardrobe::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, TickType, Fn);
	if (!Skel || !Skel->GetSkeletalMeshAsset() || Skel->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(HeadBone) == INDEX_NONE) return;
	Dt = FMath::Min(Dt, 0.1f);
	Clock += Dt;
	LookAgain -= Dt;
	if (LookAgain <= 0.f)
	{
		LookAgain = bDoll ? 0.05f : 0.5f;
		const UArenaProgressionSubsystem* P = Progress(this);
		TArray<const FArenaCosmetic*> Items;
		FString Sig = Skel->GetSkeletalMeshAsset()->GetName();
		for (int32 i = 0; i < (int32)EArenaWear::Count; ++i)
		{
			const FName* Try = TryOn.Find((EArenaWear)i);
			const FArenaCosmetic* C = ArenaCosmetics::Find(Try ? *Try : P ? P->Equipped((EArenaWear)i) : FName());
			if (!C || (!Try && !ArenaCosmetics::IsUnlocked(P, *C))) continue;
			Items.Add(C);
			Sig += C->Id.ToString() + TEXT(",");
		}
		if (Sig != Signature)
		{
			Signature = Sig;
			Rebuild(Items);
		}
	}

	Origin = Skel->GetComponentLocation();
	if (FVector::DistSquared(Origin, LastPos) > FMath::Square(300.f))
	{
		bReady = false; // first frame, or a teleport
		LastPos = LastStep = Origin;
	}
	Velocity = Dt > 0.f ? (Origin - LastPos) / Dt : FVector::ZeroVector;
	LastPos = Origin;
	Slash = FMath::FInterpTo(Slash, 0.f, Dt, 7.f);
	Simulate(Dt);
	StepLegs(Dt);
	Draw();
	if (TumorMat)
	{
		TumorMat->SetScalarParameterValue(TEXT("Beat"), Clock * 5.5f);
	}
	TickSparks(Dt);
}

void UArenaWardrobe::Simulate(float Dt)
{
	if (Chains.Num() == 0 && Cloths.Num() == 0)
	{
		bReady = true;
		return;
	}
	TMap<FName, FTransform> Bones;
	auto Bone = [&](FName N) -> const FTransform& { if (const FTransform* T = Bones.Find(N)) return *T; return Bones.Add(N, Skel->GetSocketTransform(N)); };
	for (const FName N : { HeadBone, ChestBone, HipBone, NeckBone }) Bone(N);
	const float Scale = Skel->GetComponentScale().X;
	const float Floor = Origin.Z + 1.5f;

	if (!bReady)
	{
		for (FChain& K : Chains)
		{
			const FTransform& B = Bone(K.Bone);
			const FVector Root = B.TransformPosition(K.Root), Dir = B.TransformVectorNoScale(K.Dir);
			for (int32 i = 0; i < K.P.Num(); ++i) K.P[i] = K.Prev[i] = Root + Dir * (K.Seg * Scale * i);
		}
		for (FCloth& K : Cloths)
		{
			const FTransform& B = Bone(K.Bone);
			for (int32 r = 0; r < K.H; ++r)
			{
				for (int32 c = 0; c < K.W; ++c)
				{
					FVector P = B.TransformPosition(K.Pin[c]) + B.TransformVectorNoScale(K.Out[c]) * (K.Flare * r / (K.H - 1) + 0.5f) - FVector(0, 0, K.SegH * r * 0.9f);
					P.Z = FMath::Max(P.Z, Floor);
					K.At(r, c) = K.Prev[r * K.W + c] = P;
				}
			}
		}
		bReady = true;
		Accum = 0.f;
	}

	// Body shapes.
	struct FCap { FVector A, B; float R; };
	TArray<FCap, TInlineAllocator<12>> Caps;
	auto Loc = [&](const TCHAR* N) { return Skel->GetSocketLocation(N); };
	const FVector Skull = Bone(HeadBone).GetLocation() + (Bone(HeadBone).GetLocation() - Bone(NeckBone).GetLocation()).GetSafeNormal() * 11.f * Scale;
	Caps.Add({ Skull, Skull, 12.5f * Scale });
	Caps.Add({ Loc(TEXT("spine_01")), Loc(TEXT("neck_01")) - FVector(0, 0, 8), 14.5f * Scale });
	Caps.Add({ Bone(HipBone).GetLocation(), Loc(TEXT("spine_01")), 20.f * Scale });
	for (const TCHAR* S : { TEXT("_l"), TEXT("_r") })
	{
		const FVector Th = Loc(*(FString(TEXT("thigh")) + S)), Ca = Loc(*(FString(TEXT("calf")) + S)), Fo = Loc(*(FString(TEXT("foot")) + S));
		Caps.Add({ Th, Ca, 13.5f * Scale });
		Caps.Add({ Ca, Fo, 11.f * Scale });
		const FVector Ua = Loc(*(FString(TEXT("upperarm")) + S)), La = Loc(*(FString(TEXT("lowerarm")) + S));
		Caps.Add({ Ua, La, 8.f * Scale });
	}

	Accum = FMath::Min(Accum + Dt, StepTime * 6.f);
	const int32 Steps = FMath::FloorToInt(Accum / StepTime);
	Accum -= Steps * StepTime;
	const float H2 = StepTime * StepTime;
	const FVector Gust(FMath::Sin(Clock * 0.9f) * 90.f, FMath::Cos(Clock * 0.7f) * 90.f, 0.f);

	TArray<TArray<FVector>> From, To;
	TArray<FVector> ChainFrom;
	for (FCloth& K : Cloths)
	{
		TArray<FVector>& F = From.AddDefaulted_GetRef();
		TArray<FVector>& T = To.AddDefaulted_GetRef();
		const FTransform& B = Bone(K.Bone);
		for (int32 c = 0; c < K.W; ++c)
		{
			F.Add(K.At(0, c));
			T.Add(B.TransformPosition(K.Pin[c]));
		}
	}
	for (const FChain& K : Chains) ChainFrom.Add(K.P[0]);

	for (int32 Sub = 1; Sub <= Steps; ++Sub)
	{
		const float T = float(Sub) / Steps;
		for (int32 q = 0; q < Cloths.Num(); ++q)
		{
			FCloth& K = Cloths[q];
			const float SegH = K.SegH * Scale;
			for (int32 c = 0; c < K.W; ++c) K.At(0, c) = K.Prev[c] = FMath::Lerp(From[q][c], To[q][c], T);
			for (int32 r = 1; r < K.H; ++r)
			{
				for (int32 c = 0; c < K.W; ++c)
				{
					const int32 i = r * K.W + c;
					const FVector V = (K.P[i] - K.Prev[i]) * 0.982f;
					K.Prev[i] = K.P[i];
					const FVector Wave(FMath::Sin(Clock * 3.1f + r * 0.5f + c * 0.35f) * 70.f, FMath::Cos(Clock * 2.6f + r * 0.4f - c * 0.4f) * 70.f, 0.f);
					K.P[i] += V + (FVector(0.f, 0.f, -880.f) + Gust + Wave) * H2;
				}
			}
			for (int32 It = 0; It < 5; ++It)
			{
				for (int32 r = 1; r < K.H; ++r)
				{
					const float RW = K.RowW[r] * Scale;
					for (int32 c = 0; c < K.W; ++c)
					{
						FVector& P = K.At(r, c);
						FVector& U = K.At(r - 1, c);
						const FVector D = P - U;
						const float L = FMath::Max(0.01f, (float)D.Size());
						const FVector Fix = D * ((L - SegH) / L);
						if (r == 1) P -= Fix;
						else { P -= Fix * 0.5f; U += Fix * 0.5f; }
						if (c + 1 < K.W)
						{
							FVector& N = K.At(r, c + 1);
							const FVector E = N - P;
							const float M = FMath::Max(0.01f, (float)E.Size());
							const float Want = FMath::Clamp(M, RW * 0.55f, RW); // folds, but does not stretch
							const FVector Fx2 = E * ((M - Want) / M * 0.5f);
							P += Fx2;
							N -= Fx2;
						}
					}
				}
			}
			for (int32 i = K.W; i < K.P.Num(); ++i)
			{
				FVector& P = K.P[i];
				for (const FCap& B : Caps) P = PushOut(P, B.A, B.B, B.R);
				if (K.Bell > 0.f)
				{
					// Legs would pull it in between them: keep it a bell around the hips.
					const FVector Hip = Bone(HipBone).GetLocation();
					FVector D(P.X - Hip.X, P.Y - Hip.Y, 0.f);
					const float Min = FMath::Lerp(24.f, K.Bell, float(i / K.W) / (K.H - 1)) * Scale, L = D.Size();
					if (L < Min) P += (L > 1.f ? D / L : Bone(K.Bone).TransformVectorNoScale(K.Out[i % K.W])) * (Min - L);
				}
				if (P.Z < Floor)
				{
					P.Z = Floor;
					K.Prev[i] = FMath::Lerp(K.Prev[i], P, 0.25f); // drags
				}
			}
			// A hard limit from the top down, so a dash can't stretch it.
			for (int32 r = 1; r < K.H; ++r) for (int32 c = 0; c < K.W; ++c) K.At(r, c) = K.At(r - 1, c) + (K.At(r, c) - K.At(r - 1, c)).GetClampedToMaxSize(SegH * 1.08f);
		}
		for (int32 q = 0; q < Chains.Num(); ++q)
		{
			FChain& K = Chains[q];
			const FTransform& B = Bone(K.Bone);
			const float Seg = K.Seg * Scale;
			const FVector Dir = B.TransformVectorNoScale(K.Dir);
			const FVector Side = FVector::CrossProduct(Dir, FVector(0.2f, 0.3f, 0.93f)).GetSafeNormal(), Side2 = FVector::CrossProduct(Dir, Side);
			const int32 N = K.P.Num();
			K.P[0] = K.Prev[0] = FMath::Lerp(ChainFrom[q], B.TransformPosition(K.Root), T);
			for (int32 i = 1; i < N; ++i)
			{
				const FVector V = (K.P[i] - K.Prev[i]) * 0.955f;
				K.Prev[i] = K.P[i];
				const float W = K.Wriggle * float(i) / N;
				const FVector Curl = Side * (FMath::Sin(Clock * 2.7f + K.Phase - i * 0.62f) * W) + Side2 * (FMath::Cos(Clock * 2.1f + K.Phase * 1.3f - i * 0.5f) * W);
				K.P[i] += V + (FVector(0.f, 0.f, K.Gravity) + Gust * 0.6f + Curl) * H2;
			}
			for (int32 It = 0; It < 3; ++It)
			{
				for (int32 i = 1; i < N; ++i)
				{
					// Styled near the root; a stiff one all the way up.
					const float Hold = K.Stiff >= 0.4f ? K.Stiff * (1.f - 0.6f * i / N) : i == 1 ? FMath::Min(0.5f, K.Stiff * 8.f) : K.Stiff * FMath::Max(0.f, 1.f - (i - 1) / 5.f);
					if (Hold > 0.f) K.P[i] = FMath::Lerp(K.P[i], K.P[i - 1] + (K.Stiff >= 0.4f || i < 2 ? Dir : (K.P[i - 1] - K.P[i - 2]).GetSafeNormal()) * Seg, Hold);
					const FVector D = K.P[i] - K.P[i - 1];
					const float L = FMath::Max(0.01f, (float)D.Size());
					const FVector Fix = D * ((L - Seg) / L);
					if (i == 1) K.P[i] -= Fix;
					else { K.P[i] -= Fix * 0.5f; K.P[i - 1] += Fix * 0.5f; }
				}
			}
			for (int32 i = 2; i < N; ++i)
			{
				for (int32 c = 0; c < 3; ++c) K.P[i] = PushOut(K.P[i], Caps[c].A, Caps[c].B, Caps[c].R + 1.f);
				K.P[i].Z = FMath::Max(K.P[i].Z, (double)Floor);
			}
			for (int32 i = 1; i < N; ++i) K.P[i] = K.P[i - 1] + (K.P[i] - K.P[i - 1]).GetClampedToMaxSize(Seg * 1.06f);
		}
	}
	if (Steps == 0)
	{
		for (int32 q = 0; q < Cloths.Num(); ++q) for (int32 c = 0; c < Cloths[q].W; ++c) Cloths[q].At(0, c) = Cloths[q].Prev[c] = To[q][c];
		for (FChain& K : Chains) K.P[0] = K.Prev[0] = Bone(K.Bone).TransformPosition(K.Root);
	}
}

/** Spider legs walk: every foot stays planted until the hero has left it behind. Blade arms hover and slash. */
void UArenaWardrobe::StepLegs(float Dt)
{
	if (Legs.Num() == 0) return;
	const FTransform Chest = Skel->GetSocketTransform(ChestBone);
	const FVector Fwd = Skel->GetRightVector().GetSafeNormal2D(); // the skeleton faces its +Y
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	int32 Busy = 0;
	for (const FLeg& G : Legs) Busy += G.T < 1.f;
	for (int32 i = 0; i < Legs.Num(); ++i)
	{
		FLeg& G = Legs[i];
		const FVector Root = Chest.TransformPosition(G.Root);
		const FVector Out = Fwd.RotateAngleAxis(G.Angle, FVector::UpVector);
		if (bBlades)
		{
			const float Sd = G.Angle > 0.f ? 1.f : -1.f;
			const FVector Want = Origin + Fwd * (28.f + 70.f * Slash) + Right * Sd * (66.f - 34.f * Slash) + FVector(0, 0, 158.f - 40.f * Slash + 6.f * FMath::Sin(Clock * 2.4f + i));
			G.Foot = G.bReady ? FMath::VInterpTo(G.Foot, Want, Dt, 14.f) : Want;
			const FVector KneeWant = Root + Right * Sd * 44.f - Fwd * 18.f + FVector(0, 0, 46.f);
			G.Knee = G.bReady ? FMath::VInterpTo(G.Knee, KneeWant, Dt, 18.f) : KneeWant;
			G.bReady = true;
			continue;
		}
		const FVector Home = Origin + Out * G.Reach + FVector(Velocity.X, Velocity.Y, 0.f).GetClampedToMaxSize(420.f) * 0.11f;
		if (!G.bReady || FVector::DistSquared2D(G.Foot, Home) > FMath::Square(300.f))
		{
			G.Foot = G.From = G.To = Home;
			G.T = 1.f;
		}
		if (G.T < 1.f)
		{
			G.T = FMath::Min(1.f, G.T + Dt / 0.13f);
			G.To = FMath::Lerp(G.To, Home, FMath::Min(1.f, Dt * 8.f));
			G.Foot = FMath::Lerp(G.From, G.To, G.T) + FVector(0, 0, FMath::Sin(G.T * PI) * 46.f);
		}
		else if (FVector::DistSquared2D(G.Foot, Home) > FMath::Square(52.f) && Busy < Legs.Num() / 2)
		{
			G.From = G.Foot;
			G.To = Home;
			G.T = 0.f;
			++Busy;
		}
		const FVector KneeWant = FMath::Lerp(Root, G.Foot, 0.45f) + FVector(0, 0, 70.f) + Out * 16.f;
		G.Knee = G.bReady ? FMath::VInterpTo(G.Knee, KneeWant, Dt, 22.f) : KneeWant;
		G.bReady = true;
	}
}

// ============================================================================ drawing
int32 UArenaWardrobe::Vert(const FVector& P, const FVector& N, const FColor& C)
{
	Norms.Add(N);
	Cols.Add(C);
	return Verts.Add(P - Origin);
}

void UArenaWardrobe::Tube(const TArray<FVector>& P, TFunctionRef<float(float)> Radius, TFunctionRef<FColor(float)> Color, int32 Sides)
{
	const int32 N = P.Num(), Base = Verts.Num();
	FVector X = FVector::ZeroVector;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector D = (P[FMath::Min(i + 1, N - 1)] - P[FMath::Max(i - 1, 0)]).GetSafeNormal();
		X = (i == 0 ? FVector::CrossProduct(D, FVector(0.31f, 0.95f, 0.1f)) : X - D * FVector::DotProduct(X, D)).GetSafeNormal();
		if (X.IsNearlyZero()) X = FVector::ForwardVector;
		const FVector Y = FVector::CrossProduct(D, X);
		const float T = float(i) / (N - 1), R = Radius(T);
		const FColor C = Color(T);
		for (int32 s = 0; s < Sides; ++s)
		{
			const float A = 2.f * PI * s / Sides;
			const FVector Nn = X * FMath::Cos(A) + Y * FMath::Sin(A);
			Vert(P[i] + Nn * R, Nn, C);
			if (i + 1 < N)
			{
				const int32 a = Base + i * Sides + s, b = Base + i * Sides + (s + 1) % Sides;
				Tri(a, a + Sides, b);
				Tri(b, a + Sides, b + Sides);
			}
		}
	}
}

void UArenaWardrobe::Draw()
{
	const float Scale = Skel->GetComponentScale().X;
	Verts.Reset();
	Norms.Reset();
	Cols.Reset();
	if (bTopo) Tris.Reset();

	for (const FChain& K : Chains)
	{
		const int32 N = K.P.Num();
		Tube(K.P, [&](float T)
			{
				float R = FMath::Lerp(K.R0, K.R1, T * T) + K.Bulge * FMath::Sin(FMath::Pow(T, 0.8f) * PI);
				if (K.bBeads) R *= (FMath::RoundToInt(T * (N - 1)) % 2) ? 1.25f : 0.45f;
				if (K.bHead && T > 0.82f) R = T > 0.97f ? 0.4f : K.R0 * 1.35f; // a snake's head
				return R * Scale;
			},
			[&](float T)
			{
				const float Tip = FMath::Clamp((T - 0.35f) / 0.65f, 0.f, 1.f);
				return Pack(FMath::Lerp(K.C0, K.C1, Tip), K.Glow * Tip * Tip);
			}, K.R0 > 3.5f || K.Bulge > 0.f ? 7 : 5);
	}

	for (FCloth& K : Cloths)
	{
		const int32 Base = Verts.Num();
		for (int32 r = 0; r < K.H; ++r)
		{
			for (int32 c = 0; c < K.W; ++c)
			{
				const FVector Dx = K.At(r, FMath::Min(c + 1, K.W - 1)) - K.At(r, FMath::Max(c - 1, 0));
				const FVector Dy = K.At(FMath::Min(r + 1, K.H - 1), c) - K.At(FMath::Max(r - 1, 0), c);
				const float Down = float(r) / FMath::Max(1, K.Cut[c]);
				const bool bEdge = (c == 0 || c == K.W - 1) && K.W > 6;
				const float Trim = FMath::Max(FMath::Clamp((Down - 0.88f) / 0.12f, 0.f, 1.f), bEdge ? 0.8f : 0.f);
				// Folds read better with a little shading of their own.
				const float Fold = 0.75f + 0.25f * FMath::Sin(c * 1.9f);
				Vert(K.At(r, c), FVector::CrossProduct(Dx, Dy).GetSafeNormal(), Pack(FMath::Lerp(K.C0 * Fold, K.C1, Trim), K.Glow * Trim * Trim));
				if (r + 1 < K.H && c + 1 < K.W && r < K.Cut[c] && r < K.Cut[c + 1])
				{
					const int32 i = Base + r * K.W + c;
					Tri(i, i + K.W, i + 1);
					Tri(i + 1, i + K.W, i + K.W + 1);
				}
			}
		}
	}

	if (LegLook)
	{
		const FTransform Chest = Skel->GetSocketTransform(ChestBone);
		const FVector Fwd = Skel->GetRightVector().GetSafeNormal2D();
		for (const FLeg& G : Legs)
		{
			const FVector Root = Chest.TransformPosition(G.Root);
			TArray<FVector> P;
			for (int32 i = 0; i <= 5; ++i)
			{
				const float t = i / 5.f;
				P.Add(FMath::Lerp(Root, G.Knee, t) + FVector(0, 0, FMath::Sin(t * PI) * 9.f));
			}
			Tube(P, [](float t) { return FMath::Lerp(3.2f, 2.3f, t) + FMath::Sin(t * PI) * 0.8f + 0.35f * FMath::Cos(t * 31.f); }, [&](float t) { return Pack(FMath::Lerp(LegLook->Base, LegLook->Trim, t * 0.5f), 0.f); }, 6);
			// A spike at the joint, then the lower leg: bony, thin, with a glowing band.
			const FVector Knee = G.Knee, Out = (Knee - Root).GetSafeNormal();
			P = { Knee, Knee + Out * 7.f + FVector(0, 0, 8.f), Knee + Out * 13.f + FVector(0, 0, 18.f) };
			Tube(P, [](float t) { return FMath::Lerp(3.2f, 0.2f, t); }, [&](float) { return Pack(LegLook->Trim, 0.f); }, 5);
			P.Reset();
			if (bBlades)
			{
				const FVector Hand = G.Foot, Tip = Hand + Fwd * 74.f - FVector(0, 0, 62.f + 20.f * Slash);
				for (int32 i = 0; i <= 10; ++i)
				{
					const float t = i / 10.f;
					P.Add(t < 0.4f ? FMath::Lerp(Knee, Hand, t / 0.4f) : FMath::Lerp(Hand, Tip, (t - 0.4f) / 0.6f) + (Fwd * 12.f + FVector(0, 0, 26.f)) * FMath::Sin((t - 0.4f) / 0.6f * PI));
				}
				Tube(P, [](float t) { return t < 0.4f ? 3.6f : FMath::Lerp(4.6f, 0.2f, FMath::Square((t - 0.4f) / 0.6f)); }, [&](float t) { return t < 0.35f ? Pack(LegLook->Base, 0.f) : Pack(LegLook->Trim, 0.f); }, 5);
			}
			else
			{
				for (int32 i = 0; i <= 8; ++i)
				{
					const float t = i / 8.f;
					P.Add(FMath::Lerp(Knee, G.Foot, t) + Out * FMath::Sin(t * PI) * 10.f);
				}
				Tube(P, [](float t) { return FMath::Lerp(2.6f, 0.2f, t); }, [&](float t) { return t > 0.15f && t < 0.4f ? Pack(LegLook->Glow, 0.8f) : Pack(LegLook->Trim, 0.f); }, 5);
			}
		}
	}
	DrawWings();

	if (Verts.Num() == 0) return;
	SetWorldLocation(Origin);
	if (bTopo || GetNumSections() == 0)
	{
		bTopo = false;
		CreateMeshSection(0, Verts, Tris, Norms, TArray<FVector2D>(), Cols, TArray<FProcMeshTangent>(), false);
		SetMaterial(0, Mat(TEXT("M_Cosmetic")));
	}
	else
	{
		UpdateMeshSection(0, Verts, Norms, TArray<FVector2D>(), Cols, TArray<FProcMeshTangent>());
	}
}

void UArenaWardrobe::DrawWings()
{
	if (!WingLook) return;
	const float Dt = GetWorld()->GetDeltaSeconds();
	const FTransform Chest = Skel->GetSocketTransform(ChestBone);
	const FTransform Ref = RefCS(ChestBone);
	auto Wld = [&](const FVector& C) { return Chest.TransformPosition(Ref.InverseTransformPosition(C)); };
	const float Speed = Velocity.Size2D();
	const bool bDash = Clock < DashUntil || Speed > 900.f;
	WingOpen = FMath::FInterpTo(WingOpen, bDash ? 1.25f : 0.55f + 0.2f * FMath::Min(1.f, Speed / 500.f), Dt, bDash ? 16.f : 4.f);
	const float O = WingOpen, F = FMath::Sin(Clock * (2.2f + Speed * 0.006f)) * (0.35f + 0.5f * FMath::Min(1.f, Speed / 500.f));
	const bool bFirst = WingP.Num() != 14;
	if (bFirst) WingP.SetNumZeroed(14);
	for (int32 w = 0; w < 2; ++w)
	{
		const float Sd = w ? 1.f : -1.f;
		FVector Want[7];
		Want[0] = FVector(Sd * 6.f, -15.f, 141.f);
		Want[1] = Want[0] + FVector(Sd * (14.f + 16.f * O), -14.f, 30.f + 10.f * F);
		Want[2] = Want[1] + FVector(Sd * (12.f + 24.f * O), -10.f, 20.f + 18.f * F);
		for (int32 k = 0; k < 4; ++k)
		{
			const float An = FMath::DegreesToRadians(12.f - k * 34.f + 20.f * F), L = (96.f - k * 6.f) * (0.55f + 0.45f * O);
			Want[3 + k] = Want[2] + FVector(Sd * FMath::Cos(An) * L, -14.f - k * 9.f, FMath::Sin(An) * L);
		}
		FVector* P = &WingP[w * 7];
		for (int32 i = 0; i < 7; ++i)
		{
			const FVector T = Wld(Want[i]);
			P[i] = bFirst || i == 0 || FVector::DistSquared(P[i], T) > FMath::Square(260.f) ? T : FMath::Lerp(P[i], T, FMath::Min(1.f, Dt * (i < 3 ? 26.f : 10.f)));
		}
		const bool bShard = WingLook->Variant == 2, bBone = WingLook->Variant == 0;
		Tube({ P[0], P[1], P[2] }, [&](float t) { return FMath::Lerp(4.2f, 2.8f, t); }, [&](float) { return Pack(bBone ? WingLook->Base : WingLook->Base * 1.4f, 0.f); }, 6);
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector M = (P[2] + P[3 + k]) * 0.5f + (P[2] - P[0]).GetSafeNormal() * 6.f;
			Tube({ P[2], M, P[3 + k] }, [&](float t) { return bShard ? 1.5f + 5.f * FMath::Sin(FMath::Max(0.06f, t) * PI * 0.97f) : FMath::Lerp(2.8f, 0.3f, t); }, [&](float t) { return bShard ? Pack(FMath::Lerp(WingLook->Base, WingLook->Trim, t) * 0.5f, 0.1f + 0.3f * t) : Pack(WingLook->Base, 0.f); }, 5);
		}
		if (bShard) continue;
		// Skin between the fingers; on the bone wings only torn rags of it.
		const FColor Skin = Pack(WingLook->Trim, 0.f), EdgeC = Pack(bBone ? WingLook->Trim * 1.5f : WingLook->Glow * 0.6f, bBone ? 0.f : 0.35f);
		const FVector Nn = FVector::CrossProduct(P[3] - P[2], P[6] - P[2]).GetSafeNormal();
		for (int32 k = 0; k < 4; ++k)
		{
			// A scalloped sail between two fingers: five strips from the wrist to the rim.
			const FVector A = P[3 + k], B = k < 3 ? P[4 + k] : P[0];
			int32 La = -1;
			const int32 c = Vert(P[2], Nn, Skin);
			for (int32 s = 0; s <= 6; ++s)
			{
				const float u = s / 6.f;
				const float Scallop = 1.f - (bBone ? 0.3f : 0.24f) * FMath::Sin(u * PI) - (bBone ? (s % 2) * 0.22f : 0.f);
				const FVector Rim = P[2] + (FMath::Lerp(A, B, u) - P[2]) * Scallop;
				const int32 v = Vert(Rim + Nn * FMath::Sin(Clock * 3.f + u * 5.f + k) * 2.5f, Nn, EdgeC);
				if (La >= 0) Tri(c, La, v);
				La = v;
			}
		}
	}
}

// ============================================================================ particles
void UArenaWardrobe::Emit(const FArenaSparks& S, const FVector& At, const FVector& Dir, int32 Count, float Speed, float Spread, float Life, float Size, bool bFlat)
{
	for (int32 i = 0; i < Count && Live.Num() < MaxSparks; ++i)
	{
		FSpark& K = Live.AddDefaulted_GetRef();
		const bool bB = FMath::RandBool();
		K.P = At + (bFlat ? FVector::ZeroVector : FMath::VRand() * 6.f);
		K.V = bFlat ? FVector::ZeroVector : (Dir.GetSafeNormal() + FMath::VRand() * Spread) * Speed * FMath::FRandRange(0.45f, 1.1f);
		K.Life = Life * FMath::FRandRange(0.75f, 1.2f);
		K.Size = Size * S.Size * FMath::FRandRange(0.75f, 1.2f);
		K.Roll = FMath::FRandRange(0.f, 360.f);
		K.Spin = bFlat ? 0.f : FMath::FRandRange(-260.f, 260.f);
		K.Gravity = bFlat ? 0.f : S.Gravity;
		K.Shape = (float)(bB ? S.ShapeB : S.ShapeA);
		K.C = bB ? S.B : S.A;
		K.bFlat = bFlat;
	}
}

void UArenaWardrobe::TickSparks(float Dt)
{
	if (!Sparks) return;
	const FVector Mid = Origin + FVector(0, 0, 90.f);
	if (const FArenaCosmetic* C = Wearing(EArenaWear::Aura))
	{
		for (AuraOwed = FMath::Min(AuraOwed + Dt * 9.f, 3.f); AuraOwed >= 1.f; AuraOwed -= 1.f)
		{
			const float A = FMath::FRandRange(0.f, 2.f * PI);
			const FVector P = Origin + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * FMath::FRandRange(28.f, 62.f) + FVector(0, 0, FMath::FRandRange(15.f, 165.f));
			Emit(C->Fx, P, FVector(-FMath::Sin(A), FMath::Cos(A), 0.2f), 1, 55.f, 0.3f, 1.1f, 13.f);
		}
	}
	if (const FArenaCosmetic* C = Wearing(EArenaWear::Dash))
	{
		if (Clock < DashUntil) Emit(C->Fx, Mid + FMath::VRand() * 32.f, -Velocity.GetSafeNormal() + FVector(0, 0, 0.2f), FMath::Clamp(FMath::RoundToInt(Dt * 190.f), 1, 8), 190.f, 0.8f, 0.7f, 15.f);
	}
	if (const FArenaCosmetic* C = Wearing(EArenaWear::Steps))
	{
		if (FVector::DistSquared2D(Origin, LastStep) > FMath::Square(58.f))
		{
			StepSide = -StepSide;
			const FVector Dir = (Origin - LastStep).GetSafeNormal2D();
			LastStep = Origin;
			const FVector At = Origin + FVector::CrossProduct(FVector::UpVector, Dir) * 14.f * StepSide + FVector(0, 0, 3.f);
			Emit(C->Fx, At, FVector::UpVector, 1, 0.f, 0.f, 1.5f, 30.f, true);
			Emit(C->Fx, At, FVector::UpVector, 2, 60.f, 0.7f, 0.6f, 7.f);
		}
	}
	if (bDoll && Clock > DemoAt)
	{
		DemoAt = Clock + 1.1f;
		if (Demo == EArenaWear::Dash) DashUntil = Clock + 0.4f;
		if (Demo == EArenaWear::Kill) if (const FArenaCosmetic* C = Wearing(EArenaWear::Kill)) Emit(C->Fx, Mid + FVector(0, 0, 10), FVector::UpVector, 20, 230.f, 1.f, 0.9f, 22.f);
		if (Demo == EArenaWear::Steps) if (const FArenaCosmetic* C = Wearing(EArenaWear::Steps)) for (int32 i = 0; i < 6; ++i) Emit(C->Fx, Origin + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 3.f), FVector::UpVector, 1, 0.f, 0.f, 1.2f, 30.f, true);
		if (DemoGun >= 0) Emit(ArenaCosmetics::Gun((EArenaWeapon)DemoGun).Fx, Mid + FVector(30, 0, 10), FVector(1, 0, 0.2f), 18, 240.f, 0.8f, 0.9f, 20.f);
	}

	if (Live.Num() == 0 && Sparks->GetInstanceCount() == 0) return;
	FVector Face(-0.53f, 0.f, 0.85f);
	if (bDoll) Face = GetOwner()->GetActorForwardVector();
	else if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0)) Face = -Cam->GetCameraRotation().Vector();
	for (int32 i = Live.Num() - 1; i >= 0; --i)
	{
		FSpark& K = Live[i];
		K.Age += Dt;
		K.V.Z += K.Gravity * Dt;
		K.V *= FMath::Max(0.f, 1.f - 1.6f * Dt);
		K.P += K.V * Dt;
		K.Roll += K.Spin * Dt;
		if (K.Age >= K.Life) Live.RemoveAtSwap(i, EAllowShrinking::No);
	}
	Sparks->SetWorldTransform(FTransform(Origin));
	TArray<FTransform> X;
	for (const FSpark& K : Live)
	{
		const FVector Up = K.bFlat ? FVector::UpVector : Face;
		const FQuat Q = FQuat(Up, FMath::DegreesToRadians(K.Roll)) * FRotationMatrix::MakeFromZX(Up, FVector::RightVector).ToQuat();
		X.Emplace(Q, K.P, FVector(K.Size / 100.f));
	}
	Sparks->ClearInstances();
	if (X.Num() > 0) Sparks->AddInstances(X, false, true);
	for (int32 i = 0; i < Live.Num(); ++i)
	{
		const FSpark& K = Live[i];
		const float V[5] = { K.Shape, K.Age / K.Life, K.C.R, K.C.G, K.C.B };
		for (int32 d = 0; d < 5; ++d) Sparks->SetCustomDataValue(i, d, V[d], false);
	}
	Sparks->MarkRenderStateDirty();
}

// ============================================================================ guns, kills, dashes
void UArenaWardrobe::ShowGun(EArenaWeapon W, UStaticMeshComponent* Gun)
{
	if (!Gun) return;
	const bool bOn = GunStep(W) >= 1;
	if (!bOn)
	{
		if (Gun->GetOverlayMaterial()) Gun->SetOverlayMaterial(nullptr);
		return;
	}
	if (!GunMat)
	{
		if (UMaterialInterface* M = Mat(TEXT("M_Skin"))) GunMat = UMaterialInstanceDynamic::Create(M, this);
		if (GunMat) GunMat->SetScalarParameterValue(TEXT("Power"), 1.3f);
	}
	if (!GunMat) return;
	GunMat->SetVectorParameterValue(TEXT("Color"), ArenaCosmetics::Gun(W).Fx.A);
	if (Gun->GetOverlayMaterial() != GunMat) Gun->SetOverlayMaterial(GunMat);
}

void UArenaWardrobe::OnShot(EArenaWeapon W, UStaticMeshComponent* Gun, const FVector& Tip, const FVector& Dir)
{
	Slash = 1.f;
	if (Clock < ShotAt || GunStep(W) < 2) return;
	ShotAt = Clock + 0.07f;
	Emit(ArenaCosmetics::Gun(W).Fx, Tip, Dir + FVector(0, 0, 0.15f), 3, 230.f, 0.45f, 0.55f, 13.f);
}

void UArenaWardrobe::OnKill(EArenaWeapon W, const FVector& Where)
{
	if (const FArenaCosmetic* C = Wearing(EArenaWear::Kill)) Emit(C->Fx, Where, FVector::UpVector, 12, 260.f, 1.f, 0.85f, 15.f);
	if (GunStep(W) >= 3) Emit(ArenaCosmetics::Gun(W).Fx, Where, FVector::UpVector, 8, 300.f, 1.f, 0.8f, 14.f);
}

void UArenaWardrobe::OnDash()
{
	DashUntil = Clock + 0.3f;
}

// ============================================================================ the doll
AArenaDoll::AArenaDoll()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = Stand = CreateDefaultSubobject<USceneComponent>(TEXT("Stand"));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Stand);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Camera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera"));
	Camera->SetupAttachment(Stand);
	Camera->SetRelativeLocationAndRotation(FVector(430.f, 0.f, 175.f), FRotator(-9.5f, 180.f, 0.f));
	Camera->FOVAngle = 29.f;
	Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Camera->ShowFlags.SetFog(false);
	Camera->ShowFlags.SetAtmosphere(false);
	Camera->ShowFlags.SetPostProcessMaterial(false); // true colours here, without the game's noir filter
	Camera->ShowFlags.SetEyeAdaptation(false);
	Camera->ShowFlags.SetGrain(false);
	Camera->ShowFlags.SetMotionBlur(false);
	struct FLamp { FVector P; float I; FLinearColor C; };
	const FLamp Lamps[] = { { FVector(220.f, -190.f, 260.f), 16.f, FLinearColor(1.f, 0.93f, 0.85f) }, { FVector(160.f, 220.f, 130.f), 6.f, FLinearColor(0.8f, 0.85f, 1.f) }, { FVector(-200.f, 60.f, 260.f), 22.f, FLinearColor::White } };
	for (int32 i = 0; i < 3; ++i)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), i));
		L->SetupAttachment(Stand);
		L->SetRelativeLocation(Lamps[i].P);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Lamps[i].I);
		L->SetLightColor(Lamps[i].C);
		L->SetAttenuationRadius(900.f);
		L->SetCastShadows(i == 0);
	}
}

UTextureRenderTarget2D* AArenaDoll::Picture()
{
	static UTextureRenderTarget2D* T = nullptr;
	if (!T)
	{
		T = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
		T->AddToRoot(); // a Slate brush holds on to it
		T->ClearColor = FLinearColor::Black;
		T->InitCustomFormat(720, 900, PF_B8G8R8A8, false);
		T->UpdateResourceImmediate(true);
	}
	return T;
}

void AArenaDoll::BeginPlay()
{
	Super::BeginPlay();
	Camera->TextureTarget = Picture();
	Camera->ShowOnlyActorComponents(this);
	Camera->ShowOnlyActors.Add(this);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Arena/Characters/Drogunz/SK_Drogunz.SK_Drogunz"))) Body->SetSkeletalMesh(M);
	if (UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Arena/Characters/Drogunz/Anims/A_Body_Idle.A_Body_Idle"))) Body->PlayAnimation(A, true);
	Wardrobe = NewObject<UArenaWardrobe>(this, TEXT("Wardrobe"));
	Wardrobe->bDoll = true;
	Wardrobe->SetupAttachment(Body);
	Wardrobe->RegisterComponent();
	Wardrobe->Setup(Body);
}

void AArenaDoll::Tick(float Dt)
{
	Super::Tick(Dt);
	// Slow turns with a stop and a swing back, so cloth and hair move.
	Spin += Dt;
	const float Yaw = FMath::Sin(Spin * 0.5f) * 165.f + FMath::Sin(Spin * 1.7f) * 18.f;
	Body->SetRelativeRotation(FRotator(0.f, -90.f + Yaw, 0.f));
}

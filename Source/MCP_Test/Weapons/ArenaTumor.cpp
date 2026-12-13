#include "ArenaTumor.h"
#include "ArenaFX.h"
#include "Audio/DrogunzAudio.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	float Num(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	/** A spray of dark drops. (The Niagara blood comes out white and blinding without the colour the Blueprints feed it.) */
	void Blood(UWorld* W, const FVector& At, const FVector& Dir, int32 Drops, float Power)
	{
		for (int32 i = 0; i < Drops; ++i)
		{
			const FVector V = (Dir.GetSafeNormal() + FMath::VRand() * 0.55f + FVector(0, 0, 0.25f)) * FMath::FRandRange(0.35f, 1.f) * Power;
			AArenaFX::SpawnPuff(W, At + FMath::VRand() * 12.f, V, FMath::FRandRange(4.f, 13.f), FLinearColor(0.045f, 0.f, 0.f), FMath::FRandRange(0.25f, 0.55f));
		}
	}
	constexpr float BaseSize = 0.82f;
}

AArenaTumor::AArenaTumor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Tags.Add(TEXT("Gen")); // the director clears it with the room
	RootComponent = Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetBoundsScale(1.4f);
}

void AArenaTumor::Follow(APawn* InNest, APawn* InPlayer)
{
	Nest = InNest;
	Player = InPlayer;
	Born = GetWorld()->GetTimeSeconds();
	Beat = FMath::FRandRange(0.f, 6.f);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Arena/FX/Tumor/SM_Tumor.SM_Tumor"))) Mesh->SetStaticMesh(M);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/FX/Tumor/M_Tumor.M_Tumor"))) Mesh->SetMaterial(0, Mat = UMaterialInstanceDynamic::Create(M, this));
	TArray<UStaticMeshComponent*> Parts;
	InNest->GetComponents(Parts);
	for (UStaticMeshComponent* P : Parts) if (P->GetName().StartsWith(TEXT("Core"))) Core = P;
	if (Core.IsValid())
	{
		CoreSlow = Core->GetRelativeScale3D().X;
	}
	Lamp = InNest->FindComponentByClass<UPointLightComponent>();
	Anchor = InNest->GetActorLocation();
	if (ACharacter* C = Cast<ACharacter>(InNest))
	{
		// As wide as it looks, so shots land on the flesh and not on a thin pole in the middle.
		const float S = FMath::Max(0.1f, C->GetCapsuleComponent()->GetComponentScale().X);
		C->GetCapsuleComponent()->SetCapsuleRadius(62.f / S);
	}
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) Seen.Add(*It);
	SetActorRotation(FRotator(0.f, FMath::FRandRange(-25.f, 25.f), 0.f)); // the mouth stays towards the camera
	SetActorScale3D(FVector(0.05f));
}

void AArenaTumor::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	const float T = W->GetTimeSeconds();
	Dt = FMath::Min(Dt, 0.05f);

	// Dead: a quick swell, then it bursts and caves in to a dark husk that stays until the next room.
	if (DeadAt >= 0.f)
	{
		const float A = T - DeadAt;
		const float Pop = FMath::Clamp(A / 0.14f, 0.f, 1.f), Fall = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((A - 0.14f) / 0.5f, 0.f, 1.f), 3.f);
		SetActorScale3D(FVector(FMath::Lerp(1.f + 0.2f * Pop, 1.25f, Fall), FMath::Lerp(1.f + 0.2f * Pop, 1.25f, Fall), FMath::Lerp(1.f + 0.3f * Pop, 0.2f, Fall)) * Size);
		if (Mat)
		{
			Mat->SetScalarParameterValue(TEXT("Hit"), 1.f - Fall);
			Mat->SetScalarParameterValue(TEXT("Dead"), Fall);
		}
		if (Pop >= 1.f && Born >= 0.f)
		{
			Born = -1.f;
			Burst();
		}
		if (A > 1.f) SetActorTickEnabled(false);
		return;
	}
	APawn* N = Nest.Get();
	if (!N || N->IsActorBeingDestroyed() || (LastHealth >= 0.f && Num(N, TEXT("Health"), 1.f) <= 0.f))
	{
		DeadAt = T;
		return;
	}

	// The Blueprint keeps pulsing and growing its ball; only its slow size is used.
	if (Core.IsValid())
	{
		Core->SetVisibility(false);
		const float Now = Core->GetRelativeScale3D().X;
		if (Now > CoreSlow * 1.22f) Squash(3.f); // it evolved
		CoreSlow = FMath::FInterpTo(CoreSlow, Now, Dt, 1.2f);
	}
	// Rooted: knockback does not move it.
	const FVector Here = N->GetActorLocation();
	if (T - Born > 0.3f && FVector::Dist2D(Here, Anchor) > 1.f) N->SetActorLocation(FVector(Anchor.X, Anchor.Y, Here.Z), false, nullptr, ETeleportType::TeleportPhysics);
	const float Half = N->GetSimpleCollisionHalfHeight();
	Ground = N->GetActorLocation() - FVector(0.f, 0.f, Half);
	const float Grow = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((T - Born) / 0.7f, 0.f, 1.f), 2.f);
	Size = BaseSize * FMath::Clamp(CoreSlow / CoreBase, 0.85f, 1.7f) * Grow;

	// Hurt: flinch away from the hero, wobble where the shot landed, bleed.
	const float HP = Num(N, TEXT("Health"), 1.f), Max = FMath::Max(1.f, Num(N, TEXT("MaxHP"), HP));
	if (LastHealth >= 0.f && HP < LastHealth - 0.01f)
	{
		const float Big = FMath::Clamp((LastHealth - HP) / Max * 12.f, 0.25f, 1.f);
		Hit = FMath::Max(Hit, 0.45f + 0.55f * Big);
		const FVector From = Player.IsValid() ? (Player->GetActorLocation() - Ground).GetSafeNormal2D() : -FVector::ForwardVector;
		TiltDir = -From;
		Tilt = FMath::Max(Tilt, 5.f * Big);
		Squash(-2.2f * Big);
		const FVector At = Ground + From * 80.f * Size + FVector(0.f, 0.f, 70.f * Size);
		const FVector Local = GetActorTransform().InverseTransformPosition(At);
		if (Mat) Mat->SetVectorParameterValue(TEXT("HitPos"), FLinearColor(Local));
		if (T > SoundReady)
		{
			SoundReady = T + 0.16f;
			Blood(W, At, From + FVector(0, 0, 0.5f), 7, 480.f);
			DrogunzAudio::PlayAt(this, Ground, TEXT("Impacts/Gib"), 0.22f, 0.7f, 0.12f);
		}
	}
	LastHealth = HP;
	Rage = FMath::FInterpTo(Rage, 1.f - FMath::Clamp(HP / Max, 0.f, 1.f), Dt, 4.f);

	// Giving birth: an enemy that was not there a moment ago, right next to it.
	if (T > LookReady)
	{
		LookReady = T + 0.1f;
		for (TActorIterator<APawn> It(W); It; ++It)
		{
			if (Seen.Contains(*It)) continue;
			Seen.Add(*It);
			if (T - Born < 1.f || *It == N || FVector::Dist2D(It->GetActorLocation(), Ground) > 420.f) continue;
			Squash(5.f);
			Swell = 1.f;
			const FVector Mouth = Ground + FVector(-30.f, 0.f, 95.f) * Size;
			Blood(W, Mouth, (It->GetActorLocation() - Ground).GetSafeNormal2D() + FVector(0, 0, 0.8f), 14, 620.f);
			DrogunzAudio::PlayAt(this, Ground, TEXT("Impacts/Gib"), 0.4f, 0.55f, 0.1f);
		}
	}

	// Heartbeat: about 50 a minute when left alone, 140 when nearly dead or fully grown.
	const float Level = FMath::Clamp((CoreSlow / CoreBase - 1.f) * 1.5f, 0.f, 1.f);
	Beat += Dt * (5.2f + 9.f * FMath::Max(Rage, 0.6f * Level));
	const float Phase = FMath::Fmod(Beat, 2.f * PI);
	if (Phase < LastBeat) Squash(0.9f + 0.6f * Rage);
	LastBeat = Phase;
	Hit = FMath::FInterpTo(Hit, 0.f, Dt, 6.f);
	Swell = FMath::FInterpTo(Swell, 0.f, Dt, 3.5f);
	Tilt = FMath::FInterpTo(Tilt, 0.f, Dt, 7.f);
	SpringV = FMath::Clamp(SpringV, -6.f, 6.f);
	SpringV += (-170.f * Spring - 9.f * SpringV) * Dt; // jelly
	Spring = FMath::Clamp(Spring + SpringV * Dt, -0.3f, 0.35f);

	if (Lamp.IsValid())
	{
		// The nest's own lamp would sit inside the flesh: hang it above and let it beat.
		const float Throb = FMath::Pow(FMath::Max(0.f, FMath::Sin(Beat)), 4.f);
		Lamp->SetWorldLocation(Ground + FVector(-60.f, 0.f, 260.f));
		Lamp->SetIntensity(0.5f + 0.9f * Throb + 0.8f * Hit);
	}
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, TiltDir);
	const FQuat Lean(Axis, FMath::DegreesToRadians(Tilt));
	SetActorLocationAndRotation(Ground, Lean * FRotator(0.f, GetActorRotation().Yaw, 0.f).Quaternion());
	SetActorScale3D(FVector(1.f - 0.45f * Spring, 1.f - 0.45f * Spring, 1.f + Spring) * Size);
	if (Mat)
	{
		Mat->SetScalarParameterValue(TEXT("Beat"), Beat);
		Mat->SetScalarParameterValue(TEXT("Hit"), Hit);
		Mat->SetScalarParameterValue(TEXT("Swell"), Swell);
		Mat->SetScalarParameterValue(TEXT("Rage"), FMath::Max(Rage, Level * 0.5f));
	}
}

void AArenaTumor::Burst()
{
	UWorld* W = GetWorld();
	const FVector Mid = Ground + FVector(0.f, 0.f, 60.f * Size);
	for (int32 i = 0; i < 7; ++i)
	{
		const FVector D = FRotator(FMath::FRandRange(15.f, 60.f), i * 51.f, 0.f).Vector();
		Blood(W, Mid + D * 50.f * Size, D, 8, 900.f);
	}
	for (int32 i = 0; i < 22; ++i) // chunks
	{
		const FVector D = FRotator(FMath::FRandRange(10.f, 70.f), FMath::FRandRange(0.f, 360.f), 0.f).Vector();
		AArenaFX::SpawnPuff(W, Mid + D * 30.f, D * FMath::FRandRange(250.f, 750.f), FMath::FRandRange(8.f, 24.f), FLinearColor(0.06f, 0.f, 0.f), FMath::FRandRange(0.3f, 0.6f));
	}
	DrogunzAudio::PlayAt(this, Ground, TEXT("Impacts/Gib"), 1.f, 0.5f, 0.05f);
	DrogunzAudio::Explosion(this, Ground, 220.f);
}

#include "ArenaFX.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UStaticMesh* SphereMesh()
	{
		static TWeakObjectPtr<UStaticMesh> Cached;
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		}
		return Cached.Get();
	}

	UStaticMesh* CylinderMesh()
	{
		static TWeakObjectPtr<UStaticMesh> Cached;
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		}
		return Cached.Get();
	}

	UMaterialInterface* EmissiveMaster()
	{
		static TWeakObjectPtr<UMaterialInterface> Cached;
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arena/Materials/M_Emissive_Master.M_Emissive_Master"));
		}
		return Cached.Get();
	}
}

AArenaFX::AArenaFX()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->SetMobility(EComponentMobility::Movable);
}

void AArenaFX::InitVisual(bool bCylinder, const FLinearColor& Color, float Intensity)
{
	Mesh->SetStaticMesh(bCylinder ? CylinderMesh() : SphereMesh());
	SetColor(Color, Intensity);
}

void AArenaFX::SetColor(const FLinearColor& Color, float Intensity)
{
	if (!MID)
	{
		if (UMaterialInterface* Base = EmissiveMaster())
		{
			MID = UMaterialInstanceDynamic::Create(Base, this);
			Mesh->SetMaterial(0, MID);
		}
	}
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		MID->SetScalarParameterValue(TEXT("Intensity"), Intensity);
	}
}

AArenaFX* AArenaFX::SpawnBlast(UWorld* World, const FVector& Center, float Radius, const FLinearColor& Color, float InLifetime)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AArenaFX* FX = World->SpawnActor<AArenaFX>(AArenaFX::StaticClass(), FTransform(Center), P);
	if (!FX) return nullptr;
	FX->Kind = EKind::Blast;
	FX->Lifetime = InLifetime;
	const float S = Radius / 50.f; // engine sphere is 100 cm across
	FX->StartScale = FVector(S * 0.25f, S * 0.25f, S * 0.08f);
	FX->EndScale = FVector(S, S, S * 0.3f);
	FX->SetActorScale3D(FX->StartScale);
	FX->InitVisual(false, Color, 30.f);
	return FX;
}

AArenaFX* AArenaFX::SpawnBeam(UWorld* World, const FVector& Start, const FVector& End, float Width, const FLinearColor& Color, float InLifetime)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AArenaFX* FX = World->SpawnActor<AArenaFX>(AArenaFX::StaticClass(), FTransform(Start), P);
	if (!FX) return nullptr;
	FX->Kind = EKind::Beam;
	FX->Lifetime = InLifetime;
	FX->InitVisual(true, Color, 40.f);
	FX->SetBeam(Start, End, Width);
	FX->StartScale = FX->GetActorScale3D();
	FX->EndScale = FVector(0.f, 0.f, FX->StartScale.Z);
	return FX;
}

AArenaFX* AArenaFX::SpawnPuff(UWorld* World, const FVector& Start, const FVector& InVelocity, float Size, const FLinearColor& Color, float InLifetime)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AArenaFX* FX = World->SpawnActor<AArenaFX>(AArenaFX::StaticClass(), FTransform(Start), P);
	if (!FX) return nullptr;
	FX->Kind = EKind::Puff;
	FX->Lifetime = InLifetime;
	FX->Velocity = InVelocity;
	const float S = Size / 100.f;
	FX->StartScale = FVector(S * 0.4f);
	FX->EndScale = FVector(S * 1.6f);
	FX->SetActorScale3D(FX->StartScale);
	FX->InitVisual(false, Color, 18.f);
	return FX;
}

void AArenaFX::SetBeam(const FVector& Start, const FVector& End, float Width)
{
	if (!Mesh->GetStaticMesh())
	{
		Kind = EKind::Persistent;
		InitVisual(true, FLinearColor::Red, 40.f);
	}
	const FVector Delta = End - Start;
	const float Len = FMath::Max(1.f, Delta.Size());
	// Cylinder is 100 cm tall along Z and 100 cm wide, centred on its origin.
	const FRotator Rot = FRotationMatrix::MakeFromZ(Delta / Len).Rotator();
	SetActorLocationAndRotation((Start + End) * 0.5f, Rot);
	SetActorScale3D(FVector(Width / 100.f, Width / 100.f, Len / 100.f));
}

void AArenaFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Kind == EKind::Persistent)
	{
		return;
	}
	Age += DeltaSeconds;
	const float A = FMath::Clamp(Age / FMath::Max(Lifetime, 0.01f), 0.f, 1.f);
	if (Kind == EKind::Puff)
	{
		AddActorWorldOffset(Velocity * DeltaSeconds);
		Velocity *= FMath::Max(0.f, 1.f - 2.5f * DeltaSeconds);
	}
	FVector Scale = FMath::Lerp(StartScale, EndScale, A);
	if (Kind == EKind::Blast && A > 0.6f)
	{
		// Pop: grow, then collapse quickly.
		const float Shrink = 1.f - (A - 0.6f) / 0.4f;
		Scale = EndScale * FMath::Max(Shrink, 0.f);
	}
	SetActorScale3D(Scale.ComponentMax(FVector(0.001f)));
	if (Age >= Lifetime)
	{
		Destroy();
	}
}

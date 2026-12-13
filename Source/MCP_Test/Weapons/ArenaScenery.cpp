#include "ArenaScenery.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	UInstancedStaticMeshComponent* MakeISM(AActor* A, const TCHAR* Name, USceneComponent* Root, int32 Floats)
	{
		UInstancedStaticMeshComponent* C = A->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		if (Root) C->SetupAttachment(Root);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		C->NumCustomDataFloats = Floats;
		return C;
	}

	void Skin(UInstancedStaticMeshComponent* C, const TCHAR* Mesh, const TCHAR* Mat)
	{
		if (C->GetStaticMesh()) return;
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
		C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Mat));
	}

	const TCHAR* PlanePath = TEXT("/Engine/BasicShapes/Plane.Plane");
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	float Num(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(P)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}
}

// ============================================================================ fire
AArenaFlame::AArenaFlame()
{
	Mesh = MakeISM(this, TEXT("Fire"), nullptr, 2);
	RootComponent = Mesh;
	Mesh->SetBoundsScale(4.f);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetAttenuationRadius(800.f);
	Light->SetLightColor(FLinearColor(1.f, 0.35f, 0.08f));
}

void AArenaFlame::Feed(float Dt, bool bOn, const FVector& Tip, const FVector& Dir, float Range, float HalfAngle)
{
	if (!bOn && Puffs.Num() == 0 && Glow <= 0.01f) return;
	Skin(Mesh, PlanePath, TEXT("/Game/Arena/FX/Ruins/M_FlamePuff.M_FlamePuff"));
	Dt = FMath::Min(Dt, 0.05f); // a hitch must not swallow the whole stream
	const float Rate = 150.f;
	Owed = bOn ? FMath::Min(Owed + Dt * Rate, 12.f) : 0.f;
	for (; Owed >= 1.f; Owed -= 1.f)
	{
		FPuff F;
		const float Yaw = FMath::FRandRange(-1.f, 1.f) * HalfAngle * 0.85f;
		const FVector D = Dir.RotateAngleAxis(Yaw, FVector::UpVector);
		// Outer flames are shorter, so the cone ends round; a wall cuts them off.
		float Reach = Range * FMath::FRandRange(0.82f, 1.f);
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaFlame), false, this);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Tip, Tip + D * Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Q)) Reach = FMath::Max(40.f, Hit.Distance);
		const float Full = FMath::FRandRange(0.42f, 0.55f);
		F.Life = Full * Reach / Range;
		F.V = D * (Range / Full) + FVector(0.f, 0.f, FMath::FRandRange(-20.f, 60.f));
		F.Age = FMath::FRand() * Dt;
		F.P = Tip + F.V * F.Age;
		F.Roll = FMath::FRandRange(0.f, 360.f);
		F.Seed = (float)FMath::RandRange(0, 3);
		F.End = FMath::FRandRange(0.24f, 0.36f) * Range * FMath::Max(0.45f, Reach / Range);
		Puffs.Add(F);
	}
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FPuff& F = Puffs[i];
		F.Age += Dt;
		F.P += F.V * Dt;
		F.Roll += 120.f * Dt * (F.Seed < 2.f ? 1.f : -1.f);
		if (F.Age >= F.Life) Puffs.RemoveAtSwap(i, EAllowShrinking::No);
	}

	// Planes that face the camera.
	SetActorLocation(Tip);
	FVector Face(-0.53f, 0.f, 0.85f);
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0)) Face = -Cam->GetCameraRotation().Vector();
	TArray<FTransform> Xf;
	for (const FPuff& F : Puffs)
	{
		const float A = F.Age / F.Life;
		const FQuat Rot = FQuat(Face, FMath::DegreesToRadians(F.Roll)) * FRotationMatrix::MakeFromZX(Face, FVector::RightVector).ToQuat();
		Xf.Emplace(Rot, F.P, FVector(FMath::Lerp(22.f, F.End, FMath::Pow(A, 0.8f)) / 100.f));
	}
	if (Mesh->GetInstanceCount() != Xf.Num())
	{
		Mesh->ClearInstances();
		Mesh->AddInstances(Xf, false, true);
	}
	else if (Xf.Num() > 0)
	{
		Mesh->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	}
	for (int32 i = 0; i < Puffs.Num(); ++i)
	{
		Mesh->SetCustomDataValue(i, 0, Puffs[i].Age / Puffs[i].Life, false);
		Mesh->SetCustomDataValue(i, 1, Puffs[i].Seed, false);
	}
	Mesh->MarkRenderStateDirty();

	Glow = FMath::FInterpTo(Glow, bOn ? 1.f : 0.f, Dt, 12.f);
	Light->SetWorldLocation(Tip + Dir * Range * 0.45f + FVector(0.f, 0.f, 90.f));
	Light->SetIntensity(Glow * 14.f * FMath::FRandRange(0.8f, 1.2f));
}

// ============================================================================ ruins
AArenaRuins::AArenaRuins()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Roof = MakeISM(this, TEXT("Roof"), nullptr, 2);
	RootComponent = Roof;
	Beams = MakeISM(this, TEXT("Beams"), Roof, 2);
	Smoke = MakeISM(this, TEXT("Smoke"), Roof, 2);
}

void AArenaRuins::Tick(float Dt)
{
	Super::Tick(Dt);
	const AActor* Dir = Director.Get();
	const float X = Num(Dir, TEXT("HalfX"), 0.f), Y = Num(Dir, TEXT("HalfY"), 0.f), Depth = Num(Dir, TEXT("Depth"), 0.f);
	if (X < 100.f || Y < 100.f || (X == SeenX && Y == SeenY && Depth == SeenDepth)) return;
	SeenX = X;
	SeenY = Y;
	SeenDepth = Depth;
	Build(X, Y, 100 + (int32)Depth * 7);
}

void AArenaRuins::Build(float HalfX, float HalfY, int32 Seed)
{
	Skin(Roof, PlanePath, TEXT("/Game/Arena/FX/Ruins/M_RuinRoof.M_RuinRoof"));
	Skin(Beams, CubePath, TEXT("/Game/Arena/FX/Ruins/M_RuinRoof.M_RuinRoof"));
	Skin(Smoke, PlanePath, TEXT("/Game/Arena/FX/Ruins/M_RuinSmoke.M_RuinSmoke"));
	Roof->ClearInstances();
	Beams->ClearInstances();
	Smoke->ClearInstances();
	FRandomStream R(Seed);
	auto Add = [](UInstancedStaticMeshComponent* C, const FTransform& X, float A, float B)
	{
		const int32 i = C->AddInstance(X, true);
		C->SetCustomDataValue(i, 0, A, false);
		C->SetCustomDataValue(i, 1, B, false);
	};

	const float X0 = 2000.f - HalfX, X1 = 2000.f + HalfX; // every room is built around (2000, 0)
	const float Cell = 200.f, Out = 2400.f, Wall = 22.f; // the roof starts on top of the wall
	const int32 N = FMath::CeilToInt(Out / Cell), NX = FMath::RoundToInt(HalfX * 2.f / Cell), NY = FMath::RoundToInt(HalfY * 2.f / Cell);
	for (int32 ix = -N; ix < NX + N; ++ix)
	for (int32 iy = -N; iy < NY + N; ++iy)
	{
		float X = X0 + (ix + 0.5f) * Cell, Y = -HalfY + (iy + 0.5f) * Cell;
		if (ix < 0) X -= Wall; else if (ix >= NX) X += Wall;
		if (iy < 0) Y -= Wall; else if (iy >= NY) Y += Wall;
		const float West = X0 - X, East = X - X1, Side = FMath::Abs(Y) - HalfY;
		const float D = FMath::Max3(West, East, Side); // distance from the wall to the middle of this sheet
		if (D < 0.f) continue;
		if (East > 0.f && X < X1 + 400.f && FMath::Abs(Y) < 290.f) continue; // the exit corridor stays open
		const bool bWest = West >= East && West >= Side; // camera side: kept low so it never covers the fight
		const bool bEast = !bWest && East >= Side;
		const FVector Outward = bWest ? FVector(-1, 0, 0) : bEast ? FVector(1, 0, 0) : FVector(0, FMath::Sign(Y), 0);
		// Pitched bays: 4 m up, 4 m down.
		const float Bay = FMath::Fmod(D, 800.f), Pitch = bWest ? 8.f : 15.f;
		const bool bUp = Bay < 400.f;
		const float Base = bWest ? 108.f : 303.f;
		const float Z = Base + (bUp ? Bay : 800.f - Bay) * FMath::Tan(FMath::DegreesToRadians(Pitch)) - (bWest ? 0.f : 4.f);
		const FVector Along = (Outward + FVector(0, 0, (bUp ? 1.f : -1.f) * FMath::Tan(FMath::DegreesToRadians(Pitch)))).GetSafeNormal();
		const FVector Across = FVector::CrossProduct(FVector::UpVector, Outward);
		const FVector Up = FVector::CrossProduct(Along, Across).GetSafeNormal();
		const FQuat Rot = FRotationMatrix::MakeFromZX(Up.Z > 0.f ? Up : -Up, Across).ToQuat(); // ridges run down the slope
		const float Light = FMath::Pow(FMath::Clamp(1.f - D / Out, 0.f, 1.f), 1.4f);
		// Dark attic under the sheets, so holes are black instead of showing the ground.
		Add(Roof, FTransform(FQuat::Identity, FVector(X, Y, Base - (bWest ? 30.f : 45.f)), FVector(2.25f)), 0.f, 0.f);
		if (!bWest) Add(Roof, FTransform(FQuat::Identity, FVector(X, Y, 62.f), FVector(2.25f)), 0.f, 0.f); // seen past the edge of the high roofs at the camera-side corners
		// Holes come in patches.
		const float Rot1 = FMath::PerlinNoise2D(FVector2D(X * 0.0021f + Seed * 3.7f, Y * 0.0021f)) + R.FRandRange(-0.25f, 0.25f);
		const FVector P(X, Y, Z);
		if (Rot1 < 0.42f)
		{
			const float Sag = Rot1 > 0.1f ? 7.f : 1.5f;
			const FQuat Loose = FRotator(R.FRandRange(-Sag, Sag), R.FRandRange(-Sag, Sag) * 0.6f, R.FRandRange(-Sag, Sag)).Quaternion();
			const float Kind = Rot1 < -0.12f ? 0.f : Rot1 < 0.12f ? 1.f : Rot1 < 0.28f ? 2.f : 3.f;
			Add(Roof, FTransform(Loose * Rot, P + FVector(0, 0, R.FRandRange(-3.f, 6.f)), FVector(2.14f)), Kind, Light * R.FRandRange(0.65f, 1.f));
		}
		if (Rot1 > 0.05f) // bare rafters
		{
			const FQuat BQ = FRotationMatrix::MakeFromXZ(Along, Up).ToQuat();
			for (float K : { -0.35f, 0.35f }) Add(Beams, FTransform(BQ, P + Across * (K * Cell) - FVector(0, 0, 16.f), FVector(2.1f, 0.09f, 0.14f)), 1.f, Light * 0.5f);
			Add(Beams, FTransform(BQ, P - FVector(0, 0, 9.f), FVector(0.08f, 2.1f, 0.08f)), 1.f, Light * 0.45f);
		}
		// Smoke: out of the holes, and a thick bank further out that swallows the edges.
		const bool bHole = Rot1 > 0.22f && R.FRand() < 0.7f;
		const bool bBank = D > 180.f && R.FRand() < FMath::GetMappedRangeValueClamped(FVector2f(200.f, 1100.f), FVector2f(0.3f, 0.65f), D);
		if (bHole || bBank)
		{
			const float Size = bHole ? R.FRandRange(240.f, 440.f) : FMath::Min(R.FRandRange(450.f, 900.f), (D - 35.f) * 1.95f);
			if (D > Size * 0.5f + (bWest ? 260.f : 30.f)) // never over the arena itself
			{
				const FVector Face(-0.53f, 0.f, 0.848f); // towards the fixed camera
				const FQuat SQ = FQuat(Face, R.FRandRange(0.f, 6.28f)) * FRotationMatrix::MakeFromZX(Face, FVector::RightVector).ToQuat();
				Add(Smoke, FTransform(SQ, P + FVector(0, 0, bWest ? 60.f : Size * 0.35f), FVector(Size / 100.f)), R.FRand(), bHole ? 0.5f : 0.55f);
			}
		}
	}
	for (UInstancedStaticMeshComponent* C : { Roof.Get(), Beams.Get(), Smoke.Get() }) C->MarkRenderStateDirty();
}

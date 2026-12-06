#include "Desert/ArenaDesertDresser.h"
#include "MCP_Test.h"

#include "Components/DecalComponent.h"
#include "Components/LightComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalFogVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const FName GenTag(TEXT("Gen"));

	/** Trees / shrubs the dresser spawned (weak: the director's room cleanup destroys them). */
	TArray<TWeakObjectPtr<AActor>> GDesertVeg;

	/** Hides any tree / shrub between the camera and the player (its shadow stays), so foliage never
	 *  hides the fight from the top-down camera. */
	void UpdateVegOcclusion(const UObject* Ctx)
	{
		APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(Ctx, 0);
		const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(Ctx, 0);
		if (!Cam || !Player) return;
		const FVector C = Cam->GetCameraLocation();
		const FVector P = Player->GetActorLocation() + FVector(0.f, 0.f, 40.f);
		for (int32 i = GDesertVeg.Num() - 1; i >= 0; --i)
		{
			AActor* A = GDesertVeg[i].Get();
			if (!A || A->IsActorBeingDestroyed())
			{
				GDesertVeg.RemoveAtSwap(i);
				continue;
			}
			if (A->GetWorld() != Player->GetWorld()) continue;
			FVector O, E;
			A->GetActorBounds(false, O, E);
			// Foliage bounds are loose: test a slightly shrunk box, padded for the player's width.
			const FBox Box(O - E * 0.85f - FVector(45.f), O + E * 0.85f + FVector(45.f));
			const bool bBlocks = FMath::LineBoxIntersection(Box, C, P, P - C);
			if (A->IsHidden() != bBlocks) A->SetActorHiddenInGame(bBlocks);
		}
	}
	const FVector RoomOrigin(2000.f, 0.f, 0.f); // the director builds every room around (2000, 0)

	float GetFloat(const UObject* Obj, FName Name, float Default)
	{
		const FProperty* P = Obj ? Obj->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return (float)D->GetPropertyValue_InContainer(Obj);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(Obj);
		if (const FIntProperty* I = CastField<FIntProperty>(P)) return (float)I->GetPropertyValue_InContainer(Obj);
		return Default;
	}

	template <class T>
	T* LoadSoft(const TSoftObjectPtr<T>& Ptr)
	{
		return Ptr.IsNull() ? nullptr : Ptr.LoadSynchronous();
	}

	/** Room rectangle (+ exit corridor) and the dune height around it. */
	struct FDuneField
	{
		float XMin, XMax, YMin, YMax, Height;

		float Outside(float X, float Y) const
		{
			// The exit corridor (east side, |y| < 260) stays flat out to the trigger.
			const float XMaxHere = FMath::Abs(Y) < 260.f ? XMax + 450.f : XMax;
			const float Dx = FMath::Max3(XMin - X, 0.f, X - XMaxHere);
			const float Dy = FMath::Max3(YMin - Y, 0.f, Y - YMax);
			return FMath::Sqrt(Dx * Dx + Dy * Dy);
		}

		float H(float X, float Y) const
		{
			// Inside: a gentle surface just under the floor line (the floor collision is at z = 0); the
			// ripples themselves are drawn through the normals (HShade).
			const float Ripple = 3.f * FMath::Sin(0.0031f * X + 1.3f) * FMath::Sin(0.0027f * Y + 0.4f) - 5.f;
			const float D = Outside(X, Y);
			const float T = FMath::SmoothStep(0.f, 900.f, D);
			if (T <= 0.f) return Ripple;
			// Dunes: long sharp-crested ridges (|sin| ridge) on top of broad swells.
			const float Ridge = FMath::Square(1.f - FMath::Abs(FMath::Sin(0.0016f * X + 0.0011f * Y + 1.7f * FMath::Sin(0.0009f * Y))));
			const float Swell = 0.5f + 0.5f * FMath::Sin(0.0023f * Y - 0.0014f * X);
			const float Dune = Height * (0.25f + 0.5f * Ridge + 0.35f * Swell) * FMath::Min(1.f, 0.4f + D / 2200.f);
			return FMath::Lerp(Ripple, Dune, T);
		}

		/** Height used only for shading: wind ripples much deeper than the walkable surface, so the
		 *  sun picks them out without the player floating over dips. */
		float HShade(float X, float Y) const
		{
			const float T = FMath::SmoothStep(0.f, 900.f, Outside(X, Y));
			const float Bands = 22.f * FMath::Sin(0.012f * X + 0.9f * FMath::Sin(0.0035f * Y) + 0.004f * Y);
			return H(X, Y) + Bands * (1.f - 0.6f * T);
		}
	};

	/** The current room's dune field (footprints sit on its surface). */
	FDuneField GField{ 0.f, 0.f, 0.f, 0.f, 0.f };
	bool GHasField = false;
}

AArenaDesertDresser::AArenaDesertDresser()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void AArenaDesertDresser::BeginPlay()
{
	Super::BeginPlay();
	if (UWorld* W = GetWorld())
	{
		SpawnHandle = W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &AArenaDesertDresser::OnSpawned));
	}
}

void AArenaDesertDresser::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* W = GetWorld()) W->RemoveOnActorSpawnedHandler(SpawnHandle);
	Super::EndPlay(Reason);
}

void AArenaDesertDresser::OnSpawned(AActor* Actor)
{
	if (!Actor) return;
	const FString Cls = Actor->GetClass()->GetName();
	if (Cls.Contains(TEXT("BP_GenPiece")) || Cls.Contains(TEXT("BP_Door")) || Cls.Contains(TEXT("BP_GenLight")))
	{
		Pending.Add(Actor); // its Setup runs right after spawn: look at it next tick
	}
}

void AArenaDesertDresser::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Pending.Num() > 0) ProcessPending();
	TickFootprints();
	UpdateVegOcclusion(this);
}

void AArenaDesertDresser::ProcessPending()
{
	for (const TWeakObjectPtr<AActor>& Ptr : Pending)
	{
		AActor* A = Ptr.Get();
		if (!A || A->IsActorBeingDestroyed()) continue;
		if (A->GetClass()->GetName().Contains(TEXT("BP_GenLight")))
		{
			// The facility's ceiling lamps: the desert is lit by the sun.
			TArray<ULightComponent*> Lights;
			A->GetComponents(Lights);
			for (ULightComponent* L : Lights) L->SetVisibility(false);
			A->SetActorHiddenInGame(true);
			continue;
		}
		if (A->GetClass()->GetName().Contains(TEXT("BP_Door")))
		{
			A->SetActorHiddenInGame(true); // the storm has a gap there instead; its collision still blocks until it opens
			continue;
		}
		const UStaticMeshComponent* SMC = A->FindComponentByClass<UStaticMeshComponent>();
		const FString MeshName = SMC && SMC->GetStaticMesh() ? SMC->GetStaticMesh()->GetName() : FString();
		const FVector Loc = A->GetActorLocation();
		const FVector Scl = A->GetActorScale3D();
		if (A->IsHidden())
		{
			// Hidden collision proxy of a prop (crate pillar 1.5x1.5, barrel row 3x0.5, tank 2x2).
			if (MeshName == TEXT("Cube") && Loc.Z > 30.f && Loc.Z < 220.f && FMath::Max(Scl.X, Scl.Y) <= 3.6f)
			{
				PropSpots.Add(Loc);
				PropSizes.Add(Scl * 100.f);
			}
			continue;
		}
		if (MeshName.Contains(TEXT("Rubble"))) RubbleSpots.Add(Loc);
		if (MeshName == TEXT("Cube") && Loc.Z < 0.f && Scl.X > 5.f) bRoomDirty = true; // the room floor: a new room
		A->SetActorHiddenInGame(true); // industrial look off; collision stays
	}
	Pending.Reset();
	if (bRoomDirty)
	{
		bRoomDirty = false;
		DressRoom();
	}
}

AActor* AArenaDesertDresser::SpawnMesh(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Mat, bool bShadow)
{
	if (!Mesh || !GetWorld()) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Loc, Rot, P);
	if (!A) return nullptr;
	A->Tags.Add(GenTag);
	A->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	if (Mat) C->SetMaterial(0, Mat);
	A->SetActorScale3D(Scale);
	if (!Mat)
	{
		// Vegetation (meshes keep their own materials): may be faded out over the player; keep its shadow then.
		C->bCastHiddenShadow = bShadow;
		GDesertVeg.Add(A);
	}
	return A;
}

void AArenaDesertDresser::DressRoom()
{
	++RoomSerial;
	AActor* Dir = UGameplayStatics::GetActorOfClass(this,
		LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/Endless/BP_EndlessDirector.BP_EndlessDirector_C")));
	const float HalfX = GetFloat(Dir, TEXT("HalfX"), 1400.f);
	const float HalfY = GetFloat(Dir, TEXT("HalfY"), 1000.f);
	const bool bBossRoom = (int32)GetFloat(Dir, TEXT("RoomInFloor"), 0.f) == 3;

	BuildDunes(HalfX, HalfY);
	BuildStorm(HalfX, HalfY);

	// Trees on the props' collision: one per pillar / tank, two along a barrel row.
	TArray<UStaticMesh*> TreeMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& T : Trees) if (UStaticMesh* M = LoadSoft(T)) TreeMeshes.Add(M);
	TArray<UStaticMesh*> ShrubMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& T : Shrubs) if (UStaticMesh* M = LoadSoft(T)) ShrubMeshes.Add(M);
	TArray<UStaticMesh*> PalmMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& T : Palms) if (UStaticMesh* M = LoadSoft(T)) PalmMeshes.Add(M);
	if (PalmMeshes.Num() == 0) PalmMeshes = TreeMeshes;

	TSet<FIntPoint> Used;
	for (int32 i = 0; i < PropSpots.Num() && TreeMeshes.Num() > 0; ++i)
	{
		const FVector L = PropSpots[i];
		const FVector S = PropSizes[i];
		const FIntPoint Key(FMath::RoundToInt(L.X / 60.f), FMath::RoundToInt(L.Y / 60.f));
		if (Used.Contains(Key)) continue;
		Used.Add(Key);
		const bool bRow = FMath::Max(S.X, S.Y) >= 250.f && FMath::Min(S.X, S.Y) < 100.f;
		const FVector Axis = S.X > S.Y ? FVector(1, 0, 0) : FVector(0, 1, 0);
		const int32 N = bRow ? 2 : 1;
		for (int32 k = 0; k < N; ++k)
		{
			const FVector Off = bRow ? Axis * (k == 0 ? -0.25f : 0.25f) * FMath::Max(S.X, S.Y) : FVector::ZeroVector;
			const float Sc = TreeScale * FMath::FRandRange(0.85f, 1.15f) * (bRow ? 0.9f : 1.1f);
			SpawnMesh(TreeMeshes[FMath::RandRange(0, TreeMeshes.Num() - 1)], FVector(L.X, L.Y, 0.f) + Off,
				FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), FVector(Sc));
		}
	}
	for (const FVector& R : RubbleSpots)
	{
		if (ShrubMeshes.Num() > 0)
		{
			SpawnMesh(ShrubMeshes[FMath::RandRange(0, ShrubMeshes.Num() - 1)], FVector(R.X, R.Y, 0.f),
				FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), FVector(FMath::FRandRange(0.8f, 1.2f)), nullptr, false);
		}
	}

	// Scenery on the dunes beyond the storm wall: a few palms and shrubs half-swallowed by dust.
	const FDuneField Field{ RoomOrigin.X - HalfX, RoomOrigin.X + HalfX, -HalfY, HalfY, DuneHeight };
	for (int32 i = 0; i < 18; ++i)
	{
		const float Ang = FMath::FRandRange(0.f, 2.f * PI);
		const float R = FMath::FRandRange(1.f, 1.6f);
		const FVector P(RoomOrigin.X + FMath::Cos(Ang) * (HalfX + 700.f) * R, FMath::Sin(Ang) * (HalfY + 700.f) * R, 0.f);
		UStaticMesh* M = (i % 3 == 0 && ShrubMeshes.Num() > 0) ? ShrubMeshes[FMath::RandRange(0, ShrubMeshes.Num() - 1)]
			: (PalmMeshes.Num() > 0 ? PalmMeshes[FMath::RandRange(0, PalmMeshes.Num() - 1)] : nullptr);
		SpawnMesh(M, FVector(P.X, P.Y, Field.H(P.X, P.Y) - 20.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f),
			FVector(TreeScale * FMath::FRandRange(0.9f, 1.4f)));
	}

	// Oasis in some rooms (never the boss room), in one quarter of the arena.
	if (!bBossRoom && FMath::FRand() < OasisChance)
	{
		const float Sx = FMath::RandBool() ? 1.f : -1.f;
		const float Sy = FMath::RandBool() ? 1.f : -1.f;
		BuildOasis(FVector(RoomOrigin.X + Sx * 0.36f * HalfX, Sy * 0.42f * HalfY, 0.f), FMath::FRandRange(210.f, 270.f));
	}

	PropSpots.Reset();
	PropSizes.Reset();
	RubbleSpots.Reset();
	UE_LOG(LogArenaWeapons, Log, TEXT("Desert: dressed room %d (%.0f x %.0f)"), RoomSerial, HalfX * 2.f, HalfY * 2.f);
}

void AArenaDesertDresser::BuildDunes(float HalfX, float HalfY)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	if (!A) return;
	A->Tags.Add(GenTag);
	UProceduralMeshComponent* PM = NewObject<UProceduralMeshComponent>(A, TEXT("Dunes"));
	A->SetRootComponent(PM);
	PM->RegisterComponent();

	const FDuneField F{ RoomOrigin.X - HalfX, RoomOrigin.X + HalfX, -HalfY, HalfY, DuneHeight };
	GField = F;
	GHasField = true;
	const float Margin = 3200.f;
	const float Step = 100.f;
	const float X0 = F.XMin - Margin, X1 = F.XMax + Margin, Y0 = F.YMin - Margin, Y1 = F.YMax + Margin;
	const int32 NX = FMath::CeilToInt((X1 - X0) / Step) + 1;
	const int32 NY = FMath::CeilToInt((Y1 - Y0) / Step) + 1;

	TArray<FVector> V; TArray<FVector> N; TArray<FVector2D> UV; TArray<FLinearColor> C; TArray<FProcMeshTangent> Tg; TArray<int32> Tri;
	V.Reserve(NX * NY); N.Reserve(NX * NY); UV.Reserve(NX * NY);
	for (int32 j = 0; j < NY; ++j)
	{
		for (int32 i = 0; i < NX; ++i)
		{
			const float X = X0 + i * Step, Y = Y0 + j * Step;
			const float Z = F.H(X, Y);
			V.Add(FVector(X, Y, Z));
			const float Hx = F.HShade(X + 25.f, Y) - F.HShade(X - 25.f, Y);
			const float Hy = F.HShade(X, Y + 25.f) - F.HShade(X, Y - 25.f);
			N.Add(FVector(-Hx, -Hy, 50.f).GetSafeNormal());
			UV.Add(FVector2D(X / 400.f, Y / 400.f));
			Tg.Add(FProcMeshTangent(1.f, 0.f, 0.f));
		}
	}
	for (int32 j = 0; j < NY - 1; ++j)
	{
		for (int32 i = 0; i < NX - 1; ++i)
		{
			const int32 A0 = j * NX + i, A1 = A0 + 1, B0 = A0 + NX, B1 = B0 + 1;
			Tri.Append({ A0, B0, A1, A1, B0, B1 });
		}
	}
	PM->CreateMeshSection_LinearColor(0, V, Tri, N, UV, C, Tg, false);
	PM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PM->SetCastShadow(true);
	if (UMaterialInterface* Sand = LoadSoft(SandMaterial)) PM->SetMaterial(0, Sand);
}

void AArenaDesertDresser::BuildStorm(float HalfX, float HalfY)
{
	UWorld* W = GetWorld();
	const float X0 = RoomOrigin.X - HalfX, X1 = RoomOrigin.X + HalfX;
	struct FSide { FVector A, B; };
	// Four sides, 220 cm outside the walls; the east side leaves the exit gap open.
	TArray<FSide> Sides = {
		{ FVector(X0 - 220.f, -HalfY - 220.f, 0.f), FVector(X1 + 220.f, -HalfY - 220.f, 0.f) },
		{ FVector(X0 - 220.f, HalfY + 220.f, 0.f), FVector(X1 + 220.f, HalfY + 220.f, 0.f) },
		{ FVector(X0 - 220.f, -HalfY - 220.f, 0.f), FVector(X0 - 220.f, HalfY + 220.f, 0.f) },
		{ FVector(X1 + 220.f, -HalfY - 220.f, 0.f), FVector(X1 + 220.f, -330.f, 0.f) },
		{ FVector(X1 + 220.f, 330.f, 0.f), FVector(X1 + 220.f, HalfY + 220.f, 0.f) },
	};
	const float Base = ULocalFogVolumeComponent::GetBaseVolumeSize();
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Curtain = LoadSoft(DustCurtainMaterial);
	UNiagaraSystem* Wisps = LoadSoft(DustWisps);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (const FSide& S : Sides)
	{
		const FVector Dir = (S.B - S.A);
		const float Len = Dir.Size();
		if (Len < 50.f) continue;
		const FVector U = Dir / Len;
		const float Yaw = U.Rotation().Yaw;
		// Unit vector pointing away from the arena, and whether this is the camera side. The camera looks
		// east (+X) from far behind the player, so the west wall sits between the camera and the player:
		// there the storm is pushed out and kept low so it never hides the fight.
		const FVector Mid = (S.A + S.B) * 0.5f;
		FVector Outward = FVector::CrossProduct(U, FVector::UpVector);
		if (FVector::DotProduct(Outward, Mid - FVector(RoomOrigin.X, 0.f, 0.f)) < 0.f) Outward = -Outward;
		const bool bCameraSide = Outward.X < -0.5f;
		// Thick volumetric dust: overlapping fog ellipsoids along the side.
		const float Spacing = bCameraSide ? 450.f : 420.f;
		const int32 Count = FMath::Max(1, FMath::CeilToInt(Len / Spacing));
		for (int32 k = 0; k <= Count; ++k)
		{
			const FVector L = S.A + U * (Len * k / Count) + Outward * (bCameraSide ? 300.f : 120.f) + FVector(0, 0, bCameraSide ? 80.f : 140.f);
			if (ALocalFogVolume* Fog = W->SpawnActor<ALocalFogVolume>(L, FRotator(0.f, Yaw, 0.f), P))
			{
				Fog->Tags.Add(GenTag);
				// Radii: X along the wall, Y across it, Z height (the base volume size is a radius, so these
				// stay outside the walls instead of spilling into the arena).
				Fog->SetActorScale3D(bCameraSide ? FVector(420.f / Base, 260.f / Base, 200.f / Base)
					: FVector(560.f / Base, 340.f / Base, 380.f / Base));
				if (ULocalFogVolumeComponent* C = Fog->GetComponent())
				{
					C->SetRadialFogExtinction(StormDensity);
					C->SetHeightFogExtinction(StormDensity);
					C->SetHeightFogFalloff(700.f);
					// Neutral grey: the noir filter keeps saturated colours, so warm dust would glow orange.
					C->SetFogAlbedo(FLinearColor(0.38f, 0.38f, 0.38f));
					C->SetFogEmissive(FLinearColor(0.018f, 0.018f, 0.018f)); // dust glowing faintly in the haze, not a black wall
				}
			}
		}
		// Two drifting dust curtains (vertical planes): a lower one at the storm line, a tall one behind it.
		if (Plane && Curtain)
		{
			for (int32 Layer = 0; Layer < 2; ++Layer)
			{
				const FVector Out = Outward * (Layer == 0 ? -60.f : 140.f);
				const float H = bCameraSide ? (Layer == 0 ? 260.f : 420.f) : (Layer == 0 ? 420.f : 700.f);
				AActor* A = SpawnMesh(Plane, (S.A + S.B) * 0.5f + Out + FVector(0, 0, H * 0.5f - 30.f), FRotator(0.f, Yaw, 90.f),
					FVector(Len / 100.f + 2.f, H / 100.f, 1.f), Curtain, false);
				if (A) A->GetRootComponent()->SetVisibility(true);
			}
		}
		// Wind wisps
		if (Wisps)
		{
			AActor* Holder = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(S.A), P);
			if (Holder)
			{
				Holder->Tags.Add(GenTag);
				USceneComponent* Root = NewObject<USceneComponent>(Holder, TEXT("Root"));
				Holder->SetRootComponent(Root);
				Root->RegisterComponent();
				for (float D = 0.f; D <= Len; D += 600.f)
				{
					UNiagaraFunctionLibrary::SpawnSystemAttached(Wisps, Root, NAME_None, S.A + U * D + FVector(0, 0, 60.f),
						FRotator(0.f, Yaw, 0.f), EAttachLocation::KeepWorldPosition, false);
				}
			}
		}
	}
}

void AArenaDesertDresser::BuildOasis(const FVector& Center, float Radius)
{
	UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (UMaterialInterface* Water = LoadSoft(WaterMaterial))
	{
		// Shallow pool: a flattened disc just above the sand (walkable, purely visual).
		SpawnMesh(Disc, Center + FVector(0, 0, 0.5f), FRotator::ZeroRotator, FVector(Radius / 50.f, Radius / 50.f, 0.01f), Water, false);
	}
	TArray<UStaticMesh*> PalmMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& T : Palms) if (UStaticMesh* M = LoadSoft(T)) PalmMeshes.Add(M);
	TArray<UStaticMesh*> ShrubMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& T : Shrubs) if (UStaticMesh* M = LoadSoft(T)) ShrubMeshes.Add(M);
	// Palms lean over the water; lush plants ring the bank.
	const int32 NPalms = 3;
	for (int32 i = 0; i < NPalms && PalmMeshes.Num() > 0; ++i)
	{
		const float A = (i + FMath::FRandRange(-0.2f, 0.2f)) * 2.f * PI / NPalms;
		const FVector P = Center + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (Radius + 40.f);
		SpawnMesh(PalmMeshes[FMath::RandRange(0, PalmMeshes.Num() - 1)], P, FRotator(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(0.f, 360.f), 0.f),
			FVector(TreeScale * FMath::FRandRange(1.f, 1.3f)));
	}
	for (int32 i = 0; i < 10 && ShrubMeshes.Num() > 0; ++i)
	{
		const float A = i * 2.f * PI / 10.f + FMath::FRandRange(-0.2f, 0.2f);
		const FVector P = Center + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (Radius + FMath::FRandRange(10.f, 90.f));
		SpawnMesh(ShrubMeshes[FMath::RandRange(0, ShrubMeshes.Num() - 1)], P, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f),
			FVector(FMath::FRandRange(0.7f, 1.1f)), nullptr, false);
	}
}

void AArenaDesertDresser::TickFootprints()
{
	// Fade old prints (alive 5 s, then fade over 3 s); they are small flat meshes on the sand.
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Footprints.Num() - 1; i >= 0; --i)
	{
		AActor* A = Cast<AActor>(Footprints[i].Get());
		if (!A || A->IsActorBeingDestroyed())
		{
			Footprints.RemoveAt(i);
			continue;
		}
		const float Age = Now - A->CreationTime;
		if (Age > 8.f)
		{
			A->Destroy();
			Footprints.RemoveAt(i);
			continue;
		}
		if (Age > 5.f)
		{
			if (UStaticMeshComponent* C = A->FindComponentByClass<UStaticMeshComponent>())
			{
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(C->GetMaterial(0)))
				{
					MID->SetScalarParameterValue(TEXT("Fade"), 1.f - (Age - 5.f) / 3.f);
				}
			}
		}
	}

	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	UMaterialInterface* Mat = LoadSoft(FootprintMaterial);
	static UStaticMesh* PlaneMesh = nullptr;
	if (!PlaneMesh) PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Player || !Mat || !PlaneMesh || !GHasField) return;
	const UCharacterMovementComponent* Move = Player->GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround()) return;
	const FVector Loc = Player->GetActorLocation();
	const float Stride = FVector::Dist2D(Loc, LastStep);
	if (Stride < 58.f) return;
	const FVector Fwd = (Loc - LastStep).GetSafeNormal2D();
	LastStep = Loc;
	if (Stride > 220.f) return; // a teleport (new room, reset): no print
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Fwd) * (bLeftFoot ? -14.f : 14.f);
	bLeftFoot = !bLeftFoot;
	FVector Foot = FVector(Loc.X, Loc.Y, 0.f) + Side;
	Foot.Z = GField.H(Foot.X, Foot.Y) + 0.8f; // just above the sand surface
	// A flat print (Plane, 100 x 100) a bit larger than a real boot so the trail reads from the
	// top-down camera; its length runs along the plane's Y, so turn Y to the walking direction.
	if (AActor* A = SpawnMesh(PlaneMesh, Foot, FRotator(0.f, Fwd.Rotation().Yaw - 90.f, 0.f), FVector(0.26f, 0.44f, 1.f), Mat, false))
	{
		if (UStaticMeshComponent* C = A->FindComponentByClass<UStaticMeshComponent>())
		{
			C->SetMaterial(0, UMaterialInstanceDynamic::Create(Mat, A));
			C->SetVisibility(true);
		}
		Footprints.Add(A);
	}
	if (Footprints.Num() > 90)
	{
		if (AActor* Old = Cast<AActor>(Footprints[0].Get())) Old->Destroy();
		Footprints.RemoveAt(0);
	}
}

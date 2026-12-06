// DUNES level (2026-12-06): place one in a copy of Endless_Main. The Endless director still builds
// every room (same procedural rooms, waves, bosses, collision). This actor restyles each room as it
// is built:
//  - the industrial floor, walls and props are hidden (their collision stays, so cover and pathing
//    are unchanged)
//  - a dune surface replaces the floor: almost flat where you fight, rising into big dunes outside
//  - the room boundary becomes a dust storm: thick local fog + drifting dust curtains + wind wisps
//  - every crate pillar / barrel row / tank becomes swaying trees (palms, cork oaks) on its collision
//  - some rooms get an oasis: a pool, palms and lush plants
//  - the player leaves footprints in the sand
// Everything it spawns is tagged "Gen", so the director's own room cleanup removes it.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArenaDesertDresser.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UNiagaraSystem;

UCLASS()
class MCP_TEST_API AArenaDesertDresser : public AActor
{
	GENERATED_BODY()

public:
	AArenaDesertDresser();

	// ---- Assets (soft paths, set in the level) ----
	UPROPERTY(EditAnywhere, Category = "Desert") TSoftObjectPtr<UMaterialInterface> SandMaterial;
	UPROPERTY(EditAnywhere, Category = "Desert") TSoftObjectPtr<UMaterialInterface> DustCurtainMaterial;
	UPROPERTY(EditAnywhere, Category = "Desert") TSoftObjectPtr<UMaterialInterface> FootprintMaterial;
	UPROPERTY(EditAnywhere, Category = "Desert") TSoftObjectPtr<UMaterialInterface> WaterMaterial;
	UPROPERTY(EditAnywhere, Category = "Desert") TArray<TSoftObjectPtr<UStaticMesh>> Trees;        // on prop collision
	UPROPERTY(EditAnywhere, Category = "Desert") TArray<TSoftObjectPtr<UStaticMesh>> Palms;        // oasis rim
	UPROPERTY(EditAnywhere, Category = "Desert") TArray<TSoftObjectPtr<UStaticMesh>> Shrubs;       // rubble spots, oasis, dune scatter
	UPROPERTY(EditAnywhere, Category = "Desert") TSoftObjectPtr<UNiagaraSystem> DustWisps;          // along the storm wall

	UPROPERTY(EditAnywhere, Category = "Desert") float TreeScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Desert") float DuneHeight = 420.f;        // outside the arena
	UPROPERTY(EditAnywhere, Category = "Desert") float OasisChance = 0.45f;
	UPROPERTY(EditAnywhere, Category = "Desert") float StormDensity = 2.5f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void OnSpawned(AActor* Actor);
	void ProcessPending();
	void DressRoom();
	void BuildDunes(float HalfX, float HalfY);
	void BuildStorm(float HalfX, float HalfY);
	void BuildOasis(const FVector& Center, float Radius);
	AActor* SpawnMesh(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Mat = nullptr, bool bShadow = true);
	void TickFootprints();

	FDelegateHandle SpawnHandle;
	TArray<TWeakObjectPtr<AActor>> Pending;
	TArray<FVector> PropSpots;     // collision proxies of crate pillars / barrel rows / tanks (XY + footprint in Z)
	TArray<FVector> PropSizes;
	TArray<FVector> RubbleSpots;
	bool bRoomDirty = false;
	int32 RoomSerial = 0;
	FVector LastStep = FVector::ZeroVector;
	bool bLeftFoot = false;
	TArray<TWeakObjectPtr<UObject>> Footprints;
};

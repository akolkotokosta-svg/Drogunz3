#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArenaScenery.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/** The flamethrower's fire: puffs that fly out to exactly the weapon's range, fill its cone and stop at walls. */
UCLASS()
class AArenaFlame : public AActor
{
	GENERATED_BODY()
public:
	AArenaFlame();
	/** Call every frame. */
	void Feed(float Dt, bool bOn, const FVector& Tip, const FVector& Dir, float Range, float HalfAngle);

private:
	struct FPuff { FVector P, V; float Age = 0.f, Life = 1.f, Roll = 0.f, Seed = 0.f, End = 100.f; };
	TArray<FPuff> Puffs;
	float Owed = 0.f;
	float Glow = 0.f;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
};

/** Hides everything outside an Endless room: broken corrugated roofs and smoke, rebuilt when the director makes a new room. */
UCLASS()
class AArenaRuins : public AActor
{
	GENERATED_BODY()
public:
	AArenaRuins();
	virtual void Tick(float Dt) override;
	TWeakObjectPtr<AActor> Director;

private:
	void Build(float HalfX, float HalfY, int32 Seed);
	float SeenX = 0.f, SeenY = 0.f, SeenDepth = -1.f;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Roof;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Beams;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke;
};

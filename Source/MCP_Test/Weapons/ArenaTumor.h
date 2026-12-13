#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArenaTumor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** The look of a spawn nest: a living tumor. It beats like a heart (faster the more it is hurt or the higher its level), wobbles
 *  where it is hit, swells before it spits out an enemy, convulses when it evolves, and bursts when it dies. Follows its nest. */
UCLASS()
class AArenaTumor : public AActor
{
	GENERATED_BODY()
public:
	AArenaTumor();
	void Follow(APawn* InNest, APawn* InPlayer);
	virtual void Tick(float Dt) override;

private:
	void Burst();
	void Squash(float Amount) { SpringV += Amount; }
	TWeakObjectPtr<APawn> Nest;
	TWeakObjectPtr<APawn> Player;
	TWeakObjectPtr<class UStaticMeshComponent> Core; // the nest's old ball: hidden, but its Blueprint still drives the size
	TWeakObjectPtr<class UPointLightComponent> Lamp;
	FVector Anchor = FVector::ZeroVector;
	TSet<TWeakObjectPtr<AActor>> Seen;
	FVector Ground = FVector::ZeroVector;
	float Size = 0.f, CoreBase = 1.4f, CoreSlow = 0.f;
	float Beat = 0.f, Hit = 0.f, Swell = 0.f, Rage = 0.f, LastHealth = -1.f, LastBeat = 0.f;
	float Spring = 0.f, SpringV = 0.f, Tilt = 0.f;
	FVector TiltDir = FVector::ForwardVector;
	float SoundReady = 0.f, LookReady = 0.f, Born = 0.f, DeadAt = -1.f;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Mat;
};

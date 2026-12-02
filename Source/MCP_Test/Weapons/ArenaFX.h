// Lightweight visual effects for the weapon arsenal: blasts, beams and flame puffs.
// Emissive meshes only (no dynamic lights), so they're cheap to spawn many times a second.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArenaFX.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(NotBlueprintable)
class MCP_TEST_API AArenaFX : public AActor
{
	GENERATED_BODY()

public:
	AArenaFX();

	/** Expanding, flattened sphere that shrinks away (explosions, slams, impacts). */
	static AArenaFX* SpawnBlast(UWorld* World, const FVector& Center, float Radius, const FLinearColor& Color, float Lifetime = 0.25f);

	/** Glowing line from Start to End that thins out over Lifetime (rails, sniper shots, arcs). */
	static AArenaFX* SpawnBeam(UWorld* World, const FVector& Start, const FVector& End, float Width, const FLinearColor& Color, float Lifetime = 0.15f);

	/** Small glowing ball that drifts with Velocity and grows (flamethrower). */
	static AArenaFX* SpawnPuff(UWorld* World, const FVector& Start, const FVector& Velocity, float Size, const FLinearColor& Color, float Lifetime = 0.35f);

	/** Persistent beam, updated every frame by the laser. */
	void SetBeam(const FVector& Start, const FVector& End, float Width);
	void SetColor(const FLinearColor& Color, float Intensity = 25.f);

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

private:
	enum class EKind : uint8 { Blast, Beam, Puff, Persistent };
	EKind Kind = EKind::Blast;
	float Age = 0.f;
	float Lifetime = 0.25f;
	FVector StartScale = FVector::OneVector;
	FVector EndScale = FVector::OneVector;
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MID;

	void InitVisual(bool bCylinder, const FLinearColor& Color, float Intensity);
};

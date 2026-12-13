// Shows the cosmetic rewards on the hero: sculpted pieces, simulated cloth / hair / tentacles, spider legs that walk, wings, skins
// and particles. Everything soft is simulated here (Verlet) and drawn as one procedural mesh.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "Progression/ArenaCosmetics.h"
#include "ArenaWardrobe.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class UArenaWardrobe : public UProceduralMeshComponent
{
	GENERATED_BODY()
public:
	UArenaWardrobe(const FObjectInitializer& Init);
	void Setup(USkeletalMeshComponent* InSkel);
	virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn) override;

	/** Shows these instead of what the profile has equipped (the wardrobe's doll, tests). */
	TMap<EArenaWear, FName> TryOn;
	bool bDoll = false;
	EArenaWear Demo = EArenaWear::Count; // the doll shows this effect off
	int32 DemoGun = -1;

	void OnShot(EArenaWeapon W, UStaticMeshComponent* Gun, const FVector& Tip, const FVector& Dir);
	void OnKill(EArenaWeapon W, const FVector& Where);
	void OnDash();
	void ShowGun(EArenaWeapon W, UStaticMeshComponent* Gun);

private:
	struct FChain
	{
		FName Bone;
		FVector Root, Dir;                  // bone space
		float Seg = 5.f, R0 = 2.f, R1 = 0.2f, Stiff = 0.05f, Gravity = -900.f, Wriggle = 0.f, Phase = 0.f, Bulge = 0.f;
		FLinearColor C0, C1;
		float Glow = 0.f;                   // of the tip
		bool bBeads = false, bHead = false; // a chain's links; a snake's head
		TArray<FVector> P, Prev;
	};
	struct FCloth
	{
		FName Bone;
		int32 W = 0, H = 0;
		TArray<FVector> Pin, Out;           // bone space: top edge, and the way it hangs out from the body
		TArray<float> RowW;                 // distance between columns in each row
		TArray<int32> Cut;                  // last row of each column (torn cloth)
		float SegH = 6.f, Flare = 0.f;
		float Bell = 0.f;                   // a skirt: never closer to the middle than this at the hem
		FLinearColor C0, C1;
		float Glow = 0.f;
		TArray<FVector> P, Prev;
		FVector& At(int32 R, int32 C) { return P[R * W + C]; }
	};
	struct FLeg
	{
		FVector Root;                       // spine space
		float Angle = 0.f, Reach = 110.f, T = 1.f;
		FVector Foot = FVector::ZeroVector, From = FVector::ZeroVector, To = FVector::ZeroVector, Knee = FVector::ZeroVector;
		bool bReady = false;
	};
	struct FSpark
	{
		FVector P, V;
		float Age = 0.f, Life = 1.f, Size = 10.f, Roll = 0.f, Spin = 0.f, Gravity = 0.f, Shape = 0.f;
		FLinearColor C;
		bool bFlat = false;
	};

	void Rebuild(const TArray<const FArenaCosmetic*>& Worn);
	void AddPiece(const FArenaCosmetic& C);
	void AddHair(const FArenaCosmetic& C);
	void AddCloth(const FArenaCosmetic& C);
	void AddBack(const FArenaCosmetic& C);
	FChain& Chain(FName Bone, const FVector& At, const FVector& Dir, int32 N, float Length, float R0, float R1);
	FCloth& Cloth(FName Bone, int32 W, int32 H, float Angle, const FVector& Center, float RX, float RY, float Length, float Flare);
	FTransform RefCS(FName Bone) const;
	void Simulate(float Dt);
	void StepLegs(float Dt);
	void Draw();
	void Tube(const TArray<FVector>& P, TFunctionRef<float(float)> Radius, TFunctionRef<FColor(float)> Color, int32 Sides);
	void Tri(int32 A, int32 B, int32 C) { if (bTopo) Tris.Append({ A, B, C }); }
	int32 Vert(const FVector& P, const FVector& N, const FColor& C);
	void DrawWings();
	void Emit(const FArenaSparks& S, const FVector& At, const FVector& Dir, int32 Count, float Speed, float Spread, float Life, float Size, bool bFlat = false);
	void TickSparks(float Dt);
	const FArenaCosmetic* Wearing(EArenaWear W) const { return Worn[(int32)W]; }
	int32 GunStep(EArenaWeapon W) const;

	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Skel;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sparks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TumorMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkinMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GunMat;
	const FArenaCosmetic* Worn[(int32)EArenaWear::Count] = {};
	FString Signature = TEXT("-");
	float LookAgain = 0.f;

	TArray<FChain> Chains;
	TArray<FCloth> Cloths;
	TArray<FLeg> Legs;
	TArray<FSpark> Live;
	const FArenaCosmetic* LegLook = nullptr;
	const FArenaCosmetic* WingLook = nullptr;
	TArray<FVector> WingP;
	bool bBlades = false, bReady = false, bTopo = true;
	float Accum = 0.f, Clock = 0.f, WingOpen = 0.f, ShotAt = 0.f, DashUntil = 0.f, AuraOwed = 0.f, Slash = 0.f, DemoAt = 0.f;
	FVector LastStep = FVector::ZeroVector, LastPos = FVector::ZeroVector, Velocity = FVector::ZeroVector, Origin = FVector::ZeroVector;
	int32 StepSide = 1;
	TArray<FVector> Verts, Norms;
	TArray<FColor> Cols;
	TArray<int32> Tris;
};

/** The hero on a turntable, filmed into a texture for the wardrobe page. */
UCLASS()
class AArenaDoll : public AActor
{
	GENERATED_BODY()
public:
	AArenaDoll();
	virtual void Tick(float Dt) override;
	static class UTextureRenderTarget2D* Picture();
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<UArenaWardrobe> Wardrobe;
	float Spin = 0.f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Stand;
	UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> Camera;
};

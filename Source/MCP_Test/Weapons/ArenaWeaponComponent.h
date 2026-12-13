// Weapon arsenal component. Add it to the player Blueprint (BP_CreativeCharactersFree) and route
// StartFire / StopFire to SetTriggerHeld. It owns:
//  - 2 weapon slots (swap: Q / mouse wheel / 1 / 2, reload: R)
//  - firing, reloading and special behaviour of all 15 weapons
//  - per-run weapon progress (mastery XP and levels, variant, giga), kept when a weapon is dropped
//  - the armory after every boss in Endless mode (pick a weapon, empower one, or take its giga)
//  - its own HUD panel and armory screen (built in C++, no widget assets needed)
//
// The player's existing upgrades still apply to every weapon: BulletDamage, FireInterval,
// ProjectileCount and BulletBounces are read from the player Blueprint by name each shot.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArenaWeaponTypes.h"
#include "ArenaCards.h"
#include "ArenaWeaponComponent.generated.h"

class ACharacter;
class APlayerController;
class AArenaFX;
class UArenaWeaponHUD;
class UArenaArmoryWidget;
class UUserWidget;
class UArenaCombatTextWidget;
enum class EArenaDamageKind : uint8;
class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class AArenaProjectile;

/** One card in the armory. */
struct FArenaArmoryOffer
{
	enum class EKind : uint8 { NewWeapon, Empower, Giga, Spec, Keep };
	int32 Spec = 0;
	EKind Kind = EKind::NewWeapon;
	EArenaWeapon Type = EArenaWeapon::Pistol;
	int32 Variant = 0;
	FString Title;
	FString Subtitle;
	FString Body;
	FString Status;
	FLinearColor Color = FLinearColor::White;
	FLinearColor AccentColor = FLinearColor::White;
};

UCLASS(ClassGroup = (Arena), meta = (BlueprintSpawnableComponent))
class MCP_TEST_API UArenaWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** What an enemy is suffering from right now (its body shows it). */
	struct FArenaStatus StatusOf(const AActor* Target) const;
	UArenaWeaponComponent();

	// ---- Blueprint API ----
	/** Call from StartFire (true) and StopFire (false). */
	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void SetTriggerHeld(bool bHeld);

	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void Reload();

	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void SwapWeapon();

	/** Puts a weapon in the free slot, or replaces the active one when both are full. */
	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void GiveWeapon(EArenaWeapon Type, int32 Variant = 0);

	UFUNCTION(BlueprintCallable, Category = "Arena|Weapons")
	void OpenArmory();

	UFUNCTION(BlueprintPure, Category = "Arena|Weapons")
	EArenaWeapon GetActiveWeapon() const;

	/** Starting weapon for a new run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena|Weapons")
	EArenaWeapon StartingWeapon = EArenaWeapon::Pistol;

	/** Show the armory after every boss in Endless mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena|Weapons")
	bool bArmoryAfterBoss = true;

	// ---- Used by projectiles, FX and widgets ----
	const TArray<TWeakObjectPtr<APawn>>& GetEnemies() const { return Enemies; }
	static float EnemyRadius(const APawn* Enemy);
	APawn* FindNearestEnemy(const FVector& From, float MaxDist, const TSet<TWeakObjectPtr<AActor>>* Exclude = nullptr) const;
	void PullEnemies(const FVector& Center, float Radius, float Strength);

	/** Applies damage plus all on-hit effects of that weapon (variant, giga, XP, lifesteal...). */
	void DealHit(AActor* Target, float Damage, bool bCrit, EArenaWeapon Weapon, AActor* Causer, const FVector& From,
		float Knockback, float BurnDps, float BurnTime);
	void Explode(const FVector& Center, float Radius, float Damage, EArenaWeapon Weapon, float Knockback,
		const FLinearColor& Color, float BurnDps = 0.f, float BurnTime = 0.f);
	void SpawnCluster(EArenaWeapon Weapon, const FVector& Center, int32 Count, float Damage, float Radius, const FLinearColor& Color);
	void SpawnImpact(const FVector& Where, const FVector& Normal, float Scale, EArenaWeapon Type = EArenaWeapon::Count);
	/** Stage 5: trail Niagara for a player projectile (ArenaWeaponPresentation.cpp). */
	void AttachTrail(AArenaProjectile* Projectile, EArenaWeapon Type, const FLinearColor& Color, float Scale);

	// Armory (called by UArenaArmoryWidget)
	const TArray<FArenaArmoryOffer>& GetOffers() const { return Offers; }
	bool NeedsReplaceChoice(int32 OfferIndex) const;
	void ChooseOffer(int32 OfferIndex, int32 ReplaceSlot);
	FString SlotLabel(int32 Slot) const;
	void CloseArmory();

	// HUD
	struct FHudState
	{
		FString Name;
		FString Variant;
		FLinearColor Color = FLinearColor::White;
		FLinearColor VariantColor = FLinearColor::White;
		int32 Level = 0;
		float LevelProgress = 0.f;
		bool bGiga = false;
		int32 GigaTier = 0;
		FString AmmoText;
		float Bar = 0.f;          // reload / heat / charge / spin
		FLinearColor BarColor = FLinearColor::White;
		FString BarLabel;
		FString OtherSlot;
		FString Prompt;
		// Meter under the player (HUD overhaul 2026-12-06): shown only while in use.
		bool bMeter = false;
		float MeterFrac = 0.f;
		FLinearColor MeterColor = FLinearColor::White;
		FString MeterLabel;
		float ZoneStart = -1.f;   // assault rifle perfect-reload window (0..1 of the bar)
		float ZoneEnd = -1.f;
		FString Flash;            // PERFECT / JAMMED / OVERHEATED, for about a second
		FLinearColor FlashColor = FLinearColor::White;
		float FlashAge = 99.f;
	};
	FHudState BuildHudState() const;

	// Progression / UI
	FString DescribeStartingWeapon() const;
	void AddArmoryRerolls(int32 Count) { ArmoryRerolls += Count; }
	/** Shard Shop boosts and permanent perks for this run (progression subsystem). */
	void SetRunMods(const FArenaRunMods& Mods);
	/** Floating damage number over an enemy (HUD overhaul). */
	void AddDamageNumber(AActor* Target, float Amount, EArenaDamageKind Kind);
	/** GIGA START boost: the weapon in the active slot gets mastery 3 and Giga I. */
	void GrantGigaStart();
	/** Mastery level the next giga tier of a weapon needs (perks included). */
	int32 GigaRequirement(int32 Tier) const;
	int32 GetArmoryRerolls() const { return ArmoryRerolls; }
	/** Rolls new armory offers (Shard Shop boost). */
	bool RerollArmory(bool bPay = false);
	/** "SHOTGUN LV2 + PISTOL LV0" */
	FString DescribeLoadout() const;

	// ---- Stage 5: Tab overlay ----
	bool GetSlotWeapon(int32 Slot, EArenaWeapon& OutType) const;
	int32 GetActiveSlotIndex() const { return ActiveSlot; }
	/** Variant, mastery, giga and the main stats of the weapon in a slot (several lines). */
	FString DescribeSlotDetails(int32 Slot) const;
	/** Player bonuses from level-up cards and upgrades (damage, fire rate, projectiles, bounces, HP, speed). */
	FString DescribeCards() const;
	void ShowToast(const FString& Text, const FLinearColor& Color) { Toast(Text, Color); }

	// ---- Endless cards, Giga Mode (ArenaWeaponCards.cpp) ----
	static UArenaWeaponComponent* OfPlayer(const UWorld* World);
	bool IsEndless() const { return bEndlessRun; }
	/** Rolls the cards for a card screen that just opened (once per screen). */
	void PrepareCardOffer(UObject* CardWidget);
	const TArray<EArenaCard>& GetCardOffer() const { return CardOffer; }
	int32 GetOfferSerial() const { return OfferSerial; }
	int32 GetCardRerolls() const { return CardRerolls; }
	/** Rerolls the cards: free ones first, then for shards (only with bPay). */
	bool RerollCardOffer(bool bPay = false);
	/** Shards the next card reroll costs, 0 = a free one is left. */
	int32 CardRerollPrice() const;
	int32 ArmoryRerollPrice() const { return ArmoryRerolls > 0 ? 0 : 40 * (1 + PaidArmory); }
	bool HasSchoolBonus(EArenaSchool S, int32 Step) const { return SchoolBonus(S, Step); }
	int32 GigaTierNow(EArenaWeapon Type) const { return GigaTierOf(Type); }
	int32 MasteryOf(EArenaWeapon Type) const { return ProgressOf(Type).Level; }
	bool ChooseCard(int32 Index);
	void TakeCard(EArenaCard Id);
	int32 CardTier(EArenaCard Id) const;
	int32 SchoolPoints(EArenaSchool S) const;
	FString DescribeDeck() const;
	void FillGiga() { GigaCharge = 1.f; }
	/** Milestone cards only show up once unlocked. */
	bool IsCardUnlocked(EArenaCard Id) const;
	/** Run start rewards: a random card of a rarity (1 rare, 2 epic, 3 legendary). */
	void TakeRandomCard(int32 Rarity);
	void AddCardRerolls(int32 Count) { CardRerolls += Count; }
	/** Highest mastery level and Giga tier of any weapon this run. */
	void GetBestProgress(int32& OutLevel, int32& OutTier) const;
	/** Balance testing: forget all cards and weapon progress / draw and take cards as a player would. */
	void DevResetBuild(EArenaWeapon Weapon, int32 Level, int32 GigaTier);
	void DevDraw(int32 Picks);
	float GetGigaCharge() const { return GigaCharge; }

	// Debug (console: Arena.GiveWeapon, Arena.Armory, Arena.WeaponLevel, Arena.Giga, Arena.Variant)
	void DebugSetLevel(int32 Level);
	void DebugToggleGiga();
	void DebugSetVariant(int32 Variant);
	FString DebugDescribe() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	// ---- Setup ----
	void TryBindInput();
	void OnSwapPressed();
	void OnSlot1Pressed();
	void OnSlot2Pressed();
	void LoadClasses();

	// ---- State helpers ----
	FArenaSlot& Active() { return Slots[ActiveSlot]; }
	const FArenaSlot& Active() const { return Slots[ActiveSlot]; }
	FArenaWeaponProgress& ProgressOf(EArenaWeapon Type);
	const FArenaWeaponProgress& ProgressOf(EArenaWeapon Type) const;
	FArenaWeaponMods GlobalMods() const;
	FArenaWeaponStats StatsOf(EArenaWeapon Type) const;
	void EquipSlot(int32 Slot, EArenaWeapon Type, int32 Variant);
	void SelectSlot(int32 Slot);
	void ResetSlotState(FArenaSlot& S, bool bFull);
	bool IsPlayerDead() const;
	bool UpdateAim(float DeltaTime);
	FVector MuzzleLocation() const;
	float Now() const;

	// ---- Per-frame weapon logic ----
	void TickReload(FArenaSlot& S, const FArenaWeaponStats& St, float Dt);
	void TickFiring(FArenaSlot& S, const FArenaWeaponStats& St, float Dt);
	bool HasAmmo(const FArenaSlot& S, const FArenaWeaponStats& St) const;
	void ConsumeAmmo(FArenaSlot& S, const FArenaWeaponStats& St, int32 Count = 1);
	void StartReload(FArenaSlot& S, const FArenaWeaponStats& St, bool bManual);
	void OnTriggerPressed();
	void OnTriggerReleased();

	// ---- Fire behaviours ----
	void FireProjectileWeapon(FArenaSlot& S, const FArenaWeaponStats& St);
	void SpawnProjectile(EArenaWeapon Type, const FArenaWeaponStats& St, const FVector& Origin, const FVector& Dir,
		float Damage, bool bCrit, int32 ExtraPierce = 0, float SpeedScale = 1.f);
	void FireHitscan(FArenaSlot& S, const FArenaWeaponStats& St);
	void TickBeam(FArenaSlot& S, const FArenaWeaponStats& St, bool bFiringNow);
	void FireCone(FArenaSlot& S, const FArenaWeaponStats& St);
	void ReleaseRail(FArenaSlot& S, const FArenaWeaponStats& St);
	void MeleeRelease(FArenaSlot& S, const FArenaWeaponStats& St, float HeldTime);
	void MeleeArc(const FArenaWeaponStats& St, float Damage, float Range, float HalfAngleDeg, float Knock, bool bCrit);

	/** Enemies along a line, nearest first. Stops at the first wall unless bThroughWalls. */
	/** An instant shot (sniper, rail, laser) that can bounce. Points = the corners of its path; Hits = enemy and how often the shot had bounced by then.
	 *  bSeek: after a bounce it turns to an enemy it can see, and it also bounces off the enemy that used up its pierce. */
	struct FShotHit { TWeakObjectPtr<APawn> Enemy; int32 Bounce = 0; };
	void TraceShot(const FVector& Start, const FVector& Dir, float Range, float Width, bool bThroughWalls, int32 MaxHits, int32 Bounces, bool bSeek,
		TArray<FVector>& OutPoints, TArray<FShotHit>& OutHits) const;
	void LineHits(const FVector& Start, const FVector& Dir, float Range, float Width, bool bThroughWalls,
		TArray<APawn*>& OutHits, FVector& OutEnd) const;
	bool HasLineOfSight(const FVector& From, const FVector& To) const;
	bool RollCrit(const FArenaWeaponStats& St) const;
	void ChainCrit(AActor* From, float Damage, EArenaWeapon Weapon, int32 Jumps, const FVector& StartLoc);

	// ---- Feedback ----
	void FireFeedback(const FArenaWeaponStats& St, bool bAnim = true);
	void CallOwnerFunction(FName Function, float Arg = 0.f, bool bHasArg = false) const;
	void Heal(float Amount);
	void SetMoveFactor(float Factor);
	void Toast(const FString& Text, const FLinearColor& Color);

	// ---- Damage over time & status ----
	struct FBurnState
	{
		float Dps = 0.f;
		float Until = 0.f;
		EArenaWeapon Weapon = EArenaWeapon::Flamethrower;
		bool bInferno = false;
		FVector LastLocation = FVector::ZeroVector;
		float PuffTimer = 0.f;
	};
	void ApplyBurn(AActor* Target, float Dps, float Duration, EArenaWeapon Weapon);
	void ApplyFrost(AActor* Target, float Duration);
	void TickStatus(float Dt);
	void OnKill(AActor* Target, const FVector& Where, float HitDamage, EArenaWeapon Weapon);
	void AddXP(EArenaWeapon Weapon, float Amount);

	// ---- Boss / armory flow ----
	void TickArmoryWatch(float Dt);
	void BuildOffers();
	FArenaArmoryOffer MakeWeaponOffer(EArenaWeapon Type) const;
	int32 RollVariant(EArenaWeapon Type) const;

	// ---- Data ----
	FArenaSlot Slots[2];
	int32 ActiveSlot = 0;
	TMap<EArenaWeapon, FArenaWeaponProgress> Progress;
	FArenaWeaponProgress DefaultProgress;

	bool bTriggerHeld = false;
	float TriggerDownTime = 0.f;
	FVector AimDir = FVector::ForwardVector;
	bool bInputBound = false;
	float MoveFactor = 1.f;
	float FeedbackTimer = 0.f;
	float StatusTimer = 0.f;
	float ChargeStart = -1.f;   // railgun / gloves hold start
	bool bCharging = false;

	TArray<TWeakObjectPtr<APawn>> Enemies;
	TMap<TWeakObjectPtr<AActor>, FBurnState> Burns;
	TMap<TWeakObjectPtr<AActor>, float> Frosts;
	struct FPendingBlast
	{
		FVector Center;
		float Radius;
		float Damage;
		EArenaWeapon Weapon;
		FLinearColor Color;
		bool bInferno;
		int32 Depth;
	};
	TArray<FPendingBlast> PendingBlasts;
	int32 BlastDepth = 0;
	float LifestealBudget = 0.f;
	float KillHealBudget = 10.f;
	float EnemyScale = 1.f;   // HP of a plain enemy now, compared to the first room
	float NovaReadyAt = 0.f;
	int32 PaidRerolls = 0, PaidArmory = 0;
	TMap<TWeakObjectPtr<AActor>, float> FreezeReady;
	TWeakObjectPtr<AActor> RunDirector;
	struct FBossFight { float Budget = 0.15f, Time = -1.f, ShieldUntil = -1.f, PulseAt = 0.f; int32 Phase = 0; };
	TMap<TWeakObjectPtr<AActor>, FBossFight> BossFights;
	float LimitBossDamage(AActor* Target, float Damage);
	void TickBosses();

	// Boss watch
	bool bBossSeen = false;
	bool bBossDown = false;
	bool bCardsSeen = false;
	float BossDownTime = 0.f;
	float QuietTime = 0.f;
	TWeakObjectPtr<UObject> CardsAtBossDeath;

	TArray<FArenaArmoryOffer> Offers;
	int32 ArmoryRerolls = 0;

	UPROPERTY()
	TArray<TObjectPtr<AArenaFX>> LaserBeams; // one per straight piece of beam (bounces add pieces)

	UPROPERTY()
	TObjectPtr<UArenaWeaponHUD> Hud;

	UPROPERTY()
	TObjectPtr<UArenaArmoryWidget> Armory;

	UPROPERTY()
	TObjectPtr<UUserWidget> EnemyBars;

	UPROPERTY()
	TSubclassOf<APawn> EnemyClass;

	UPROPERTY()
	TSubclassOf<APawn> BossClass;

	UPROPERTY()
	TSubclassOf<AActor> DirectorClass;

	UPROPERTY()
	TObjectPtr<UObject> ImpactFX;

	UPROPERTY()
	TObjectPtr<UObject> MuzzleFX;

	// ---- Stage 5 visuals: model in the hand, animations, Niagara (ArenaWeaponPresentation.cpp) ----
	void TickVisuals(float Dt);
	void RefreshWeaponModel();
	FVector GunTip() const;
	void PlayAnim(const TCHAR* Path, float Rate, float BlendIn = 0.06f);
	UNiagaraComponent* SpawnFX(const TCHAR* Path, const FVector& Where, const FRotator& Rot, float Scale,
		const FLinearColor* Color = nullptr);
	void ShotFX(EArenaWeapon Type, const FLinearColor& Color, float Scale = 1.f);
	void BeamFX(EArenaWeapon Type, const FVector& Start, const FVector& End, const FLinearColor& Color, float Width, float Life);
	void ExplosionFX(EArenaWeapon Type, const FVector& Center, float Radius, const FLinearColor& Color);
	void KickHero();
	void SetFlame(bool bOn, float Dt);
	void KeepInside();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GunMesh;

	/** The magazine of weapons that swap one (bone weapon_mag). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MagMesh;

	UPROPERTY(Transient)
	TObjectPtr<class USkeletalMeshComponent> GloveMesh;

	/** Second hand on two-handed weapons, and the hair. */
	UPROPERTY(Transient)
	TObjectPtr<class UArenaHeroBody> HeroBody;

	/** The new hero's animation (SK_Drogunz); null while the old hero is used. */
	class UDrogHeroAnim* HeroAnim() const;
	float SeenHealth = -1.f;
	float GetHealthNow() const;

	UPROPERTY()
	TObjectPtr<class AArenaFlame> Flame;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> FistAura[2];


	UPROPERTY()
	TArray<TObjectPtr<UNiagaraComponent>> TimedFX;
	TArray<float> TimedFXEnd;

	EArenaWeapon ShownWeapon = EArenaWeapon::Count;
	FVector GunTipLocal = FVector::ZeroVector;
	float FlameUntil = 0.f;
	bool bGunBoneHidden = false;
	// ---- Mastery 10 / Giga tiers (2026-12-06) ----
	FArenaRunMods RunMods;
	UPROPERTY()
	TObjectPtr<UArenaCombatTextWidget> CombatText;
	FString FlashText;
	FLinearColor FlashColor = FLinearColor::White;
	float FlashTime = -100.f;
	void FlashMeter(const FString& Text, const FLinearColor& Color) { FlashText = Text; FlashColor = Color; FlashTime = Now(); }
	float FrenzyUntil = -1.f;      // SMG LEAD STORM
	float FanReadyAt = -1.f;       // Revolver FAN THE HAMMER cooldown
	float BeamStart = -1.f;        // Laser FOCUS ramp
	int32 ShotKills = 0;           // kills from the current hitscan shot (Sniper HEADHUNTER)
	int32 GigaTierOf(EArenaWeapon Type) const;
	bool IsMastered(EArenaWeapon Type) const;
	void OnOverlayPressed();
	void OnOverlayReleased();
	bool bEndlessRun = false;
	UPROPERTY()
	TObjectPtr<UUserWidget> RunOverlay;
	TSet<TWeakObjectPtr<APawn>> TumorNests; // spawn nests that already have their tumor
	UPROPERTY()
	TSubclassOf<APawn> NestClass;
	UPROPERTY()
	TObjectPtr<class UArenaWardrobe> Wardrobe;
	TSet<TWeakObjectPtr<APawn>> Bodies; // enemies that already have their monster body
	TMap<TWeakObjectPtr<AActor>, float> Bleeds, Shocks; // shown on the body until then
	uint64 BeamFrame = 0; // last frame the laser fired; its beams are hidden as soon as it stops for any reason
	float LastFireAnim = -1.f;
	FString AppliedTune;
	TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<UNiagaraComponent>> BurnFX;

	// ---- Endless cards, mastery procs, Giga Mode (2026-12-07, ArenaWeaponCards.cpp) ----
	struct FTimedSpot { FVector Where; float Until; };
	float CardValue(EArenaCard Id, float V1, float V2, float V3) const;
	bool SchoolBonus(EArenaSchool S, int32 Step) const;
	void RecalcCards();
	void ApplyPlayerCard(int32 BlueprintId);
	void GainMastery(int32 Levels);
	float MasteryXPMult() const;
	void RollCardOffer();
	float Power();
	void ProcHit(AActor* Target, float Damage);
	void ProcBlast(const FVector& Where, float Radius, float Damage, const FLinearColor& Color);
	float LightningMult() const;
	void Lightning(const FVector& From, AActor* First, float Damage, int32 Targets);
	void FreezeEnemy(AActor* Target, float Duration);
	bool IsFrozen(const AActor* Target) const;
	float CardHitMult(AActor* Target, float HP, float MaxHP, bool bCrit, EArenaWeapon Weapon, const FArenaWeaponStats& St, const FVector& From, bool bBoss);
	void CardAfterHit(AActor* Target, const FVector& Where, float Damage, float HPBefore, bool bCrit, const FArenaWeaponStats& St, bool bKilled);
	void CardOnKill(AActor* Target, const FVector& Where, float HitDamage, EArenaWeapon Weapon);
	void CardOnShot(const FArenaWeaponStats& St);
	void CardOnDash(const FVector& Start);
	void CardOnHurt(float Lost);
	void OnGigaPressed();
	void RefreshHelpers();
	void TickCards(float Dt);

	int32 CardTiers[(int32)EArenaCard::Count] = {};
	int32 SchoolSteps[(int32)EArenaSchool::Count] = {};
	FArenaWeaponMods CardMods;
	TArray<EArenaCard> CardOffer;
	TWeakObjectPtr<UObject> OfferWidget;
	int32 OfferSerial = 0, CardRerolls = 2;
	bool bCardTaken = false, bBossOffer = false;

	int32 ProcDepth = 0;
	bool bDerivedHit = false; // damage that comes from another hit already carries the card bonuses
	float PowerNow = 60.f, PowerTime = -1.f;
	bool bHomingShot = false;
	TMap<EArenaWeapon, int32> WeaponKills;
	int32 KillFrenzy = 0, RageStacks = 0, RingShots = 0, MissileKills = 0, PendingMissiles = 0, DroneTurn = 0;
	float KillFrenzyUntil = -1.f, RageUntil = -1.f, AmbushUntil = -1.f, SwapBonusUntil = -1.f, TrailUntil = -1.f;
	float StaticReadyAt = 0.f, OverloadReadyAt = 0.f, BarrierReadyAt = 0.f, BloodNovaReadyAt = 0.f, TrailDropAt = 0.f, FlameTickAt = 0.f, ShieldTickAt = 0.f,
		MeteorAt = 0.f, GigaMeteorAt = 0.f, NovaAt = 0.f, ThunderAt = 0.f, TeslaAt = 0.f, MineAt = 0.f, MineBlinkAt = 0.f, MissileAt = 0.f, BladeTickAt = 0.f, DroneAt = 0.f, GigaGlowAt = 0.f;
	float LastHealth = -1.f, LastDash = -100.f, MarkBonus = 0.f;
	float GigaCharge = 0.f, GigaStart = -1.f, GigaUntil = -1.f;
	TMap<TWeakObjectPtr<AActor>, float> Marks, Frozen, BladeHits;
	TArray<FTimedSpot> Flames, Clones, MineSpots;
	TSet<TWeakObjectPtr<AActor>> Toughened;
	TMap<TWeakObjectPtr<AActor>, float> NewEnemies;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> BladeMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DroneMeshes;
};

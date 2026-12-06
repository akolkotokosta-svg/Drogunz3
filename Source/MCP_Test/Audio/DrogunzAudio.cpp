#include "Audio/DrogunzAudio.h"
#include "MCP_Test.h"
#include "UI/ArenaComicWidget.h"
#include "UI/ArenaRunScreens.h"

#include "Blueprint/UserWidget.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Sound/SoundBase.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"

namespace
{
	const TCHAR* AudioRoot = TEXT("/Game/Arena/Audio/");
	const TCHAR* CfgSection = TEXT("Drogunz.Audio");

	float VolMusic = 0.45f;
	float VolSfx = 0.9f;
	float VolAmbience = 0.5f;
	bool bVolumesLoaded = false;

	// ---------------------------------------------------------------- sound groups
	TMap<FName, TArray<TStrongObjectPtr<USoundBase>>> Groups;
	TMap<FName, int32> LastPick;
	TMap<FName, int32> PlayCount; // Drogunz.AudioStats

	void LoadVolumes()
	{
		if (bVolumesLoaded) return;
		bVolumesLoaded = true;
		GConfig->GetFloat(CfgSection, TEXT("Music"), VolMusic, GGameIni);
		GConfig->GetFloat(CfgSection, TEXT("SFX"), VolSfx, GGameIni);
		GConfig->GetFloat(CfgSection, TEXT("Ambience"), VolAmbience, GGameIni);
	}

	USoundBase* TryLoad(const FString& Rel)
	{
		FString Folder, Leaf;
		Rel.Split(TEXT("/"), &Folder, &Leaf, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		const FString Path = FString::Printf(TEXT("%s%s.%s"), AudioRoot, *Rel, *Leaf);
		return Cast<USoundBase>(StaticLoadObject(USoundBase::StaticClass(), nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn));
	}

	const TArray<TStrongObjectPtr<USoundBase>>& Group(FName Name)
	{
		if (const TArray<TStrongObjectPtr<USoundBase>>* Found = Groups.Find(Name)) return *Found;
		TArray<TStrongObjectPtr<USoundBase>> List;
		const FString Base = Name.ToString();
		if (USoundBase* One = TryLoad(Base)) List.Emplace(One);
		for (int32 i = 1; i <= 12; ++i)
		{
			USoundBase* S = TryLoad(FString::Printf(TEXT("%s_%02d"), *Base, i));
			if (!S) break;
			List.Emplace(S);
		}
		if (List.Num() == 0) UE_LOG(LogArenaWeapons, Warning, TEXT("Audio: no sound for '%s'."), *Base);
		return Groups.Add(Name, MoveTemp(List));
	}

	USoundBase* Pick(FName Name)
	{
		const TArray<TStrongObjectPtr<USoundBase>>& L = Group(Name);
		if (L.Num() == 0) return nullptr;
		int32& Last = LastPick.FindOrAdd(Name, -1);
		int32 i = FMath::RandRange(0, L.Num() - 1);
		if (L.Num() > 1 && i == Last) i = (i + 1) % L.Num(); // never the same one twice in a row
		Last = i;
		return L[i].Get();
	}

	UWorld* GameWorld(const UObject* Ctx = nullptr)
	{
		if (Ctx)
		{
			if (UWorld* W = Ctx->GetWorld()) return W;
		}
		if (GEngine)
		{
			for (const FWorldContext& C : GEngine->GetWorldContexts())
			{
				if ((C.WorldType == EWorldType::PIE || C.WorldType == EWorldType::Game) && C.World()) return C.World();
			}
		}
		return nullptr;
	}

	// Simple global rate limiter, per key.
	TMap<FName, double> NextAllowed;
	bool Allow(FName Key, double Gap)
	{
		const double Now = FPlatformTime::Seconds();
		double& Next = NextAllowed.FindOrAdd(Key, 0.0);
		if (Now < Next) return false;
		Next = Now + Gap;
		return true;
	}

	// ---------------------------------------------------------------- reading Blueprint state
	double Num(const UObject* O, FName Name, double Default = 0.0)
	{
		const FProperty* P = O ? O->GetClass()->FindPropertyByName(Name) : nullptr;
		if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) return D->GetPropertyValue_InContainer(O);
		if (const FFloatProperty* F = CastField<FFloatProperty>(P)) return F->GetPropertyValue_InContainer(O);
		if (const FIntProperty* I = CastField<FIntProperty>(P)) return I->GetPropertyValue_InContainer(O);
		return Default;
	}

	bool Flag(const UObject* O, FName Name)
	{
		const FBoolProperty* B = O ? CastField<FBoolProperty>(O->GetClass()->FindPropertyByName(Name)) : nullptr;
		return B && B->GetPropertyValue_InContainer(O);
	}

	// ---------------------------------------------------------------- continuous layers (music, ambience, loops)
	struct FLayer
	{
		TWeakObjectPtr<UAudioComponent> Comp;
		FName Playing;
		float Target = 0.f;
	};

	FLayer Music, Ambience;
	TMap<FName, FLayer> Loops;
	TMap<FName, double> LoopUntil;

	UAudioComponent* StartLayer(UWorld* W, FName Name, float Volume, float FadeIn)
	{
		USoundBase* S = Pick(Name);
		if (!W || !S) return nullptr;
		UAudioComponent* C = UGameplayStatics::CreateSound2D(W, S, 1.f, 1.f, 0.f, nullptr, false, false);
		if (!C) return nullptr;
		C->bIsUISound = true;       // keeps playing while the game is paused (menus, cutscenes)
		C->bAutoDestroy = true;       // gone once its fade-out ends
		C->FadeIn(FadeIn, FMath::Max(0.001f, Volume));
		return C;
	}

	/** Crossfades a layer to another sound (NAME_None = silence) and glides its volume. */
	void UpdateLayer(UWorld* W, FLayer& L, FName Want, float Volume, float Fade)
	{
		UAudioComponent* C = L.Comp.Get();
		if (!C || !C->IsPlaying()) L.Playing = NAME_None;
		if (L.Playing != Want)
		{
			if (C) { C->FadeOut(Fade, 0.f); }
			L.Comp = Want.IsNone() ? nullptr : StartLayer(W, Want, Volume, Fade);
			L.Playing = L.Comp.IsValid() ? Want : NAME_None;
			L.Target = Volume;
		}
		else if (C && !FMath::IsNearlyEqual(L.Target, Volume, 0.005f))
		{
			C->AdjustVolume(0.6f, FMath::Max(0.001f, Volume));
			L.Target = Volume;
		}
	}

	// ---------------------------------------------------------------- per-world watch state
	struct FWatch
	{
		TWeakObjectPtr<UWorld> World;
		float LastHealth = -1.f;
		bool bWasDead = false;
		int32 LastWave = -1;
		double LastShards = -1.0;
		FVector LastStep = FVector::ZeroVector;
		bool bDashing = false;
		float ButtonScan = 0.f;
		FDelegateHandle SpawnHandle;
	} Watch;

	AActor* FindDirector(UWorld* W)
	{
		static TWeakObjectPtr<UClass> Cls;
		if (!Cls.IsValid()) Cls = LoadClass<AActor>(nullptr, TEXT("/Game/Arena/Blueprints/Endless/BP_EndlessDirector.BP_EndlessDirector_C"));
		return Cls.IsValid() ? UGameplayStatics::GetActorOfClass(W, Cls.Get()) : nullptr;
	}

	bool BossAlive(UWorld* W)
	{
		for (TActorIterator<APawn> It(W); It; ++It)
		{
			if (It->GetClass()->GetName().Contains(TEXT("Boss")) && Num(*It, TEXT("Health"), 1.0) > 0.0) return true;
		}
		return false;
	}

	bool ResultsOnScreen()
	{
		for (TObjectIterator<UArenaRunResultsWidget> It; It; ++It)
		{
			if (It->IsInViewport()) return true;
		}
		return false;
	}

	void TickMusic(UWorld* W)
	{
		const FString Map = UGameplayStatics::GetCurrentLevelName(W, true);
		const bool bDesert = Map == TEXT("Desert_Main");
		const bool bRun = bDesert || Map == TEXT("Endless_Main") || Map == TEXT("Arena_Main");
		FName Track = TEXT("Music/Menu");
		FName Amb = NAME_None;
		float MusicVol = VolMusic;
		float AmbVol = VolAmbience;
		if (bRun)
		{
			AActor* Dir = FindDirector(W);
			const int32 Floor = FMath::Max(1, (int32)Num(Dir, TEXT("Floor"), 1.0));
			Track = BossAlive(W) ? FName(TEXT("Music/Boss")) : (bDesert ? FName(TEXT("Music/Desert")) : FName(TEXT("Music/Combat")));
			const FName Moods[] = { TEXT("Ambience/Facility"), TEXT("Ambience/Infested"), TEXT("Ambience/Hive") };
			Amb = bDesert ? FName(TEXT("Ambience/Desert")) : Moods[(Floor - 1) % 3];
			if (Flag(Dir, TEXT("bBetweenWaves")) && !BossAlive(W)) MusicVol *= 0.55f; // breathe between waves
			if (bDesert) AmbVol *= 1.3f;
			if (ResultsOnScreen()) { Track = TEXT("Music/Results"); MusicVol = VolMusic * 0.8f; AmbVol *= 0.5f; }
		}
		if (UArenaComicWidget::IsPlaying(W)) { Track = TEXT("Music/Story"); MusicVol = VolMusic * 0.8f; AmbVol *= 0.35f; }
		UpdateLayer(W, Music, Track, MusicVol, 1.6f);
		UpdateLayer(W, Ambience, Amb, AmbVol, 2.5f);

		// Weapon loops: keep while refreshed, fade out when the calls stop.
		const double Now = FPlatformTime::Seconds();
		for (auto& Pair : LoopUntil)
		{
			const bool bOn = Pair.Value > Now && !UGameplayStatics::IsGamePaused(W);
			UpdateLayer(W, Loops.FindOrAdd(Pair.Key), bOn ? Pair.Key : NAME_None, VolSfx * 0.6f, bOn ? 0.06f : 0.12f);
		}
	}

	void TickPlayer(UWorld* W, float Dt)
	{
		ACharacter* P = UGameplayStatics::GetPlayerCharacter(W, 0);
		if (!P) return;
		// Footsteps and dash, by what the body does.
		const bool bDesert = UGameplayStatics::GetCurrentLevelName(W, true) == TEXT("Desert_Main");
		const FVector Loc = P->GetActorLocation();
		const float Speed = P->GetVelocity().Size2D();
		const bool bGround = P->GetCharacterMovement() && P->GetCharacterMovement()->IsMovingOnGround();
		const bool bDash = Speed > 1200.f;
		if (bDash && !Watch.bDashing) DrogunzAudio::Play(P, TEXT("Player/Dash"), 0.7f, 1.f, 0.08f);
		Watch.bDashing = bDash;
		const float Stride = FMath::Clamp(Speed * 0.33f, 120.f, 190.f);
		const float Moved = FVector::Dist2D(Loc, Watch.LastStep);
		if (Moved > 400.f) Watch.LastStep = Loc; // teleport
		else if (bGround && !bDash && Speed > 80.f && Moved >= Stride)
		{
			Watch.LastStep = Loc;
			DrogunzAudio::Play(P, bDesert ? TEXT("Player/Step_Sand") : TEXT("Player/Step_Concrete"), bDesert ? 0.35f : 0.28f, 1.f, 0.07f);
		}

		// Hurt, death, heartbeat.
		const float HP = (float)Num(P, TEXT("Health"), -1.0);
		const float MaxHP = FMath::Max(1.f, (float)Num(P, TEXT("MaxHealth"), 100.0));
		const bool bDead = Flag(P, TEXT("bDead"));
		if (HP >= 0.f)
		{
			if (Watch.LastHealth > 0.f && HP < Watch.LastHealth - 0.5f && !bDead && Allow(TEXT("Hurt"), 0.45))
			{
				DrogunzAudio::Play(P, TEXT("Player/Hurt"), 0.75f, 1.f, 0.06f);
			}
			Watch.LastHealth = HP;
			if (!bDead && HP > 0.f && HP / MaxHP < 0.3f && !UGameplayStatics::IsGamePaused(W))
			{
				const float Rate = FMath::GetMappedRangeValueClamped(FVector2f(0.05f, 0.3f), FVector2f(0.55f, 0.95f), HP / MaxHP);
				if (Allow(TEXT("Heartbeat"), Rate)) DrogunzAudio::Play(P, TEXT("Player/Heartbeat"), 0.8f, 1.f, 0.f);
			}
		}
		if (bDead && !Watch.bWasDead)
		{
			DrogunzAudio::Play(P, TEXT("Player/Death"), 0.9f, 0.9f, 0.f);
			DrogunzAudio::Play(P, TEXT("Impacts/Boom"), 0.8f, 0.85f, 0.f);
		}
		Watch.bWasDead = bDead;

		// Shards picked up.
		const double Shards = Num(UGameplayStatics::GetGameInstance(W), TEXT("RunShards"), -1.0);
		if (Watch.LastShards >= 0.0 && Shards > Watch.LastShards && Allow(TEXT("Shard"), 0.05))
		{
			DrogunzAudio::Play(P, TEXT("Player/Shard"), 0.35f, 1.f, 0.12f);
		}
		Watch.LastShards = Shards;

		// Waves: a horn and a deep hit when one starts.
		const AActor* Dir = FindDirector(W);
		const int32 Wave = Dir ? (int32)Num(Dir, TEXT("Wave"), 0.0) : -1;
		if (Watch.LastWave >= 0 && Wave > 0 && Wave != Watch.LastWave)
		{
			DrogunzAudio::Play(P, TEXT("Enemies/WaveHorn"), 0.35f, 0.8f, 0.04f);
			DrogunzAudio::Play(P, TEXT("Impacts/Boom"), 0.4f, 1.f, 0.05f);
		}
		Watch.LastWave = Wave;
	}

	/** Gives every game button the hover and click sounds (unless it already has some). */
	void StyleButtons(float Dt)
	{
		Watch.ButtonScan -= Dt;
		if (Watch.ButtonScan > 0.f) return;
		Watch.ButtonScan = 0.4f;
		USoundBase* Click = Pick(TEXT("UI/Click"));
		USoundBase* Hover = Pick(TEXT("UI/Hover"));
		for (TObjectIterator<UButton> It; It; ++It)
		{
			UButton* B = *It;
			if (!B->GetWorld() || !B->GetWorld()->IsGameWorld()) continue;
			FButtonStyle S = B->GetStyle();
			if (S.PressedSlateSound.GetResourceObject()) continue;
			S.PressedSlateSound.SetResourceObject(Click);
			S.HoveredSlateSound.SetResourceObject(Hover);
			B->SetStyle(S);
		}
	}

	bool TickAudio(float Dt)
	{
		LoadVolumes();
		UWorld* W = GameWorld();
		if (!W || !W->HasBegunPlay()) return true;
		if (Watch.World.Get() != W)
		{
			Watch = FWatch();
			Watch.World = W;
			Music = FLayer();
			Ambience = FLayer();
			Loops.Reset();
			LoopUntil.Reset();
			Watch.SpawnHandle = W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([](AActor* A)
			{
				if (A && A->GetClass()->GetName().Contains(TEXT("EnemyProjectile"))) DrogunzAudio::EnemyShot(A);
			}));
			if (ACharacter* P = UGameplayStatics::GetPlayerCharacter(W, 0)) Watch.LastStep = P->GetActorLocation();
		}
		TickMusic(W);
		TickPlayer(W, Dt);
		StyleButtons(Dt);
		return true;
	}

	struct FAudioStarter
	{
		FAudioStarter()
		{
			FCoreDelegates::OnPostEngineInit.AddLambda([]() { FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickAudio)); });
			if (GEngine && GEngine->IsInitialized()) FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickAudio)); // Live Coding patch
		}
	} AudioStarter;

	FAutoConsoleCommand VolumeCmd(TEXT("Drogunz.Volume"), TEXT("Drogunz.Volume <music|sfx|ambience> <0-1>: set and save a volume."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			LoadVolumes();
			if (Args.Num() >= 2)
			{
				const float V = FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 2.f);
				const FString K = Args[0].ToLower();
				float* T = K.StartsWith(TEXT("mus")) ? &VolMusic : K.StartsWith(TEXT("amb")) ? &VolAmbience : &VolSfx;
				*T = V;
				GConfig->SetFloat(CfgSection, T == &VolMusic ? TEXT("Music") : T == &VolAmbience ? TEXT("Ambience") : TEXT("SFX"), V, GGameIni);
				GConfig->Flush(false, GGameIni);
			}
			UE_LOG(LogArenaWeapons, Log, TEXT("Volume: music %.2f  sfx %.2f  ambience %.2f"), VolMusic, VolSfx, VolAmbience);
		}));
}

// ============================================================================ public API
void DrogunzAudio::Play(const UObject* Ctx, FName Name, float Volume, float Pitch, float PitchVar)
{
	LoadVolumes();
	UWorld* W = GameWorld(Ctx);
	USoundBase* S = Pick(Name);
	if (!W || !S) return;
	++PlayCount.FindOrAdd(Name);
	UGameplayStatics::PlaySound2D(W, S, Volume * VolSfx, Pitch * FMath::FRandRange(1.f - PitchVar, 1.f + PitchVar));
}

void DrogunzAudio::PlayAt(const UObject* Ctx, const FVector& Where, FName Name, float Volume, float Pitch, float PitchVar)
{
	UWorld* W = GameWorld(Ctx);
	const APawn* P = W ? UGameplayStatics::GetPlayerPawn(W, 0) : nullptr;
	const float Dist = P ? FVector::Dist(P->GetActorLocation(), Where) : 0.f;
	const float Fall = FMath::Clamp(1.f - Dist / 3800.f, 0.1f, 1.f);
	Play(Ctx, Name, Volume * Fall, Pitch, PitchVar);
}

void DrogunzAudio::UI(const UObject* Ctx, FName Name, float Volume)
{
	Play(Ctx, *(FString(TEXT("UI/")) + Name.ToString()), Volume, 1.f, 0.f);
}

void DrogunzAudio::Shot(const UObject* Ctx, EArenaWeapon Type)
{
	if (Type == EArenaWeapon::Laser || Type == EArenaWeapon::Flamethrower) return; // loops
	if (!Allow(TEXT("Shot"), 0.035)) return; // multi-pellet / simultaneous shots
	switch (Type)
	{
	case EArenaWeapon::Pistol: Play(Ctx, TEXT("Weapons/Pistol"), 0.6f); break;
	case EArenaWeapon::Revolver: Play(Ctx, TEXT("Weapons/Revolver"), 0.8f, 0.95f); break;
	case EArenaWeapon::SMG: Play(Ctx, TEXT("Weapons/SMG"), 0.5f, 1.12f, 0.08f); break;
	case EArenaWeapon::AssaultRifle: Play(Ctx, TEXT("Weapons/AssaultRifle"), 0.6f, 1.f, 0.06f); break;
	case EArenaWeapon::Shotgun: Play(Ctx, TEXT("Weapons/Shotgun"), 0.85f, 1.f, 0.04f); break;
	case EArenaWeapon::DoubleBarrel: Play(Ctx, TEXT("Weapons/Shotgun"), 1.f, 0.82f, 0.04f); break;
	case EArenaWeapon::Sniper:
		Play(Ctx, TEXT("Weapons/Sniper"), 0.9f, 0.82f, 0.03f);
		Play(Ctx, TEXT("Weapons/Sniper_Tail"), 0.35f, 0.9f, 0.f);
		break;
	case EArenaWeapon::Minigun: Play(Ctx, TEXT("Weapons/AssaultRifle"), 0.4f, 1.2f, 0.07f); break;
	case EArenaWeapon::Rocket: Play(Ctx, TEXT("Weapons/Launcher_Fire"), 0.9f, 0.75f, 0.03f); break;
	case EArenaWeapon::GrenadeLauncher: Play(Ctx, TEXT("Weapons/Launcher_Fire"), 0.8f, 1.f, 0.04f); break;
	case EArenaWeapon::Railgun: Play(Ctx, TEXT("Weapons/Railgun"), 0.8f, 1.f, 0.03f); break;
	case EArenaWeapon::Plasma: Play(Ctx, TEXT("Weapons/Plasma"), 0.6f, 0.9f, 0.06f); break;
	case EArenaWeapon::Gloves: Play(Ctx, TEXT("Weapons/Punch_Whoosh"), 0.35f, 1.4f, 0.1f); break;
	default: break;
	}
}

void DrogunzAudio::KeepLoop(const UObject* Ctx, EArenaWeapon Type)
{
	FName Name;
	switch (Type)
	{
	case EArenaWeapon::Laser: Name = TEXT("Weapons/Laser_Loop"); break;
	case EArenaWeapon::Flamethrower: Name = TEXT("Weapons/Flamethrower_Loop"); break;
	case EArenaWeapon::Railgun: Name = TEXT("Weapons/Railgun_Charge_Loop"); break;
	default: return;
	}
	LoopUntil.Add(Name, FPlatformTime::Seconds() + 0.22);
}

void DrogunzAudio::ReloadStart(const UObject* Ctx, EArenaWeapon Type)
{
	switch (Type)
	{
	case EArenaWeapon::Pistol: Play(Ctx, TEXT("Weapons/Reload_PistolOut"), 0.6f); break;
	case EArenaWeapon::Revolver: Play(Ctx, TEXT("Weapons/Reload_Cylinder"), 0.7f); break;
	case EArenaWeapon::Sniper: Play(Ctx, TEXT("Weapons/Reload_Bolt"), 0.7f); break;
	case EArenaWeapon::DoubleBarrel:
	case EArenaWeapon::Rocket:
	case EArenaWeapon::GrenadeLauncher: Play(Ctx, TEXT("Weapons/Reload_BreechOpen"), 0.7f); break;
	case EArenaWeapon::Laser:
	case EArenaWeapon::Plasma:
	case EArenaWeapon::Flamethrower: Play(Ctx, TEXT("Weapons/Vent_Start"), 0.5f); break;
	case EArenaWeapon::Shotgun: break; // shells speak for themselves
	default: Play(Ctx, TEXT("Weapons/Reload_MagOut"), 0.65f); break;
	}
}

void DrogunzAudio::ReloadStep(const UObject* Ctx, EArenaWeapon Type)
{
	if (Allow(TEXT("Shell"), 0.1)) Play(Ctx, TEXT("Weapons/Reload_Shell"), 0.6f, 1.f, 0.08f);
}

void DrogunzAudio::ReloadDone(const UObject* Ctx, EArenaWeapon Type)
{
	switch (Type)
	{
	case EArenaWeapon::Pistol:
		Play(Ctx, TEXT("Weapons/Reload_PistolIn"), 0.6f);
		Play(Ctx, TEXT("Weapons/Reload_PistolRack"), 0.5f);
		break;
	case EArenaWeapon::Revolver: Play(Ctx, TEXT("Weapons/Reload_CylinderFull"), 0.6f); break;
	case EArenaWeapon::Sniper: Play(Ctx, TEXT("Weapons/Reload_Bolt"), 0.7f, 1.15f); break;
	case EArenaWeapon::Shotgun: Play(Ctx, TEXT("Weapons/Reload_Pump"), 0.7f); break;
	case EArenaWeapon::DoubleBarrel:
	case EArenaWeapon::Rocket:
	case EArenaWeapon::GrenadeLauncher: Play(Ctx, TEXT("Weapons/Reload_BreechClose"), 0.7f); break;
	case EArenaWeapon::Laser:
	case EArenaWeapon::Plasma:
	case EArenaWeapon::Flamethrower: Play(Ctx, TEXT("Weapons/Vent_Done"), 0.45f); break;
	default:
		Play(Ctx, TEXT("Weapons/Reload_MagIn"), 0.65f);
		Play(Ctx, TEXT("Weapons/Reload_Charge"), 0.55f);
		break;
	}
}

void DrogunzAudio::Equip(const UObject* Ctx, EArenaWeapon Type)
{
	const bool bSmall = Type == EArenaWeapon::Pistol || Type == EArenaWeapon::Revolver || Type == EArenaWeapon::Gloves;
	Play(Ctx, bSmall ? TEXT("Weapons/Equip_Pistol") : TEXT("Weapons/Equip_Rifle"), 0.5f);
}

void DrogunzAudio::Explosion(const UObject* Ctx, const FVector& Where, float Radius)
{
	if (!Allow(TEXT("Explosion"), 0.06)) return;
	const float Big = FMath::Clamp(Radius / 350.f, 0.6f, 1.3f);
	PlayAt(Ctx, Where, TEXT("Impacts/Explosion"), 0.75f * Big, 1.15f - 0.2f * Big, 0.08f);
}

void DrogunzAudio::Hit(const UObject* Ctx, const FVector& Where, bool bCrit, EArenaWeapon Weapon)
{
	if (Weapon == EArenaWeapon::Gloves)
	{
		if (Allow(TEXT("Punch"), 0.06)) Play(Ctx, TEXT("Weapons/Punch"), 0.9f, 1.f, 0.1f);
		return;
	}
	if (Weapon == EArenaWeapon::Flamethrower || !Allow(TEXT("Hit"), 0.05)) return;
	if (bCrit) PlayAt(Ctx, Where, TEXT("Impacts/Crit"), 0.5f, 1.15f, 0.08f);
	else PlayAt(Ctx, Where, Weapon == EArenaWeapon::Laser || Weapon == EArenaWeapon::Plasma ? TEXT("Weapons/LaserHit") : TEXT("Impacts/Hit"), 0.3f, 1.f, 0.12f);
}

void DrogunzAudio::EnemySpawned(AActor* Enemy)
{
	if (!Enemy) return;
	if (Enemy->GetClass()->GetName().Contains(TEXT("Boss")))
	{
		Play(Enemy, TEXT("Enemies/BossRoar"), 1.f, 0.9f, 0.03f);
		Play(Enemy, TEXT("Impacts/Boom"), 0.9f, 0.8f, 0.f);
		return;
	}
	// Now and then, something growls in the dark.
	if (FMath::FRand() < 0.22f && Allow(TEXT("Growl"), 1.2))
	{
		PlayAt(Enemy, Enemy->GetActorLocation(), FMath::RandBool() ? TEXT("Enemies/Growl") : TEXT("Enemies/Creature"), 0.4f, 1.f, 0.12f);
	}
}

void DrogunzAudio::EnemyKilled(AActor* Enemy, bool bBoss)
{
	if (!Enemy) return;
	const FVector Where = Enemy->GetActorLocation();
	if (bBoss)
	{
		Play(Enemy, TEXT("Enemies/BossDeath"), 1.f, 0.85f, 0.f);
		Play(Enemy, TEXT("Impacts/Boom"), 1.f, 0.7f, 0.f);
	}
	if (!Allow(TEXT("Gore"), 0.03)) return; // a wall of kills shouldn't phase
	PlayAt(Enemy, Where, TEXT("Impacts/Gore"), 0.75f, 1.f, 0.12f);
	PlayAt(Enemy, Where, TEXT("Impacts/Gib"), 0.45f, 1.f, 0.15f);
}

void DrogunzAudio::EnemyShot(AActor* Projectile)
{
	if (Projectile && Allow(TEXT("EnemyShot"), 0.05)) PlayAt(Projectile, Projectile->GetActorLocation(), TEXT("Weapons/EnemyShot"), 0.45f, 0.85f, 0.06f);
}

namespace
{
	FAutoConsoleCommand AudioStatsCmd(TEXT("Drogunz.AudioStats"), TEXT("How often each sound group has played (and reset)."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			for (const auto& P : PlayCount) UE_LOG(LogArenaWeapons, Log, TEXT("Sound %s: %d"), *P.Key.ToString(), P.Value);
			PlayCount.Reset();
		}));
}

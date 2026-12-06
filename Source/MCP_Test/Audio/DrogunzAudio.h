// DROGUNZ sound engine (2026-12-06). All sounds live in /Game/Arena/Audio (copied from free Fab packs or
// synthesised), grouped by name: "Weapons/Pistol" plays a random Pistol_01..NN.
//
// Design (vault: Art Direction - Dark & Gory): dark, gritty, industrial. Danger is always readable
// (enemy shots, boss roars, the wave horn are unlike anything the player makes); gore is the reward
// (every kill is a wet, punchy squelch); the mood escalates with the floor (facility, infested, hive)
// and the desert gets its sandstorm.
//
// Game code calls the event functions below. Everything continuous (music and ambience per map and
// floor, footsteps, dash, hurt, heartbeat, shards, waves, weapon loops, button sounds) is driven by a
// global ticker that watches the running game world. Volumes: Drogunz.Volume <music|sfx|ambience> <0-1>,
// saved in Game.ini [Drogunz.Audio].
#pragma once

#include "CoreMinimal.h"
#include "Weapons/ArenaWeaponTypes.h"

namespace DrogunzAudio
{
	/** One sound of a group, 2D. Pitch is randomised by +-PitchVar. */
	void Play(const UObject* Ctx, FName Group, float Volume = 1.f, float Pitch = 1.f, float PitchVar = 0.05f);
	/** As Play, quieter with distance from the player (the camera hangs 15 m above, so engine attenuation won't do). */
	void PlayAt(const UObject* Ctx, const FVector& Where, FName Group, float Volume = 1.f, float Pitch = 1.f, float PitchVar = 0.05f);

	// Weapons
	void Shot(const UObject* Ctx, EArenaWeapon Type);
	/** Call every frame while a continuous weapon fires or charges; the loop stops by itself when the calls stop. */
	void KeepLoop(const UObject* Ctx, EArenaWeapon Type);
	void ReloadStart(const UObject* Ctx, EArenaWeapon Type);
	void ReloadStep(const UObject* Ctx, EArenaWeapon Type); // one shell
	void ReloadDone(const UObject* Ctx, EArenaWeapon Type);
	void Equip(const UObject* Ctx, EArenaWeapon Type);
	void Explosion(const UObject* Ctx, const FVector& Where, float Radius);
	void Hit(const UObject* Ctx, const FVector& Where, bool bCrit, EArenaWeapon Weapon);

	// Enemies
	void EnemySpawned(AActor* Enemy);
	void EnemyKilled(AActor* Enemy, bool bBoss);
	void EnemyShot(AActor* Projectile);

	// Interface
	void UI(const UObject* Ctx, FName Name, float Volume = 1.f);
}

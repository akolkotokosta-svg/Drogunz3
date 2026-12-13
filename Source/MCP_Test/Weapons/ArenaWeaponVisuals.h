// Weapon look & feel (stage 5 graphics): model in the hand, firing animation, and Niagara effects
// per weapon. Models are free Fab packs (PolynestLab "Cosmic Retro" demos, RPG7, Apocalyptic
// Flamethrower); effects are free Fab Niagara packs (NW Muzzle FX, Stylized Laser Beam, M5 Fire,
// Fire & Explosion Vol.1, 18 Free Spells). Paths are plain strings: those folders are listed in
// DefaultGame.ini DirectoriesToAlwaysCook so packaged builds get them.
#pragma once

#include "CoreMinimal.h"
#include "ArenaWeaponTypes.h"

struct FArenaWeaponVisual
{
	const TCHAR* Mesh = nullptr;     // static mesh in the hand (null = energy fists)
	const TCHAR* Mag = nullptr;      // its magazine, when that is a model of its own
	float Length = 60.f;             // target length in cm in the world (the model is scaled to it)
	// Points on the model, (Y along the barrel, Z up) in model units:
	FVector2D Grip = FVector2D::ZeroVector; // middle of the handle: sits in the gun hand's palm
	FVector2D Fore = FVector2D::ZeroVector; // where the free hand holds it (two-handed weapons)
	FVector2D Tip = FVector2D::ZeroVector;  // muzzle
	bool bTwoHanded = false;
	bool bShoulder = false; // two-handed: stock against the right shoulder, else held at the hip
	float Side = 9.f;       // hip hold: how far to the right of the body's middle
	float Raise = -30.f;    // hip hold: palm above (below) the shoulders
	float Kick = 1.f;                          // recoil of the two-handed hold
	const TCHAR* FireAnim = nullptr; // Revenant anim sequence (upper body slot)
	float AnimRate = 1.f;
	const TCHAR* Muzzle = nullptr;   // Niagara at the muzzle on each shot
	float MuzzleScale = 1.f;
	bool bMuzzleColor = false;       // system has User.Color
	const TCHAR* Smoke = nullptr;    // extra muzzle smoke
	bool bShells = false;            // eject shell casings
	const TCHAR* Trail = nullptr;    // attached to each projectile
	float TrailScale = 1.f;
	bool bTrailColor = false;
	const TCHAR* Impact = nullptr;   // on hit
	float ImpactScale = 1.f;
	bool bImpactColor = false;
	const TCHAR* Explosion = nullptr;
	float ExplosionScale = 1.f;
	bool bExplosionColor = false;
	const TCHAR* Beam = nullptr;     // Niagara beam (User.LaserEnd) for hitscan / laser / rail
	float BeamWidth = 1.f;
};

namespace ArenaWeaponVisuals
{
	const FArenaWeaponVisual& Get(EArenaWeapon Type);

	/** Revenant reload animation for a reload time. */
	const TCHAR* ReloadAnim(float ReloadSeconds);

	/** Side-view icon texture of the weapon's model (null for the RPG7, flamethrower and fists). */
	const TCHAR* Icon(EArenaWeapon Type);
}

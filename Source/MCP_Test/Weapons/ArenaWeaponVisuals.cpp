#include "ArenaWeaponVisuals.h"

#define ANIM(Name) TEXT("/Game/ParagonRevenant/Characters/Heroes/Revenant/Animations/" #Name "." #Name)
#define NW(Name) TEXT("/Game/NW_MuzzleFX/Particle_FX/" #Name "." #Name)
#define NWS(Name) TEXT("/Game/NW_MuzzleFX/Particle_FX/Smoke/" #Name "." #Name)
#define LASER(Path, Name) TEXT("/Game/FreeStylizedLaserBeamVFX/VFX/" Path #Name "." #Name)
#define EXP(Path, Name) TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/" Path #Name "." #Name)
#define SPELL(Name) TEXT("/Game/Free_Spells/VFX_Niagara/" #Name "." #Name)

namespace
{
	TArray<FArenaWeaponVisual> Build()
	{
		TArray<FArenaWeaponVisual> V;
		V.SetNum((int32)EArenaWeapon::Count);
		auto& Pistol = V[(int32)EArenaWeapon::Pistol];
		Pistol.Mesh = TEXT("/Game/Tactical_Weapon_Demo/Meshes/SSG_Guns_Pack_01.SSG_Guns_Pack_01");
		Pistol.Grip = FVector2D(-9.f, -5.f); Pistol.Tip = FVector2D(23.3f, 7.5f); Pistol.Kick = 1.f;
		Pistol.Length = 28.f; Pistol.FireAnim = ANIM(Fire_Fast_Var_A); Pistol.AnimRate = 1.4f;
		Pistol.Muzzle = NW(FXS_Pistol_MuzzleFlash); Pistol.MuzzleScale = 0.6f; Pistol.bShells = true;
		Pistol.Impact = LASER("Hit/", NS_Hit_01); Pistol.ImpactScale = 0.45f; Pistol.bImpactColor = true;

		auto& Rev = V[(int32)EArenaWeapon::Revolver];
		Rev.Mesh = TEXT("/Game/Blaster_Gamma_Demo/Meshes/Cosmic_Retro_Blaster_3_9.Cosmic_Retro_Blaster_3_9");
		Rev.Grip = FVector2D(-13.f, -4.f); Rev.Tip = FVector2D(39.6f, 8.f); Rev.Kick = 1.f;
		Rev.Length = 40.f; Rev.FireAnim = ANIM(Primary_Fire_Med); Rev.AnimRate = 1.2f;
		Rev.Muzzle = NW(FXS_NS_MuzzleFlash_07); Rev.MuzzleScale = 0.9f; Rev.Smoke = NWS(FXS_NS_Smoke);
		Rev.Impact = LASER("Hit/", NS_Hit_02); Rev.ImpactScale = 0.8f; Rev.bImpactColor = true;

		auto& Smg = V[(int32)EArenaWeapon::SMG];
		Smg.Mesh = TEXT("/Game/Tactical_Weapon_Demo/Meshes/SSG_Guns_Pack_07.SSG_Guns_Pack_07");
		Smg.Grip = FVector2D(-5.5f, -5.f); Smg.Tip = FVector2D(31.9f, 8.f); Smg.Kick = 0.5f; Smg.bTwoHanded = true; Smg.Fore = FVector2D(15.f, -2.f); Smg.bShoulder = true;
		Smg.Length = 55.f; Smg.FireAnim = ANIM(Primary_Fire_Fast); Smg.AnimRate = 1.6f;
		Smg.Muzzle = NW(FXS_NS_MuzzleFlash_04); Smg.MuzzleScale = 0.45f; Smg.bShells = true;
		Smg.Impact = LASER("Hit/", NS_Hit_01); Smg.ImpactScale = 0.3f; Smg.bImpactColor = true;

		auto& Ar = V[(int32)EArenaWeapon::AssaultRifle];
		Ar.Mesh = TEXT("/Game/Blaster_Beta_Demo/Meshes/Cosmic_Retro_Blaster_2_6.Cosmic_Retro_Blaster_2_6");
		Ar.Grip = FVector2D(-2.f, 9.f); Ar.Tip = FVector2D(50.7f, 20.f); Ar.Kick = 0.7f; Ar.bTwoHanded = true; Ar.Fore = FVector2D(22.f, 13.f); Ar.bShoulder = true;
		Ar.Length = 75.f; Ar.FireAnim = ANIM(Primary_Fire_Fast); Ar.AnimRate = 1.2f;
		Ar.Muzzle = NW(FXS_NS_MuzzleFlash_02); Ar.MuzzleScale = 0.6f; Ar.bShells = true;
		Ar.Impact = LASER("Hit/", NS_Hit_01); Ar.ImpactScale = 0.45f; Ar.bImpactColor = true;

		// Two-handed weapons all use the compact kick: the Revenant's slow shots and abilities throw the
		// gun arm far back, which only suits a handgun.
		auto& Sg = V[(int32)EArenaWeapon::Shotgun];
		Sg.Mesh = TEXT("/Game/Blaster_Gamma_Demo/Meshes/Cosmic_Retro_Blaster_3_4.Cosmic_Retro_Blaster_3_4");
		Sg.Grip = FVector2D(-9.f, -4.f); Sg.Tip = FVector2D(23.6f, 7.f); Sg.Kick = 1.8f; Sg.bTwoHanded = true; Sg.Fore = FVector2D(12.f, -1.f);
		Sg.Length = 48.f; Sg.FireAnim = ANIM(Primary_Fire_Fast); Sg.AnimRate = 1.f;
		Sg.Muzzle = NW(FXS_NS_ShotBurst_01); Sg.MuzzleScale = 1.f; Sg.Smoke = NWS(FXS_NS_Smoke_2); Sg.bShells = true;
		Sg.Impact = LASER("Hit/", NS_Hit_02); Sg.ImpactScale = 0.35f; Sg.bImpactColor = true;

		auto& Db = V[(int32)EArenaWeapon::DoubleBarrel];
		Db.Mesh = TEXT("/Game/Blaster_Alpha_Demo/Meshes/Cosmic_Retro_Blaster_1.Cosmic_Retro_Blaster_1");
		Db.Grip = FVector2D(-0.5f, 8.f); Db.Tip = FVector2D(27.5f, 15.5f); Db.Kick = 2.2f; Db.bTwoHanded = true; Db.Fore = FVector2D(17.f, 8.5f);
		Db.Length = 50.f; Db.FireAnim = ANIM(Primary_Fire_Fast); Db.AnimRate = 0.9f;
		Db.Muzzle = NW(FXS_NS_ShotBurst_02); Db.MuzzleScale = 1.3f; Db.Smoke = NWS(FXS_NS_Smoke_3);
		Db.Impact = LASER("Hit/", NS_Hit_02); Db.ImpactScale = 0.45f; Db.bImpactColor = true;

		auto& Sn = V[(int32)EArenaWeapon::Sniper];
		Sn.Mesh = TEXT("/Game/Blaster_Beta_Demo/Meshes/Cosmic_Retro_Blaster_2_12.Cosmic_Retro_Blaster_2_12");
		Sn.Grip = FVector2D(-3.5f, 9.f); Sn.Tip = FVector2D(49.8f, 21.f); Sn.Kick = 2.f; Sn.bTwoHanded = true; Sn.Fore = FVector2D(20.f, 11.f); Sn.bShoulder = true;
		Sn.Length = 80.f; Sn.FireAnim = ANIM(Primary_Fire_Fast); Sn.AnimRate = 0.8f;
		Sn.Muzzle = NW(FXS_NS_MuzzleFlash_09); Sn.MuzzleScale = 0.6f;
		Sn.Impact = LASER("Hit/", NS_Hit_03); Sn.ImpactScale = 0.9f; Sn.bImpactColor = true;

		auto& Mg = V[(int32)EArenaWeapon::Minigun];
		Mg.Mesh = TEXT("/Game/Blaster_Alpha_Demo/Meshes/Cosmic_Retro_Blaster_10.Cosmic_Retro_Blaster_10");
		Mg.Grip = FVector2D(-0.5f, 7.f); Mg.Tip = FVector2D(22.7f, 15.f); Mg.Kick = 0.35f; Mg.bTwoHanded = true; Mg.Fore = FVector2D(14.f, 8.5f);
		Mg.Length = 54.f; Mg.FireAnim = ANIM(Primary_Fire_Fast); Mg.AnimRate = 1.8f;
		Mg.Muzzle = NW(FXS_NS_MuzzleFlash_06); Mg.MuzzleScale = 0.5f; Mg.bShells = true;
		Mg.Impact = LASER("Hit/", NS_Hit_01); Mg.ImpactScale = 0.3f; Mg.bImpactColor = true;

		auto& La = V[(int32)EArenaWeapon::Laser];
		La.Mesh = TEXT("/Game/Blaster_Gamma_Demo/Meshes/Cosmic_Retro_Blaster_3_6.Cosmic_Retro_Blaster_3_6");
		La.Grip = FVector2D(-9.f, -4.f); La.Tip = FVector2D(24.7f, 7.5f); La.Kick = 0.f; La.bTwoHanded = true; La.Fore = FVector2D(14.f, 0.f);
		La.Length = 48.f; La.FireAnim = ANIM(Primary_Fire_Fast); La.AnimRate = 1.f;
		La.Muzzle = LASER("MuzzleFlash/", NS_MuzzleFlash_01); La.MuzzleScale = 0.5f; La.bMuzzleColor = true;
		La.Beam = LASER("", NS_Laser_01); La.BeamWidth = 0.6f;
		La.Impact = LASER("Hit/", NS_Hit_01); La.ImpactScale = 0.4f; La.bImpactColor = true;

		auto& Ro = V[(int32)EArenaWeapon::Rocket];
		Ro.Mesh = TEXT("/Game/Fab/RPG7/RPG71.RPG71");
		Ro.Grip = FVector2D(8.f, 4.2f); Ro.Tip = FVector2D(23.6f, 8.3f); Ro.Kick = 1.5f; Ro.bTwoHanded = true; Ro.Fore = FVector2D(20.5f, 6.4f); Ro.Side = 20.f; Ro.Raise = 3.f;
		Ro.Length = 125.f; Ro.FireAnim = ANIM(Primary_Fire_Fast); Ro.AnimRate = 0.8f;
		Ro.Muzzle = NW(FXS_NS_MuzzleFlash_10); Ro.MuzzleScale = 1.2f; Ro.Smoke = NWS(FXS_NS_Smoke_3);
		Ro.Trail = EXP("Fire/Loop/", NS_Sub_FireTorch_Loop_002); Ro.TrailScale = 0.35f;
		Ro.Explosion = EXP("EXP/", NS_Sub_EXP_Large_001_01); Ro.ExplosionScale = 0.55f;

		auto& Gl = V[(int32)EArenaWeapon::GrenadeLauncher];
		Gl.Mesh = TEXT("/Game/Tactical_Weapon_Demo/Meshes/SSG_Guns_Pack_06.SSG_Guns_Pack_06");
		Gl.Grip = FVector2D(-7.f, -5.f); Gl.Tip = FVector2D(39.5f, 8.f); Gl.Kick = 1.5f; Gl.bTwoHanded = true; Gl.Fore = FVector2D(17.f, 3.5f); Gl.bShoulder = true;
		Gl.Length = 68.f; Gl.FireAnim = ANIM(Primary_Fire_Fast); Gl.AnimRate = 1.f;
		Gl.Muzzle = NW(FXS_NS_MuzzleFlash_03); Gl.MuzzleScale = 0.8f; Gl.Smoke = NWS(FXS_NS_Smoke);
		Gl.Trail = SPELL(NS_Free_Spells_Aura_Lightning); Gl.TrailScale = 0.12f;
		Gl.Explosion = EXP("EXP/", NS_Sub_EXP_Mid_002_02); Gl.ExplosionScale = 0.6f;

		auto& Fl = V[(int32)EArenaWeapon::Flamethrower];
		Fl.Mesh = TEXT("/Game/Fab/Apocalyptic_Flamethrower/lanzallamas_cinta_movida.lanzallamas_cinta_movida");
		Fl.Grip = FVector2D(-36.5f, -5.f); Fl.Tip = FVector2D(25.4f, 5.f); Fl.Kick = 0.f; Fl.bTwoHanded = true; Fl.Fore = FVector2D(-5.f, 3.f); Fl.Side = 20.f;
		Fl.Length = 75.f; Fl.FireAnim = ANIM(Primary_Fire_Fast); Fl.AnimRate = 0.6f;
		Fl.Muzzle = TEXT("/Game/M5VFXVOL2/Niagara/Fire_for_Dir/NFire_Dir_00.NFire_Dir_00"); Fl.MuzzleScale = 0.8f;
		Fl.Impact = EXP("Fire/Loop/", NS_Sub_FireSmall_Loop_001); Fl.ImpactScale = 0.35f;

		auto& Ra = V[(int32)EArenaWeapon::Railgun];
		Ra.Mesh = TEXT("/Game/Blaster_Beta_Demo/Meshes/Cosmic_Retro_Blaster_2_5.Cosmic_Retro_Blaster_2_5");
		Ra.Grip = FVector2D(-3.5f, 8.f); Ra.Tip = FVector2D(39.f, 23.f); Ra.Kick = 2.f; Ra.bTwoHanded = true; Ra.Fore = FVector2D(17.5f, 8.f);
		Ra.Length = 60.f; Ra.FireAnim = ANIM(Primary_Fire_Fast); Ra.AnimRate = 0.8f;
		Ra.Muzzle = LASER("MuzzleFlash/", NS_MuzzleFlash_03); Ra.MuzzleScale = 0.9f; Ra.bMuzzleColor = true;
		Ra.Impact = LASER("Hit/", NS_Hit_03); Ra.ImpactScale = 1.1f; Ra.bImpactColor = true;

		auto& Pl = V[(int32)EArenaWeapon::Plasma];
		Pl.Mesh = TEXT("/Game/Blaster_Alpha_Demo/Meshes/Cosmic_Retro_Blaster_11.Cosmic_Retro_Blaster_11");
		Pl.Grip = FVector2D(-1.f, 7.f); Pl.Tip = FVector2D(28.f, 17.5f); Pl.Kick = 1.2f; Pl.bTwoHanded = true; Pl.Fore = FVector2D(11.f, 8.f);
		Pl.Length = 63.f; Pl.FireAnim = ANIM(Primary_Fire_Fast); Pl.AnimRate = 1.f;
		Pl.Muzzle = LASER("MuzzleFlash/", NS_MuzzleFlash_02); Pl.MuzzleScale = 0.9f; Pl.bMuzzleColor = true;
		Pl.Trail = SPELL(NS_Free_Spells_Aura_Mana); Pl.TrailScale = 0.3f;
		Pl.Explosion = SPELL(NS_Free_Spells_Explosion); Pl.ExplosionScale = 0.5f;

		auto& Fi = V[(int32)EArenaWeapon::Gloves];
		Fi.Mesh = nullptr; // energy fists
		Fi.FireAnim = ANIM(Cast); Fi.AnimRate = 1.8f;
		Fi.Muzzle = EXP("Fire/Loop/", NS_Sub_FireSmall_Loop_001); Fi.MuzzleScale = 0.12f; // small fire on each hand
		Fi.Impact = LASER("Hit/", NS_Hit_02); Fi.ImpactScale = 0.7f; Fi.bImpactColor = true;
		Fi.Explosion = SPELL(NS_Free_Spells_Shockwave); Fi.ExplosionScale = 0.35f;
		// The new models (2026-12-07): origin and size as in the hand, barrel along +Y, muzzle in cm.
#define GUN(N) TEXT("/Game/Arena/Characters/Drogunz/Weapons/SM_" #N ".SM_" #N)
		V[(int32)EArenaWeapon::Pistol].Mesh = GUN(01_Pistol); V[(int32)EArenaWeapon::Pistol].Tip = FVector2D(10.6f, 5.8f);
		V[(int32)EArenaWeapon::Revolver].Mesh = GUN(02_Revolver); V[(int32)EArenaWeapon::Revolver].Tip = FVector2D(14.0f, 6.6f);
		V[(int32)EArenaWeapon::SMG].Mesh = GUN(03_SMG); V[(int32)EArenaWeapon::SMG].Tip = FVector2D(33.5f, 6.3f); V[(int32)EArenaWeapon::SMG].Mag = GUN(03_SMG_Mag);
		V[(int32)EArenaWeapon::AssaultRifle].Mesh = GUN(04_AssaultRifle); V[(int32)EArenaWeapon::AssaultRifle].Tip = FVector2D(42.6f, 6.0f); V[(int32)EArenaWeapon::AssaultRifle].Mag = GUN(04_AssaultRifle_Mag);
		V[(int32)EArenaWeapon::Shotgun].Mesh = GUN(05_Shotgun); V[(int32)EArenaWeapon::Shotgun].Tip = FVector2D(46.9f, 6.8f);
		V[(int32)EArenaWeapon::DoubleBarrel].Mesh = GUN(06_DoubleBarrel); V[(int32)EArenaWeapon::DoubleBarrel].Tip = FVector2D(43.1f, 6.5f);
		V[(int32)EArenaWeapon::Sniper].Mesh = GUN(07_Sniper); V[(int32)EArenaWeapon::Sniper].Tip = FVector2D(57.2f, 3.4f);
		V[(int32)EArenaWeapon::Minigun].Mesh = GUN(08_Minigun); V[(int32)EArenaWeapon::Minigun].Tip = FVector2D(47.1f, 4.8f);
		V[(int32)EArenaWeapon::Laser].Mesh = GUN(09_Laser); V[(int32)EArenaWeapon::Laser].Tip = FVector2D(41.8f, 3.9f); V[(int32)EArenaWeapon::Laser].Mag = GUN(09_Laser_Mag);
		V[(int32)EArenaWeapon::Rocket].Mesh = GUN(10_Rocket); V[(int32)EArenaWeapon::Rocket].Tip = FVector2D(47.0f, 2.0f);
		V[(int32)EArenaWeapon::GrenadeLauncher].Mesh = GUN(11_GrenadeLauncher); V[(int32)EArenaWeapon::GrenadeLauncher].Tip = FVector2D(36.7f, 2.0f);
		V[(int32)EArenaWeapon::Flamethrower].Mesh = GUN(12_Flamethrower); V[(int32)EArenaWeapon::Flamethrower].Tip = FVector2D(43.5f, 7.6f);
		V[(int32)EArenaWeapon::Railgun].Mesh = GUN(13_Railgun); V[(int32)EArenaWeapon::Railgun].Tip = FVector2D(52.1f, 1.1f); V[(int32)EArenaWeapon::Railgun].Mag = GUN(13_Railgun_Mag);
		V[(int32)EArenaWeapon::Plasma].Mesh = GUN(14_Plasma); V[(int32)EArenaWeapon::Plasma].Tip = FVector2D(38.3f, 4.8f);
#undef GUN
		return V;
	}
}

namespace ArenaWeaponVisuals
{
	const FArenaWeaponVisual& Get(EArenaWeapon Type)
	{
		static const TArray<FArenaWeaponVisual> Visuals = Build();
		return Visuals[FMath::Clamp((int32)Type, 0, Visuals.Num() - 1)];
	}

	const TCHAR* ReloadAnim(float ReloadSeconds)
	{
		if (ReloadSeconds < 1.0f) return ANIM(RMB_Reload_Fast);
		if (ReloadSeconds < 2.0f) return ANIM(RMB_Reload_Med);
		return ANIM(RMB_Reload_Slow);
	}

	const TCHAR* Icon(EArenaWeapon Type)
	{
#define ICON(Name) TEXT("/Game/Arena/Characters/Drogunz/Icons/T_Icon_" #Name ".T_Icon_" #Name)
		switch (Type)
		{
		case EArenaWeapon::Pistol: return ICON(01_Pistol);
		case EArenaWeapon::Revolver: return ICON(02_Revolver);
		case EArenaWeapon::SMG: return ICON(03_SMG);
		case EArenaWeapon::AssaultRifle: return ICON(04_AssaultRifle);
		case EArenaWeapon::Shotgun: return ICON(05_Shotgun);
		case EArenaWeapon::DoubleBarrel: return ICON(06_DoubleBarrel);
		case EArenaWeapon::Sniper: return ICON(07_Sniper);
		case EArenaWeapon::Minigun: return ICON(08_Minigun);
		case EArenaWeapon::Laser: return ICON(09_Laser);
		case EArenaWeapon::Rocket: return ICON(10_Rocket);
		case EArenaWeapon::GrenadeLauncher: return ICON(11_GrenadeLauncher);
		case EArenaWeapon::Flamethrower: return ICON(12_Flamethrower);
		case EArenaWeapon::Railgun: return ICON(13_Railgun);
		case EArenaWeapon::Plasma: return ICON(14_Plasma);
		case EArenaWeapon::Gloves: return ICON(15_Gloves);
		default: return nullptr;
		}
#undef ICON
	}
}

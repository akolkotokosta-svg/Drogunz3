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
		Pistol.Length = 42.f; Pistol.FireAnim = ANIM(Fire_Fast_Var_A); Pistol.AnimRate = 1.4f;
		Pistol.Muzzle = NW(FXS_Pistol_MuzzleFlash); Pistol.MuzzleScale = 0.6f; Pistol.bShells = true;
		Pistol.Impact = LASER("Hit/", NS_Hit_01); Pistol.ImpactScale = 0.45f; Pistol.bImpactColor = true;

		auto& Rev = V[(int32)EArenaWeapon::Revolver];
		Rev.Mesh = TEXT("/Game/Blaster_Gamma_Demo/Meshes/Cosmic_Retro_Blaster_3_9.Cosmic_Retro_Blaster_3_9");
		Rev.Length = 52.f; Rev.FireAnim = ANIM(Primary_Fire_Med); Rev.AnimRate = 1.2f;
		Rev.Muzzle = NW(FXS_NS_MuzzleFlash_07); Rev.MuzzleScale = 0.9f; Rev.Smoke = NWS(FXS_NS_Smoke);
		Rev.Impact = LASER("Hit/", NS_Hit_02); Rev.ImpactScale = 0.8f; Rev.bImpactColor = true;

		auto& Smg = V[(int32)EArenaWeapon::SMG];
		Smg.Mesh = TEXT("/Game/Tactical_Weapon_Demo/Meshes/SSG_Guns_Pack_07.SSG_Guns_Pack_07");
		Smg.Length = 55.f; Smg.FireAnim = ANIM(Fire_Fast_Var_B); Smg.AnimRate = 1.8f;
		Smg.Muzzle = NW(FXS_NS_MuzzleFlash_04); Smg.MuzzleScale = 0.45f; Smg.bShells = true;
		Smg.Impact = LASER("Hit/", NS_Hit_01); Smg.ImpactScale = 0.3f; Smg.bImpactColor = true;

		auto& Ar = V[(int32)EArenaWeapon::AssaultRifle];
		Ar.Mesh = TEXT("/Game/Blaster_Beta_Demo/Meshes/Cosmic_Retro_Blaster_2_6.Cosmic_Retro_Blaster_2_6");
		Ar.Length = 75.f; Ar.FireAnim = ANIM(Primary_Fire_Fast); Ar.AnimRate = 1.2f;
		Ar.Muzzle = NW(FXS_NS_MuzzleFlash_02); Ar.MuzzleScale = 0.6f; Ar.bShells = true;
		Ar.Impact = LASER("Hit/", NS_Hit_01); Ar.ImpactScale = 0.45f; Ar.bImpactColor = true;

		auto& Sg = V[(int32)EArenaWeapon::Shotgun];
		Sg.Mesh = TEXT("/Game/Blaster_Gamma_Demo/Meshes/Cosmic_Retro_Blaster_3_4.Cosmic_Retro_Blaster_3_4");
		Sg.Length = 65.f; Sg.FireAnim = ANIM(Primary_Fire_Slow); Sg.AnimRate = 1.3f;
		Sg.Muzzle = NW(FXS_NS_ShotBurst_01); Sg.MuzzleScale = 1.f; Sg.Smoke = NWS(FXS_NS_Smoke_2); Sg.bShells = true;
		Sg.Impact = LASER("Hit/", NS_Hit_02); Sg.ImpactScale = 0.35f; Sg.bImpactColor = true;

		auto& Db = V[(int32)EArenaWeapon::DoubleBarrel];
		Db.Mesh = TEXT("/Game/Blaster_Alpha_Demo/Meshes/Cosmic_Retro_Blaster_1.Cosmic_Retro_Blaster_1");
		Db.Length = 66.f; Db.FireAnim = ANIM(RMB); Db.AnimRate = 1.25f;
		Db.Muzzle = NW(FXS_NS_ShotBurst_02); Db.MuzzleScale = 1.3f; Db.Smoke = NWS(FXS_NS_Smoke_3);
		Db.Impact = LASER("Hit/", NS_Hit_02); Db.ImpactScale = 0.45f; Db.bImpactColor = true;

		auto& Sn = V[(int32)EArenaWeapon::Sniper];
		Sn.Mesh = TEXT("/Game/Blaster_Beta_Demo/Meshes/Cosmic_Retro_Blaster_2_12.Cosmic_Retro_Blaster_2_12");
		Sn.Length = 95.f; Sn.FireAnim = ANIM(Primary_Fire_Slow); Sn.AnimRate = 0.9f;
		Sn.Muzzle = NW(FXS_Sonicboom_2_NoWhite); Sn.MuzzleScale = 0.6f; Sn.Smoke = NW(FXS_NS_MuzzleFlash_09);
		Sn.Beam = LASER("", NS_Laser_03); Sn.BeamWidth = 0.5f;
		Sn.Impact = LASER("Hit/", NS_Hit_03); Sn.ImpactScale = 0.9f; Sn.bImpactColor = true;

		auto& Mg = V[(int32)EArenaWeapon::Minigun];
		Mg.Mesh = TEXT("/Game/Blaster_Alpha_Demo/Meshes/Cosmic_Retro_Blaster_10.Cosmic_Retro_Blaster_10");
		Mg.Length = 85.f; Mg.FireAnim = ANIM(Fire_Fast_Var_C); Mg.AnimRate = 2.f;
		Mg.Muzzle = NW(FXS_NS_MuzzleFlash_06); Mg.MuzzleScale = 0.5f; Mg.bShells = true;
		Mg.Impact = LASER("Hit/", NS_Hit_01); Mg.ImpactScale = 0.3f; Mg.bImpactColor = true;

		auto& La = V[(int32)EArenaWeapon::Laser];
		La.Mesh = TEXT("/Game/Blaster_Gamma_Demo/Meshes/Cosmic_Retro_Blaster_3_6.Cosmic_Retro_Blaster_3_6");
		La.Length = 70.f; La.FireAnim = ANIM(Fire_Fast_Var_A); La.AnimRate = 1.f;
		La.Muzzle = LASER("MuzzleFlash/", NS_MuzzleFlash_01); La.MuzzleScale = 0.5f; La.bMuzzleColor = true;
		La.Beam = LASER("", NS_Laser_01); La.BeamWidth = 0.6f;
		La.Impact = LASER("Hit/", NS_Hit_01); La.ImpactScale = 0.4f; La.bImpactColor = true;

		auto& Ro = V[(int32)EArenaWeapon::Rocket];
		Ro.Mesh = TEXT("/Game/Fab/RPG7/RPG71.RPG71");
		Ro.Length = 110.f; Ro.FireAnim = ANIM(RMB); Ro.AnimRate = 1.f;
		Ro.Muzzle = NW(FXS_NS_MuzzleFlash_10); Ro.MuzzleScale = 1.2f; Ro.Smoke = NWS(FXS_NS_Smoke_3);
		Ro.Trail = EXP("Fire/Loop/", NS_Sub_FireTorch_Loop_002); Ro.TrailScale = 0.35f;
		Ro.Explosion = EXP("EXP/", NS_Sub_EXP_Large_001_01); Ro.ExplosionScale = 0.55f;

		auto& Gl = V[(int32)EArenaWeapon::GrenadeLauncher];
		Gl.Mesh = TEXT("/Game/Tactical_Weapon_Demo/Meshes/SSG_Guns_Pack_06.SSG_Guns_Pack_06");
		Gl.Length = 75.f; Gl.FireAnim = ANIM(Primary_Fire_Med); Gl.AnimRate = 1.1f;
		Gl.Muzzle = NW(FXS_NS_MuzzleFlash_03); Gl.MuzzleScale = 0.8f; Gl.Smoke = NWS(FXS_NS_Smoke);
		Gl.Trail = SPELL(NS_Free_Spells_Aura_Lightning); Gl.TrailScale = 0.12f;
		Gl.Explosion = EXP("EXP/", NS_Sub_EXP_Mid_002_02); Gl.ExplosionScale = 0.6f;

		auto& Fl = V[(int32)EArenaWeapon::Flamethrower];
		Fl.Mesh = TEXT("/Game/Fab/Apocalyptic_Flamethrower/lanzallamas_cinta_movida.lanzallamas_cinta_movida");
		Fl.Length = 95.f; Fl.FireAnim = ANIM(Fire_Fast_Var_C); Fl.AnimRate = 0.6f;
		Fl.Muzzle = TEXT("/Game/M5VFXVOL2/Niagara/Fire_for_Dir/NFire_Dir_00.NFire_Dir_00"); Fl.MuzzleScale = 0.8f;
		Fl.Impact = EXP("Fire/Loop/", NS_Sub_FireSmall_Loop_001); Fl.ImpactScale = 0.35f;

		auto& Ra = V[(int32)EArenaWeapon::Railgun];
		Ra.Mesh = TEXT("/Game/Blaster_Beta_Demo/Meshes/Cosmic_Retro_Blaster_2_5.Cosmic_Retro_Blaster_2_5");
		Ra.Length = 90.f; Ra.FireAnim = ANIM(R_Ability); Ra.AnimRate = 1.4f;
		Ra.Muzzle = LASER("MuzzleFlash/", NS_MuzzleFlash_03); Ra.MuzzleScale = 0.9f; Ra.bMuzzleColor = true; Ra.Smoke = NW(FXS_Sonicboom_2);
		Ra.Beam = LASER("", NS_Laser_02); Ra.BeamWidth = 1.2f;
		Ra.Impact = LASER("Hit/", NS_Hit_03); Ra.ImpactScale = 1.1f; Ra.bImpactColor = true;

		auto& Pl = V[(int32)EArenaWeapon::Plasma];
		Pl.Mesh = TEXT("/Game/Blaster_Alpha_Demo/Meshes/Cosmic_Retro_Blaster_11.Cosmic_Retro_Blaster_11");
		Pl.Length = 80.f; Pl.FireAnim = ANIM(E_Ability); Pl.AnimRate = 1.3f;
		Pl.Muzzle = LASER("MuzzleFlash/", NS_MuzzleFlash_02); Pl.MuzzleScale = 0.9f; Pl.bMuzzleColor = true;
		Pl.Trail = SPELL(NS_Free_Spells_Aura_Mana); Pl.TrailScale = 0.3f;
		Pl.Explosion = SPELL(NS_Free_Spells_Explosion); Pl.ExplosionScale = 0.5f;

		auto& Fi = V[(int32)EArenaWeapon::Gloves];
		Fi.Mesh = nullptr; // energy fists
		Fi.FireAnim = ANIM(Cast); Fi.AnimRate = 1.8f;
		Fi.Muzzle = SPELL(NS_Free_Spells_Aura_Fire); Fi.MuzzleScale = 0.18f; // hand aura
		Fi.Impact = LASER("Hit/", NS_Hit_02); Fi.ImpactScale = 0.7f; Fi.bImpactColor = true;
		Fi.Explosion = SPELL(NS_Free_Spells_Shockwave); Fi.ExplosionScale = 0.6f;
		return V;
	}
}

namespace ArenaWeaponVisuals
{
	const FArenaWeaponVisual& Get(EArenaWeapon Type)
	{
		static const TArray<FArenaWeaponVisual> Table = Build();
		return Table[FMath::Clamp((int32)Type, 0, Table.Num() - 1)];
	}

	const TCHAR* ReloadAnim(float ReloadSeconds)
	{
		if (ReloadSeconds < 1.0f) return ANIM(RMB_Reload_Fast);
		if (ReloadSeconds < 2.0f) return ANIM(RMB_Reload_Med);
		return ANIM(RMB_Reload_Slow);
	}

	const TCHAR* Icon(EArenaWeapon Type)
	{
#define ICON(Pack, Name) TEXT("/Game/" #Pack "/Textures/Icons/SideView/" #Name "." #Name)
		switch (Type)
		{
		case EArenaWeapon::Pistol:          return ICON(Tactical_Weapon_Demo, SideView_Guns_Pack_01);
		case EArenaWeapon::Revolver:        return ICON(Blaster_Gamma_Demo, SideView_Blaster_3_9);
		case EArenaWeapon::SMG:             return ICON(Tactical_Weapon_Demo, SideView_Guns_Pack_07);
		case EArenaWeapon::AssaultRifle:    return ICON(Blaster_Beta_Demo, SideView_Blaster_2_6);
		case EArenaWeapon::Shotgun:         return ICON(Blaster_Gamma_Demo, SideView_Blaster_3_4);
		case EArenaWeapon::DoubleBarrel:    return ICON(Blaster_Alpha_Demo, SideView_Blaster_1_1);
		case EArenaWeapon::Sniper:          return ICON(Blaster_Beta_Demo, SideView_Blaster_2_12);
		case EArenaWeapon::Minigun:         return ICON(Blaster_Alpha_Demo, SideView_Blaster_1_10);
		case EArenaWeapon::Laser:           return ICON(Blaster_Gamma_Demo, SideView_Blaster_3_6);
		case EArenaWeapon::GrenadeLauncher: return ICON(Tactical_Weapon_Demo, SideView_Guns_Pack_06);
		case EArenaWeapon::Railgun:         return ICON(Blaster_Beta_Demo, SideView_Blaster_2_5);
		case EArenaWeapon::Plasma:          return ICON(Blaster_Alpha_Demo, SideView_Blaster_1_11);
		default:                            return nullptr;
		}
#undef ICON
	}
}

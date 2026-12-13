#include "ArenaCosmetics.h"
#include "ArenaMilestones.h"
#include "ArenaProgressionSubsystem.h"
#include "MCP_Test.h"
#include "Weapons/ArenaCards.h"
#include "Weapons/ArenaWeaponData.h"
#include "HAL/IConsoleManager.h"

namespace
{
	using LC = FLinearColor;

	TArray<FArenaCosmetic> Build()
	{
		using W = EArenaWear;
		using L = EArenaLook;
		TArray<FArenaCosmetic> All;
		auto Add = [&](W Wear, L Look, const TCHAR* Id, const TCHAR* Name, const FName& Need, const TCHAR* Why) -> FArenaCosmetic&
		{
			FArenaCosmetic& C = All.AddDefaulted_GetRef();
			C.Id = Id; C.Wear = Wear; C.Look = Look; C.Name = Name; C.Need = Need; C.Why = Why; C.Mesh = Id;
			return C;
		};
		auto Piece = [&](W Wear, const TCHAR* Id, const TCHAR* Name, const FName& Need, const TCHAR* Why, const LC& Base, const LC& Trim, const LC& Glow)
		{
			FArenaCosmetic& C = Add(Wear, L::Mesh, Id, Name, Need, Why);
			C.Base = Base; C.Trim = Trim; C.Glow = Glow;
		};
		auto Soft = [&](W Wear, L Look, const TCHAR* Id, const TCHAR* Name, const FName& Need, const TCHAR* Why, int32 Variant, const LC& Base, const LC& Trim, const LC& Glow)
		{
			FArenaCosmetic& C = Add(Wear, Look, Id, Name, Need, Why);
			C.Variant = Variant; C.Base = Base; C.Trim = Trim; C.Glow = Glow;
		};
		auto Fx = [&](W Wear, const TCHAR* Id, const TCHAR* Name, const FName& Need, const TCHAR* Why, uint8 SA, uint8 SB, const LC& A, const LC& B, float Size = 1.f, float Gravity = 0.f)
		{
			FArenaCosmetic& C = Add(Wear, L::Sparks, Id, Name, Need, Why);
			C.Fx = { SA, SB, A, B, Size, Gravity };
			C.Glow = A;
		};
		auto School = [](EArenaSchool S, int32 N) { return FName(*FString::Printf(TEXT("School_%s_%d"), *ArenaCards::SchoolName(S), N)); };

		const LC Red(1.f, 0.04f, 0.02f), Orange(1.f, 0.26f, 0.02f), Gold(1.f, 0.55f, 0.06f), Ice(0.06f, 0.6f, 1.f), Violet(0.42f, 0.06f, 1.f), Pink(1.f, 0.05f, 0.5f), Bone(0.45f, 0.4f, 0.32f),
			White(0.85f, 0.85f, 0.85f), Black(0.012f, 0.012f, 0.014f), Blood(0.5f, 0.f, 0.f), Iron(0.09f, 0.09f, 0.1f);

		// ---------------------------------------------------------------- HATS, HORNS AND CROWNS
		Piece(W::Head, TEXT("Fedora"), TEXT("THE DETECTIVE"), TEXT("Minutes180"), TEXT("Three hours on this case. Time to dress like it."), LC(0.02f, 0.02f, 0.023f), LC(0.3f, 0.015f, 0.015f), Red);
		Piece(W::Head, TEXT("TopHat"), TEXT("HIGH ROLLER"), TEXT("Cards100"), TEXT("A hundred cards drawn. Keep one in the hat band."), Black, LC(0.4f, 0.02f, 0.02f), Red);
		Piece(W::Head, TEXT("WitchHat"), TEXT("SPELLBINDER"), TEXT("Mythic1"), TEXT("Two legends melted into one. That is witchcraft."), LC(0.05f, 0.012f, 0.09f), LC(0.35f, 0.2f, 0.06f), Violet);
		Piece(W::Head, TEXT("PartyHat"), TEXT("25TH FUNERAL"), TEXT("Runs25"), TEXT("Twenty-five runs. Somebody should celebrate."), LC(0.5f, 0.02f, 0.2f), LC(0.6f, 0.4f, 0.05f), Gold);
		Piece(W::Head, TEXT("KingCrown"), TEXT("KINGBREAKER"), TEXT("RunBoss2"), TEXT("Two Wardens in one run. Take the crown."), LC(0.2f, 0.1f, 0.02f), LC(0.6f, 0.36f, 0.05f), Red);
		Piece(W::Head, TEXT("WardenCrown"), TEXT("WARDEN'S ANTLERS"), TEXT("Boss10"), TEXT("Ten Wardens are missing theirs."), LC(0.1f, 0.01f, 0.01f), Bone, Red);
		Piece(W::Head, TEXT("BullHorns"), TEXT("MATADOR"), TEXT("Bull50"), TEXT("Fifty bulls charged. Fifty missed."), LC(0.1f, 0.03f, 0.015f), LC(0.26f, 0.21f, 0.16f), Orange);
		Piece(W::Head, TEXT("Halo"), TEXT("SAINT OF NOTHING"), TEXT("Clean15"), TEXT("Fifteen rooms without a scratch. Untouchable, almost holy."), Black, Black, LC(0.8f, 0.36f, 0.03f));
		Piece(W::Head, TEXT("ShardCrown"), TEXT("SHARD BARON"), TEXT("Earn3000"), TEXT("Three thousand shards. Wear a few."), Iron, Iron, Ice);
		Piece(W::Head, TEXT("IceCrown"), TEXT("WINTER KING"), TEXT("Frost300"), TEXT("Three hundred died cold."), LC(0.2f, 0.35f, 0.45f), LC(0.35f, 0.5f, 0.6f), Ice);
		Piece(W::Head, TEXT("FlameCrown"), TEXT("CROWN OF CINDERS"), TEXT("Burn300"), TEXT("You burned three hundred. It caught on."), LC(0.04f, 0.02f, 0.01f), Iron, Orange);
		Piece(W::Head, TEXT("SpikedHelm"), TEXT("THICK SKULL"), TEXT("Hurt2500"), TEXT("2,500 damage taken. You could have bought this sooner."), Iron, LC(0.3f, 0.27f, 0.22f), Red);
		Piece(W::Head, TEXT("MinerHelm"), TEXT("DEEP DIGGER"), TEXT("Floor4"), TEXT("Four floors down, and no lamp until now."), LC(0.4f, 0.24f, 0.02f), Iron, Gold);
		Piece(W::Head, TEXT("Candles"), TEXT("LAST LIGHT"), TEXT("Low150"), TEXT("You fight best when you are nearly out."), LC(0.05f, 0.04f, 0.035f), LC(0.55f, 0.5f, 0.4f), Orange);
		Piece(W::Head, TEXT("FacelessHood"), TEXT("THE EXECUTIONER"), TEXT("Kills5000"), TEXT("Five thousand saw your face last. Now nobody will."), Black, Iron, Red);
		Piece(W::Head, TEXT("CatEars"), TEXT("NINE LIVES"), TEXT("Cat50"), TEXT("You out-hunted fifty hunters. Purr."), LC(0.35f, 0.32f, 0.34f), White, Violet);
		Piece(W::Head, TEXT("ChefHat"), TEXT("WELL DONE"), TEXT("Burn50"), TEXT("Fifty served hot."), LC(0.1f, 0.1f, 0.1f), White, Orange);
		Piece(W::Head, TEXT("Pumpkin"), TEXT("JACK"), TEXT("Blast250"), TEXT("250 heads popped like pumpkins."), LC(0.5f, 0.13f, 0.01f), LC(0.1f, 0.08f, 0.03f), Gold);

		// ---------------------------------------------------------------- MASKS
		Piece(W::Face, TEXT("SkullMask"), TEXT("OLD FRIEND"), TEXT("Death10"), TEXT("Die ten times and you start to look like him."), Black, Bone, Red);
		Piece(W::Face, TEXT("PlagueMask"), TEXT("PLAGUE DOCTOR"), TEXT("Heal1500"), TEXT("1,500 HP patched up. The doctor is in."), LC(0.03f, 0.024f, 0.02f), LC(0.3f, 0.18f, 0.05f), Red);
		Piece(W::Face, TEXT("OniMask"), TEXT("ONI"), TEXT("Streak100"), TEXT("A hundred kills, not one hit taken. Not human."), LC(0.32f, 0.01f, 0.01f), Bone, Gold);
		Piece(W::Face, TEXT("ThirdEye"), TEXT("THIRD EYE"), TEXT("Crit1000"), TEXT("A thousand crits. You see where it hurts."), LC(0.3f, 0.16f, 0.12f), White, Pink);
		Piece(W::Face, TEXT("Visor"), TEXT("PERFECT TIMING"), TEXT("Perfect75"), TEXT("75 perfect reloads. Machine precision."), Iron, Iron, Red);
		Piece(W::Face, TEXT("GasMask"), TEXT("THE SURGEON"), TEXT("Tumor5"), TEXT("Five tumors cut out. Do not breathe in."), LC(0.04f, 0.04f, 0.035f), LC(0.14f, 0.14f, 0.13f), Gold);

		// ---------------------------------------------------------------- HAIR
		Soft(W::Hair, L::Hair, TEXT("Mane"), TEXT("WANDERER'S MANE"), TEXT("Rooms100"), TEXT("A hundred rooms and no barber."), 0, LC(0.06f, 0.035f, 0.02f), LC(0.12f, 0.07f, 0.04f), Black);
		Soft(W::Hair, L::Hair, TEXT("Mohawk"), TEXT("MASSACRE HAWK"), TEXT("RunKills250"), TEXT("250 kills in one run. It stood up by itself."), 1, LC(0.25f, 0.f, 0.f), LC(0.8f, 0.02f, 0.02f), Red);
		Soft(W::Hair, L::Hair, TEXT("Dreads"), TEXT("RUINLOCKS"), TEXT("Damage250000"), TEXT("A quarter million damage, knotted in."), 2, LC(0.03f, 0.02f, 0.015f), LC(0.3f, 0.18f, 0.05f), Black);
		Soft(W::Hair, L::Hair, TEXT("WhiteHair"), TEXT("TURNED WHITE"), TEXT("Survive25"), TEXT("25 minutes down there would do it to anyone."), 0, LC(0.4f, 0.4f, 0.42f), LC(0.8f, 0.8f, 0.82f), Black);
		Soft(W::Hair, L::Hair, TEXT("FireHair"), TEXT("BURNING MAN"), TEXT("Burn1500"), TEXT("1,500 burned. You joined in."), 3, LC(0.5f, 0.02f, 0.f), LC(1.f, 0.3f, 0.02f), Orange);
		Soft(W::Hair, L::Hair, TEXT("Medusa"), TEXT("MEDUSA"), TEXT("Elite50"), TEXT("Fifty elites stared. All stopped moving."), 4, LC(0.035f, 0.03f, 0.012f), LC(0.16f, 0.11f, 0.02f), Gold);
		Soft(W::Hair, L::Hair, TEXT("GhostHair"), TEXT("DROWNED"), TEXT("Death50"), TEXT("Fifty deaths. It still floats like it did in the water."), 5, LC(0.05f, 0.1f, 0.14f), LC(0.1f, 0.5f, 0.8f), Ice);
		Soft(W::Hair, L::Hair, TEXT("GoldHair"), TEXT("LIVING LEGEND"), TEXT("Legend25"), TEXT("25 Legendary cards. Some of the gold rubbed off."), 0, LC(0.35f, 0.17f, 0.02f), LC(0.9f, 0.5f, 0.08f), Gold);

		// ---------------------------------------------------------------- ROBES, LIMBS, WINGS
		Soft(W::Back, L::Cloth, TEXT("Scarf"), TEXT("RED SCARF"), TEXT("Runs5"), TEXT("Five times back. Somebody knitted you something."), 4, LC(0.35f, 0.005f, 0.005f), LC(0.5f, 0.01f, 0.01f), Black);
		Soft(W::Back, L::Cloth, TEXT("Cloak"), TEXT("SHADOW CLOAK"), TEXT("Dash1000"), TEXT("A thousand dashes. The shadow kept up and stayed."), 1, Black, LC(0.03f, 0.03f, 0.035f), Black);
		Soft(W::Back, L::Cloth, TEXT("Robe"), TEXT("THE WARDEN'S ROBE"), TEXT("Boss5"), TEXT("Five Wardens. One was your size."), 0, LC(0.06f, 0.004f, 0.004f), LC(0.5f, 0.02f, 0.01f), Red);
		Soft(W::Back, L::Cloth, TEXT("Tatters"), TEXT("ON THE EDGE"), TEXT("Low25"), TEXT("Whoever wins at death's door does not keep a whole coat."), 2, LC(0.04f, 0.035f, 0.03f), LC(0.12f, 0.02f, 0.015f), Black);
		Soft(W::Back, L::Cloth, TEXT("Mantle"), TEXT("ROYAL MANTLE"), TEXT("RunBoss4"), TEXT("Four kings in one run. This one drags on the floor."), 3, LC(0.2f, 0.004f, 0.006f), LC(0.7f, 0.4f, 0.05f), Gold);
		Soft(W::Back, L::Cloth, TEXT("FrostRobe"), TEXT("SHROUD OF WINTER"), TEXT("Frost1500"), TEXT("1,500 cold bodies. Their breath froze to the cloth."), 0, LC(0.12f, 0.17f, 0.2f), LC(0.1f, 0.6f, 0.9f), Ice);
		Soft(W::Back, L::Cloth, TEXT("FireRobe"), TEXT("ROBE OF ASH"), School(EArenaSchool::Fire, 60), TEXT("Master of the school of fire. The hem never stops burning."), 2, LC(0.02f, 0.015f, 0.012f), LC(1.f, 0.22f, 0.01f), Orange);
		Soft(W::Back, L::Cloth, TEXT("VoidRobe"), TEXT("VOIDWALKER"), TEXT("Giga3"), TEXT("Past the limits of a gun there is nothing. You wear it."), 0, LC(0.006f, 0.003f, 0.012f), LC(0.3f, 0.04f, 0.9f), Violet);
		Soft(W::Back, L::Tentacles, TEXT("Tentacles"), TEXT("EYE FOR AN EYE"), TEXT("Eye50"), TEXT("Fifty Watchers. Their arms looked useful."), 0, LC(0.07f, 0.01f, 0.03f), LC(0.16f, 0.015f, 0.07f), Pink);
		Soft(W::Back, L::Tentacles, TEXT("ElderArms"), TEXT("THE ELDER"), TEXT("Eye250"), TEXT("250 Watchers watch from inside now."), 1, LC(0.02f, 0.008f, 0.035f), LC(0.1f, 0.02f, 0.2f), Violet);
		Soft(W::Back, L::SpiderArms, TEXT("SpiderArms"), TEXT("PEST CONTROL"), TEXT("Spider100"), TEXT("A hundred spiders. Six good legs left over."), 0, LC(0.03f, 0.022f, 0.016f), LC(0.1f, 0.08f, 0.06f), Gold);
		Soft(W::Back, L::SpiderArms, TEXT("WidowArms"), TEXT("BLACK WIDOW"), TEXT("Spider500"), TEXT("500 spiders. They call you mother."), 1, Black, LC(0.3f, 0.f, 0.f), Red);
		Soft(W::Back, L::BladeArms, TEXT("BladeArms"), TEXT("SECOND PAIR"), TEXT("Chaser100"), TEXT("A hundred Rippers. You kept the best arms."), 0, LC(0.13f, 0.012f, 0.01f), LC(0.3f, 0.26f, 0.2f), Red);
		Soft(W::Back, L::Wings, TEXT("BoneWings"), TEXT("BONE WINGS"), TEXT("Multi12"), TEXT("Twelve dead in one second. You almost flew."), 0, Bone, LC(0.1f, 0.02f, 0.02f), Red);
		Soft(W::Back, L::Wings, TEXT("DemonWings"), TEXT("DARK ANGEL"), TEXT("RunKills700"), TEXT("700 in one run. Heaven sent the wrong pair."), 1, LC(0.05f, 0.004f, 0.004f), LC(0.2f, 0.f, 0.f), Red);
		Soft(W::Back, L::Wings, TEXT("ShardWings"), TEXT("WINGS OF WEALTH"), TEXT("Earn10000"), TEXT("Ten thousand shards, finally spent on style."), 2, LC(0.08f, 0.25f, 0.4f), LC(0.1f, 0.6f, 1.f), Ice);
		Soft(W::Back, L::Tails, TEXT("NineTails"), TEXT("NINE TAILS"), TEXT("Cat200"), TEXT("200 hunters hunted. One tail for each life you took back."), 0, LC(0.16f, 0.15f, 0.16f), LC(0.5f, 0.1f, 1.f), Violet);
		Soft(W::Back, L::Chains, TEXT("Chains"), TEXT("UNCHAINED"), TEXT("Hurt10000"), TEXT("10,000 damage. They tried to hold you. Look what is left."), 0, LC(0.08f, 0.08f, 0.09f), LC(0.3f, 0.1f, 0.03f), Orange);
		Piece(W::Back, TEXT("Coffin"), TEXT("BRING YOUR OWN"), TEXT("Death1"), TEXT("You died. This saves time for the next one."), LC(0.03f, 0.02f, 0.015f), Iron, Red);
		Piece(W::Back, TEXT("SpinePlates"), TEXT("BULLHIDE"), TEXT("Bull200"), TEXT("200 bulls' worth of armour."), LC(0.06f, 0.02f, 0.01f), LC(0.18f, 0.15f, 0.12f), Orange);
		Piece(W::Back, TEXT("Greatsword"), TEXT("HEAVY HAND"), TEXT("BigHit600"), TEXT("600 HP in one hit. Guns are only for manners."), LC(0.05f, 0.02f, 0.015f), LC(0.3f, 0.3f, 0.32f), Red);
		Piece(W::Back, TEXT("ShardCluster"), TEXT("BIG HAUL"), TEXT("RunEarn300"), TEXT("You carried out so many that some grew on."), Iron, LC(0.1f, 0.2f, 0.3f), Ice);
		Soft(W::Back, L::Tumor, TEXT("PetTumor"), TEXT("PET TUMOR"), TEXT("Tumor25"), TEXT("25 tumors removed. This one is friendly. Mostly."), 0, Black, Black, Red);
		{
			Soft(W::Back, L::Cloth, TEXT("DrogunzRobe"), TEXT("DROGUNZ"), NAME_None, TEXT("The last rank. There is nobody left to impress."), 3, LC(0.008f, 0.008f, 0.01f), LC(1.f, 0.03f, 0.02f), Red);
			All.Last().Rank = 10;
		}

		// ---------------------------------------------------------------- SKINS (Variant = Kind of M_Skin)
		Soft(W::Skin, L::Skin, TEXT("SkinAsh"), TEXT("BURNED ALIVE"), School(EArenaSchool::Fire, 20), TEXT("Play with fire for twenty cards."), 1, LC(0.2f, 0.15f, 0.12f), Black, LC(1.f, 0.2f, 0.01f));
		Soft(W::Skin, L::Skin, TEXT("SkinIce"), TEXT("COLD BLOODED"), School(EArenaSchool::Frost, 20), TEXT("Twenty frost cards. You stopped shivering."), 2, Black, Black, LC(0.3f, 0.75f, 1.f));
		Soft(W::Skin, L::Skin, TEXT("SkinGold"), TEXT("SOLID GOLD"), TEXT("Mastery20"), TEXT("Mastery 20. There is nothing left to learn, so: gold."), 3, LC(1.f, 0.85f, 0.5f), Black, LC(1.f, 0.5f, 0.08f));
		Soft(W::Skin, L::Skin, TEXT("SkinShadow"), TEXT("SHADOW"), TEXT("Dash5000"), TEXT("5,000 dashes. Your body is still somewhere back there."), 4, Black, Black, LC(0.5f, 0.5f, 0.55f));
		Soft(W::Skin, L::Skin, TEXT("SkinBlood"), TEXT("BLOODBATH"), TEXT("Kills10000"), TEXT("Ten thousand. It does not wash off."), 5, Black, Black, LC(0.9f, 0.f, 0.f));
		Soft(W::Skin, L::Skin, TEXT("SkinBone"), TEXT("STILL STANDING"), TEXT("Survive40"), TEXT("Forty minutes in one run. Only marble lasts that long."), 3, LC(1.f, 1.f, 1.f), Black, LC(0.7f, 0.68f, 0.64f));
		Soft(W::Skin, L::Skin, TEXT("SkinVoid"), TEXT("BEYOND LIMITS"), TEXT("Giga5"), TEXT("The last Giga tier. There are stars in here."), 6, LC(0.8f, 0.7f, 1.f), Black, Violet);
		Soft(W::Skin, L::Skin, TEXT("SkinWarden"), TEXT("WARDEN FLESH"), TEXT("Boss20"), TEXT("Twenty Wardens in, you grew into it."), 1, LC(0.5f, 0.02f, 0.02f), Black, Red);

		// ---------------------------------------------------------------- AURAS
		Fx(W::Aura, TEXT("AuraEmber"), TEXT("UNLEASHED"), TEXT("GigaMode5"), TEXT("Giga Mode never quite switches off."), 0, 0, Orange, Red, 0.8f, 120.f);
		Fx(W::Aura, TEXT("AuraSnow"), TEXT("PRIVATE WINTER"), TEXT("Frost50"), TEXT("It snows where you stand."), 10, 0, Ice, White, 0.9f, -60.f);
		Fx(W::Aura, TEXT("AuraSouls"), TEXT("FOLLOWED"), TEXT("Kills2500"), TEXT("2,500 dead, and some have not left."), 5, 0, LC(0.3f, 0.5f, 0.8f), White, 1.f, 60.f);
		Fx(W::Aura, TEXT("AuraGold"), TEXT("MIDAS"), TEXT("Mastery10"), TEXT("Mastery shows. It glitters."), 2, 0, Gold, White, 0.6f, 40.f);
		Fx(W::Aura, TEXT("AuraRunes"), TEXT("MYTHMAKER"), TEXT("Mythic5"), TEXT("Five myths forged. The words still circle you."), 12, 12, Violet, Pink, 1.2f, 20.f);
		Fx(W::Aura, TEXT("AuraStorm"), TEXT("STATIC"), School(EArenaSchool::Storm, 20), TEXT("Twenty storm cards. Do not touch metal."), 11, 11, LC(0.2f, 0.5f, 1.f), White, 0.9f, 0.f);
		Fx(W::Aura, TEXT("AuraHearts"), TEXT("BLEEDING HEART"), TEXT("Heal250"), TEXT("250 HP healed. Full of love."), 8, 8, Red, Pink, 0.8f, 70.f);
		Fx(W::Aura, TEXT("AuraCards"), TEXT("FULL HOUSE"), TEXT("RunCards25"), TEXT("25 cards in one run. They do not all fit in the sleeve."), 7, 9, White, Red, 0.9f, 0.f);

		// ---------------------------------------------------------------- DASHES
		Fx(W::Dash, TEXT("DashBlood"), TEXT("RED MIST"), TEXT("Kills250"), TEXT("You move through what is left of them."), 0, 0, LC(0.8f, 0.f, 0.f), LC(0.4f, 0.f, 0.f), 1.6f, -200.f);
		Fx(W::Dash, TEXT("DashRaven"), TEXT("RAVEN STEP"), TEXT("Streak50"), TEXT("50 kills untouched. All they hit was feathers."), 4, 4, White, LC(0.3f, 0.3f, 0.35f), 1.5f, -60.f);
		Fx(W::Dash, TEXT("DashFire"), TEXT("BACKDRAFT"), School(EArenaSchool::Fire, 5), TEXT("Five fire cards: leave hot."), 0, 2, Orange, Red, 1.5f, 160.f);
		Fx(W::Dash, TEXT("DashIce"), TEXT("BLACK ICE"), School(EArenaSchool::Frost, 5), TEXT("Five frost cards: leave cold."), 10, 9, Ice, White, 1.2f, -120.f);
		Fx(W::Dash, TEXT("DashBolt"), TEXT("LIGHTNING STEP"), School(EArenaSchool::Storm, 5), TEXT("Five storm cards: leave before the thunder."), 11, 0, LC(0.25f, 0.6f, 1.f), White, 1.4f);
		Fx(W::Dash, TEXT("DashPetal"), TEXT("ROSE STEP"), TEXT("Clean3"), TEXT("Three clean rooms. Elegance deserves petals."), 3, 3, LC(1.f, 0.02f, 0.08f), Pink, 1.1f, -90.f);
		Fx(W::Dash, TEXT("DashSkull"), TEXT("DEATH RATTLE"), TEXT("RunKills150"), TEXT("150 in one run, rattling along behind you."), 5, 6, White, Bone * 2.f, 1.2f, -150.f);
		Fx(W::Dash, TEXT("DashCard"), TEXT("SLEIGHT OF HAND"), TEXT("Cards10"), TEXT("Ten cards. Now you see him."), 7, 8, White, Red, 1.2f, -120.f);
		Fx(W::Dash, TEXT("DashCoin"), TEXT("LOOSE CHANGE"), TEXT("RunEarn75"), TEXT("Too rich to pick it up."), 13, 13, Gold, Gold, 1.f, -500.f);
		Fx(W::Dash, TEXT("DashSwarm"), TEXT("THE SWARM"), TEXT("Multi7"), TEXT("Seven at once. They will remember the sting."), 14, 14, Gold, Orange, 1.f, 30.f);
		Fx(W::Dash, TEXT("DashSmoke"), TEXT("HALF GONE"), TEXT("Dash100"), TEXT("A hundred dashes. Part of you leaves early."), 0, 1, LC(0.25f, 0.25f, 0.28f), LC(0.1f, 0.1f, 0.12f), 2.f, 60.f);

		// ---------------------------------------------------------------- FOOTSTEPS
		Fx(W::Steps, TEXT("StepBlood"), TEXT("BLOODY BOOTS"), TEXT("Kills1000"), TEXT("A thousand kills. You stepped in something."), 0, 0, LC(0.7f, 0.f, 0.f), LC(0.4f, 0.f, 0.f), 1.f);
		Fx(W::Steps, TEXT("StepFire"), TEXT("SCORCHED EARTH"), TEXT("Damage50000"), TEXT("50,000 damage. The ground feels it."), 0, 2, Orange, Red, 1.f);
		Fx(W::Steps, TEXT("StepFrost"), TEXT("THIN ICE"), School(EArenaSchool::Frost, 60), TEXT("Master of frost. The floor freezes first."), 10, 10, Ice, White, 1.3f);
		Fx(W::Steps, TEXT("StepRose"), TEXT("WHERE ROSES GROW"), TEXT("Heal8000"), TEXT("8,000 HP given back. Life follows you."), 3, 8, LC(1.f, 0.02f, 0.08f), Pink, 1.f);
		Fx(W::Steps, TEXT("StepGold"), TEXT("PAVED IN GOLD"), TEXT("Earn1000"), TEXT("A thousand shards earned. Walk on it."), 13, 2, Gold, Gold, 0.8f);
		Fx(W::Steps, TEXT("StepRune"), TEXT("WRITTEN IN STONE"), TEXT("Legend5"), TEXT("Five legends. The floor takes notes."), 12, 12, Violet, Pink, 1.3f);
		Fx(W::Steps, TEXT("StepBolt"), TEXT("GROUNDED"), School(EArenaSchool::Storm, 60), TEXT("Master of storm. It has to go somewhere."), 11, 1, LC(0.25f, 0.6f, 1.f), White, 1.1f);
		Fx(W::Steps, TEXT("StepBone"), TEXT("BONE ROAD"), TEXT("Rooms250"), TEXT("250 rooms. You know what you are walking on."), 6, 5, White, Bone * 2.f, 0.9f);

		// ---------------------------------------------------------------- KILLS
		Fx(W::Kill, TEXT("KillRose"), TEXT("ROSES FOR THE DEAD"), TEXT("CritKill50"), TEXT("Fifty clean shots. Send flowers."), 3, 3, LC(1.f, 0.02f, 0.08f), Pink, 1.2f, -220.f);
		Fx(W::Kill, TEXT("KillStars"), TEXT("SEEING STARS"), TEXT("Multi4"), TEXT("Four in a second. They never saw it coming, only stars."), 2, 2, Gold, White, 1.2f, -120.f);
		Fx(W::Kill, TEXT("KillCoins"), TEXT("BOUNTY"), TEXT("Earn250"), TEXT("Everybody is worth something."), 13, 13, Gold, Gold, 1.1f, -700.f);
		Fx(W::Kill, TEXT("KillSouls"), TEXT("SOUL TAKER"), TEXT("Elite10"), TEXT("Ten elites. You learned to see them leave."), 5, 0, LC(0.3f, 0.6f, 1.f), White, 1.5f, 160.f);
		Fx(W::Kill, TEXT("KillSnow"), TEXT("SNOWBLIND"), School(EArenaSchool::Frost, 5), TEXT("They break like ice."), 10, 9, Ice, White, 1.2f, -160.f);
		Fx(W::Kill, TEXT("KillCards"), TEXT("DEAD MAN'S HAND"), TEXT("Cards50"), TEXT("Fifty cards in, the house always pays."), 7, 8, White, Red, 1.2f, -260.f);
		Fx(W::Kill, TEXT("KillBolts"), TEXT("SMITE"), TEXT("BigHit250"), TEXT("250 HP at once looks better with lightning."), 11, 11, LC(0.25f, 0.6f, 1.f), White, 1.5f);
		Fx(W::Kill, TEXT("KillPumpkin"), TEXT("TRICK OR TREAT"), TEXT("Blast50"), TEXT("Fifty blown up. Happy Halloween."), 15, 2, Orange, Gold, 1.4f, -300.f);
		Fx(W::Kill, TEXT("KillFeather"), TEXT("PILLOW FIGHT"), TEXT("Crit5000"), TEXT("5,000 crits. Knock the stuffing out."), 4, 4, White, White, 1.3f, -70.f);
		Fx(W::Kill, TEXT("KillHearts"), TEXT("HEARTBREAKER"), TEXT("CritKill400"), TEXT("400 shots straight through the heart."), 8, 8, Red, Pink, 1.2f, 60.f);
		Fx(W::Kill, TEXT("KillBones"), TEXT("DEBONED"), TEXT("Chaser500"), TEXT("500 Rippers taken apart. You know where the bones go."), 6, 6, White, White, 1.2f, -500.f);
		return All;
	}

	TArray<FArenaGunStyle> BuildGuns()
	{
		const LC Red(1.f, 0.04f, 0.02f), Orange(1.f, 0.26f, 0.02f), Gold(1.f, 0.55f, 0.06f), Ice(0.06f, 0.6f, 1.f), Violet(0.42f, 0.06f, 1.f), Pink(1.f, 0.05f, 0.5f), White(0.9f, 0.9f, 0.9f), Sky(0.25f, 0.6f, 1.f);
		TArray<FArenaGunStyle> G;
		G.SetNum((int32)EArenaWeapon::Count);
		auto Set = [&](EArenaWeapon W, const TCHAR* Name, const TCHAR* Why, const FArenaSparks& Fx) { G[(int32)W] = { Name, Why, Fx }; };
		Set(EArenaWeapon::Pistol, TEXT("ACE UP THE SLEEVE"), TEXT("The first gun you draw. It deals cards."), { 7, 9, White, Red, 1.f, -200.f });
		Set(EArenaWeapon::Revolver, TEXT("HIGH NOON"), TEXT("Six shots, one sheriff's star for each."), { 2, 13, Gold, Gold, 1.f, -250.f });
		Set(EArenaWeapon::SMG, TEXT("HORNET'S NEST"), TEXT("It buzzes, it stings, there are a lot of them."), { 14, 0, Gold, Orange, 0.9f, 0.f });
		Set(EArenaWeapon::AssaultRifle, TEXT("WAR ROSES"), TEXT("A soldier's gun. Petals for the fallen."), { 3, 3, LC(1.f, 0.02f, 0.08f), Pink, 0.9f, -120.f });
		Set(EArenaWeapon::Shotgun, TEXT("BONESHAKER"), TEXT("Up close it loosens every bone."), { 6, 6, White, White, 1.1f, -600.f });
		Set(EArenaWeapon::DoubleBarrel, TEXT("TWO GRAVES"), TEXT("Two barrels, two skulls. Dig both."), { 5, 0, White, Orange, 1.3f, -200.f });
		Set(EArenaWeapon::Sniper, TEXT("RAVEN"), TEXT("You never see it land. You find the feather."), { 4, 4, White, Violet, 1.3f, -60.f });
		Set(EArenaWeapon::Minigun, TEXT("JACKPOT"), TEXT("It eats money and pays in bursts."), { 13, 2, Gold, Gold, 0.9f, -700.f });
		Set(EArenaWeapon::Laser, TEXT("PRISM"), TEXT("Light, cut into gems."), { 9, 9, Pink, Sky, 0.9f, 0.f });
		Set(EArenaWeapon::Rocket, TEXT("FALLING STAR"), TEXT("Make a wish, then step back."), { 2, 0, Sky, White, 1.3f, -100.f });
		Set(EArenaWeapon::GrenadeLauncher, TEXT("ALL HALLOWS"), TEXT("Lob a pumpkin, run away giggling."), { 15, 0, Orange, Gold, 1.3f, -300.f });
		Set(EArenaWeapon::Flamethrower, TEXT("DRAGON'S HEART"), TEXT("Dragons breathe fire because they love it."), { 8, 0, Orange, Red, 1.1f, 160.f });
		Set(EArenaWeapon::Railgun, TEXT("THUNDER GOD"), TEXT("Charge it like a god would."), { 11, 12, Sky, White, 1.4f, 0.f });
		Set(EArenaWeapon::Plasma, TEXT("EVENT HORIZON"), TEXT("Rings around a thing nothing escapes."), { 1, 0, Violet, Pink, 1.5f, 0.f });
		Set(EArenaWeapon::Gloves, TEXT("KNOCKOUT"), TEXT("They see stars. Then runes. Then nothing."), { 2, 12, Pink, Gold, 1.3f, 0.f });
		return G;
	}
}

namespace ArenaCosmetics
{
	const TArray<FArenaCosmetic>& All()
	{
		static const TArray<FArenaCosmetic> A = Build();
		return A;
	}

	const FArenaCosmetic* Find(FName Id)
	{
		return Id.IsNone() ? nullptr : All().FindByPredicate([Id](const FArenaCosmetic& C) { return C.Id == Id; });
	}

	const TCHAR* WearName(EArenaWear W)
	{
		static const TCHAR* N[] = { TEXT("HAT"), TEXT("MASK"), TEXT("HAIR"), TEXT("BACK"), TEXT("SKIN"), TEXT("AURA"), TEXT("DASH"), TEXT("STEPS"), TEXT("KILL EFFECT") };
		return N[FMath::Min((int32)W, (int32)EArenaWear::Count - 1)];
	}

	const FArenaGunStyle& Gun(EArenaWeapon W)
	{
		static const TArray<FArenaGunStyle> G = BuildGuns();
		return G[FMath::Clamp((int32)W, 0, G.Num() - 1)];
	}

	FName GunNeed(EArenaWeapon W, int32 Step)
	{
		static const int32 N[] = { 75, 400, 1500 };
		return FName(*FString::Printf(TEXT("W%s_%d"), *StaticEnum<EArenaWeapon>()->GetNameStringByValue((int32)W), N[FMath::Clamp(Step, 0, 2)]));
	}

	FString RewardText(FName Milestone)
	{
		FString Out;
		for (const FArenaCosmetic& C : All())
		{
			if (C.Need != Milestone || Milestone.IsNone()) continue;
			Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + FString::Printf(TEXT("%s: %s"), WearName(C.Wear), *C.Name);
		}
		for (int32 i = 0; i < (int32)EArenaWeapon::Count && Out.IsEmpty(); ++i)
		{
			for (int32 s = 0; s < 3; ++s)
			{
				if (GunNeed((EArenaWeapon)i, s) == Milestone) Out = FString::Printf(TEXT("GUN EFFECT: %s %s"), *Gun((EArenaWeapon)i).Name, s == 0 ? TEXT("I") : s == 1 ? TEXT("II") : TEXT("III"));
			}
		}
		return Out;
	}

	bool IsUnlocked(const UArenaProgressionSubsystem* P, const FArenaCosmetic& C)
	{
		if (!P) return false;
		return C.Need.IsNone() ? P->GetRank() >= C.Rank : P->IsClaimed(C.Need);
	}

	int32 GunUnlocked(const UArenaProgressionSubsystem* P, EArenaWeapon W)
	{
		int32 N = 0;
		while (P && N < 3 && P->IsClaimed(GunNeed(W, N))) ++N;
		return N;
	}
}

namespace
{
	FAutoConsoleCommand CheckCmd(TEXT("Drogunz.Cosmetics"), TEXT("Check the cosmetics table: every reward must belong to a real milestone."), FConsoleCommandDelegate::CreateLambda([]()
	{
		TSet<FName> Ids, Goals;
		for (const FArenaTrack& T : ArenaMilestones::Tracks()) for (const FArenaTrackTier& M : T.Tiers) Goals.Add(M.Id);
		int32 Bad = 0;
		for (const FArenaCosmetic& C : ArenaCosmetics::All())
		{
			bool bHad = false;
			Ids.Add(C.Id, &bHad);
			const bool bNoGoal = !C.Need.IsNone() && !Goals.Contains(C.Need);
			if (bHad || bNoGoal) { ++Bad; UE_LOG(LogArenaWeapons, Warning, TEXT("Cosmetic %s: %s %s"), *C.Id.ToString(), bHad ? TEXT("twice") : TEXT("no milestone"), *C.Need.ToString()); }
		}
		for (int32 i = 0; i < (int32)EArenaWeapon::Count; ++i) for (int32 s = 0; s < 3; ++s) if (!Goals.Contains(ArenaCosmetics::GunNeed((EArenaWeapon)i, s))) { ++Bad; UE_LOG(LogArenaWeapons, Warning, TEXT("Gun effect without milestone %s"), *ArenaCosmetics::GunNeed((EArenaWeapon)i, s).ToString()); }
		UE_LOG(LogArenaWeapons, Display, TEXT("COSMETICS %d + %d gun effects, %d mistakes"), ArenaCosmetics::All().Num(), (int32)EArenaWeapon::Count * 3, Bad);
	}));
}

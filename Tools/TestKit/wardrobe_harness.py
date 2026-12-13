# wardrobe harness: a hero close-up per cosmetic set
t=open('C:/Users/Droga/Documents/Unreal Projects/MCP_Test/Tools/TestKit/closeups.cpp.txt',encoding='utf-8').read()
a=t.index('			// weapon, camera side'); b=t.index('			return true;\n		}));')
t=t[:a]+r'''			static float R = 0; R += FApp::GetDeltaTime();
			if (R < 10.f) return true;
			UArenaWardrobe* WR = Ch->FindComponentByClass<UArenaWardrobe>(); if (!WR) return true;
			static TArray<TArray<FName>> Sets; static bool bInit = false;
			if (!bInit) { bInit = true; PC->ConsoleCommand(TEXT("Dev.God 1")); PC->ConsoleCommand(TEXT("Drogunz.Cosmetics")); PC->ConsoleCommand(TEXT("Arena.GiveWeapon AssaultRifle"));
				auto Add = [&](std::initializer_list<const TCHAR*> L) { TArray<FName> S; for (const TCHAR* N : L) S.Add(N); Sets.Add(S); };
				SETLIST
				Cam = W->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->SetFieldOfView(40); Cam->GetCameraComponent()->bConstrainAspectRatio = false;
				for (int32 k = 0; k < 2; ++k) { APointLight* L = W->SpawnActor<APointLight>(); L->SetMobility(EComponentMobility::Movable); L->PointLightComponent->SetIntensity(700); L->PointLightComponent->SetAttenuationRadius(1100); L->AttachToActor(Cam.Get(), FAttachmentTransformRules::SnapToTargetNotIncludingScale); L->SetActorRelativeLocation(FVector(60, k ? 220 : -220, 120)); } }
			const float Len = 4.2f; const float P0 = R - 10.f; const int32 I = int32(P0 / Len); const float P = P0 - I * Len;
			if (I >= Sets.Num()) { FPlatformMisc::RequestExit(false); return false; }
			static int32 Last = -1, Shot = -1; static FVector Home = Ch->GetActorLocation();
			if (I != Last) { Last = I; Ch->TeleportTo(FVector(2000, 0, Home.Z), FRotator::ZeroRotator, false, true); WR->TryOn.Reset(); for (int32 k = 0; k < (int32)EArenaWear::Count; ++k) WR->TryOn.Add((EArenaWear)k, FName()); for (FName N : Sets[I]) if (const FArenaCosmetic* C = ArenaCosmetics::Find(N)) WR->TryOn.Add(C->Wear, N); }
			{ TArray<AActor*> All; UGameplayStatics::GetAllActorsOfClass(W, APawn::StaticClass(), All); for (AActor* A : All) if (A != Ch && A->GetName().Contains(TEXT("Enemy"))) { A->SetActorLocation(FVector(900, 0, 100)); A->SetActorHiddenInGame(true); A->CustomTimeDilation = 0.f; } TArray<AActor*> B; UGameplayStatics::GetAllActorsOfClass(W, AArenaMonster::StaticClass(), B); for (AActor* A : B) A->SetActorHiddenInGame(true); }
			// run in a circle, then stand
			if (P < 2.9f) Ch->AddMovementInput(FRotator(0, P * 120.f, 0).Vector()); 
			PC->ConsoleCommand(FString::Printf(TEXT("Arena.Aim %f"), P < 2.9f ? P * 120.f : 200.f)); static bool bF = false; if (P > 3.1f && !bF && I % 2 == 0) {}
			if (P > 1.2f && P < 1.25f) WR->OnDash();
			if (P > 3.0f && P < 3.05f) WR->OnKill(EArenaWeapon::Pistol, Ch->GetActorLocation() + FVector(60, 60, 0));
			PC->SetViewTarget(Cam.Get()); const FVector At = Ch->GetActorLocation() + FVector(0, 0, 10); const FVector From = At + (P < 2.6f ? FVector(-520, 0, 560) : FVector(-560, 300, 330)); Cam->SetActorLocationAndRotation(From, (At - From).Rotation());
			const float Tm[2] = { 1.5f, 3.6f };
			for (int32 k = 0; k < 2; ++k) if (P > Tm[k] && Shot < I * 2 + k) { Shot = I * 2 + k; FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s/hero_%02d.png"), *FPaths::ProjectSavedDir(), Shot), false, false); }
'''+t[b:]
t=t.replace('#include "Misc/Paths.h"','#include "Misc/Paths.h"\n#include "Misc/App.h"\n#include "ArenaWardrobe.h"\n#include "ArenaMonster.h"')
import sys
sets=sys.argv[1].split(';'); t=t.replace('SETLIST',' '.join('Add({ %s });'%', '.join('TEXT("%s")'%n for n in s.split(',')) for s in sets))
open('C:/Users/Droga/Documents/Unreal Projects/MCP_Test/Source/MCP_Test/Weapons/ArenaHeroTest.cpp','w',encoding='utf-8').write(t)
s=open('bt7.py').read(); i=s.index('if f:'); s=s[:i]+'''if f:
    o=Image.new('RGB',(2000,((len(f)+4)//5)*400))
    for i,k in enumerate(f):
        im=Image.open(k).convert('RGB'); im=im.crop((330,50,950,670)).resize((400,400)); o.paste(im,((i%5)*400,(i//5)*400))
    o.save(s+r'\\hs.png')
for l in open(q+r'\\Saved\\Logs\\MCP_Test.log',errors='replace'):
    if re.search('COSMETICS|Cosmetic ',l): print(l.strip()[:160])
'''
open('bt10.py','w').write(s)

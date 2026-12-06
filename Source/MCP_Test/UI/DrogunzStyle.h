// Drogunz UI style (2026-12-06): minimal black and white. Every colour the C++ UI uses goes through
// Mono(): it becomes a grey of the same brightness, strong colours (weapon colours, gold highlights)
// read as bright grey / white, and strong reds stay as the one accent: blood red.
#pragma once

#include "CoreMinimal.h"

namespace DrogunzStyle
{
	inline FLinearColor Mono(const FLinearColor& C)
	{
		const float Mx = FMath::Max3(C.R, C.G, C.B);
		const float Mn = FMath::Min3(C.R, C.G, C.B);
		const float Sat = Mx > 0.0001f ? (Mx - Mn) / Mx : 0.f;
		const bool bRed = Sat > 0.6f && C.R >= Mx - 0.001f && C.R > 3.f * FMath::Max(C.G, C.B); // deep reds only (blood, health, damage)
		if (bRed)
		{
			return FLinearColor(FMath::Clamp(Mx, 0.35f, 0.85f), 0.03f, 0.03f, C.A);
		}
		float L = 0.2126f * C.R + 0.7152f * C.G + 0.0722f * C.B;
		if (Sat > 0.35f && Mx > 0.3f) // a bright coloured highlight (not a tinted near-black)
		{
			L = FMath::Max(L, 0.6f + 0.35f * FMath::Min(Mx, 1.f)); // a coloured highlight reads as near-white
		}
		L = FMath::Clamp(L, 0.f, 1.f);
		return FLinearColor(L, L, L, C.A);
	}
}

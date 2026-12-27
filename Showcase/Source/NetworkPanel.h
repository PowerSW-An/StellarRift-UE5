#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class AHUD;
class UCanvas;

namespace StellarRift::NetworkPanel
{
	// Called only during AHUD::DrawHUD. No canvas or pawn retained across frames.
	void Draw(AHUD& Hud, UCanvas* Canvas);
}
#endif

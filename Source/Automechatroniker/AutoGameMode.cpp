// Grand Theft Automechatroniker

#include "AutoGameMode.h"
#include "HasanCharacter.h"

AAutoGameMode::AAutoGameMode()
{
	// Spawn Hasan at the PlayerStart. Later we swap this for BP_Hasan (a Blueprint child with his real mesh).
	DefaultPawnClass = AHasanCharacter::StaticClass();
}

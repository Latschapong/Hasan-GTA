// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AutoGameMode.generated.h"

/**
 * The rules of the game. For now it only says: "the player is Hasan".
 * Later it also picks the HUD, the player controller and the game state.
 */
UCLASS()
class AUTOMECHATRONIKER_API AAutoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAutoGameMode();
};

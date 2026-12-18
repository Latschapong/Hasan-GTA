// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AutoGameMode.generated.h"

class AHasanCar;

/**
 * The rules of the game. For now: "the player is Hasan" and "put a test car next to him".
 * Later it also picks the HUD, the player controller and the game state.
 */
UCLASS()
class AUTOMECHATRONIKER_API AAutoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAutoGameMode();

	virtual void StartPlay() override;

	/** Spawn a test car near the PlayerStart if the map has no car yet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
	bool bSpawnTestCar = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
	TSubclassOf<AHasanCar> TestCarClass;

	/** Where the test car appears, relative to the PlayerStart (cm: forward, right, up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
	FVector TestCarOffset = FVector(600.f, 300.f, 20.f);
};

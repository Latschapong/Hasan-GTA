// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "AutoPlayerSettings.generated.h"

/** Where the camera sits behind Hasan or the car (cm). */
struct FCameraDistance
{
	const TCHAR* Name;
	float ArmLength;
	float Rise;
};

/**
 * What the player likes, remembered between games (Saved/Config/.../GameUserSettings.ini).
 * Later the settings menu shows the same values.
 */
UCLASS(config = GameUserSettings)
class AUTOMECHATRONIKER_API UAutoPlayerSettings : public UObject
{
	GENERATED_BODY()

public:
	static UAutoPlayerSettings* Get();

	const FCameraDistance& GetCameraOnFoot() const;
	const FCameraDistance& GetCameraInCar() const;

	/** Near -> normal -> far -> very far -> near. Saves the choice and shows its name for a moment. */
	void NextCameraOnFoot();
	void NextCameraInCar();

private:
	void ShowAndSave(const FCameraDistance& Distance);

	/** 0 = near, 1 = normal, 2 = far, 3 = very far */
	UPROPERTY(config)
	int32 CameraOnFoot = 1;

	UPROPERTY(config)
	int32 CameraInCar = 1;
};

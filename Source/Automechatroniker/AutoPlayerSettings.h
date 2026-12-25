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

/** The rows of the settings on Hasan's phone */
enum class ESetting : uint8
{
	AimAssist,
	Subtitles,
	Shake,
	Rumble,
	Blood,
	Colours,
	CameraOnFoot,
	CameraInCar,
	AllWeapons
};

/** Only for whoever aims with a stick */
enum class EAimAssist : uint8
{
	Off,
	/** The stick gets slower near somebody and follows a little */
	Light,
	/** The gun finds somebody by itself and stays there */
	Strong
};

enum class EBloodAmount : uint8
{
	All,
	/** Nobody loses an arm, and there is a lot less of it */
	Less,
	None
};

/** What a colour in the picture says. Which one that is depends on what the player can tell apart. */
enum class EInk : uint8
{
	Good,
	Bad,
	/** Chosen, new, important */
	Mark,
	Breath
};

/**
 * What the player likes, remembered between games (Saved/Config/.../GameUserSettings.ini).
 * Changed in the app "Settings" on Hasan's phone.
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

	EAimAssist GetAimAssist() const;
	/** How large the text of a talk is: 1 = normal, 0 = there is none */
	float GetSubtitles() const;
	/** 0..1 */
	float GetShake() const;
	bool HasRumble() const;
	EBloodAmount GetBlood() const;
	/** Nothing has to be bought */
	bool HasAllWeapons() const;
	FLinearColor GetInk(EInk What) const;

	// ---- For the app ----
	static constexpr int32 NumSettings = 9;
	static const TCHAR* GetTitle(ESetting Which);
	/** What it does, as it is set now */
	const TCHAR* GetHelp(ESetting Which) const;
	const TCHAR* GetChoice(ESetting Which) const;
	/** The next choice of this row, and after the last one the first */
	void Next(ESetting Which);

private:
	void ShowAndSave(const FCameraDistance& Distance);
	const int32& GetValue(ESetting Which) const;

	/** 0 = near, 1 = normal, 2 = far, 3 = very far */
	UPROPERTY(config)
	int32 CameraOnFoot = 1;

	UPROPERTY(config)
	int32 CameraInCar = 1;

	/** The others: which of their choices, see AutoPlayerSettings.cpp */
	UPROPERTY(config)
	int32 AimAssist = 1;

	UPROPERTY(config)
	int32 Subtitles = 1;

	UPROPERTY(config)
	int32 CameraShake = 0;

	UPROPERTY(config)
	int32 PadRumble = 0;

	UPROPERTY(config)
	int32 Blood = 0;

	UPROPERTY(config)
	int32 Colours = 0;

	UPROPERTY(config)
	int32 AllWeapons = 0;
};

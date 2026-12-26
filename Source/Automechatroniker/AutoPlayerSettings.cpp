// Grand Theft Automechatroniker

#include "AutoPlayerSettings.h"

#include "Engine/Engine.h"

namespace
{
	constexpr int32 NumDistances = 4;

	const FCameraDistance OnFootDistances[NumDistances] = {
		{ TEXT("near"), 260.f, 60.f },
		{ TEXT("normal"), 380.f, 70.f },
		{ TEXT("far"), 560.f, 90.f },
		{ TEXT("very far"), 800.f, 120.f }
	};

	const FCameraDistance InCarDistances[NumDistances] = {
		{ TEXT("near"), 500.f, 125.f },
		{ TEXT("normal"), 650.f, 150.f },
		{ TEXT("far"), 900.f, 190.f },
		{ TEXT("very far"), 1250.f, 250.f }
	};

	struct FSettingRow
	{
		const TCHAR* Title;
		int32 NumChoices;
		const TCHAR* Choices[4];
		const TCHAR* Help[4];
	};

	/** In the order of ESetting */
	const FSettingRow SettingRows[UAutoPlayerSettings::NumSettings] = {
		{ TEXT("Aim help"), 3, { TEXT("off"), TEXT("light"), TEXT("strong") },
			{ TEXT("Nobody helps you."), TEXT("With a controller: slower near somebody, and it follows a little."), TEXT("With a controller: the gun finds somebody by itself and stays on them.") } },
		{ TEXT("Subtitles"), 3, { TEXT("off"), TEXT("on"), TEXT("large") },
			{ TEXT("Talks without text. The voices are not recorded yet!"), TEXT("What everybody says, as text."), TEXT("What everybody says, as larger text.") } },
		{ TEXT("Camera shake"), 3, { TEXT("full"), TEXT("half"), TEXT("off") },
			{ TEXT("Explosions and blows shake the picture."), TEXT("They shake it less."), TEXT("The picture never shakes.") } },
		{ TEXT("Rumble"), 2, { TEXT("on"), TEXT("off") },
			{ TEXT("The controller shakes in your hands."), TEXT("The controller stays quiet.") } },
		{ TEXT("Blood"), 3, { TEXT("all of it"), TEXT("less"), TEXT("none") },
			{ TEXT("As it was meant. Not for children, not for Mama."), TEXT("Less blood, and nobody loses an arm."), TEXT("No blood at all.") } },
		{ TEXT("Colours"), 3, { TEXT("normal"), TEXT("red-green"), TEXT("blue-yellow") },
			{ TEXT("Green is good, red is bad."), TEXT("For whoever mixes up red and green: blue is good, orange is bad."), TEXT("For whoever mixes up blue and yellow: teal is good, red is bad.") } },
		{ TEXT("Camera on foot"), NumDistances, { OnFootDistances[0].Name, OnFootDistances[1].Name, OnFootDistances[2].Name, OnFootDistances[3].Name },
			{ TEXT("Also with V or the View button."), TEXT("Also with V or the View button."), TEXT("Also with V or the View button."), TEXT("Also with V or the View button.") } },
		{ TEXT("Camera in cars"), NumDistances, { InCarDistances[0].Name, InCarDistances[1].Name, InCarDistances[2].Name, InCarDistances[3].Name },
			{ TEXT("Also with V or the View button."), TEXT("Also with V or the View button."), TEXT("Also with V or the View button."), TEXT("Also with V or the View button.") } },
		{ TEXT("Weapons"), 2, { TEXT("buy them"), TEXT("all of them") },
			{ TEXT("As it was meant: Cousin Edi sells them in Dietikon."), TEXT("For playing around: everything is yours at once.") } }
	};

	/** Somebody may have written anything into the file */
	int32 FindSettingChoice(ESetting Which, int32 Value)
	{
		return FMath::Clamp(Value, 0, SettingRows[static_cast<int32>(Which)].NumChoices - 1);
	}
}

UAutoPlayerSettings* UAutoPlayerSettings::Get()
{
	return GetMutableDefault<UAutoPlayerSettings>();
}

const int32& UAutoPlayerSettings::GetValue(ESetting Which) const
{
	switch (Which)
	{
	case ESetting::AimAssist: return AimAssist;
	case ESetting::Subtitles: return Subtitles;
	case ESetting::Shake: return CameraShake;
	case ESetting::Rumble: return PadRumble;
	case ESetting::Blood: return Blood;
	case ESetting::Colours: return Colours;
	case ESetting::CameraOnFoot: return CameraOnFoot;
	case ESetting::AllWeapons: return AllWeapons;
	default: return CameraInCar;
	}
}

const FCameraDistance& UAutoPlayerSettings::GetCameraOnFoot() const
{
	return OnFootDistances[FindSettingChoice(ESetting::CameraOnFoot, CameraOnFoot)];
}

const FCameraDistance& UAutoPlayerSettings::GetCameraInCar() const
{
	return InCarDistances[FindSettingChoice(ESetting::CameraInCar, CameraInCar)];
}

void UAutoPlayerSettings::NextCameraOnFoot()
{
	Next(ESetting::CameraOnFoot);
	ShowAndSave(GetCameraOnFoot());
}

void UAutoPlayerSettings::NextCameraInCar()
{
	Next(ESetting::CameraInCar);
	ShowAndSave(GetCameraInCar());
}

void UAutoPlayerSettings::ShowAndSave(const FCameraDistance& Distance)
{
	SaveConfig();
	if (GEngine)
	{
		const FString Text = FString::Printf(TEXT("Camera: %s"), Distance.Name);
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4712, /*Time*/ 1.5f, FColor::White, Text, true, FVector2D(2.f, 2.f));
	}
}

// ---------------------------------------------------------------------------------------------
// What the others ask
// ---------------------------------------------------------------------------------------------

EAimAssist UAutoPlayerSettings::GetAimAssist() const
{
	return static_cast<EAimAssist>(FindSettingChoice(ESetting::AimAssist, AimAssist));
}

float UAutoPlayerSettings::GetSubtitles() const
{
	const float Sizes[] = { 0.f, 1.f, 1.4f };
	return Sizes[FindSettingChoice(ESetting::Subtitles, Subtitles)];
}

float UAutoPlayerSettings::GetShake() const
{
	return 1.f - 0.5f * FindSettingChoice(ESetting::Shake, CameraShake);
}

bool UAutoPlayerSettings::HasRumble() const
{
	return FindSettingChoice(ESetting::Rumble, PadRumble) == 0;
}

EBloodAmount UAutoPlayerSettings::GetBlood() const
{
	return static_cast<EBloodAmount>(FindSettingChoice(ESetting::Blood, Blood));
}

bool UAutoPlayerSettings::HasAllWeapons() const
{
	return FindSettingChoice(ESetting::AllWeapons, AllWeapons) == 1;
}

FLinearColor UAutoPlayerSettings::GetInk(EInk What) const
{
	/** Normal, red-green, blue-yellow. Within a row they also differ in how bright they are */
	static const FLinearColor Inks[3][4] = {
		{ FLinearColor(0.12f, 0.5f, 0.13f), FLinearColor(0.85f, 0.05f, 0.03f), FLinearColor(1.f, 0.62f, 0.06f), FLinearColor(0.09f, 0.33f, 0.62f) },
		{ FLinearColor(0.03f, 0.26f, 0.8f), FLinearColor(0.95f, 0.3f, 0.f), FLinearColor(0.95f, 0.85f, 0.2f), FLinearColor(0.55f, 0.57f, 0.6f) },
		{ FLinearColor(0.f, 0.42f, 0.36f), FLinearColor(0.85f, 0.03f, 0.03f), FLinearColor(1.f, 0.36f, 0.5f), FLinearColor(0.55f, 0.57f, 0.6f) }
	};
	return Inks[FindSettingChoice(ESetting::Colours, Colours)][static_cast<int32>(What)];
}

// ---------------------------------------------------------------------------------------------
// The app
// ---------------------------------------------------------------------------------------------

const TCHAR* UAutoPlayerSettings::GetTitle(ESetting Which)
{
	return SettingRows[static_cast<int32>(Which)].Title;
}

const TCHAR* UAutoPlayerSettings::GetHelp(ESetting Which) const
{
	return SettingRows[static_cast<int32>(Which)].Help[FindSettingChoice(Which, GetValue(Which))];
}

const TCHAR* UAutoPlayerSettings::GetChoice(ESetting Which) const
{
	return SettingRows[static_cast<int32>(Which)].Choices[FindSettingChoice(Which, GetValue(Which))];
}

void UAutoPlayerSettings::Next(ESetting Which)
{
	int32& Value = const_cast<int32&>(GetValue(Which));
	Value = (FindSettingChoice(Which, Value) + 1) % SettingRows[static_cast<int32>(Which)].NumChoices;
	SaveConfig();
}

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AHUD;
class AMissions;
class UFont;

/** What a mission shows over the picture: subtitles, what to do now and where, how loud he is, the time left, choices, and how it ended. */
class FMissionScreen
{
public:
	/** Unit: pixels per line of a 1080 screen. Wide: the screen in those lines. bPhone: his phone covers the right side */
	void Draw(AHUD& NewHud, const AMissions& Missions, UFont* NewFont, float NewFontHeight, float NewUnit, float NewWide, bool bPhone);

private:
	void DrawMarkers(const AMissions& Missions);
	void DrawGoal(const AMissions& Missions);
	void DrawNoise(const AMissions& Missions);
	void DrawTalk(const AMissions& Missions);
	void DrawChoice(const AMissions& Missions);
	void DrawFailed(const AMissions& Missions);
	void DrawPassed(const AMissions& Missions);

	/** Around the middle at X. Returns how many lines it took */
	int32 Write(const FString& Text, const FLinearColor& Color, float X, float Y, float Size, float MaxWidth = 10000.f);
	void WriteLine(const FString& Text, const FLinearColor& Color, float Left, float Y, float Size);
	float Measure(const FString& Text, float Size);
	void Box(const FLinearColor& Color, float X, float Y, float Width, float Height);

	/** Only valid while drawing */
	AHUD* Hud = nullptr;
	UFont* Font = nullptr;
	float FontHeight = 1.f;
	float Unit = 1.f;
	float Wide = 1920.f;
	float Middle = 960.f;
};

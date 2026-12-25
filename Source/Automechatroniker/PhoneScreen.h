// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "HasanPhone.h"
#include "UObject/StrongObjectPtr.h"

class AHasanCharacter;
class AHUD;
class UFont;
class UTexture2D;
struct FLiveComment;

/** Draws Hasan's phone large into the corner of the picture, a short note when somebody writes, and how many people watch him live. */
class FPhoneScreen
{
public:
	/** bOnFoot: the player is him, not his car. Unit: pixels per line of a 1080 screen. Wide: the screen in those lines */
	void Draw(AHUD& NewHud, const AHasanCharacter& Hasan, bool bOnFoot, UFont* NewFont, float NewFontHeight, float NewUnit, float NewWide);

private:
	enum class EAlign : uint8
	{
		Left,
		Middle,
		Right
	};

	void DrawNews(const UHasanPhoneComponent& Phone, bool bOnFoot);
	void DrawLiveTag(const AHasanCharacter& Hasan);
	void DrawPhone(const AHasanCharacter& Hasan);

	// ---- The apps. Left and Top are the corner of the screen of the phone ----
	void DrawHome(const AHasanCharacter& Hasan);
	void DrawList(const UHasanPhoneComponent& Phone);
	void DrawChat(const UHasanPhoneComponent& Phone);
	void DrawFeed(const AHasanCharacter& Hasan);
	void DrawStream(const AHasanCharacter& Hasan);
	void DrawBank(const AHasanCharacter& Hasan);
	void DrawMap(const AHasanCharacter& Hasan);
	void DrawSave(const UHasanPhoneComponent& Phone);
	void DrawSettings(const UHasanPhoneComponent& Phone);
	void DrawCarCheck(const UHasanPhoneComponent& Phone);
	void DrawFit(const AHasanCharacter& Hasan);
	/** One line of a table */
	void DrawFact(const TCHAR* Name, const FString& Value, const FLinearColor& Color, float Y);
	void DrawHeader(const FString& Title, const FLinearColor& Color);
	void DrawFooter(const TCHAR* Text);
	void DrawAppIcon(EPhoneApp App, float X, float Y);
	/** One message. Bottom: where it ends. Returns where it begins; draws nothing if that is above Highest. */
	float DrawMessage(const FPhoneMessage& Message, float Bottom, float Highest);
	/** Returns where the next thing can go */
	float DrawComment(const FLiveComment& Comment, float Y, float Lowest);
	void DrawFace(EContact Who, float X, float Y, float Size);
	void DrawBadge(int32 Num, float X, float Y);
	void DrawButton(const TCHAR* Text, float Y, bool bChosen);

	void Write(const FString& Text, const FLinearColor& Color, float X, float Y, float Size, EAlign Align = EAlign::Left);
	float Measure(const FString& Text, float Size);
	/** Splits a text into lines that are not wider than this. Remembers it. */
	const TArray<FString>& Wrap(const FString& Text, float Width, float Size);
	/** The beginning of a text, as much as there is place */
	FString Shorten(const FString& Text, float Width, float Size);
	void Picture(const TStrongObjectPtr<UTexture2D>& What, float X, float Y, float Width, float Height, const FLinearColor& Color);
	void Box(const FLinearColor& Color, float X, float Y, float Width, float Height);
	void MakePictures();

	/** Only valid while drawing */
	AHUD* Hud = nullptr;
	UFont* Font = nullptr;
	float FontHeight = 1.f;
	float Unit = 1.f;
	float Wide = 1920.f;
	float Left = 0.f;
	float Top = 0.f;
	float Now = 0.f;

	/** The black edge of the phone, its camera, and the cracks in the glass */
	TStrongObjectPtr<UTexture2D> Frame;
	/** A filled circle */
	TStrongObjectPtr<UTexture2D> Dot;
	/** What Kevin sends */
	TStrongObjectPtr<UTexture2D> Photos[4];
	bool bHasPictures = false;

	struct FWrapped
	{
		FString Text;
		float Width = 0.f;
		float Size = 0.f;
		TArray<FString> Lines;
	};
	/** The texts of the last pictures, so that not every word is measured again and again */
	TArray<FWrapped> Wrapped;
	int32 NextWrapped = 0;
};

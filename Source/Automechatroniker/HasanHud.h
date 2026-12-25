// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "HasanWeapons.h"
#include "MissionScreen.h"
#include "PhoneScreen.h"
#include "UObject/StrongObjectPtr.h"

class AHasanCharacter;
class AHUD;
class UFont;
class UTexture2D;

/**
 * Everything about Hasan himself that is drawn over the picture: health bar, weapon in his hand, weapon wheel, the trunk, short notes,
 * and the black picture when he is knocked out. The little pictures of the weapons are made from their 3D models, once.
 */
class FHasanHud
{
public:
	/** bOnFoot: the player is him, not his car */
	void Draw(AHUD& NewHud, const AHasanCharacter& Hasan, bool bOnFoot, float Width, float Height);

private:
	enum class EAlign : uint8
	{
		Left,
		Middle,
		Right
	};

	void DrawHealth(const AHasanCharacter& Hasan);
	void DrawGun(const UHasanWeaponsComponent& Weapons);
	void DrawWheel(const UHasanWeaponsComponent& Weapons);
	void DrawTrunk(const AHasanCharacter& Hasan);
	void DrawRadio(const AHasanCharacter& Hasan);
	void DrawNotes(const AHasanCharacter& Hasan);
	/** What he has, after every change and beside the weapon wheel */
	void DrawMoney(const AHasanCharacter& Hasan, bool bOnFoot);
	/** A letter from the authorities, with the picture of the speed camera */
	void DrawLetter(const AHasanCharacter& Hasan);
	/** What people say, above their heads. */
	void DrawTalk(const AHasanCharacter& Hasan);
	/** The slow motion: a warm edge, and what breaks easily is marked */
	void DrawInstinct(const AHasanCharacter& Hasan);
	/** Four corners around a place in the world. Size: in cm there */
	void Mark(const FVector& Place, double Size, const FLinearColor& Color);
	void DrawKnockout(const AHasanCharacter& Hasan);
	/** How badly the police want him */
	void DrawStars(const AHasanCharacter& Hasan);

	/** Size and Y are for a screen with 1080 lines, Y is the top of the letters. */
	void Write(const FString& Text, const FLinearColor& Color, float X, float Y, float Size, EAlign Align, bool bShadow = true);
	void Picture(const TStrongObjectPtr<UTexture2D>& What, float X, float Y, float Width, float Height, const FLinearColor& Color, float Turn = 0.f);
	void Box(const FLinearColor& Color, float X, float Y, float Width, float Height);
	void MakePictures();

	/** Only valid while drawing */
	AHUD* Hud = nullptr;
	UFont* Font = nullptr;
	float FontHeight = 0.f;
	/** Pixels per line of a 1080 screen, and the size of the screen in those lines */
	float Unit = 1.f;
	float Wide = 1920.f;
	float High = 1080.f;

	TStrongObjectPtr<UTexture2D> Icons[UHasanWeaponsComponent::NumSlots];
	/** One piece of the wheel, the one at the bottom */
	TStrongObjectPtr<UTexture2D> Piece;
	/** Two stars: filled, and only the edge */
	TStrongObjectPtr<UTexture2D> Star[2];
	/** Dark towards the edges of the screen */
	TStrongObjectPtr<UTexture2D> Edges;
	bool bHasPictures = false;

	FPhoneScreen PhoneScreen;
	FMissionScreen MissionScreen;
};

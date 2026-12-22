// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AHUD;
class AIslandMap;
class APawn;
class APlayerController;
class UCanvas;
class UTexture2D;
class UWorld;

/**
 * Minimap, name of the place and the big map (M or the Menu button). AAutoHud draws it.
 * The picture is Art/Textures/T_MapOverview.jpg, painted by Tools/Map/overview.py.
 */
class FHudMap
{
public:
	/** Once per frame. True while the big map covers the screen: then nothing else needs drawing. */
	bool Draw(AHUD& Hud, UCanvas& Canvas);

private:
	void DrawMinimap(AHUD& Hud, UCanvas& Canvas, const APawn& Pawn, const FVector2D& Here, float CameraYaw, float PawnYaw);
	void DrawPlace(AHUD& Hud, UCanvas& Canvas);
	void DrawBigMap(AHUD& Hud, UCanvas& Canvas, const APlayerController& Player, const FVector2D& Here, float PawnYaw);
	void SetOpen(UWorld& World, bool bNewOpen, const FVector2D& Here);

	TWeakObjectPtr<AIslandMap> Island;
	TWeakObjectPtr<UTexture2D> Picture;
	bool bSearched = false;

	bool bOpen = false;
	FVector2D Center = FVector2D::ZeroVector;   // middle of the big map, map metres
	float Zoom = 1.f;
	float MetersPerPixel = 1.f;                 // of the minimap, follows the speed
};

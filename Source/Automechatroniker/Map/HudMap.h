// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "RoadRoute.h"

class AHUD;
class AIslandMap;
class APawn;
class APlayerController;
class UCanvas;
class UTexture2D;
class UWorld;

/**
 * Minimap, name of the place and the big map (M or the Menu button). AAutoHud draws it.
 * On the big map you can choose a place to go to; both maps then show the way along the streets.
 * The picture is Art/Textures/T_MapOverview.jpg, painted by Tools/Map/overview.py.
 */
class FHudMap
{
public:
	/** Once per frame. True while the big map covers the screen: then nothing else needs drawing. */
	bool Draw(AHUD& Hud, UCanvas& Canvas);

	/** For the phone: north is up, Hasan in the middle. Area: screen pixels. False if there is no island. */
	bool DrawInto(AHUD& Hud, UCanvas& Canvas, const FBox2D& Area, float MetersWide);

	/** Where he wants to go, in the world. For a saved game. */
	bool GetWaypoint(FVector& OutPlace) const;
	/** The way there is planned as soon as the map is there. */
	void SetWaypoint(const FVector& Place) { Restored = Place; }

private:
	/** Looks for the island and its picture. */
	bool FindIsland(UWorld& World);
	void DrawMinimap(AHUD& Hud, UCanvas& Canvas, const APawn& Pawn, const FVector2D& Here, float CameraYaw, float PawnYaw);
	void DrawPlace(AHUD& Hud, UCanvas& Canvas);
	void DrawBigMap(AHUD& Hud, UCanvas& Canvas, const APlayerController& Player, const FVector& Place, float PawnYaw);
	void SetOpen(UWorld& World, bool bNewOpen, const FVector2D& Here);

	void SetTarget(const FVector2D& Place, const FVector& From);
	void ClearTarget();
	/** The goal of a mission goes before the place he has chosen himself, which comes back afterwards. */
	void FollowMission(const FVector& Place);
	/** Notices when he is there, and finds a new way when he drives another one. */
	void UpdateRoute(const FVector& Place);

	TWeakObjectPtr<AIslandMap> Island;
	TWeakObjectPtr<UTexture2D> Picture;
	bool bSearched = false;

	bool bOpen = false;
	FVector2D Center = FVector2D::ZeroVector;   // middle of the big map, map metres
	float Zoom = 1.f;
	float MetersPerPixel = 1.f;                 // of the minimap, follows the speed

	TOptional<FVector2D> Target;                // where he wants to go, map metres
	TOptional<FVector> Restored;                // see SetWaypoint
	bool bForMission = false;                   // the target is the goal of a mission
	TOptional<FVector2D> MissionGoal;
	TOptional<FVector2D> OwnTarget;             // what he had chosen before that
	FRoadRoute Route;
	float NextPlan = 0.f;                       // seconds until it may look for a new way again
	float ArrivedTime = 0.f;                    // how long the message is still shown
	TOptional<FVector2D> Pointer;               // on the big map, screen pixels
};

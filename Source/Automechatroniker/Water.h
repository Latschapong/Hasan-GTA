// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** Lakes and rivers. Whoever makes the land tells where its water is. Without anybody who does, everything is dry. */
namespace Water
{
	/**
	 * Finder: true if there is water at this place, and how high its surface is (cm). The surface may be above or below the place.
	 * It has to say no for places inside or below the ground (cellars, rooms below the map).
	 */
	void SetFinder(const TFunction<bool(const UWorld* World, const FVector& Place, double& OutSurface)>& Finder);

	bool Find(const UWorld* World, const FVector& Place, double& OutSurface);

	/** How far below the surface this place is (cm). 0 = dry, or above it */
	double GetDepth(const UWorld* World, const FVector& Place);
}

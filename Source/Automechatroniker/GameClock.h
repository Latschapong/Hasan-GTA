// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** What time it is in the game, for everything that has opening hours. Whoever moves the sun tells it. Without a sun it is always early afternoon. */
namespace GameClock
{
	/** Finder: 0..24, or below 0 if there is no clock in this world */
	void SetFinder(const TFunction<double(const UWorld* World)>& Finder);

	/** Whoever moves the sun can also put it somewhere else, for missions that begin in the evening. Without one nothing happens. */
	void SetSetter(const TFunction<void(UWorld* World, double Hour)>& Setter);
	void SetHour(UWorld* World, double Hour);

	/** 0..24 */
	double GetHour(const UWorld* World);

	/** Offices are closed and most people asleep */
	bool IsNight(const UWorld* World);
}

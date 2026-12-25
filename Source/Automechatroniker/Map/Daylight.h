// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** Where the sun and the moon stand over Zurich. Pure numbers without Unreal objects. */
namespace Daylight
{
	/** Towards the sun: X east, Y north, Z up. Hour: 0 to 24. A day in late August: up at about 6:30, down at about 20:15. */
	FVector ToSun(double Hour);

	/** Towards the moon. It is full and stands in the sky all night. */
	FVector ToMoon(double Hour);

	/** 0 while the sun is up, 1 once it is dark. */
	float Darkness(double Hour);

	/** Share of the flats with light: many in the evening, hardly any at three in the morning. 0 by day. */
	float LitWindows(double Hour);

	/** The same for shops: until late in the evening. */
	float LitShops(double Hour);
}

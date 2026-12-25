// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** Everything from 0 (none) to 1 (as much as there can be). */
struct FWeatherAt
{
	float Clouds = 0.f;
	float Rain = 0.f;
	float Fog = 0.f;
};

/**
 * What the weather does where and when. Every region has its own: it can rain in Zurich while the sun shines in Luzern.
 * On some mornings fog lies in the Limmattal, and up in the Alps you stand above it. Pure numbers without Unreal objects.
 */
namespace WeatherPlan
{
	/** Hours: since the game began at midnight of the first day. Place in map metres. */
	FWeatherAt Find(double Hours, const FVector& Place, uint32 Seed);
}

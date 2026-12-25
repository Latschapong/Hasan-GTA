// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** Where cows and goats can stand. No Unreal objects in here, so it can be tested without Unreal. */
namespace Meadows
{
	/** The map is divided into squares with at most one herd each (metres). */
	inline constexpr double Square = 150.0;

	struct FHerdPlace
	{
		/** Middle, map metres */
		double X = 0.0, Y = 0.0;
		float Range = 0.f;
		int32 Num = 0;
		bool bGoats = false;
	};

	/** Grass, not steep, and nothing on it: no road, house, tree or water. */
	bool IsFree(const FIslandData& Data, double X, double Y);

	/** Always the same answer for the same square. False if no herd lives there. */
	bool FindHerd(const FIslandData& Data, int32 SquareX, int32 SquareY, FHerdPlace& Out);
}

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** Crates beside the halls of the works. No Unreal objects in here, so it can be tested without Unreal. */
namespace Yards
{
	struct FCratePlace
	{
		double X = 0.0, Y = 0.0;   // map metres
		float Yaw = 0.f;           // radians, counterclockwise seen from above
		/** One or two on top of each other */
		int32 Num = 1;
	};

	/** Always the same answer for the same house. Empty for most of them. */
	void FindCrates(const FIslandData& Data, int32 House, TArray<FCratePlace>& Out);
}

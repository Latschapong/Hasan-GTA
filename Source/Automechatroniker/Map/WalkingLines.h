// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** Where people walk on the island: the middle of the pavements. No Unreal objects, so it can be tested on its own. */
namespace WalkingLines
{
	/** Half the width that people have on a pavement (metres). */
	constexpr float HalfWidth = 0.6f;

	/** One line for each pavement of the tiles around a place, in map metres. The lines stop at junctions and level crossings. */
	void Find(const FIslandData& Data, const FVector& Near, double Radius, TArray<TArray<FVector>>& Out);
}

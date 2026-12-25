// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** Where the police have put their speed cameras. No Unreal objects in here, so it can be tested without Unreal. */
namespace Radars
{
	struct FRadar
	{
		/** The foot, on the right side of the road. Map metres */
		FVector Place = FVector::ZeroVector;
		/** Towards the cars that come: radians, counterclockwise seen from above */
		float Yaw = 0.f;
		float LimitKmh = 50.f;
		FString Road;
	};

	/** As on the signs, see Tools/Map/street.py */
	float LimitOf(const FIslandRoad& Road);
	/** Two in every town, some in the country and on the motorway. Always the same ones. */
	void Find(const FIslandData& Data, TArray<FRadar>& Out);
}

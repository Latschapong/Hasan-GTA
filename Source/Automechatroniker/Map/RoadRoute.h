// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class FIslandData;

/**
 * The way along the streets to a place, for the minimap and the big map.
 * It looks for the fastest way, not the shortest: motorways and main roads count as faster than small streets.
 */
class FRoadRoute
{
public:
	/** From a place (map metres, with height, so that a bridge is not mistaken for the road below it) to another one. False if no road leads there. */
	bool Plan(const FIslandData& Data, const FVector& From, const FVector2D& To);

	void Clear();

	/** Notices how far he has come. Returns how far he is beside the route (metres). */
	double Follow(const FVector2D& Here);

	bool IsEmpty() const { return Points.Num() < 2; }

	/** Metres that are left. */
	float GetRemaining() const { return IsEmpty() ? 0.f : Along.Last() - Passed; }

	/** The rest of the way as a line, beginning where he is now on the road. */
	TArray<FVector2D> GetRest() const;

private:
	/** A place on a road. */
	struct FSpot
	{
		int32 Road = INDEX_NONE;
		float Along = 0.f;
	};

	/** Which roads meet where. Only once, the roads never change. */
	void Connect(const FIslandData& Data);
	static FSpot Nearest(const FIslandData& Data, const FVector2D& Place, const double* Height);
	/** Adds a piece of a road, also backwards. */
	void AddPiece(const FIslandData& Data, int32 Road, float From, float To);

	TArray<int32> StartNode;            // per road, INDEX_NONE for tracks
	TArray<int32> EndNode;
	TArray<TArray<int32>> RoadsAt;      // per junction

	TArray<FVector2D> Points;
	TArray<float> Along;                // metres from the start, per point
	int32 Current = 0;                  // the piece he is on
	float Passed = 0.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** One line of the railway, with one train that goes to and fro on it. Map metres. */
struct FRailLine
{
	TArray<FVector> Points;
	TArray<float> Along;   // metres from the start, per point
	/** Seconds: so that not all trains leave at the same time */
	double Delay = 0.0;

	/** A place on the top of the rails. */
	FVector At(double Where) const;
	double Length() const { return Along.Last(); }
};

struct FTrainNow
{
	/** The middle of the train along its line */
	double Along = 0.0;
	/** Metres per second, negative on the way back */
	double Speed = 0.0;
};

/** A place where a barrier closes. */
struct FRailGate
{
	/** Number in FIslandData::Things */
	int32 Thing = INDEX_NONE;
	int32 Line = INDEX_NONE;
	float Along = 0.f;
};

/** Where trains go and when. Knows the whole timetable, so nobody has to drive them. No Unreal objects, so it can be tested on its own. */
class FRailLines
{
public:
	static constexpr double CarLength = 17.6, CarGap = 0.7;   // metres
	static constexpr int32 NumCars = 3;
	static constexpr double TrainLength = NumCars * CarLength + (NumCars - 1) * CarGap;
	static constexpr double WarnSeconds = 9.0;

	void Connect(const FIslandData& Data);

	/** Time: seconds since the start of the game */
	static FTrainNow Find(const FRailLine& Line, double Time);
	/** Is a train on this crossing, or will it be there in a moment? */
	bool IsClosed(const FRailGate& Gate, double Time) const;

	TArray<FRailLine> Lines;
	TArray<FRailGate> Gates;
};

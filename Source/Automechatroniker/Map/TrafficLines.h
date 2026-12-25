// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** Where two or more roads meet, as one car drives through. */
struct FTrafficCrossing
{
	int32 Node = INDEX_NONE;
	/** Road and direction: who comes from the same lane simply follows */
	int32 FromLane = INDEX_NONE;
	/** Metres along the way of the car */
	float From = 0.f;
	float To = 0.f;
	/** Who goes first: 0 = roundabout or straight on along the main road, 1 = left turn off it, 2 = gives way, 3 = gives way and turns left */
	int32 Rank = 0;
	/** 1 = right, -1 = left, 0 = straight on */
	int32 Turn = 0;
	bool bGranted = false;
	/** On the motorway: does not ask, the others wait */
	bool bAlways = false;
};

struct FTrafficPoint
{
	FVector Place = FVector::ZeroVector;
	float Along = 0.f;
	/** How fast one can drive here, in metres per second */
	float Pace = 0.f;
};

/** The way of one car: the right lane of one road after the other. Grows at the front. */
struct FTrafficWay
{
	TArray<FTrafficPoint> Points;
	TArray<FTrafficCrossing> Crossings;
	/** The road at the end of the points, and how far they go along it (in the direction of the car) */
	int32 Road = INDEX_NONE;
	bool bForward = true;
	float RoadDone = 0.f;
	/** On the motorway: the left lane */
	bool bFastLane = false;
	/** The road ends here. */
	bool bFinished = false;
};

/** All lanes of the island. No Unreal objects, so it can be tested on its own. Map metres. */
class FTrafficLanes
{
public:
	/** Finds out which roads meet and where cars are parked. */
	void Connect(const FIslandData& InData);

	/** Along: as the road was drawn, for both directions. False if nobody drives there. */
	bool Start(int32 Road, bool bForward, float Along, FRandomStream& Dice, FTrafficWay& Out) const;
	/** Adds roads until the way is known up to here, and forgets what lies far behind. */
	void Extend(FTrafficWay& Way, float Along, float Ahead, FRandomStream& Dice) const;

	/** The lane next to a place. Facing: prefers the one that goes this way. False if there is no road within Reach metres. */
	bool FindLane(const FVector& Place, const FVector2D& Facing, double Reach, int32& OutRoad, bool& bOutForward, float& OutAlong) const;
	/** The quickest way along the lanes, also over the motorway. Ends at the place next to the goal. */
	bool FindRoute(const FVector& From, const FVector2D& Facing, const FVector& To, FTrafficWay& Out) const;

	/** A random place on a road, the busy ones more often. False if there is none. */
	bool FindPlace(const FVector& Near, double Nearest, double Furthest, FRandomStream& Dice, int32& OutRoad, float& OutAlong, FVector& OutPlace) const;

private:
	/** Cars stand on one side of the road. */
	struct FParkedRow
	{
		float From;
		float To;
		float Side;   // 1 = left of the road, -1 = right
	};

	struct FEnd
	{
		int32 Road;
		bool bAtStart;
	};

	void ConnectSlipRoads();
	bool IsRing(int32 Road) const { return Ring[Road] != 0; }
	bool MayDrive(int32 Road, bool bForward) const;
	/** In the direction of the car. */
	FVector PlaceOnRoad(int32 Road, bool bForward, double Along, FVector2D* OutWay = nullptr) const;
	/** ... in the middle of its lane */
	FVector PlaceOnLane(int32 Road, bool bForward, bool bFast, double Along, FVector2D* OutWay = nullptr) const;
	double LaneOffset(int32 Road, bool bForward, bool bFast, double Along) const;
	float RoadPace(int32 Road, bool bFast) const;
	/** Which road comes next: INDEX_NONE at a dead end. */
	int32 ChooseNext(const FTrafficWay& Way, int32 Node, FRandomStream& Dice, bool& bOutForward) const;
	/** The rest of the last road, and through the junction to the next one. */
	void AddNext(FTrafficWay& Way, int32 Node, int32 Next, bool bNextForward) const;
	void AddPoint(FTrafficWay& Way, const FVector& Place, float Pace) const;
	void AddLane(FTrafficWay& Way, double Until) const;
	static void LimitPace(FTrafficWay& Way);

	const FIslandData* Data = nullptr;
	TArray<TArray<FEnd>> Nodes;
	TArray<int32> StartNode;
	TArray<int32> EndNode;
	TArray<uint8> Ring;   // 0 = no, 1 = counterclockwise as drawn, 2 = drawn the other way
	TArray<uint8> Slip;   // slip roads: 1 = driven as drawn, 2 = the other way, 0 = all other roads
	TArray<float> SlipJoin;   // and this far from the motorway's end they lie on its right lane
	TArray<TArray<FParkedRow>> Parked;
};

/** Something on the road. Map metres and metres per second. */
struct FTrafficThing
{
	FVector Place = FVector::ZeroVector;
	FVector2D Way = FVector2D(1.0, 0.0);
	FVector2D Speed = FVector2D(0.0, 0.0);
	bool bPerson = false;
	/** A closed barrier at the tracks. Place: the middle of the lane, Way: whoever drives in this direction waits */
	bool bGate = false;
	/** One of the cars in FTrafficDrivers, INDEX_NONE for all others */
	int32 Driver = INDEX_NONE;
};

struct FTrafficDriver
{
	// ---- What it knows about its car ----
	FVector Place = FVector::ZeroVector;
	FVector2D Facing = FVector2D(1.0, 0.0);
	float Speed = 0.f;
	/** Not driving at the moment: after a crash */
	bool bResting = false;

	// ---- What it does: pedals 0..1, steering in degrees at the front wheels, positive = right ----
	float Throttle = 0.f;
	float Brake = 0.f;
	float SteerDegrees = 0.f;
	/** Stands and holds the car with the handbrake */
	bool bHold = false;
	/** 1 = right, -1 = left */
	int32 Indicator = 0;
	/** Somebody stands in the way who is not waiting at a junction. Seconds */
	float Blocked = 0.f;
	/** Seconds without moving, for whatever reason */
	float Waiting = 0.f;
	/** How far the car is from its lane */
	float OffLane = 0.f;

	FTrafficWay Way;
	float Along = 0.f;
	float Style = 1.f;
	/** Drives around something: metres to the left of the lane */
	float Swerve = 0.f;
	float WantedSwerve = 0.f;
	float SwerveUntil = 0.f;
	/** Number of the thing that it overtakes while that moves, INDEX_NONE = nothing */
	int32 Overtakes = INDEX_NONE;
	/** Somebody with a siren wants to get past: to the right, and slowly */
	bool bMakesRoom = false;
	float OvertakePause = 0.f;
	/** 0..1: how much Hasan gets on their nerves. Then they tailgate, honk and overtake where they should not. */
	float Anger = 0.f;
	/** Seconds right behind somebody who is much slower */
	float HeldUp = 0.f;
};

/** Everybody who drives by themselves: follows the lane, keeps the distance, gives way. Also without Unreal objects. */
class FTrafficDrivers
{
public:
	TArray<FTrafficDriver> Drivers;

	void Update(const FTrafficLanes& Lanes, const TArray<FTrafficThing>& Things, float DeltaSeconds, FRandomStream& Dice);

private:
	static FVector PlaceAt(const FTrafficDriver& Driver, float Along);
	static bool Meet(const FTrafficDriver& A, const FTrafficCrossing& CrossingA, const FTrafficDriver& B, const FTrafficCrossing& CrossingB);
	void AskForWay(int32 Index, const TArray<FTrafficThing>& Things);
	/** Free metres in front of the car until the next thing on its line, and how fast that goes away from us. */
	float FindGap(int32 Index, const TArray<FTrafficThing>& Things, float Reach, float Shift, float& OutSpeed, int32& OutThing) const;
	void Drive(int32 Index, const TArray<FTrafficThing>& Things, float DeltaSeconds);
	/** Would it bump into something within the next metres if the front wheels stay like this? */
	static bool Touches(const FTrafficDriver& Me, const TArray<FTrafficThing>& Things, float SteerDegrees);
};

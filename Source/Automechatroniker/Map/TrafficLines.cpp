// Grand Theft Automechatroniker

#include "TrafficLines.h"

namespace
{
	constexpr double PointGap = 2.0;
	constexpr double TrafficCarHalfLength = 2.05;
	constexpr double TrafficCarHalfWidth = 0.86;
	constexpr double TrafficWheelBase = 2.5;
	constexpr float CurveAcceleration = 2.6f;
	constexpr float GentleBraking = 2.4f;
	/** From the middle of the road to the middle of the car */
	constexpr double BesideParkedCars = 0.48;
	constexpr double MotorwaySlowLane = 6.22;
	constexpr double ParkedOpposite = 2.7;

	double CrossOf(const FVector2D& A, const FVector2D& B)
	{
		return A.X * B.Y - A.Y * B.X;
	}

	double DotOf(const FVector2D& A, const FVector2D& B)
	{
		return A.X * B.X + A.Y * B.Y;
	}

	double FlatDistance(const FVector& A, const FVector& B)
	{
		return FVector2D(A.X - B.X, A.Y - B.Y).Size();
	}

	double EaseLane(double Share)
	{
		const double T = FMath::Clamp(Share, 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	/** Turning from one direction to the other, in degrees. Positive = to the left. */
	double TurnBetween(const FVector2D& From, const FVector2D& To)
	{
		return FMath::Atan2(static_cast<float>(CrossOf(From, To)), static_cast<float>(DotOf(From, To))) * 180.0 / UE_DOUBLE_PI;
	}

	FTrafficPoint PointAt(const TArray<FTrafficPoint>& Points, float Along)
	{
		int32 Low = 0, High = Points.Num() - 1;
		while (High - Low > 1)
		{
			const int32 Middle = (Low + High) / 2;
			(Points[Middle].Along <= Along ? Low : High) = Middle;
		}
		const FTrafficPoint& A = Points[Low];
		const FTrafficPoint& B = Points[High];
		const float Share = FMath::Clamp((Along - A.Along) / FMath::Max(B.Along - A.Along, 0.001f), 0.f, 1.f);
		FTrafficPoint Result;
		Result.Place = A.Place + (B.Place - A.Place) * Share;
		Result.Along = Along;
		Result.Pace = A.Pace + (B.Pace - A.Pace) * Share;
		return Result;
	}
}

// ---------------------------------------------------------------------------------------------
// Lanes
// ---------------------------------------------------------------------------------------------

void FTrafficLanes::Connect(const FIslandData& InData)
{
	Data = &InData;
	const int32 NumRoads = Data->Roads.Num();
	Nodes.Reset();
	StartNode.Init(INDEX_NONE, NumRoads);
	EndNode.Init(INDEX_NONE, NumRoads);
	Ring.Init(0, NumRoads);
	Parked.Reset();
	Parked.SetNum(NumRoads);

	// Roads that meet end at exactly the same point
	TMap<FIntPoint, int32> Known;
	const auto NodeAt = [&](const FVector3f& Point, int32 Road, bool bAtStart)
	{
		const FIntPoint Key(FMath::RoundToInt32(Point.X * 10.f), FMath::RoundToInt32(Point.Y * 10.f));
		const int32* Found = Known.Find(Key);
		const int32 Node = Found ? *Found : Nodes.Num();
		if (!Found)
		{
			Known.Add(Key, Node);
			Nodes.SetNum(Node + 1);
		}
		Nodes[Node].Add(FEnd{ Road, bAtStart });
		return Node;
	};
	for (int32 Index = 0; Index < NumRoads; ++Index)
	{
		const FIslandRoad& Road = Data->Roads[Index];
		if (Road.Kind == EIslandRoad::Rail)
		{
			continue;
		}
		StartNode[Index] = NodeAt(Road.Points[0], Index, true);
		EndNode[Index] = NodeAt(Road.Points.Last(), Index, false);
		if (Road.TrimStart > 500.f)
		{
			// A piece of a roundabout
			double Bend = 0.0;
			for (int32 Point = 1; Point + 1 < Road.Points.Num(); ++Point)
			{
				const FVector3f A = Road.Points[Point] - Road.Points[Point - 1], B = Road.Points[Point + 1] - Road.Points[Point];
				Bend += A.X * B.Y - A.Y * B.X;
			}
			Ring[Index] = Bend >= 0.0 ? 1 : 2;
		}
	}

	ConnectSlipRoads();

	// Where cars are parked the lane is narrower
	for (const FIslandThing& Thing : Data->Things)
	{
		if (Thing.Kind != EIslandThing::ParkingSpace)
		{
			continue;
		}
		double Best = 4.5;
		int32 BestRoad = INDEX_NONE;
		float BestAlong = 0.f, BestSide = 1.f;
		const auto Look = [&](const FIslandRoadPiece& Piece)
		{
			const FIslandRoad& Road = Data->Roads[Piece.Road];
			if (Road.Kind != EIslandRoad::Street)
			{
				return;
			}
			for (int32 Point = Piece.First; Point < Piece.Last; ++Point)
			{
				const FVector2D A(Road.Points[Point].X, Road.Points[Point].Y);
				const FVector2D Step(Road.Points[Point + 1].X - A.X, Road.Points[Point + 1].Y - A.Y);
				const FVector2D There(Thing.X - A.X, Thing.Y - A.Y);
				const double Share = FMath::Clamp(DotOf(There, Step) / FMath::Max(DotOf(Step, Step), 1.e-6), 0.0, 1.0);
				const double Distance = FVector2D(There.X - Step.X * Share, There.Y - Step.Y * Share).Size();
				if (Distance < Best)
				{
					Best = Distance;
					BestRoad = Piece.Road;
					BestAlong = Road.Along[Point] + static_cast<float>(Share) * (Road.Along[Point + 1] - Road.Along[Point]);
					BestSide = CrossOf(Step, There) > 0.0 ? 1.f : -1.f;
				}
			}
		};
		for (int32 TileY = Data->TileOf(Thing.Y - 5.0); TileY <= Data->TileOf(Thing.Y + 5.0); ++TileY)
		{
			for (int32 TileX = Data->TileOf(Thing.X - 5.0); TileX <= Data->TileOf(Thing.X + 5.0); ++TileX)
			{
				for (const FIslandRoadPiece& Piece : Data->Tile(TileX, TileY).Roads)
				{
					Look(Piece);
				}
			}
		}
		if (BestRoad != INDEX_NONE)
		{
			Parked[BestRoad].Add(FParkedRow{ BestAlong - 4.f, BestAlong + 4.f, BestSide });
		}
	}
}

void FTrafficLanes::ConnectSlipRoads()
{
	Slip.Init(0, Data->Roads.Num());
	SlipJoin.Init(0.f, Data->Roads.Num());
	for (const TArray<FEnd>& Ends : Nodes)
	{
		const FEnd* Fast = nullptr;
		for (const FEnd& End : Ends)
		{
			Fast = Data->Roads[End.Road].Kind == EIslandRoad::Motorway ? &End : Fast;
		}
		if (!Fast)
		{
			continue;
		}
		FVector2D Main;
		const FVector Middle = PlaceOnRoad(Fast->Road, Fast->bAtStart, 0.0, &Main);
		for (const FEnd& End : Ends)
		{
			const FIslandRoad& Road = Data->Roads[End.Road];
			if (Road.Kind != EIslandRoad::Link)
			{
				continue;
			}
			// The slip road begins in the middle of the motorway and moves over to the lane beside it
			double Along = 0.0, Aside = 0.0, Ahead = 0.0;
			while (FMath::Abs(Aside) < MotorwaySlowLane && Along < Road.Along.Last() * 0.6)
			{
				Along += 1.0;
				const FVector Place = PlaceOnRoad(End.Road, End.bAtStart, Along);
				const FVector2D There(Place.X - Middle.X, Place.Y - Middle.Y);
				Aside = CrossOf(Main, There);
				Ahead = DotOf(Main, There);
			}
			// On the right the cars go with Main, on the left against it. Away from here is an exit, towards here an entry
			const bool bAway = (Aside < 0.0) == (Ahead > 0.0);
			Slip[End.Road] = bAway == End.bAtStart ? 1 : 2;
			SlipJoin[End.Road] = static_cast<float>(Along);
		}
	}
}

bool FTrafficLanes::MayDrive(int32 Road, bool bForward) const
{
	const EIslandRoad Kind = Data->Roads[Road].Kind;
	if (Kind == EIslandRoad::Link)
	{
		return Slip[Road] == (bForward ? 1 : 2);
	}
	return Kind != EIslandRoad::Rail && (Ring[Road] == 0 || (Ring[Road] == 1) == bForward);
}

FVector FTrafficLanes::PlaceOnRoad(int32 RoadIndex, bool bForward, double Along, FVector2D* OutWay) const
{
	const FIslandRoad& Road = Data->Roads[RoadIndex];
	const float Where = static_cast<float>(FMath::Clamp(bForward ? Along : Road.Along.Last() - Along, 0.0, static_cast<double>(Road.Along.Last())));
	int32 Low = 0, High = Road.Points.Num() - 1;
	while (High - Low > 1)
	{
		const int32 Middle = (Low + High) / 2;
		(Road.Along[Middle] <= Where ? Low : High) = Middle;
	}
	const FVector A(Road.Points[Low]), B(Road.Points[High]);
	if (OutWay)
	{
		const double Sign = bForward ? 1.0 : -1.0;
		const FVector2D Step((B.X - A.X) * Sign, (B.Y - A.Y) * Sign);
		*OutWay = Step * (1.0 / FMath::Max(Step.Size(), 1.e-6));
	}
	return A + (B - A) * ((Where - Road.Along[Low]) / FMath::Max(Road.Along[High] - Road.Along[Low], 0.001f));
}

double FTrafficLanes::LaneOffset(int32 RoadIndex, bool bForward, bool bFast, double Along) const
{
	const FIslandRoad& Road = Data->Roads[RoadIndex];
	if (Road.Kind == EIslandRoad::Motorway)
	{
		return bFast ? 2.68 : MotorwaySlowLane;
	}
	if (IsRing(RoadIndex) || Road.Kind == EIslandRoad::Link)
	{
		return 0.0;
	}
	double Offset = Road.Width / 4.0;
	const double Where = bForward ? Along : Road.Along.Last() - Along;
	double Strongest = 0.0;
	for (const FParkedRow& Row : Parked[RoadIndex])
	{
		const double Away = FMath::Max3(Row.From - Where, Where - Row.To, 0.0);
		const double Share = EaseLane(1.0 - Away / 7.5);
		if (Share > Strongest)
		{
			Strongest = Share;
			const bool bMySide = (Row.Side < 0.f) == bForward;
			Offset = Road.Width / 4.0 + ((bMySide ? BesideParkedCars : ParkedOpposite) - Road.Width / 4.0) * Share;
		}
	}
	return Offset;
}

FVector FTrafficLanes::PlaceOnLane(int32 Road, bool bForward, bool bFast, double Along, FVector2D* OutWay) const
{
	// The direction of a longer piece, so that corners of the line do not make the car jerk
	const FVector Before = PlaceOnRoad(Road, bForward, Along - 2.5), After = PlaceOnRoad(Road, bForward, Along + 2.5);
	const FVector2D Step(After.X - Before.X, After.Y - Before.Y);
	const FVector2D Way = Step * (1.0 / FMath::Max(Step.Size(), 1.e-6));
	if (OutWay)
	{
		*OutWay = Way;
	}
	return PlaceOnRoad(Road, bForward, Along) + FVector(Way.Y, -Way.X, 0.0) * LaneOffset(Road, bForward, bFast, Along);
}

float FTrafficLanes::RoadPace(int32 RoadIndex, bool bFast) const
{
	const FIslandRoad& Road = Data->Roads[RoadIndex];
	if (IsRing(RoadIndex))
	{
		return 6.5f;
	}
	switch (Road.Kind)
	{
	case EIslandRoad::Motorway: return bFast ? 35.f : 29.f;
	case EIslandRoad::Link: return 15.f;
	case EIslandRoad::Trunk:
	case EIslandRoad::Primary:
	case EIslandRoad::Secondary: return Road.bUrban ? 13.9f : 21.5f;
	case EIslandRoad::Tertiary: return Road.bUrban ? 12.5f : 19.f;
	default: return Road.bUrban ? 9.5f : 13.f;
	}
}

void FTrafficLanes::AddPoint(FTrafficWay& Way, const FVector& Place, float Pace) const
{
	FTrafficPoint Point;
	Point.Place = Place;
	Point.Pace = Pace;
	if (Way.Points.Num() > 0)
	{
		const double Step = FlatDistance(Place, Way.Points.Last().Place);
		if (Step < 0.3)
		{
			return;
		}
		Point.Along = Way.Points.Last().Along + static_cast<float>(Step);
	}
	Way.Points.Add(Point);
}

void FTrafficLanes::AddLane(FTrafficWay& Way, double Until) const
{
	const float Pace = RoadPace(Way.Road, Way.bFastLane);
	const double From = Way.RoadDone;
	const int32 Steps = FMath::Max(1, static_cast<int32>(FMath::CeilToDouble((Until - From) / PointGap)));
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		AddPoint(Way, PlaceOnLane(Way.Road, Way.bForward, Way.bFastLane, From + (Until - From) * Step / Steps), Pace);
	}
	Way.RoadDone = static_cast<float>(Until);
}

int32 FTrafficLanes::ChooseNext(const FTrafficWay& Way, int32 Node, FRandomStream& Dice, bool& bOutForward) const
{
	const FIslandRoad& Old = Data->Roads[Way.Road];
	FVector2D Coming, Going;
	PlaceOnRoad(Way.Road, Way.bForward, Old.Along.Last() - 3.0, &Coming);

	double Sum = 0.0;
	int32 Best = INDEX_NONE;
	for (const FEnd& End : Nodes[Node])
	{
		if ((End.Road == Way.Road && End.bAtStart != Way.bForward) || !MayDrive(End.Road, End.bAtStart))
		{
			continue;
		}
		const int32 Behind = End.bAtStart ? EndNode[End.Road] : StartNode[End.Road];
		PlaceOnRoad(End.Road, End.bAtStart, 3.0, &Going);
		const double Turn = FMath::Abs(TurnBetween(Coming, Going));
		double Weight = Turn < 30.0 ? 2.5 : Turn < 115.0 ? 1.0 : 0.02;
		if (Nodes[Behind].Num() < 2)
		{
			Weight *= 0.001; // a dead end
		}
		if (Data->Roads[End.Road].Kind == EIslandRoad::Street && Old.Kind != EIslandRoad::Street)
		{
			Weight *= 0.4; // the big roads carry most of the traffic
		}
		if (Data->Roads[End.Road].Kind == EIslandRoad::Link)
		{
			// Only from the right lane
			Weight = Old.Kind != EIslandRoad::Motorway ? 0.8 : Way.bFastLane ? 0.0 : 0.7;
		}
		if (IsRing(Way.Road) && !IsRing(End.Road))
		{
			Weight = 0.9;
		}
		Sum += Weight;
		if (Dice.FRand() * Sum <= Weight)
		{
			Best = End.Road;
			bOutForward = End.bAtStart;
		}
	}
	return Best;
}

bool FTrafficLanes::Start(int32 Road, bool bForward, float Along, FRandomStream& Dice, FTrafficWay& Out) const
{
	if (!MayDrive(Road, bForward))
	{
		return false;
	}
	Out = FTrafficWay();
	Out.Road = Road;
	Out.bForward = bForward;
	Out.RoadDone = bForward ? Along : Data->Roads[Road].Along.Last() - Along;
	Out.bFastLane = Dice.FRand() < 0.35f;
	Extend(Out, 0.f, 60.f, Dice);
	return Out.Points.Num() > 1;
}

void FTrafficLanes::Extend(FTrafficWay& Way, float Along, float Ahead, FRandomStream& Dice) const
{
	const int32 NumBefore = Way.Points.Num();
	while (!Way.bFinished && (Way.Points.Num() == 0 || Way.Points.Last().Along < Along + Ahead))
	{
		const double Length = Data->Roads[Way.Road].Along.Last();
		const int32 Node = Way.bForward ? EndNode[Way.Road] : StartNode[Way.Road];
		bool bNextForward = true;
		const int32 Next = ChooseNext(Way, Node, Dice, bNextForward);
		if (Next == INDEX_NONE)
		{
			AddLane(Way, FMath::Max<double>(Way.RoadDone, Length - 4.0));
			Way.bFinished = true;
			break;
		}

		AddNext(Way, Node, Next, bNextForward);
	}

	// What lies behind is not needed any more
	int32 Old = 0;
	while (Old + 2 < Way.Points.Num() && Way.Points[Old + 1].Along < Along - 25.f)
	{
		++Old;
	}
	if (Old > 60)
	{
		Way.Points.RemoveAt(0, Old);
	}
	while (Way.Crossings.Num() > 0 && Way.Crossings[0].To < Along - 6.f)
	{
		Way.Crossings.RemoveAt(0, 1);
	}
	if (Way.Points.Num() != NumBefore)
	{
		LimitPace(Way);
	}
}

void FTrafficLanes::AddNext(FTrafficWay& Way, int32 Node, int32 Next, bool bNextForward) const
{
	const FIslandRoad& Old = Data->Roads[Way.Road];
	const double Length = Old.Along.Last();

	// ---- How much room does the turn need? ----
	const FIslandRoad& New = Data->Roads[Next];
	FVector2D Coming, Going;
	PlaceOnRoad(Way.Road, Way.bForward, Length - 6.0, &Coming);
	PlaceOnRoad(Next, bNextForward, 6.0, &Going);
	const double Turn = TurnBetween(Coming, Going);
	const auto Room = [&](int32 Road, float Trim, double Widest)
	{
		const double Whole = Data->Roads[Road].Along.Last();
		if (IsRing(Road))
		{
			return FMath::Min(5.0, Whole * 0.35);
		}
		return FMath::Min(FMath::Max<double>(Trim, 2.0 + (Widest / 2 + 3.5) * FMath::Clamp((FMath::Abs(Turn) - 10.0) / 60.0, 0.0, 1.0)), Whole * 0.45);
	};
	// Slip roads leave the motorway slowly
	const bool bExit = Old.Kind == EIslandRoad::Motorway && New.Kind == EIslandRoad::Link;
	const bool bEntry = Old.Kind == EIslandRoad::Link && New.Kind == EIslandRoad::Motorway;
	if (bEntry)
	{
		Way.bFastLane = false;
	}
	const bool bRingAhead = IsRing(Next) != IsRing(Way.Road);
	double Before = Room(Way.Road, Way.bForward ? Old.TrimEnd : Old.TrimStart, New.Width);
	double After = Room(Next, bNextForward ? New.TrimStart : New.TrimEnd, Old.Width);
	if (bRingAhead)
	{
		(IsRing(Next) ? Before : After) = FMath::Max(IsRing(Next) ? Before : After, FMath::Min(9.0, (IsRing(Next) ? Length : static_cast<double>(New.Along.Last())) * 0.45));
	}

	if (bExit || bEntry)
	{
		(bExit ? Before : After) = 2.0;
		(bExit ? After : Before) = SlipJoin[bExit ? Next : Way.Road] + 4.0;
	}

	// ---- The rest of this road, then through the junction in a curve ----
	AddLane(Way, FMath::Max<double>(Way.RoadDone, Length - Before));
	FVector2D From2, To2;
	const FVector A = PlaceOnLane(Way.Road, Way.bForward, Way.bFastLane, Way.RoadDone, &From2);
	const FVector B = PlaceOnLane(Next, bNextForward, Way.bFastLane, After, &To2);
	const double Distance = FlatDistance(A, B);
	const FVector HandleA = A + FVector(From2.X, From2.Y, 0.0) * (Distance * 0.38), HandleB = B - FVector(To2.X, To2.Y, 0.0) * (Distance * 0.38);

	FTrafficCrossing Crossing;
	Crossing.Node = Node;
	Crossing.FromLane = Way.Road * 2 + (Way.bForward ? 1 : 0);
	Crossing.From = Way.Points.Num() > 0 ? Way.Points.Last().Along : 0.f;
	const float Pace = FMath::Min(RoadPace(Way.Road, Way.bFastLane), RoadPace(Next, Way.bFastLane));
	const int32 Steps = FMath::Max(2, static_cast<int32>(FMath::CeilToDouble(Distance / 1.5)));
	for (int32 Step = 1; Step <= Steps; ++Step)
	{
		const double T = static_cast<double>(Step) / Steps, S = 1.0 - T;
		FVector Place = A * (S * S * S) + HandleA * (3 * S * S * T) + HandleB * (3 * S * T * T) + B * (T * T * T);
		Place.Z = A.Z + (B.Z - A.Z) * T;
		AddPoint(Way, Place, Pace);
	}
	Crossing.To = Way.Points.Last().Along;
	const double Whole = TurnBetween(From2, To2);
	Crossing.Turn = IsRing(Next) ? 0 : IsRing(Way.Road) ? 1 : Whole > 35.0 ? -1 : Whole < -35.0 ? 1 : 0;
	const uint8 GiveWay = static_cast<uint8>(Way.bForward ? EIslandEnd::GiveWayAtEnd : EIslandEnd::GiveWayAtStart);
	const bool bGivesWay = (Old.Ends & GiveWay) != 0 || (IsRing(Next) && !IsRing(Way.Road));
	Crossing.Rank = IsRing(Way.Road) ? 0 : (bGivesWay ? 2 : 0) + (Crossing.Turn < 0 ? 1 : 0);
	Crossing.bAlways = Old.Kind == EIslandRoad::Motorway;
	Crossing.bGranted = Crossing.bAlways;
	if (bEntry)
	{
		Crossing.Rank = 2;
		Crossing.Turn = -1;
	}
	if (bExit)
	{
		Crossing.Turn = 1;
	}
	if (Nodes[Node].Num() > 2)
	{
		Way.Crossings.Add(Crossing);
	}

	Way.Road = Next;
	Way.bForward = bNextForward;
	Way.RoadDone = static_cast<float>(After);
}

bool FTrafficLanes::FindLane(const FVector& Place, const FVector2D& Facing, double Reach, int32& OutRoad, bool& bOutForward, float& OutAlong) const
{
	double Best = Reach;
	OutRoad = INDEX_NONE;
	for (int32 TileY = Data->TileOf(Place.Y - Reach); TileY <= Data->TileOf(Place.Y + Reach); ++TileY)
	{
		for (int32 TileX = Data->TileOf(Place.X - Reach); TileX <= Data->TileOf(Place.X + Reach); ++TileX)
		{
			for (const FIslandRoadPiece& Piece : Data->Tile(TileX, TileY).Roads)
			{
				if (!MayDrive(Piece.Road, true) && !MayDrive(Piece.Road, false))
				{
					continue;
				}
				const FIslandRoad& Road = Data->Roads[Piece.Road];
				for (int32 Point = Piece.First; Point < Piece.Last; ++Point)
				{
					const FVector A(Road.Points[Point]), B(Road.Points[Point + 1]);
					const FVector2D Step(B.X - A.X, B.Y - A.Y), There(Place.X - A.X, Place.Y - A.Y);
					const double Share = FMath::Clamp(DotOf(There, Step) / FMath::Max(DotOf(Step, Step), 1.e-6), 0.0, 1.0);
					// A bridge above or below is another road
					const double Distance = FlatDistance(A + (B - A) * Share, Place) + 3.0 * FMath::Max(0.0, FMath::Abs(A.Z + (B.Z - A.Z) * Share - Place.Z) - 2.0);
					if (Distance < Best)
					{
						Best = Distance;
						OutRoad = Piece.Road;
						OutAlong = Road.Along[Point] + static_cast<float>(Share) * (Road.Along[Point + 1] - Road.Along[Point]);
						bOutForward = MayDrive(Piece.Road, true) && (!MayDrive(Piece.Road, false) || DotOf(Step, Facing) >= 0.0);
					}
				}
			}
		}
	}
	return OutRoad != INDEX_NONE;
}

bool FTrafficLanes::FindRoute(const FVector& From, const FVector2D& Facing, const FVector& To, FTrafficWay& Out) const
{
	int32 FirstRoad = INDEX_NONE, LastRoad = INDEX_NONE;
	bool bFirstForward = true, bLastForward = true;
	float FirstAlong = 0.f, LastAlong = 0.f;
	if (!FindLane(From, Facing, 60.0, FirstRoad, bFirstForward, FirstAlong) || !FindLane(To, Facing, 120.0, LastRoad, bLastForward, LastAlong))
	{
		return false;
	}
	Out = FTrafficWay();
	Out.Road = FirstRoad;
	Out.bForward = bFirstForward;
	Out.RoadDone = bFirstForward ? FirstAlong : Data->Roads[FirstRoad].Along.Last() - FirstAlong;

	// ---- A lane is a road and a direction: Road * 2 + (forward ? 1 : 0). How long until its end? ----
	const auto Finish = [&](float Until)
	{
		const double Length = Data->Roads[Out.Road].Along.Last();
		AddLane(Out, FMath::Clamp<double>(Out.bForward ? Until : Length - Until, Out.RoadDone, Length));
		Out.bFinished = true;
		LimitPace(Out);
		return Out.Points.Num() > 1;
	};
	if (FirstRoad == LastRoad && (LastAlong > FirstAlong) == bFirstForward)
	{
		return Finish(LastAlong);
	}
	const int32 NumLanes = Data->Roads.Num() * 2;
	TArray<float> Cost;
	TArray<int32> Before;
	TArray<uint8> Done;
	Cost.Init(1.e9f, NumLanes);
	Before.Init(INDEX_NONE, NumLanes);
	Done.Init(0, NumLanes);
	const int32 FirstLane = FirstRoad * 2 + (bFirstForward ? 1 : 0);
	Cost[FirstLane] = 0.f;
	TArray<int32> Open;
	Open.Add(FirstLane);
	int32 Goal = INDEX_NONE;
	while (Open.Num() > 0 && Goal == INDEX_NONE)
	{
		// Only a few dozen are open at the same time
		int32 Nearest = 0;
		for (int32 Index = 1; Index < Open.Num(); ++Index)
		{
			Nearest = Cost[Open[Index]] < Cost[Open[Nearest]] ? Index : Nearest;
		}
		const int32 Lane = Open[Nearest];
		Open[Nearest] = Open.Last();
		Open.RemoveAt(Open.Num() - 1, 1);
		if (Done[Lane])
		{
			continue;
		}
		Done[Lane] = 1;
		const int32 Road = Lane / 2;
		const bool bForward = (Lane & 1) != 0;
		for (const FEnd& End : Nodes[bForward ? EndNode[Road] : StartNode[Road]])
		{
			const int32 Next = End.Road * 2 + (End.bAtStart ? 1 : 0);
			if (Done[Next] || (End.Road == Road && End.bAtStart != bForward) || !MayDrive(End.Road, End.bAtStart))
			{
				continue;
			}
			const float NextCost = Cost[Lane] + Data->Roads[End.Road].Along.Last() / RoadPace(End.Road, true) + 1.f;
			if (NextCost < Cost[Next])
			{
				Cost[Next] = NextCost;
				Before[Next] = Lane;
				Open.Add(Next);
			}
			if (End.Road == LastRoad)
			{
				Before[Next] = Lane;
				Goal = Next;
				break;
			}
		}
	}
	if (Goal == INDEX_NONE)
	{
		return false;
	}
	TArray<int32> Lanes;
	for (int32 Lane = Goal; Lane != FirstLane || Lanes.Num() == 0; Lane = Before[Lane])
	{
		Lanes.Add(Lane);
	}
	for (int32 Index = Lanes.Num() - 1; Index >= 0; --Index)
	{
		AddNext(Out, Out.bForward ? EndNode[Out.Road] : StartNode[Out.Road], Lanes[Index] / 2, (Lanes[Index] & 1) != 0);
	}
	return Finish(LastAlong);
}

void FTrafficLanes::LimitPace(FTrafficWay& Way)
{
	TArray<FTrafficPoint>& Points = Way.Points;
	const int32 Num = Points.Num();
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const int32 Before = FMath::Max(Index - 2, 0), After = FMath::Min(Index + 2, Num - 1);
		if (Before == Index || After == Index)
		{
			continue;
		}
		const FVector In = Points[Index].Place - Points[Before].Place, Out = Points[After].Place - Points[Index].Place;
		const double Turn = FMath::Abs(TurnBetween(FVector2D(In.X, In.Y), FVector2D(Out.X, Out.Y))) * UE_DOUBLE_PI / 180.0;
		const double Bend = 2.0 * Turn / FMath::Max(static_cast<double>(Points[After].Along - Points[Before].Along), 0.5);
		if (Bend > 0.002)
		{
			Points[Index].Pace = FMath::Min(Points[Index].Pace, FMath::Max(3.f, static_cast<float>(FMath::Sqrt(CurveAcceleration / Bend))));
		}
	}
	if (Way.bFinished && Num > 0)
	{
		Points[Num - 1].Pace = 0.f;
	}
	for (int32 Index = Num - 2; Index >= 0; --Index)
	{
		const float Reachable = static_cast<float>(FMath::Sqrt(Points[Index + 1].Pace * Points[Index + 1].Pace + 2.f * GentleBraking * (Points[Index + 1].Along - Points[Index].Along)));
		Points[Index].Pace = FMath::Min(Points[Index].Pace, Reachable);
	}
}

bool FTrafficLanes::FindPlace(const FVector& Near, double Nearest, double Furthest, FRandomStream& Dice, int32& OutRoad, float& OutAlong, FVector& OutPlace) const
{
	double Sum = 0.0;
	bool bFound = false;
	for (int32 TileY = Data->TileOf(Near.Y - Furthest); TileY <= Data->TileOf(Near.Y + Furthest); ++TileY)
	{
		for (int32 TileX = Data->TileOf(Near.X - Furthest); TileX <= Data->TileOf(Near.X + Furthest); ++TileX)
		{
			for (const FIslandRoadPiece& Piece : Data->Tile(TileX, TileY).Roads)
			{
				if (IsRing(Piece.Road) || (!MayDrive(Piece.Road, true) && !MayDrive(Piece.Road, false)))
				{
					continue;
				}
				const FIslandRoad& Road = Data->Roads[Piece.Road];
				const double Along = Road.Along[Piece.First] + (Road.Along[Piece.Last] - Road.Along[Piece.First]) * Dice.FRand();
				if (Along < 15.0 || Along > Road.Along.Last() - 15.0)
				{
					continue;
				}
				const FVector Place = PlaceOnRoad(Piece.Road, true, Along);
				const double Distance = FlatDistance(Place, Near);
				if (Distance < Nearest || Distance > Furthest)
				{
					continue;
				}
				const double Busy = Road.Kind == EIslandRoad::Motorway ? 5.0 : Road.Kind <= EIslandRoad::Secondary ? 3.0 : Road.Kind == EIslandRoad::Tertiary ? 1.6 : 0.5;
				const double Weight = Busy * (Road.Along[Piece.Last] - Road.Along[Piece.First]);
				Sum += Weight;
				if (Dice.FRand() * Sum <= Weight)
				{
					bFound = true;
					OutRoad = Piece.Road;
					OutAlong = static_cast<float>(Along);
					OutPlace = Place;
				}
			}
		}
	}
	return bFound;
}

// ---------------------------------------------------------------------------------------------
// Drivers
// ---------------------------------------------------------------------------------------------

FVector FTrafficDrivers::PlaceAt(const FTrafficDriver& Driver, float Along)
{
	const FTrafficPoint Point = PointAt(Driver.Way.Points, Along);
	if (FMath::Abs(Driver.Swerve) < 0.01f)
	{
		return Point.Place;
	}
	const FVector Next = PointAt(Driver.Way.Points, Along + 1.f).Place, Last = PointAt(Driver.Way.Points, Along - 1.f).Place;
	const FVector Left = FVector(Last.Y - Next.Y, Next.X - Last.X, 0.0).GetSafeNormal();
	return Point.Place + Left * Driver.Swerve;
}

bool FTrafficDrivers::Meet(const FTrafficDriver& A, const FTrafficCrossing& CrossingA, const FTrafficDriver& B, const FTrafficCrossing& CrossingB)
{
	const FVector StartA = PointAt(A.Way.Points, CrossingA.From).Place, StartB = PointAt(B.Way.Points, CrossingB.From).Place;
	if (FlatDistance(StartA, StartB) > CrossingA.To - CrossingA.From + CrossingB.To - CrossingB.From + 8.0 || FMath::Abs(StartA.Z - StartB.Z) > 4.0)
	{
		return false;
	}
	for (float AlongA = CrossingA.From; AlongA <= CrossingA.To + 2.f; AlongA += 1.5f)
	{
		const FVector PlaceA = PointAt(A.Way.Points, AlongA).Place;
		for (float AlongB = CrossingB.From; AlongB <= CrossingB.To + 2.f; AlongB += 1.5f)
		{
			if (FlatDistance(PlaceA, PointAt(B.Way.Points, AlongB).Place) < 2.3)
			{
				return true;
			}
		}
	}
	return false;
}

float FTrafficDrivers::FindGap(int32 Index, const TArray<FTrafficThing>& Things, float Reach, float Shift, float& OutSpeed, int32& OutThing) const
{
	const FTrafficDriver& Me = Drivers[Index];
	OutThing = INDEX_NONE;
	OutSpeed = 0.f;
	float Best = Reach;
	for (int32 Number = 0; Number < Things.Num(); ++Number)
	{
		const FTrafficThing& Thing = Things[Number];
		const FVector2D There(Thing.Place.X - Me.Place.X, Thing.Place.Y - Me.Place.Y);
		if (Thing.Driver == Index || There.Size() > Reach + 6.0 || FMath::Abs(Thing.Place.Z - Me.Place.Z) > 3.5)
		{
			continue;
		}
		if (Thing.bGate && (DotOf(Thing.Way, Me.Facing) < 0.3 || DotOf(There, Me.Facing) < 2.4 + Me.Speed * Me.Speed / 14.0))
		{
			continue; // the bar is on the other side, or it is too late to stop: quickly across
		}
		// A car is three circles in a row, a person is one, and also where that person will be in a moment
		for (int32 Circle = Thing.bGate ? 1 : -1; Circle <= 1; ++Circle)
		{
			const FVector2D Off = Thing.bGate ? FVector2D(0.0, 0.0) : Thing.bPerson ? Thing.Speed * (0.45 * (Circle + 1)) : Thing.Way * (1.3 * Circle);
			const FVector Middle = Thing.Place + FVector(Off.X, Off.Y, 0.0);
			const double Side = Thing.bPerson ? TrafficCarHalfWidth + 0.65 : TrafficCarHalfWidth * 2 + 0.2;
			for (float Ahead = 0.f; Ahead < Best + 3.f; Ahead += 1.f)
			{
				FVector Place = PlaceAt(Me, Me.Along + Ahead);
				if (Shift != 0.f)
				{
					const FVector Step = PlaceAt(Me, Me.Along + Ahead + 1.f) - Place;
					Place += FVector(-Step.Y, Step.X, 0.0).GetSafeNormal() * Shift;
				}
				if (FlatDistance(Place, Middle) >= Side || (Ahead < 1.f && DotOf(There, Me.Facing) < 0.0))
				{
					continue;
				}
				const float Gap = FMath::Max(0.f, Ahead - static_cast<float>(TrafficCarHalfLength) - 0.2f);
				if (Gap < Best)
				{
					const FVector Step = PlaceAt(Me, Me.Along + Ahead + 1.f) - PlaceAt(Me, Me.Along + Ahead);
					const FVector2D Way = FVector2D(Step.X, Step.Y) * (1.0 / FMath::Max(FVector2D(Step.X, Step.Y).Size(), 0.01));
					Best = Gap;
					OutSpeed = static_cast<float>(DotOf(Thing.Speed, Way));
					OutThing = Number;
				}
				break;
			}
		}
	}
	return Best;
}

void FTrafficDrivers::AskForWay(int32 Index, const TArray<FTrafficThing>& Things)
{
	FTrafficDriver& Me = Drivers[Index];
	for (int32 Number = 0; Number < Me.Way.Crossings.Num(); ++Number)
	{
		FTrafficCrossing& Mine = Me.Way.Crossings[Number];
		const float Far = Mine.From - Me.Along;
		// As long as there is time to stop, the answer can still change
		if (Mine.bAlways || Mine.To < Me.Along || (Mine.bGranted && Far < Me.Speed * Me.Speed / (2.f * 3.2f) + 2.f))
		{
			continue;
		}
		Mine.bGranted = false;
		// Asks early enough to roll through without braking, when it is free
		if (Far > Me.Speed * Me.Speed / (2.f * GentleBraking) + 9.f)
		{
			return;
		}

		bool bFree = true;
		const float LeavesIn = FMath::Max(Far, 0.f) / FMath::Max(Me.Speed, 4.5f) + (Mine.To - Mine.From) / 5.5f + 1.2f;
		// Nobody stops in the middle of a junction
		if (Me.Waiting < 14.f)
		{
			float ItsSpeed = 0.f;
			int32 Thing = INDEX_NONE;
			const float Reach = Mine.To - Me.Along + 6.5f;
			bFree = FindGap(Index, Things, Reach, 0.f, ItsSpeed, Thing) >= Reach - 0.1f || ItsSpeed > 2.f;
		}
		for (int32 Other = 0; Other < Drivers.Num() && bFree && Me.Waiting < 24.f; ++Other)
		{
			const FTrafficDriver& They = Drivers[Other];
			if (Other == Index || FlatDistance(They.Place, Me.Place) > 90.0)
			{
				continue;
			}
			for (const FTrafficCrossing& Theirs : They.Way.Crossings)
			{
				// Junctions can be so close to each other that also the next one matters
				if ((Theirs.Node == Mine.Node && Theirs.FromLane == Mine.FromLane) || Theirs.To + 3.f < They.Along || !(Theirs.bGranted || Theirs.Node == Mine.Node))
				{
					continue;
				}
				const float Until = Theirs.From - They.Along;
				const bool bComesFirst = Theirs.Rank < Mine.Rank && Me.Waiting < 9.f && They.Speed > 1.f && !They.bResting
					&& Until < They.Speed * LeavesIn + 3.f;
				if ((Theirs.bGranted || bComesFirst) && Meet(Me, Mine, They, Theirs))
				{
					bFree = false;
					break;
				}
			}
		}
		// The player does not ask anybody
		for (int32 Number2 = 0; Number2 < Things.Num() && bFree && Me.Waiting < 14.f; ++Number2)
		{
			const FTrafficThing& Thing = Things[Number2];
			const double Pace = Thing.Speed.Size();
			if (Thing.Driver != INDEX_NONE || Thing.bPerson || Pace < 3.0)
			{
				continue;
			}
			// Will it drive over our line during the next seconds?
			for (float Along = Mine.From + 1.f; Along < Mine.To && bFree; Along += 2.f)
			{
				const FVector Place = PointAt(Me.Way.Points, Along).Place;
				const FVector2D There(Place.X - Thing.Place.X, Place.Y - Thing.Place.Y);
				const double Ahead = DotOf(There, Thing.Speed) / Pace;
				bFree = !(Ahead > 0.0 && Ahead < Pace * 3.0 + 4.0 && FMath::Abs(CrossOf(There, Thing.Speed)) / Pace < 2.2 && FMath::Abs(Place.Z - Thing.Place.Z) < 3.0);
			}
		}
		Mine.bGranted = bFree;
		if (!bFree)
		{
			return;
		}
	}
}

void FTrafficDrivers::Drive(int32 Index, const TArray<FTrafficThing>& Things, float DeltaSeconds)
{
	FTrafficDriver& Me = Drivers[Index];
	const TArray<FTrafficPoint>& Points = Me.Way.Points;

	// ---- Where on the line? ----
	double Nearest = 1.e9;
	const float From = Me.Along - 1.f, To = Me.Along + 3.f + Me.Speed * DeltaSeconds * 2.f;
	for (float Along = From; Along <= To; Along += 0.25f)
	{
		const double Distance = FlatDistance(PlaceAt(Me, Along), Me.Place);
		if (Distance < Nearest)
		{
			Nearest = Distance;
			Me.Along = FMath::Max(Along, Points[0].Along);
		}
	}
	Me.OffLane = static_cast<float>(Nearest);

	// ---- Around something that stands there ----
	Me.OvertakePause -= DeltaSeconds;
	if (Me.Overtakes != INDEX_NONE)
	{
		if (!Things.IsValidIndex(Me.Overtakes) || Things[Me.Overtakes].Driver != INDEX_NONE || Things[Me.Overtakes].bPerson)
		{
			Me.Overtakes = INDEX_NONE;
		}
		else
		{
			// Back into the lane as soon as there is a car's length between them
			const FVector2D Behind(Things[Me.Overtakes].Place.X - Me.Place.X, Things[Me.Overtakes].Place.Y - Me.Place.Y);
			const double Before = DotOf(Behind, Me.Facing);
			if (Before < -7.5 || Before > 30.0)
			{
				Me.Overtakes = INDEX_NONE;
				Me.WantedSwerve = 0.f;
			}
			else
			{
				Me.SwerveUntil = Me.Along + 5.f;
			}
		}
	}
	if (Me.bMakesRoom && Me.WantedSwerve <= 0.f)
	{
		Me.WantedSwerve = -0.9f;
		Me.SwerveUntil = Me.Along + 4.f;
	}
	// Around something that stands there: the line jumps aside at once, and the car creeps over to it
	const bool bAround = Me.WantedSwerve > 0.f && Me.Overtakes == INDEX_NONE;
	const float SwerveStep = bAround ? 10.f : DeltaSeconds * FMath::Clamp(Me.Speed * 0.45f, 0.5f, 2.2f);
	if (Me.WantedSwerve != 0.f && Me.Along > Me.SwerveUntil)
	{
		Me.WantedSwerve = 0.f;
	}
	Me.Swerve += FMath::Clamp(Me.WantedSwerve - Me.Swerve, -SwerveStep, SwerveStep);

	// ---- Steering: at a point of the line some metres ahead ----
	const float LookAhead = bAround ? 2.6f : FMath::Clamp(2.6f + Me.Speed * 0.5f, 3.6f, 20.f);
	const FVector Target = PlaceAt(Me, Me.Along + LookAhead);
	const FVector2D There(Target.X - Me.Place.X, Target.Y - Me.Place.Y);
	const double Distance = FMath::Max(There.Size(), 1.0);
	const double Aside = -CrossOf(Me.Facing, There) / Distance; // positive = to the right
	Me.SteerDegrees = static_cast<float>(FMath::Atan2(static_cast<float>(2.0 * TrafficWheelBase * Aside), static_cast<float>(Distance)) * 180.0 / UE_DOUBLE_PI);

	// ---- How fast? ----
	Me.Indicator = Me.WantedSwerve > 0.f ? -1 : Me.WantedSwerve < 0.f ? 1 : 0;
	float Wanted = PointAt(Points, Me.Along + Me.Speed * 0.4f).Pace * Me.Style;
	if (bAround)
	{
		Wanted = FMath::Min(Wanted, 2.2f);
	}
	else if (Me.bMakesRoom)
	{
		Wanted = FMath::Min(Wanted, 3.f);
	}
	float Stop = 1.e6f;
	for (const FTrafficCrossing& Crossing : Me.Way.Crossings)
	{
		if (Crossing.To > Me.Along && Crossing.From < Me.Along + FMath::Max(22.f, Me.Speed * 2.6f) && Me.Indicator == 0)
		{
			Me.Indicator = Crossing.Turn;
		}
		if (!Crossing.bGranted && Crossing.From > Me.Along - 1.f)
		{
			Stop = Crossing.From - Me.Along - static_cast<float>(TrafficCarHalfLength);
			break;
		}
	}
	if (Me.Way.bFinished)
	{
		Stop = FMath::Min(Stop, Points.Last().Along - Me.Along - 2.f);
	}

	const float Reach = FMath::Min(90.f, 9.f + Me.Speed * 1.6f + Me.Speed * Me.Speed / 5.f);
	float ItsSpeed = 0.f;
	int32 InTheWay = INDEX_NONE;
	const float Gap = FindGap(Index, Things, Reach, 0.f, ItsSpeed, InTheWay);

	// The usual rule for a queue of cars: closer when slow, further when fast or when coming closer quickly
	constexpr float Strong = 2.3f;
	const auto Pressure = [&](float Free, float TheirSpeed, float Rest, float Seconds)
	{
		const float Need = Rest + FMath::Max(0.f, Me.Speed * Seconds + Me.Speed * (Me.Speed - TheirSpeed) / (2.f * static_cast<float>(FMath::Sqrt(Strong * 3.f))));
		return FMath::Square(Need / FMath::Max(Free, 0.15f));
	};
	float Acceleration = Strong * (1.f - FMath::Square(FMath::Square(Me.Speed / FMath::Max(Wanted, 0.5f))));
	if (InTheWay != INDEX_NONE)
	{
		// Something that does not move by itself: leaves room to drive around it
		const float Room = bAround && ItsSpeed < 1.f ? 0.4f : Things[InTheWay].Driver != INDEX_NONE || Things[InTheWay].bPerson || Things[InTheWay].bGate || ItsSpeed > 1.f ? 2.f - Me.Anger : 5.8f;
		Acceleration = FMath::Min(Acceleration, Strong * (1.f - Pressure(Gap, FMath::Max(ItsSpeed, 0.f), Room, 1.1f - 0.7f * Me.Anger)));
	}
	if (Stop < 60.f)
	{
		Acceleration = FMath::Min(Acceleration, Strong * (1.f - Pressure(Stop + 0.6f, 0.f, 0.6f, 0.25f)));
	}
	if (Me.bResting)
	{
		Acceleration = -6.f;
	}
	Acceleration = FMath::Clamp(Acceleration, -9.f, Strong);

	// ---- Pedals ----
	Me.bHold = Me.Speed < 0.6f && Acceleration < 0.05f;
	Me.Throttle = Acceleration > -0.4f && !Me.bHold ? FMath::Clamp(0.02f + (Acceleration + 0.02f * Me.Speed) / 7.f, 0.02f, 1.f) : 0.f;
	Me.Brake = Acceleration <= -0.4f && !Me.bHold && Me.Speed > 0.6f ? FMath::Clamp(-Acceleration / 14.f, 0.02f, 1.f) : 0.f;

	// ---- Stuck ----
	Me.Waiting = Me.Speed < 0.4f && !Me.bResting ? Me.Waiting + DeltaSeconds : 0.f;
	const bool bStands = InTheWay != INDEX_NONE && Gap < 7.f && Things[InTheWay].Speed.Size() < 0.5;
	const bool bQueue = bStands && (Things[InTheWay].bGate || (Things[InTheWay].Driver != INDEX_NONE && !Drivers[Things[InTheWay].Driver].bResting));
	Me.Blocked = bStands && !bQueue && Me.Speed < 0.6f && !Me.bResting ? Me.Blocked + DeltaSeconds : 0.f;
	if (Me.Blocked > 3.f && Me.WantedSwerve <= 0.f && !Me.bMakesRoom && (!Things[InTheWay].bPerson || Me.Blocked > 6.f))
	{
		// Room on the left, and nobody is coming?
		for (const float Shift : { 1.5f, 2.6f, 3.6f, 4.2f })
		{
			float Speed = 0.f;
			int32 Thing = INDEX_NONE;
			if (FindGap(Index, Things, 38.f, Shift - 0.35f, Speed, Thing) >= 37.f && FindGap(Index, Things, 38.f, Shift, Speed, Thing) >= 37.f)
			{
				Me.WantedSwerve = Shift;
				Me.SwerveUntil = Me.Along + Gap + 11.5f;
				break;
			}
		}
	}

	// ---- Somebody who does not belong to the traffic crawls along in front of it ----
	const bool bCrawls = InTheWay != INDEX_NONE && Things[InTheWay].Driver == INDEX_NONE && !Things[InTheWay].bPerson && Gap < 12.f + Me.Speed && ItsSpeed > 0.5f && ItsSpeed < Wanted * 0.65f;
	Me.HeldUp = bCrawls ? Me.HeldUp + DeltaSeconds : FMath::Max(0.f, Me.HeldUp - DeltaSeconds * 0.5f);
	Me.Anger = FMath::Clamp(Me.Anger + DeltaSeconds * (bCrawls || Me.Blocked > 2.f ? 0.07f : -0.02f), 0.f, 1.f);
	if (bCrawls && Me.HeldUp > 5.f && Me.Anger > 0.3f && Me.WantedSwerve == 0.f && Me.OvertakePause <= 0.f)
	{
		Me.OvertakePause = 0.7f;
		const float Lane = 3.6f;
		const float Need = 45.f + Me.Speed * 4.f;
		const bool bJunction = Me.Way.Crossings.Num() > 0 && Me.Way.Crossings[0].From < Me.Along + 40.f - 20.f * Me.Anger;
		float Speed = 0.f;
		int32 Thing = INDEX_NONE;
		if (!bJunction && FindGap(Index, Things, Need, Lane, Speed, Thing) >= Need - 1.f)
		{
			Me.WantedSwerve = Lane;
			Me.SwerveUntil = Me.Along + 10.f;
			Me.Overtakes = InTheWay;
		}
	}
	if (bAround && !Me.bResting)
	{
		// Does its corner clear the thing? If not, it turns harder; and if that does not help either, it waits
		if (Touches(Me, Things, Me.SteerDegrees))
		{
			Me.SteerDegrees = -34.f;
			if (Touches(Me, Things, Me.SteerDegrees))
			{
				Me.Throttle = 0.f;
				Me.Brake = Me.Speed > 0.6f ? 0.6f : 0.f;
				Me.bHold = Me.Speed <= 0.6f;
			}
		}
	}
}

bool FTrafficDrivers::Touches(const FTrafficDriver& Me, const TArray<FTrafficThing>& Things, float SteerDegrees)
{
	// The next metres on the arc that the front wheels show
	constexpr double Step = 0.5;
	const double Turn = -FMath::Tan(FMath::DegreesToRadians(static_cast<double>(SteerDegrees))) / TrafficWheelBase * Step;
	for (const FTrafficThing& Thing : Things)
	{
		const FVector2D There(Thing.Place.X - Me.Place.X, Thing.Place.Y - Me.Place.Y);
		if (There.Size() > 9.0 || There.Size() < 0.5 || FMath::Abs(Thing.Place.Z - Me.Place.Z) > 3.5)
		{
			continue;
		}
		const double Side = Thing.bPerson ? TrafficCarHalfWidth + 0.4 : TrafficCarHalfWidth * 2 + 0.05;
		FVector2D At(0.0, 0.0), Facing = Me.Facing;
		double Before = 0.0;
		for (int32 Number = 0; Number <= 5; ++Number)
		{
			double Closest = 1.e9;
			for (int32 Mine = -1; Mine <= 1; ++Mine)
			{
				for (int32 Its = -1; Its <= (Thing.bPerson ? -1 : 1); ++Its)
				{
					const FVector2D Circle = At + Facing * (1.3 * Mine), Other = There + Thing.Way * (Thing.bPerson ? 0.0 : 1.3 * Its);
					Closest = FMath::Min(Closest, (Circle - Other).Size());
				}
			}
			// Whoever stands too close already may still drive away from it
			if (Number > 0 && Closest < Side && Closest < Before - 0.02)
			{
				return true;
			}
			Before = Closest;
			At = At + Facing * Step;
			Facing = FVector2D(Facing.X - Facing.Y * Turn, Facing.Y + Facing.X * Turn);
			Facing = Facing * (1.0 / FMath::Max(Facing.Size(), 0.01));
		}
	}
	return false;
}

void FTrafficDrivers::Update(const FTrafficLanes& Lanes, const TArray<FTrafficThing>& Things, float DeltaSeconds, FRandomStream& Dice)
{
	for (FTrafficDriver& Driver : Drivers)
	{
		Lanes.Extend(Driver.Way, Driver.Along, 130.f, Dice);
	}
	for (int32 Index = 0; Index < Drivers.Num(); ++Index)
	{
		AskForWay(Index, Things);
	}
	for (int32 Index = 0; Index < Drivers.Num(); ++Index)
	{
		Drive(Index, Things, DeltaSeconds);
	}
}

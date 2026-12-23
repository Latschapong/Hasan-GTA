// Grand Theft Automechatroniker

#include "RoadRoute.h"
#include "IslandData.h"

#include "Algo/Reverse.h"

namespace
{
	/** How fast you get on, in metres per second. */
	float RoutePace(EIslandRoad Kind)
	{
		switch (Kind)
		{
		case EIslandRoad::Motorway: return 33.f;
		case EIslandRoad::Trunk: return 25.f;
		case EIslandRoad::Primary: return 20.f;
		case EIslandRoad::Secondary: return 18.f;
		case EIslandRoad::Link: return 17.f;
		case EIslandRoad::Tertiary: return 15.f;
		default: return 11.f;
		}
	}

	struct FOpenJunction
	{
		float Cost;
		int32 Node;
		bool operator<(const FOpenJunction& Other) const { return Cost < Other.Cost; }
	};
}

void FRoadRoute::Clear()
{
	Points.Reset();
	Along.Reset();
	Current = 0;
	Passed = 0.f;
}

void FRoadRoute::Connect(const FIslandData& Data)
{
	if (StartNode.Num() == Data.Roads.Num())
	{
		return;
	}
	StartNode.Init(INDEX_NONE, Data.Roads.Num());
	EndNode.Init(INDEX_NONE, Data.Roads.Num());
	RoadsAt.Reset();

	// Roads that meet end at exactly the same point
	TMap<FIntPoint, int32> Known;
	const auto NodeAt = [&](const FVector3f& Point, int32 Road)
	{
		const FIntPoint Key(FMath::RoundToInt32(Point.X * 10.f), FMath::RoundToInt32(Point.Y * 10.f));
		const int32* Found = Known.Find(Key);
		const int32 Node = Found ? *Found : Known.Add(Key, RoadsAt.AddDefaulted());
		RoadsAt[Node].AddUnique(Road);
		return Node;
	};
	for (int32 Index = 0; Index < Data.Roads.Num(); ++Index)
	{
		const FIslandRoad& Road = Data.Roads[Index];
		if (Road.Kind != EIslandRoad::Rail)
		{
			StartNode[Index] = NodeAt(Road.Points[0], Index);
			EndNode[Index] = NodeAt(Road.Points.Last(), Index);
		}
	}
}

FRoadRoute::FSpot FRoadRoute::Nearest(const FIslandData& Data, const FVector2D& Place, const double* Height)
{
	FSpot Spot;
	double Best = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < Data.Roads.Num(); ++Index)
	{
		const FIslandRoad& Road = Data.Roads[Index];
		if (Road.Kind == EIslandRoad::Rail)
		{
			continue;
		}
		for (int32 Piece = 0; Piece + 1 < Road.Points.Num(); ++Piece)
		{
			const FVector A(Road.Points[Piece]), B(Road.Points[Piece + 1]);
			const FVector2D Way(B.X - A.X, B.Y - A.Y);
			const double Share = FMath::Clamp(FVector2D::DotProduct(Place - FVector2D(A.X, A.Y), Way) / FMath::Max(Way.SizeSquared(), 1.e-6), 0.0, 1.0);
			double Distance = (FVector2D(A.X, A.Y) + Way * Share - Place).SizeSquared();
			if (Height)
			{
				Distance += FMath::Square(3.0 * (FMath::Lerp(A.Z, B.Z, Share) - *Height));
			}
			if (Distance < Best)
			{
				Best = Distance;
				Spot.Road = Index;
				Spot.Along = FMath::Lerp(Road.Along[Piece], Road.Along[Piece + 1], static_cast<float>(Share));
			}
		}
	}
	return Spot;
}

void FRoadRoute::AddPiece(const FIslandData& Data, int32 RoadIndex, float From, float To)
{
	const FIslandRoad& Road = Data.Roads[RoadIndex];
	const auto Add = [this](const FVector2D& Point)
	{
		const float Step = Points.Num() ? static_cast<float>((Point - Points.Last()).Size()) : 0.f;
		if (Points.Num() == 0 || Step > 0.05f)
		{
			Along.Add(Points.Num() ? Along.Last() + Step : 0.f);
			Points.Add(Point);
		}
	};
	const auto At = [&Road](float Where)
	{
		int32 Piece = 0;
		while (Piece + 2 < Road.Points.Num() && Road.Along[Piece + 1] < Where)
		{
			++Piece;
		}
		const float Share = FMath::Clamp((Where - Road.Along[Piece]) / FMath::Max(Road.Along[Piece + 1] - Road.Along[Piece], 0.001f), 0.f, 1.f);
		const FVector3f Point = FMath::Lerp(Road.Points[Piece], Road.Points[Piece + 1], Share);
		return FVector2D(Point.X, Point.Y);
	};

	Add(At(From));
	const int32 Num = Road.Points.Num();
	for (int32 Step = 0; Step < Num; ++Step)
	{
		const int32 Index = From <= To ? Step : Num - 1 - Step;
		if (Road.Along[Index] > FMath::Min(From, To) && Road.Along[Index] < FMath::Max(From, To))
		{
			Add(FVector2D(Road.Points[Index].X, Road.Points[Index].Y));
		}
	}
	Add(At(To));
}

bool FRoadRoute::Plan(const FIslandData& Data, const FVector& From, const FVector2D& To)
{
	Clear();
	Connect(Data);
	const FSpot Start = Nearest(Data, FVector2D(From.X, From.Y), &From.Z);
	const FSpot Goal = Nearest(Data, To, nullptr);
	if (Start.Road == INDEX_NONE || Goal.Road == INDEX_NONE)
	{
		return false;
	}

	const FIslandRoad& First = Data.Roads[Start.Road];
	const FIslandRoad& Last = Data.Roads[Goal.Road];
	const float FirstLength = First.Along.Last(), LastLength = Last.Along.Last();
	const float FirstPace = RoutePace(First.Kind), LastPace = RoutePace(Last.Kind);

	// Dijkstra: always goes on from the junction that is reached the fastest
	TArray<float> Cost;
	TArray<int32> Before, Via;
	Cost.Init(TNumericLimits<float>::Max(), RoadsAt.Num());
	Before.Init(INDEX_NONE, RoadsAt.Num());
	Via.Init(INDEX_NONE, RoadsAt.Num());
	TArray<FOpenJunction> Open;
	const auto Reach = [&](int32 Node, float NewCost, int32 From_, int32 Road)
	{
		if (NewCost < Cost[Node])
		{
			Cost[Node] = NewCost;
			Before[Node] = From_;
			Via[Node] = Road;
			Open.HeapPush(FOpenJunction{ NewCost, Node });
		}
	};
	Reach(StartNode[Start.Road], Start.Along / FirstPace, INDEX_NONE, INDEX_NONE);
	Reach(EndNode[Start.Road], (FirstLength - Start.Along) / FirstPace, INDEX_NONE, INDEX_NONE);
	while (Open.Num() > 0)
	{
		FOpenJunction Next;
		Open.HeapPop(Next, EAllowShrinking::No);
		if (Next.Cost > Cost[Next.Node])
		{
			continue; // found a faster way in the meantime
		}
		for (const int32 Road : RoadsAt[Next.Node])
		{
			const int32 Other = StartNode[Road] == Next.Node ? EndNode[Road] : StartNode[Road];
			Reach(Other, Next.Cost + Data.Roads[Road].Along.Last() / RoutePace(Data.Roads[Road].Kind), Next.Node, Road);
		}
	}

	const int32 GoalStart = StartNode[Goal.Road], GoalEnd = EndNode[Goal.Road];
	const float ByStart = Cost[GoalStart] < TNumericLimits<float>::Max() ? Cost[GoalStart] + Goal.Along / LastPace : TNumericLimits<float>::Max();
	const float ByEnd = Cost[GoalEnd] < TNumericLimits<float>::Max() ? Cost[GoalEnd] + (LastLength - Goal.Along) / LastPace : TNumericLimits<float>::Max();
	const float Best = FMath::Min(ByStart, ByEnd);

	if (Start.Road == Goal.Road && FMath::Abs(Start.Along - Goal.Along) / FirstPace <= Best)
	{
		AddPiece(Data, Start.Road, Start.Along, Goal.Along);
		return !IsEmpty();
	}
	if (Best == TNumericLimits<float>::Max())
	{
		return false;
	}

	TArray<int32> Nodes;
	for (int32 Node = ByStart <= ByEnd ? GoalStart : GoalEnd; Node != INDEX_NONE; Node = Before[Node])
	{
		Nodes.Add(Node);
	}
	Algo::Reverse(Nodes);

	const bool bLoop = StartNode[Start.Road] == EndNode[Start.Road];
	const bool bBack = Nodes[0] == StartNode[Start.Road] && (!bLoop || Start.Along <= FirstLength - Start.Along);
	AddPiece(Data, Start.Road, Start.Along, bBack ? 0.f : FirstLength);
	for (int32 Index = 1; Index < Nodes.Num(); ++Index)
	{
		const int32 Road = Via[Nodes[Index]];
		const float Length = Data.Roads[Road].Along.Last();
		const bool bForward = StartNode[Road] == Nodes[Index - 1];
		AddPiece(Data, Road, bForward ? 0.f : Length, bForward ? Length : 0.f);
	}
	AddPiece(Data, Goal.Road, ByStart <= ByEnd ? 0.f : LastLength, Goal.Along);
	return !IsEmpty();
}

double FRoadRoute::Follow(const FVector2D& Here)
{
	if (IsEmpty())
	{
		return 0.0;
	}
	// Only the next bit: the route may pass the same place twice
	const int32 Until = FMath::Min(Current + 60, Points.Num() - 1);
	double Best = TNumericLimits<double>::Max();
	int32 BestPiece = Current;
	for (int32 Piece = FMath::Max(Current - 4, 0); Piece < Until; ++Piece)
	{
		const FVector2D Way = Points[Piece + 1] - Points[Piece];
		const double Share = FMath::Clamp(FVector2D::DotProduct(Here - Points[Piece], Way) / FMath::Max(Way.SizeSquared(), 1.e-6), 0.0, 1.0);
		const double Distance = (Points[Piece] + Way * Share - Here).Size();
		if (Distance < Best)
		{
			Best = Distance;
			BestPiece = Piece;
			Passed = FMath::Lerp(Along[Piece], Along[Piece + 1], static_cast<float>(Share));
		}
	}
	Current = BestPiece;
	return Best;
}

TArray<FVector2D> FRoadRoute::GetRest() const
{
	TArray<FVector2D> Rest;
	if (!IsEmpty())
	{
		const float Share = (Passed - Along[Current]) / FMath::Max(Along[Current + 1] - Along[Current], 0.001f);
		Rest.Reserve(Points.Num() - Current);
		Rest.Add(FMath::Lerp(Points[Current], Points[Current + 1], static_cast<double>(FMath::Clamp(Share, 0.f, 1.f))));
		Rest.Append(Points.GetData() + Current + 1, Points.Num() - Current - 1);
	}
	return Rest;
}

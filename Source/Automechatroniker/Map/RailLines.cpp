// Grand Theft Automechatroniker

#include "RailLines.h"

namespace
{
	constexpr double TrainPace = 17.0, TrainGathers = 0.8;   // m/s, m/s²
	constexpr double TrainRests = 22.0;                      // seconds at each end
	constexpr double RailTop = 0.14;                         // above the line in the data, see AddRailway in IslandMesher.cpp
	constexpr double RailRoom = 3.3;                         // metres between the middles of two tracks
	constexpr double ShortestTrack = 260.0;

	double FlatWay(const FVector& A, const FVector& B)
	{
		return FVector2D(A.X - B.X, A.Y - B.Y).Size();
	}

	/** Seconds and metres of a ride from one end to the other. */
	struct FRide
	{
		double Far, Fast, Speeding, Seconds;

		explicit FRide(double InFar)
			: Far(InFar)
			, Fast(FMath::Min(TrainPace, FMath::Sqrt(InFar * TrainGathers)))
			, Speeding(Fast / TrainGathers)
			, Seconds(2.0 * Speeding + (InFar - Fast * Speeding) / Fast)
		{
		}

		double At(double Time, double& OutSpeed) const
		{
			const double Early = FMath::Min(Time, Seconds - Time);
			OutSpeed = FMath::Clamp(Early * TrainGathers, 0.0, Fast);
			const double Done = Early < Speeding ? 0.5 * TrainGathers * Early * Early : 0.5 * Fast * Speeding + Fast * (Early - Speeding);
			return Time * 2.0 < Seconds ? Done : Far - Done;
		}
	};
}

FVector FRailLine::At(double Where) const
{
	int32 Low = 0, High = Points.Num() - 1;
	while (High - Low > 1)
	{
		const int32 Middle = (Low + High) / 2;
		(Along[Middle] <= Where ? Low : High) = Middle;
	}
	const double Share = FMath::Clamp((Where - Along[Low]) / FMath::Max(static_cast<double>(Along[High] - Along[Low]), 0.001), 0.0, 1.0);
	return Points[Low] + (Points[High] - Points[Low]) * Share;
}

void FRailLines::Connect(const FIslandData& Data)
{
	Lines.Reset();
	Gates.Reset();

	// ---- Pieces of track that go on straight belong together ----
	TArray<int32> Tracks;
	for (int32 Index = 0; Index < Data.Roads.Num(); ++Index)
	{
		if (Data.Roads[Index].Kind == EIslandRoad::Rail && Data.Roads[Index].Points.Num() > 1)
		{
			Tracks.Add(Index);
		}
	}
	TArray<uint8> Used;
	Used.Init(0, Tracks.Num());
	TArray<TArray<FVector>> Ways;
	for (;;)
	{
		int32 First = INDEX_NONE;
		for (int32 Index = 0; Index < Tracks.Num(); ++Index)
		{
			if (!Used[Index] && (First == INDEX_NONE || Data.Roads[Tracks[Index]].Along.Last() > Data.Roads[Tracks[First]].Along.Last()))
			{
				First = Index;
			}
		}
		if (First == INDEX_NONE)
		{
			break;
		}
		Used[First] = 1;
		TArray<FVector> Way;
		for (const FVector3f& Point : Data.Roads[Tracks[First]].Points)
		{
			Way.Add(FVector(Point));
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (;;)
			{
				const FVector End = Way.Last(), Before = Way[Way.Num() - 2];
				const FVector2D Going = FVector2D(End.X - Before.X, End.Y - Before.Y).GetSafeNormal();
				int32 Best = INDEX_NONE;
				bool bBackwards = false;
				double Straightest = 0.9;   // about 25 degrees
				for (int32 Index = 0; Index < Tracks.Num(); ++Index)
				{
					const TArray<FVector3f>& Points = Data.Roads[Tracks[Index]].Points;
					for (const bool bBack : { false, true })
					{
						const FVector From(bBack ? Points.Last() : Points[0]), Next(bBack ? Points[Points.Num() - 2] : Points[1]);
						const double Straight = FVector2D::DotProduct(Going, FVector2D(Next.X - From.X, Next.Y - From.Y).GetSafeNormal());
						if (!Used[Index] && FlatWay(From, End) < 0.2 && Straight > Straightest)
						{
							Straightest = Straight;
							Best = Index;
							bBackwards = bBack;
						}
					}
				}
				if (Best == INDEX_NONE)
				{
					break;
				}
				Used[Best] = 1;
				const TArray<FVector3f>& Points = Data.Roads[Tracks[Best]].Points;
				for (int32 Number = 1; Number < Points.Num(); ++Number)
				{
					Way.Add(FVector(Points[bBackwards ? Points.Num() - 1 - Number : Number]));
				}
			}
			for (int32 Low = 0, High = Way.Num() - 1; Low < High; ++Low, --High)
			{
				Swap(Way[Low], Way[High]);
			}
		}
		Ways.Add(Way);
	}

	// ---- The longest first. The others keep away from it, so that no two trains ever meet at a switch ----
	const auto LengthOf = [](const TArray<FVector>& Way)
	{
		double Sum = 0.0;
		for (int32 Index = 1; Index < Way.Num(); ++Index)
		{
			Sum += FlatWay(Way[Index - 1], Way[Index]);
		}
		return Sum;
	};
	while (Ways.Num() > 0)
	{
		int32 Longest = 0;
		for (int32 Index = 1; Index < Ways.Num(); ++Index)
		{
			Longest = LengthOf(Ways[Index]) > LengthOf(Ways[Longest]) ? Index : Longest;
		}
		const TArray<FVector> Way = Ways[Longest];
		Ways.RemoveAt(Longest);

		// Points every few metres, also for smooth curves
		TArray<FVector> Fine;
		for (int32 Index = 1; Index < Way.Num(); ++Index)
		{
			const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FlatWay(Way[Index - 1], Way[Index]) / 3.0));
			for (int32 Step = Index == 1 ? 0 : 1; Step <= Steps; ++Step)
			{
				Fine.Add(Way[Index - 1] + (Way[Index] - Way[Index - 1]) * (static_cast<double>(Step) / Steps));
			}
		}
		int32 BestFirst = 0, BestNum = 0, RunFirst = 0;
		for (int32 Index = 0; Index <= Fine.Num(); ++Index)
		{
			bool bTaken = Index == Fine.Num();
			if (Index > 0 && Index + 1 < Fine.Num())
			{
				// No train goes around a corner
				const FVector In = Fine[Index] - Fine[Index - 1], Out = Fine[Index + 1] - Fine[Index];
				bTaken = FVector2D::DotProduct(FVector2D(In.X, In.Y).GetSafeNormal(), FVector2D(Out.X, Out.Y).GetSafeNormal()) < 0.95;
			}
			for (int32 Other = 0; Other < Lines.Num() && !bTaken; ++Other)
			{
				for (const FVector& Point : Lines[Other].Points)
				{
					if (FMath::Abs(Point.X - Fine[Index].X) < RailRoom && FlatWay(Point, Fine[Index]) < RailRoom && FMath::Abs(Point.Z - Fine[Index].Z) < 4.5)
					{
						bTaken = true;
						break;
					}
				}
			}
			if (bTaken)
			{
				if (Index - RunFirst > BestNum)
				{
					BestNum = Index - RunFirst;
					BestFirst = RunFirst;
				}
				RunFirst = Index + 1;
			}
		}
		FRailLine Line;
		for (int32 Index = BestFirst; Index < BestFirst + BestNum; ++Index)
		{
			const FVector Place = Fine[Index] + FVector(0.0, 0.0, RailTop);
			Line.Along.Add(Line.Points.Num() > 0 ? Line.Along.Last() + static_cast<float>(FlatWay(Line.Points.Last(), Place)) : 0.f);
			Line.Points.Add(Place);
		}
		if (Line.Points.Num() > 1 && Line.Length() > ShortestTrack)
		{
			Line.Delay = Lines.Num() * 37.0;
			Lines.Add(Line);
		}
	}

	// ---- Which line does a barrier belong to? ----
	for (int32 Index = 0; Index < Data.Things.Num(); ++Index)
	{
		const FIslandThing& Thing = Data.Things[Index];
		if (Thing.Kind != EIslandThing::Barrier)
		{
			continue;
		}
		// The post stands beside the lane that it closes
		const FVector2D Lane(Thing.X - FMath::Cos(Thing.Yaw) * 2.3, Thing.Y - FMath::Sin(Thing.Yaw) * 2.3);
		// Between two tracks a barrier stays open: whoever is there has to get out. The one before the first track closes for both
		const FVector2D Drives(-FMath::Sin(Thing.Yaw), FMath::Cos(Thing.Yaw));
		bool bBetween = false;
		for (const FRailLine& Line : Lines)
		{
			for (const FVector& Point : Line.Points)
			{
				const FVector2D There(Point.X - Lane.X, Point.Y - Lane.Y);
				const double Ahead = FVector2D::DotProduct(There, Drives);
				bBetween |= Ahead < -1.0 && Ahead > -14.0 && FMath::Abs(There.X * Drives.Y - There.Y * Drives.X) < 1.8 && FMath::Abs(Point.Z - Thing.Z) < 4.0;
			}
		}
		if (bBetween)
		{
			continue;
		}
		// Several tracks can lie side by side: one gate for each
		for (int32 Number = 0; Number < Lines.Num(); ++Number)
		{
			double Nearest = 6.0;
			FRailGate Gate;
			for (int32 Point = 0; Point < Lines[Number].Points.Num(); ++Point)
			{
				const FVector2D There(Lines[Number].Points[Point].X - Lane.X, Lines[Number].Points[Point].Y - Lane.Y);
				const double Ahead = FVector2D::DotProduct(There, Drives), Far = FMath::Abs(There.X * Drives.Y - There.Y * Drives.X);
				if (Ahead > 0.0 && Ahead < 26.0 && Far < Nearest && FMath::Abs(Lines[Number].Points[Point].Z - Thing.Z) < 4.0)
				{
					Nearest = Far;
					Gate = FRailGate{ Index, Number, Lines[Number].Along[Point] };
				}
			}
			if (Gate.Line != INDEX_NONE)
			{
				Gates.Add(Gate);
			}
		}
	}
}

FTrainNow FRailLines::Find(const FRailLine& Line, double Time)
{
	const FRide Ride(Line.Length() - TrainLength - 2.0);
	const double Round = 2.0 * (Ride.Seconds + TrainRests);
	double Clock = FMath::Fmod(Time + Line.Delay, Round);
	Clock += Clock < 0.0 ? Round : 0.0;
	const bool bBack = Clock >= Round * 0.5;
	Clock -= bBack ? Round * 0.5 : 0.0;
	double Speed = 0.0;
	const double Done = Clock < TrainRests ? 0.0 : Ride.At(Clock - TrainRests, Speed);
	FTrainNow Now;
	Now.Along = TrainLength * 0.5 + 1.0 + (bBack ? Ride.Far - Done : Done);
	Now.Speed = bBack ? -Speed : Speed;
	return Now;
}

bool FRailLines::IsClosed(const FRailGate& Gate, double Time) const
{
	double Low = 1.0e9, High = -1.0e9;
	for (double Ahead = -1.5; Ahead <= WarnSeconds; Ahead += 1.5)
	{
		const double Along = Find(Lines[Gate.Line], Time + Ahead).Along;
		Low = FMath::Min(Low, Along);
		High = FMath::Max(High, Along);
	}
	const double Reach = TrainLength * 0.5 + 5.0;
	return Gate.Along > Low - Reach && Gate.Along < High + Reach;
}

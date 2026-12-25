// Grand Theft Automechatroniker

#include "WalkingLines.h"

namespace
{
	constexpr double PavementMiddle = 1.0;   // from the edge of the road, see WALK in Tools/Map/surfaces.py
	constexpr double PavementHeight = 0.1;
	constexpr double ShortestLine = 4.0;

	/** Does this road have pavements? */
	bool IsWalkable(const FIslandRoad& Road)
	{
		return Road.bUrban && Road.Kind != EIslandRoad::Motorway && Road.Kind != EIslandRoad::Link && Road.Kind != EIslandRoad::Rail;
	}

	/** A roundabout: people walk around it, but not on its island. */
	bool IsRing(const FIslandRoad& Road)
	{
		return Road.Points.Num() > 3 && (FVector(Road.Points[0]) - FVector(Road.Points.Last())).Size() < 0.5;
	}

	double SignedArea(const FIslandRoad& Road)
	{
		double Area = 0.0;
		for (int32 Index = 0; Index + 1 < Road.Points.Num(); ++Index)
		{
			const FVector A(Road.Points[Index]), B(Road.Points[Index + 1]);
			Area += (A.X * B.Y - B.X * A.Y) / 2;
		}
		return Area;
	}

	/** The line beside a piece of road. Side: 1 = left, -1 = right. */
	void AddLine(const FIslandRoad& Road, const FIslandRoadPiece& Piece, double Side, TArray<TArray<FVector>>& Out)
	{
		// The first and the last metres belong to the junctions
		const double From = FMath::Max<double>(Road.Along[Piece.First], Road.TrimStart);
		const double To = FMath::Min<double>(Road.Along[Piece.Last], Road.Along.Last() - Road.TrimEnd);
		if (To - From < ShortestLine)
		{
			return;
		}

		TArray<FVector> Line;
		const double Away = Side * (Road.Width / 2 + PavementMiddle);
		for (int32 Index = Piece.First; Index < Piece.Last; ++Index)
		{
			const double Start = Road.Along[Index], End = Road.Along[Index + 1];
			if (End <= From || Start >= To || End - Start < 0.01)
			{
				continue;
			}
			const FVector A(Road.Points[Index]), B(Road.Points[Index + 1]);
			const auto Beside = [&](double Along)
			{
				// At a corner the line follows the middle between both directions
				const int32 Corner = Along <= Start ? Index : Along >= End ? Index + 1 : INDEX_NONE;
				FVector Way = B - A;
				if (Corner > 0 && Corner + 1 < Road.Points.Num())
				{
					const FVector Before = FVector(Road.Points[Corner]) - FVector(Road.Points[Corner - 1]);
					const FVector After = FVector(Road.Points[Corner + 1]) - FVector(Road.Points[Corner]);
					Way = Before.GetSafeNormal() + After.GetSafeNormal();
				}
				const FVector Left = FVector(-Way.Y, Way.X, 0.0).GetSafeNormal();
				return A + (B - A) * ((Along - Start) / (End - Start)) + Left * Away + FVector(0, 0, PavementHeight);
			};
			const FVector Next = Beside(FMath::Min(End, To));
			if (Line.Num() == 0)
			{
				Line.Add(Beside(FMath::Max(Start, From)));
			}
			// On the inside of a sharp corner the pavement is shorter than the road
			const FVector Step = Next - Line.Last();
			if (Step.X * (B.X - A.X) + Step.Y * (B.Y - A.Y) > 0.0)
			{
				Line.Add(Next);
			}
		}
		if (Line.Num() > 1)
		{
			Out.Add(Line);
		}
	}
}

void WalkingLines::Find(const FIslandData& Data, const FVector& Near, double Radius, TArray<TArray<FVector>>& Out)
{
	for (int32 TileY = Data.TileOf(Near.Y - Radius); TileY <= Data.TileOf(Near.Y + Radius); ++TileY)
	{
		for (int32 TileX = Data.TileOf(Near.X - Radius); TileX <= Data.TileOf(Near.X + Radius); ++TileX)
		{
			for (const FIslandRoadPiece& Piece : Data.Tile(TileX, TileY).Roads)
			{
				const FIslandRoad& Road = Data.Roads[Piece.Road];
				if (!IsWalkable(Road))
				{
					continue;
				}
				const double Inside = IsRing(Road) ? (SignedArea(Road) > 0.0 ? 1.0 : -1.0) : 0.0;
				for (const double Side : { 1.0, -1.0 })
				{
					if (Side != Inside)
					{
						AddLine(Road, Piece, Side, Out);
					}
				}
			}
		}
	}
}

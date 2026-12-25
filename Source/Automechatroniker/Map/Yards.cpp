// Grand Theft Automechatroniker

#include "Yards.h"

namespace
{
	constexpr uint8 HallStyle = 4;

	/** Level, and neither a road nor another house in the way. */
	bool HasRoom(const FIslandData& Data, double X, double Y, int32 Own)
	{
		const double Height = Data.GroundHeight(X, Y);
		if (FMath::Abs(Data.GroundHeight(X + 1.5, Y) - Height) > 0.25 || FMath::Abs(Data.GroundHeight(X, Y + 1.5) - Height) > 0.25 || Data.WaterHeight(X, Y) > Height - 0.4)
		{
			return false;
		}
		constexpr double Around = 40.0;   // half of the longest hall
		for (int32 TileY = Data.TileOf(Y - Around); TileY <= Data.TileOf(Y + Around); ++TileY)
		{
			for (int32 TileX = Data.TileOf(X - Around); TileX <= Data.TileOf(X + Around); ++TileX)
			{
				const FIslandTile& Tile = Data.Tile(TileX, TileY);
				for (const FIslandRoadPiece& Piece : Tile.Roads)
				{
					const FIslandRoad& Road = Data.Roads[Piece.Road];
					const double Reach = Road.Width / 2 + 3.6;   // with the pavement
					for (int32 Index = Piece.First; Index < Piece.Last; ++Index)
					{
						const double Ax = Road.Points[Index].X, Ay = Road.Points[Index].Y;
						const double StepX = Road.Points[Index + 1].X - Ax, StepY = Road.Points[Index + 1].Y - Ay;
						const double Share = FMath::Clamp(((X - Ax) * StepX + (Y - Ay) * StepY) / FMath::Max(StepX * StepX + StepY * StepY, 0.01), 0.0, 1.0);
						const double AwayX = X - Ax - StepX * Share, AwayY = Y - Ay - StepY * Share;
						if (AwayX * AwayX + AwayY * AwayY < Reach * Reach)
						{
							return false;
						}
					}
				}
				for (const int32 Index : Tile.Buildings)
				{
					const FIslandBuilding& House = Data.Buildings[Index];
					const double C = FMath::Cos(House.Yaw), S = FMath::Sin(House.Yaw);
					const double U = (X - House.X) * C + (Y - House.Y) * S, V = (Y - House.Y) * C - (X - House.X) * S;
					if (Index != Own && FMath::Abs(U) < House.Width / 2 + 0.9 && FMath::Abs(V) < House.Depth / 2 + 0.9)
					{
						return false;
					}
				}
			}
		}
		return true;
	}
}

void Yards::FindCrates(const FIslandData& Data, int32 House, TArray<FCratePlace>& Out)
{
	Out.Reset();
	const FIslandBuilding& Hall = Data.Buildings[House];
	FRandomStream Dice(House * 7 + 3);
	if (Hall.Style != HallStyle || Hall.Width < 10.f || Dice.FRand() > 0.5f)
	{
		return;
	}
	// A row along the wall away from the street
	const double C = FMath::Cos(Hall.Yaw), S = FMath::Sin(Hall.Yaw);
	const int32 Row = Dice.RandRange(2, 4);
	const double First = (Dice.FRand() - 0.5f) * (Hall.Width - Row * 1.2 - 2.0) - Row * 0.6 + 0.6;
	for (int32 Index = 0; Index < Row; ++Index)
	{
		const double U = First + Index * 1.2, V = Hall.Depth / 2 + 0.85 + Dice.FRandRange(0.f, 0.25f);
		FCratePlace Place;
		Place.X = Hall.X + C * U - S * V;
		Place.Y = Hall.Y + S * U + C * V;
		Place.Yaw = Hall.Yaw + Dice.FRandRange(-0.12f, 0.12f);
		Place.Num = Dice.FRand() < 0.35f ? 2 : 1;
		if (HasRoom(Data, Place.X, Place.Y, House))
		{
			Out.Add(Place);
		}
	}
}

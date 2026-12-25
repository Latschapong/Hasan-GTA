// Grand Theft Automechatroniker

#include "Meadows.h"

namespace
{
	/** Goats like it steeper, and live higher up (metres). */
	constexpr float GoatHeight = 95.f;

	uint32 MixSquare(int32 X, int32 Y)
	{
		uint32 Value = static_cast<uint32>(X) * 73856093u ^ static_cast<uint32>(Y) * 19349663u;
		Value = (Value ^ (Value >> 13)) * 1274126177u;
		return Value ^ (Value >> 16);
	}
}

bool Meadows::IsFree(const FIslandData& Data, double X, double Y)
{
	const int32 Column = FMath::RoundToInt32((X + Data.Border) / Data.Cell);
	const int32 Row = FMath::RoundToInt32((Y + Data.Border) / Data.Cell);
	if (Column < 2 || Row < 2 || Column > Data.Size - 3 || Row > Data.Size - 3)
	{
		return false;
	}
	for (int32 Dy = -1; Dy <= 1; ++Dy)
	{
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			if (Data.CoverAt(Column + Dx, Row + Dy) != EIslandCover::Grass)
			{
				return false;
			}
		}
	}
	const double Height = Data.GroundHeight(X, Y);
	const double SlopeX = (Data.GroundHeight(X + 2.0, Y) - Data.GroundHeight(X - 2.0, Y)) / 4.0;
	const double SlopeY = (Data.GroundHeight(X, Y + 2.0) - Data.GroundHeight(X, Y - 2.0)) / 4.0;
	if (SlopeX * SlopeX + SlopeY * SlopeY > 0.4 * 0.4 || Data.WaterHeight(X, Y) > Height - 0.4)
	{
		return false;
	}

	constexpr double Around = 14.0;
	for (int32 TileY = Data.TileOf(Y - Around); TileY <= Data.TileOf(Y + Around); ++TileY)
	{
		for (int32 TileX = Data.TileOf(X - Around); TileX <= Data.TileOf(X + Around); ++TileX)
		{
			const FIslandTile& Tile = Data.Tile(TileX, TileY);
			for (const FIslandRoadPiece& Piece : Tile.Roads)
			{
				const FIslandRoad& Road = Data.Roads[Piece.Road];
				const double Reach = Road.Width / 2 + 4.5;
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
			for (const int32 Index : Tile.Trees)
			{
				const FIslandTree& Tree = Data.Trees[Index];
				if (FMath::Abs(Tree.X - X) < 1.6 && FMath::Abs(Tree.Y - Y) < 1.6)
				{
					return false;
				}
			}
			for (const int32 Index : Tile.Buildings)
			{
				const FIslandBuilding& House = Data.Buildings[Index];
				const double Reach = (House.Width + House.Depth) / 2 + 3.0;
				if (FMath::Abs(House.X - X) < Reach && FMath::Abs(House.Y - Y) < Reach)
				{
					return false;
				}
			}
		}
	}
	return true;
}

bool Meadows::FindHerd(const FIslandData& Data, int32 SquareX, int32 SquareY, FHerdPlace& Out)
{
	FRandomStream Dice(static_cast<int32>(MixSquare(SquareX, SquareY)));
	if (Dice.FRand() > 0.75f)
	{
		return false;
	}
	for (int32 Try = 0; Try < 10; ++Try)
	{
		Out.X = (SquareX + Dice.FRandRange(0.15f, 0.85f)) * Square - Data.Border;
		Out.Y = (SquareY + Dice.FRandRange(0.15f, 0.85f)) * Square - Data.Border;
		const bool bAirport = Out.X > 3800.0 && Out.X < 5140.0 && Out.Y > 6250.0;   // see Tools/Map/airport.py
		if (bAirport || !IsFree(Data, Out.X, Out.Y))
		{
			continue;
		}
		// How far does the meadow go in every direction?
		int32 Free = 0;
		constexpr int32 Num = 24;
		constexpr double Reach = 20.0;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Index / 8.0, Far = Reach * (1 + Index / 8) / 3.0;
			Free += IsFree(Data, Out.X + FMath::Cos(Angle) * Far, Out.Y + FMath::Sin(Angle) * Far) ? 1 : 0;
		}
		if (Free < Num * 3 / 4)
		{
			continue;
		}
		const bool bHigh = Data.GroundHeight(Out.X, Out.Y) > Data.SeaLevel + GoatHeight;
		Out.bGoats = Dice.FRand() < (bHigh ? 0.5f : 0.15f);
		Out.Num = Out.bGoats ? Dice.RandRange(4, 7) : Dice.RandRange(4, 8);
		Out.Range = static_cast<float>(Reach);
		return true;
	}
	return false;
}

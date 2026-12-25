// Grand Theft Automechatroniker

#include "Radars.h"

namespace
{
	constexpr int32 RadarsPerTown = 2, RadarsInCountry = 10, RadarsOnMotorway = 5;
	constexpr double RadarView = 45.0;       // metres of straight, level road in front of it
	constexpr double RadarsApart = 230.0;

	/** On the right of the road for whoever drives bForward. False if there is no good place. */
	bool PlaceBeside(const FIslandData& Data, const FIslandRoad& Road, float Where, bool bForward, Radars::FRadar& Out)
	{
		int32 Point = 0;
		while (Point + 2 < Road.Points.Num() && Road.Along[Point + 1] < Where)
		{
			++Point;
		}
		const double Sign = bForward ? 1.0 : -1.0;
		const FVector A(Road.Points[Point]), B(Road.Points[Point + 1]);
		const FVector2D Way = FVector2D((B.X - A.X) * Sign, (B.Y - A.Y) * Sign).GetSafeNormal();
		const double Share = (Where - Road.Along[Point]) / FMath::Max(Road.Along[Point + 1] - Road.Along[Point], 0.01f);
		const FVector Middle = A + (B - A) * Share;

		// It has to see the cars, and stands on solid ground
		for (int32 Index = 0; Index < Road.Points.Num(); ++Index)
		{
			const double Before = (Where - Road.Along[Index]) * Sign;
			if (Before < -12.0 || Before > RadarView)
			{
				continue;
			}
			const FVector Place(Road.Points[Index]);
			const double Aside = (Place.X - Middle.X) * Way.Y - (Place.Y - Middle.Y) * Way.X;
			if (Road.Deck[Index] || FMath::Abs(Aside) > 1.8 || FMath::Abs(Place.Z - Middle.Z) > 2.2)
			{
				return false;
			}
		}
		const double Beside = Road.Width / 2 + (Road.Kind == EIslandRoad::Motorway ? 1.9 : 1.55);
		const FVector2D Foot(Middle.X + Way.Y * Beside, Middle.Y - Way.X * Beside);
		for (int32 TileY = Data.TileOf(Foot.Y - 4.0); TileY <= Data.TileOf(Foot.Y + 4.0); ++TileY)
		{
			for (int32 TileX = Data.TileOf(Foot.X - 4.0); TileX <= Data.TileOf(Foot.X + 4.0); ++TileX)
			{
				for (const int32 Index : Data.Tile(TileX, TileY).Things)
				{
					const FIslandThing& Thing = Data.Things[Index];
					const double Reach = Thing.Kind == EIslandThing::Shelter || Thing.Kind == EIslandThing::ParkedCar || Thing.Kind == EIslandThing::ParkingSpace ? 4.0 : 1.6;
					if (FMath::Abs(Thing.X - Foot.X) < Reach && FMath::Abs(Thing.Y - Foot.Y) < Reach)
					{
						return false;
					}
				}
			}
		}
		const double Ground = Data.GroundHeight(Foot.X, Foot.Y);
		if (FMath::Abs(Ground - Middle.Z) > 0.8)
		{
			return false;
		}
		Out.Place = FVector(Foot.X, Foot.Y, FMath::Max(Ground, Middle.Z));
		Out.Yaw = static_cast<float>(FMath::Atan2(-Way.Y, -Way.X));
		Out.LimitKmh = Radars::LimitOf(Road);
		Out.Road = Road.Name;
		return true;
	}
}

float Radars::LimitOf(const FIslandRoad& Road)
{
	return Road.Kind == EIslandRoad::Motorway ? 120.f : Road.Kind != EIslandRoad::Link && Road.bUrban ? 50.f : 80.f;
}

void Radars::Find(const FIslandData& Data, TArray<FRadar>& Out)
{
	Out.Reset();
	FRandomStream Dice(1819);
	TArray<int32> InTown;
	InTown.Init(0, Data.Places.Num());
	int32 InCountry = 0, OnMotorway = 0;
	for (int32 Try = 0; Try < 9000; ++Try)
	{
		const FIslandRoad& Road = Data.Roads[Dice.RandRange(0, Data.Roads.Num() - 1)];
		const bool bFast = Road.Kind == EIslandRoad::Motorway;
		const float Length = Road.Along.Last();
		// Roundabouts have no lines at all, see FIslandRoad::TrimStart
		if (Road.Kind == EIslandRoad::Rail || Road.Kind == EIslandRoad::Link || Road.Kind == EIslandRoad::Street || Length < 85.f || Road.TrimStart > 500.f)
		{
			continue;
		}
		const bool bForward = Dice.FRand() < 0.5f;
		const float Where = Dice.FRandRange(20.f, Length - 20.f);
		FRadar Radar;
		if ((bForward ? Where : Length - Where) < 50.f || !PlaceBeside(Data, Road, Where, bForward, Radar))
		{
			continue;
		}
		int32 Town = INDEX_NONE;
		for (int32 Index = 0; Index < Data.Places.Num(); ++Index)
		{
			const FIslandPlace& Place = Data.Places[Index];
			Town = Road.bUrban && Town == INDEX_NONE && FVector2D(Place.X - Radar.Place.X, Place.Y - Radar.Place.Y).Size() < Place.Radius ? Index : Town;
		}
		int32& Count = bFast ? OnMotorway : Town != INDEX_NONE ? InTown[Town] : InCountry;
		const int32 Most = bFast ? RadarsOnMotorway : Town != INDEX_NONE ? RadarsPerTown : RadarsInCountry;
		if (Count >= Most || Out.ContainsByPredicate([&Radar](const FRadar& Other) { return FVector::Dist2D(Other.Place, Radar.Place) < RadarsApart; }))
		{
			continue;
		}
		++Count;
		Out.Add(Radar);
	}
}

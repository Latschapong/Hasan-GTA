// Grand Theft Automechatroniker

#include "WeatherPlan.h"

namespace
{
	struct FWeatherRegion
	{
		double X, Y;
		/** Shares of the time with a clear sky, with clouds, and with rain. The rest is heavy rain. */
		float Clear, Cloudy, Rainy;
		/** How many mornings begin with fog */
		float Foggy;
	};

	// Zurich and the Limmattal, Winterthur, the Saeuliamt, Luzern, the Goldkueste, the Gotthard
	constexpr FWeatherRegion WeatherRegions[] = {
		{ 2300.0, 5000.0, 0.60f, 0.20f, 0.14f, 0.60f },
		{ 5560.0, 4950.0, 0.57f, 0.23f, 0.14f, 0.25f },
		{ 1370.0, 2985.0, 0.60f, 0.21f, 0.14f, 0.40f },
		{ 1080.0, 1250.0, 0.53f, 0.22f, 0.17f, 0.30f },
		{ 4600.0, 2800.0, 0.62f, 0.20f, 0.13f, 0.20f },
		{ 4200.0, 1000.0, 0.68f, 0.16f, 0.10f, 0.0f } };

	constexpr double SpellHours = 4.0;     // so long the weather stays, then it may change
	constexpr double ChangeHours = 0.7;

	float WeatherDice(uint32 Seed, int32 A, int32 B)
	{
		uint32 Hash = Seed ^ (static_cast<uint32>(A) * 0x9E3779B9u) ^ (static_cast<uint32>(B) * 0x85EBCA6Bu);
		Hash = (Hash ^ (Hash >> 15)) * 0x2C1B3C6Du;
		Hash = (Hash ^ (Hash >> 12)) * 0x297A2D39u;
		Hash ^= Hash >> 15;
		return static_cast<float>(Hash >> 8) / 16777216.f;
	}

	FWeatherAt Spell(int32 Number, int32 Region, uint32 Seed)
	{
		FWeatherAt Result;
		// The first day begins with sun
		const float Dice = Number < 4 ? 0.f : WeatherDice(Seed, Number, Region);
		const FWeatherRegion& Here = WeatherRegions[Region];
		if (Dice < Here.Clear)
		{
			Result.Clouds = 0.15f * WeatherDice(Seed, Number, Region + 100);
		}
		else if (Dice < Here.Clear + Here.Cloudy)
		{
			Result.Clouds = 0.6f + 0.3f * WeatherDice(Seed, Number, Region + 100);
		}
		else
		{
			const bool bHeavy = Dice > Here.Clear + Here.Cloudy + Here.Rainy;
			Result.Clouds = bHeavy ? 1.f : 0.85f;
			Result.Rain = bHeavy ? 1.f : 0.35f + 0.3f * WeatherDice(Seed, Number, Region + 100);
		}
		return Result;
	}
}

FWeatherAt WeatherPlan::Find(double Hours, const FVector& Place, uint32 Seed)
{
	const int32 Number = FMath::FloorToInt32(Hours / SpellHours);
	const float Change = static_cast<float>(FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Hours - Number * SpellHours) / ChangeHours, 0.0, 1.0)));
	const int32 Day = FMath::FloorToInt32(Hours / 24.0);
	const double Hour = Hours - Day * 24.0;
	// Thickest from 4 to 8, gone by 10
	const float Morning = static_cast<float>(FMath::Clamp(FMath::Min((Hour - 2.0) / 2.0, (10.0 - Hour) / 2.0), 0.0, 1.0));
	// It fills the valley and ends some way up the hills
	const float Low = static_cast<float>(1.0 - FMath::SmoothStep(55.0, 95.0, Place.Z));

	FWeatherAt Result;
	double Sum = 0.0;
	for (int32 Region = 0; Region < static_cast<int32>(UE_ARRAY_COUNT(WeatherRegions)); ++Region)
	{
		const FWeatherRegion& Here = WeatherRegions[Region];
		const double Far = FMath::Square((Place.X - Here.X) / 700.0) + FMath::Square((Place.Y - Here.Y) / 700.0);
		const double Share = FMath::Exp(-0.5 * Far) + 1e-9 / (1.0 + Far);
		const FWeatherAt Before = Spell(Number - 1, Region, Seed), Now = Spell(Number, Region, Seed);
		const float Part = static_cast<float>(Share);
		const float Fog = Day > 0 && WeatherDice(Seed, Day, Region + 200) < Here.Foggy ? Morning * Low : 0.f;
		Result.Clouds += Part * FMath::Lerp(Before.Clouds, Now.Clouds, Change);
		Result.Rain += Part * FMath::Lerp(Before.Rain, Now.Rain, Change);
		Result.Fog += Part * Fog;
		Sum += Share;
	}
	Result.Clouds = static_cast<float>(Result.Clouds / Sum);
	Result.Rain = static_cast<float>(Result.Rain / Sum);
	Result.Fog = static_cast<float>(Result.Fog / Sum);
	// Between two regions there is no endless drizzle
	Result.Rain = FMath::Clamp((Result.Rain - 0.25f) / 0.75f, 0.f, 1.f);
	return Result;
}

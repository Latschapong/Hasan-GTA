// Grand Theft Automechatroniker

#include "Daylight.h"

namespace
{
	/** Direction to something in the sky. Turn: its angle after the highest point, Declination: how high its path is. Degrees. */
	FVector InTheSky(double Turn, double Declination)
	{
		constexpr double Latitude = 47.4;
		const double L = FMath::DegreesToRadians(Latitude), D = FMath::DegreesToRadians(Declination), H = FMath::DegreesToRadians(Turn);
		return FVector(
			-FMath::Cos(D) * FMath::Sin(H),
			FMath::Sin(D) * FMath::Cos(L) - FMath::Cos(D) * FMath::Cos(H) * FMath::Sin(L),
			FMath::Sin(D) * FMath::Sin(L) + FMath::Cos(D) * FMath::Cos(H) * FMath::Cos(L));
	}

	constexpr double Noon = 13.35;   // summer time

	/** From one point of the day to the next, in straight lines. The last point is the first one of the next day. */
	float OnTheCurve(const FVector2D* Points, int32 Num, double Hour)
	{
		for (int32 Index = 1; Index < Num; ++Index)
		{
			if (Hour <= Points[Index].X)
			{
				const FVector2D& A = Points[Index - 1];
				const FVector2D& B = Points[Index];
				return static_cast<float>(FMath::Lerp(A.Y, B.Y, FMath::Clamp((Hour - A.X) / (B.X - A.X), 0.0, 1.0)));
			}
		}
		return static_cast<float>(Points[Num - 1].Y);
	}
}

FVector Daylight::ToSun(double Hour)
{
	return InTheSky((Hour - Noon) * 15.0, 11.0);
}

FVector Daylight::ToMoon(double Hour)
{
	return InTheSky((Hour - Noon) * 15.0 - 180.0, 14.0);
}

float Daylight::Darkness(double Hour)
{
	// From 3 degrees above the horizon to 6 below it
	return static_cast<float>(FMath::Clamp((0.052 - ToSun(Hour).Z) / 0.157, 0.0, 1.0));
}

float Daylight::LitWindows(double Hour)
{
	static const FVector2D Points[] = { FVector2D(0.0, 0.22), FVector2D(1.5, 0.09), FVector2D(4.5, 0.05), FVector2D(6.0, 0.24), FVector2D(7.2, 0.0),
		FVector2D(19.4, 0.0), FVector2D(20.6, 0.42), FVector2D(22.2, 0.5), FVector2D(24.0, 0.22) };
	return OnTheCurve(Points, UE_ARRAY_COUNT(Points), Hour);
}

float Daylight::LitShops(double Hour)
{
	static const FVector2D Points[] = { FVector2D(0.0, 0.3), FVector2D(2.0, 0.15), FVector2D(5.0, 0.15), FVector2D(6.3, 0.7), FVector2D(7.2, 0.0),
		FVector2D(19.2, 0.0), FVector2D(20.0, 0.92), FVector2D(22.0, 0.75), FVector2D(24.0, 0.3) };
	return OnTheCurve(Points, UE_ARRAY_COUNT(Points), Hour);
}

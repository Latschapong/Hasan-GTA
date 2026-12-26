// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AHasanCar;

/**
 * Somebody at the wheel who knows where to go: officers, taxi drivers, and Kevin. Keeps to a route, brakes before curves,
 * goes around other cars and backs out of corners. The car needs AHasanCar::SetTrafficDriver.
 */
struct FCarPilot
{
	/** Along the road, and how fast one can be at each point (cm/s) */
	TArray<FVector> Points;
	TArray<float> Paces;
	int32 Next = 0;
	/** Does not brake for people, and hardly for cars. That is Kevin */
	bool bReckless = false;
	/** It has got stuck and backs out: a new route would not be bad. Whoever has read it sets it back */
	bool bBlocked = false;

	void SetRoute(TArray<FVector>&& NewPoints, TArray<float>&& NewPaces);
	void ClearRoute();
	bool HasRoute() const { return Points.IsValidIndex(Next); }
	/** How much of the route is left (cm) */
	double GetLeft(const FVector& Here) const;

	/** Follows the route. Fastest: cm/s, Hurry: times the pace of the curves. bStops: the last point is where it ends. Returns true when it is there. */
	bool Follow(AHasanCar& Car, double Fastest, double Hurry, bool bStops, float DeltaSeconds);

	/** Gas, brakes and steering towards a point at this pace (cm/s). Prey: this car may be hit */
	void Steer(AHasanCar& Car, const FVector& Aim, double Pace, const AHasanCar* Prey, float DeltaSeconds);

private:
	float StuckTime = 0.f;
	float ReverseTime = 0.f;
	float ReverseSteer = 0.f;
};

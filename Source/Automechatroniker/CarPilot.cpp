// Grand Theft Automechatroniker

#include "CarPilot.h"
#include "Citizen.h"
#include "HasanCar.h"
#include "StreetPeople.h"

#include "Engine/World.h"
#include "EngineUtils.h"

void FCarPilot::SetRoute(TArray<FVector>&& NewPoints, TArray<float>&& NewPaces)
{
	Points = MoveTemp(NewPoints);
	Paces = MoveTemp(NewPaces);
	Paces.SetNum(Points.Num());
	Next = 0;
}

void FCarPilot::ClearRoute()
{
	Points.Reset();
	Paces.Reset();
	Next = 0;
}

double FCarPilot::GetLeft(const FVector& Here) const
{
	double Left = HasRoute() ? (Points[Next] - Here).Size2D() : 0.0;
	for (int32 Index = Next + 1; Index < Points.Num(); ++Index)
	{
		Left += (Points[Index] - Points[Index - 1]).Size2D();
	}
	return Left;
}

bool FCarPilot::Follow(AHasanCar& Car, double Fastest, double Hurry, bool bStops, float DeltaSeconds)
{
	const FVector Here = Car.GetActorLocation();
	const double Reach = 380.0 + 0.42 * Car.GetVelocity().Size2D();
	while (Next < Points.Num() - 1 && ((Points[Next] - Here).Size2D() < Reach || (Points[Next + 1] - Here).Size2D() < (Points[Next] - Here).Size2D()))
	{
		++Next;
	}
	if (!HasRoute())
	{
		return true;
	}
	// As fast as the next curve allows
	double Pace = Fastest;
	const double Along = (Points[Next] - Here).Size2D();
	double Reached = FMath::Max(0.0, Along - 1.2 * Reach);
	for (int32 Index = Next; Index < Points.Num() && Reached < 7000.0; ++Index)
	{
		if (Index > Next)
		{
			Reached += (Points[Index] - Points[Index - 1]).Size2D();
		}
		const double Curve = Index == Points.Num() - 1 && bStops ? 0.0 : Paces[Index] * Hurry;
		Pace = FMath::Min(Pace, FMath::Sqrt(Curve * Curve + 2.0 * 800.0 * Reached));
	}
	const bool bThere = Next >= Points.Num() - 1 && Along < 500.0;
	Steer(Car, Points[Next], bThere ? 0.0 : Pace, nullptr, DeltaSeconds);
	return bThere;
}

void FCarPilot::Steer(AHasanCar& Car, const FVector& Aim, double Pace, const AHasanCar* Prey, float DeltaSeconds)
{
	if (!Car.HasTrafficDriver())
	{
		return;
	}
	const FTransform& Place = Car.GetActorTransform();
	const FVector Speed = Place.InverseTransformVectorNoScale(Car.GetVelocity());
	const double Forward = Speed.X;
	FVector Local = Place.InverseTransformPosition(Aim);

	// ---- Backwards out of a corner ----
	if (ReverseTime > 0.f)
	{
		ReverseTime -= DeltaSeconds;
		Car.DriveTraffic(0.f, 0.85f, ReverseSteer, false);
		return;
	}
	if (Pace > 200.0 && FMath::Abs(Forward) < 70.0)
	{
		StuckTime += DeltaSeconds;
		if (StuckTime > 1.5f)
		{
			StuckTime = 0.f;
			ReverseTime = FMath::FRandRange(1.f, 1.7f);
			ReverseSteer = Local.Y > 0.0 ? -34.f : 34.f;
			bBlocked = true;
		}
	}
	else
	{
		StuckTime = FMath::Max(0.f, StuckTime - DeltaSeconds);
	}

	// ---- Around other cars, and carefully past people ----
	double Aside = 0.0;
	double Nearest = 450.0 + 1.1 * FMath::Max(0.0, Forward);
	const double AimWay = Local.Y / FMath::Max(300.0, FMath::Abs(Local.X));
	for (TActorIterator<AHasanCar> It(Car.GetWorld()); It && Pace > 50.0; ++It)
	{
		if (*It == &Car || *It == Prey)
		{
			continue;
		}
		const FVector Other = Place.InverseTransformPosition(It->GetActorLocation());
		const double Off = Other.Y - AimWay * Other.X;
		if (Other.X < 150.0 || Other.X > Nearest || FMath::Abs(Off) > 215.0 || FMath::Abs(Other.Z) > 250.0)
		{
			continue;
		}
		Nearest = Other.X;
		Aside = (Off > 0.0 ? -1.0 : 1.0) * (265.0 - FMath::Abs(Off));
		const double Its = Place.InverseTransformVectorNoScale(It->GetVelocity()).X;
		// Somebody without manners squeezes past at full speed
		const double Gap = FMath::Max(Its, 0.0) + 250.0 + 0.9 * FMath::Max(0.0, Other.X - 420.0);
		Pace = FMath::Min(Pace, bReckless ? FMath::Max(1100.0, 1.8 * Gap) : Gap);
		Aside = Other.X > 900.0 ? Aside : Aside * 1.25;
	}
	if (const AStreetPeople* People = bReckless ? nullptr : AStreetPeople::Find(Car.GetWorld()))
	{
		for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
		{
			if (!IsValid(Somebody.Get()) || !Somebody->IsUpright())
			{
				continue;
			}
			const FVector Other = Place.InverseTransformPosition(Somebody->GetActorLocation());
			if (Other.X > 150.0 && Other.X < 350.0 + 0.7 * FMath::Max(0.0, Forward) && FMath::Abs(Other.Y - AimWay * Other.X) < 125.0 && FMath::Abs(Other.Z) < 200.0)
			{
				Pace = FMath::Min(Pace, 0.9 * FMath::Max(0.0, Other.X - 330.0));
			}
		}
	}
	if (Aside != 0.0)
	{
		Local.Y += Aside * FMath::Clamp(Local.X / FMath::Max(400.0, Nearest), 1.0, 3.0);
	}

	// ---- The front wheels point so that the car goes along a circle through that place ----
	const double Far = FMath::Max(250.0, Local.Size2D());
	double Angle = FMath::RadiansToDegrees(FMath::Atan2(2.0 * 250.0 * Local.Y / Far, Far));
	if (Local.X < 0.0)
	{
		Angle = Local.Y > 0.0 ? 40.0 : -40.0; // turns round
		Pace = FMath::Min(Pace, 700.0);
		if (Local.X < -300.0 && FMath::Abs(Forward) < 300.0 && Pace > 200.0 && StuckTime > 0.8f)
		{
			StuckTime = 2.f;
		}
	}
	const double Tight = FMath::Abs(FMath::Tan(static_cast<float>(FMath::DegreesToRadians(FMath::Clamp(Angle, -40.0, 40.0))))) / 250.0; // 1 / radius
	Pace = FMath::Min(Pace, FMath::Sqrt(1250.0 / FMath::Max(Tight, 1.0e-6)));

	const double Missing = Pace - Forward;
	float Gas = 0.f;
	float Brakes = 0.f;
	bool bHold = false;
	if (Pace < 40.0 && FMath::Abs(Forward) < 90.0)
	{
		bHold = true;
	}
	else if (Missing > 0.0)
	{
		Gas = static_cast<float>(FMath::Clamp(0.12 + Missing / 350.0, 0.0, 1.0));
	}
	else if (Missing < -70.0 && Forward > 60.0)
	{
		Brakes = static_cast<float>(FMath::Clamp(-Missing / 600.0, 0.12, 1.0));
	}
	Car.DriveTraffic(Gas, Brakes, static_cast<float>(FMath::Clamp(Angle, -40.0, 40.0)), bHold);
}

// Grand Theft Automechatroniker

#include "CarWater.h"
#include "CarDamage.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanSwim.h"
#include "HasanWeapons.h"
#include "Water.h"
#include "WaterSplash.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"

namespace
{
	/** The underside of the car, and the air intake behind its grille, seen from the middle of the physics box (cm) */
	constexpr double CarFloor = -42.0;
	const FVector CarIntake(170.0, 0.0, 5.0);
	/** It carries this many times its own weight while it is empty, and this much when it is full */
	constexpr double DryLift = 1.75;
	constexpr double FullLift = 0.62;
	/** Seconds until it is full, with closed and with open windows */
	constexpr float FillTime = 17.f;
	constexpr float FillTimeOpen = 9.f;
	constexpr float EngineLasts = 2.8f;

	/** Where the water pushes, and how much of the body is there. The boot is a box full of air, in front sits the engine */
	struct FFloatPoint
	{
		FVector Place;
		double Share;
		/** The water comes in here at this part of the filling time */
		float FillsFrom, FillsTo;
	};
	const FFloatPoint FloatPoints[] = {
		{ FVector(145.0, -58.0, CarFloor), 0.17, 0.f, 0.5f }, { FVector(145.0, 58.0, CarFloor), 0.17, 0.f, 0.5f },
		{ FVector(0.0, -62.0, CarFloor), 0.155, 0.2f, 0.8f }, { FVector(0.0, 62.0, CarFloor), 0.155, 0.2f, 0.8f },
		{ FVector(-145.0, -58.0, CarFloor), 0.175, 0.45f, 1.f }, { FVector(-145.0, 58.0, CarFloor), 0.175, 0.45f, 1.f } };
}

void UCarWaterComponent::Update(float DeltaSeconds)
{
	AHasanCar* Car = Cast<AHasanCar>(GetOwner());
	if (!Car || DeltaSeconds <= 0.f || !Car->Chassis->IsSimulatingPhysics())
	{
		return;
	}
	UBoxComponent* Body = Car->Chassis;
	const FTransform Place = Body->GetComponentTransform();
	const FVector Middle = Place.GetLocation();
	double Surface = 0.0;
	const double Before = Under;
	Under = Water::Find(GetWorld(), Middle, Surface) ? Surface - (Middle.Z + CarFloor) : 0.0;
	if (Under <= 0.0)
	{
		Under = 0.0;
		// It runs out again
		Filled = FMath::Max(0.f, Filled - DeltaSeconds / 12.f);
		Choking = FMath::Max(0.f, Choking - DeltaSeconds);
		if (Murk > 0.f)
		{
			Murk = 0.f;
			UHasanSwimComponent::ShowMurk(Car->ChaseCamera->PostProcessSettings, 0.f);
		}
		return;
	}
	const FVector Speed = Body->GetPhysicsLinearVelocity();

	// ---- It hits the water ----
	if (Before <= 0.0 && Speed.Size() > 220.0)
	{
		const FVector At(Middle.X, Middle.Y, Surface);
		const float Power = FMath::Clamp(static_cast<float>((0.5 * Speed.Size2D() + FMath::Abs(Speed.Z)) / 700.0), 0.5f, 2.f);
		if (AWaterSplash* Splash = AWaterSplash::Get(GetWorld()))
		{
			for (const double Along : { 120.0, -90.0 })
			{
				Splash->AddSplash(At + Place.GetUnitAxis(EAxis::X) * Along, Speed, Power);
			}
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Splash, At, 1.f);
		if (Car->GetHasan())
		{
			AHasanCharacter::Rumble(GetWorld(), 0.7f, 0.3f);
		}
	}

	// ---- The water comes in through every gap, faster where a window is missing ----
	if (Under > 50.0)
	{
		const bool bOpen = Car->Damage->IsDoorWindowOpen(0) || Car->Damage->IsDoorWindowOpen(1);
		Filled = FMath::Min(1.f, Filled + DeltaSeconds / (bOpen ? FillTimeOpen : FillTime));
	}

	// ---- It carries the car, and it is thick: every point brakes by itself, so the car also rocks and settles ----
	const double Weight = Body->GetMass() * 980.0;
	for (const FFloatPoint& Point : FloatPoints)
	{
		const FVector At = Place.TransformPosition(Point.Place);
		const double Dips = FMath::Clamp((Surface - At.Z) / 82.0, 0.0, 1.0);
		if (Dips <= 0.0)
		{
			continue;
		}
		const double Full = FMath::Clamp((Filled - Point.FillsFrom) / (Point.FillsTo - Point.FillsFrom), 0.f, 1.f);
		const double Lift = FMath::Lerp(DryLift, FullLift, Full) * Dips;
		const FVector Flow = Body->GetPhysicsLinearVelocityAtPoint(At);
		// Never so strong that it turns the speed around within one picture
		const double Thick = FMath::Min(1.5, 0.4 / DeltaSeconds) * Dips;
		const FVector Drag(-0.75 * Thick * Flow.X, -0.75 * Thick * Flow.Y, -1.7 * Thick * Flow.Z);
		// The last air is under the roof, so in the end it lies on its wheels again
		const FVector Pulls = Place.TransformPosition(FVector(Point.Place.X, Point.Place.Y, 32.0));
		Body->AddForceAtLocation((FVector(0.0, 0.0, Lift * Weight) + Drag * Body->GetMass()) * Point.Share, Pulls);
	}

	// ---- The engine breathes water ----
	if (Place.TransformPosition(CarIntake).Z < Surface && !Car->IsWrecked())
	{
		Choking += DeltaSeconds;
		if (!bCoughed && Choking > 0.9f)
		{
			bCoughed = true;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::EngineCough, Middle, 0.9f);
		}
		if (Choking > EngineLasts)
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Zap, Middle, 0.6f);
			Car->Drown();
		}
	}

	ShowWater(DeltaSeconds, *Car, Surface);
}

void UCarWaterComponent::ShowWater(float DeltaSeconds, const AHasanCar& Car, double Surface)
{
	const FTransform& Place = Car.Chassis->GetComponentTransform();
	const FVector Middle = Place.GetLocation();
	const FVector Speed = Car.Chassis->GetPhysicsLinearVelocity();
	AWaterSplash* Splash = AWaterSplash::Get(GetWorld());
	const bool bGone = Middle.Z + 75.0 < Surface;

	// White water along its sides while it floats
	FoamPause -= DeltaSeconds * static_cast<float>(1.0 + Speed.Size2D() / 200.0);
	if (Splash && !bGone && FoamPause <= 0.f)
	{
		FoamPause = 0.3f;
		const FVector Edge = Place.TransformPosition(FVector(FMath::FRandRange(-200.0, 200.0), FMath::RandBool() ? 92.0 : -92.0, 0.0));
		Splash->AddFoam(FVector(Edge.X, Edge.Y, Surface), Speed * 0.2, 45.f, 2.2f);
	}
	// And what was inside comes up
	if (Splash && Filled > 0.15f && AirLeft > 0.f)
	{
		AirLeft -= bGone ? DeltaSeconds : 0.f;
		BubblePause -= DeltaSeconds;
		if (BubblePause <= 0.f)
		{
			BubblePause = FMath::FRandRange(0.12f, 0.4f) * (AirLeft < 6.f ? 3.f : 1.f);
			const FVector From = Place.TransformPosition(FVector(FMath::FRandRange(-160.0, 150.0), FMath::FRandRange(-70.0, 70.0), 30.0));
			Splash->AddBubbles(FVector(From.X, From.Y, FMath::Min(From.Z, Surface - 15.0)), Surface, 5, 6.f);
			if (!bGone || FMath::FRand() < 0.4f)
			{
				Splash->AddFoam(FVector(From.X, From.Y, Surface), FVector::ZeroVector, 40.f, 1.6f);
			}
		}
	}

	// ---- What he sees and breathes ----
	if (AHasanCharacter* Hasan = Car.GetHasan())
	{
		const double Head = Middle.Z + 38.0;
		// The last air is under the roof
		if (Filled > 0.86f && Head < Surface)
		{
			Hasan->Swim->HoldBreath();
		}
	}
	const float Before = Murk;
	const bool bBelow = Water::GetDepth(GetWorld(), Car.ChaseCamera->GetComponentLocation()) > 4.0;
	Murk = FMath::FInterpConstantTo(Murk, bBelow ? 1.f : 0.f, DeltaSeconds, 9.f);
	if (Murk != Before)
	{
		UHasanSwimComponent::ShowMurk(Car.ChaseCamera->PostProcessSettings, Murk);
	}
}

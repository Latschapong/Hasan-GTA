// Grand Theft Automechatroniker

#include "Traffic.h"
#include "AutoModel.h"
#include "Automechatroniker.h"
#include "CarDamage.h"
#include "CarElectrics.h"
#include "Citizen.h"
#include "CitizenBodyComponent.h"
#include "DayTime.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "IslandMap.h"
#include "IslandMesher.h"
#include "PersonModels.h"
#include "Police.h"
#include "PoliceCar.h"
#include "StreetPeople.h"
#include "Trains.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarTraffic(TEXT("auto.Traffic"), -1, TEXT("How many cars drive around. -1 = as usual, 0 = none"));

	/** Paint of the cars, the usual colours more often. The same as in Tools/Map/street.py. */
	constexpr uint32 TrafficPaints[] = {
		0xD9D9D6, 0xD9D9D6, 0x23252A, 0x23252A, 0x23252A, 0x7D8288, 0x7D8288, 0xA9ADB0, 0x8E1B1B, 0x1F3A63, 0x2C4F7C, 0x31513A, 0xC9B458, 0x6B4B35, 0xC25A1E
	};

	const TCHAR* const CrashLines[] = {
		TEXT("Are you blind?!"), TEXT("My car! It's leased!"), TEXT("Gopfertami, my bumper!"), TEXT("You pay for that, in cash!"), TEXT("I'm calling my insurance. And my cousin."),
	};

	/** A crash at least this hard (speed lost in cm/s) makes the driver stop. */
	constexpr float ShockKnock = 280.f;
	constexpr float BodyDistance = 45.f;
	constexpr int32 MaxLeft = 4;
	/** The body sits on the seat; its origin is the lowest point. */
	constexpr double SeatBottom = -35.0;
}

ATraffic::ATraffic()
{
	PrimaryActorTick.bCanEverTick = true;
	// Before the physics, so that the pedals of this picture count
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATraffic::Setup(AIslandMap* InMap, const TSharedPtr<FIslandData>& InData)
{
	Map = InMap;
	Data = InData;
	Dice.Initialize(FMath::Rand());
	Lanes.Connect(*Data);

	if (APolice* Police = APolice::Get(GetWorld()))
	{
		Police->SetRoads([Weak = TWeakObjectPtr<ATraffic>(this)](const FVector& Near, double Nearest, double Furthest, FTransform& Out)
		{
			ATraffic* Traffic = Weak.Get();
			return Traffic && Traffic->FindPlaceOnLane(Near, Nearest, Furthest, Out);
		}, [Weak = TWeakObjectPtr<ATraffic>(this)](const FVector& From, const FVector& Facing, const FVector& To, TArray<FVector>& OutPoints, TArray<float>& OutPaces)
		{
			const ATraffic* Traffic = Weak.Get();
			return Traffic && Traffic->FindRoute(From, Facing, To, OutPoints, OutPaces);
		});
	}
}

FVector ATraffic::WorldPlace(const FVector& MapPlace) const
{
	return Map->GetActorTransform().TransformPosition(IslandMesher::ToUnreal(*Data, MapPlace));
}

FVector2D ATraffic::MapWay(const FVector& World) const
{
	const FVector Local = Map->GetActorTransform().InverseTransformVectorNoScale(World);
	return FVector2D(Local.X, -Local.Y);
}

bool ATraffic::CanSee(const FVector& Place) const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager)
	{
		return false;
	}
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	if (FVector::DotProduct((Place - Eye).GetSafeNormal(), Player->PlayerCameraManager->GetCameraRotation().Vector()) < 0.6)
	{
		return false;
	}
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Place, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(TrafficView), /*bTraceComplex*/ false));
}

void ATraffic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	if (!Data || !Map || !Player || DeltaSeconds <= 0.f)
	{
		return;
	}
	const FVector Viewer = Map->MapPosition(Player->GetActorLocation());

	// ---- Who has crashed, is lost or far away ----
	for (int32 Index = Cars.Num() - 1; Index >= 0; --Index)
	{
		const AHasanCar* Car = Cars[Index].Car.Get();
		if (!Car)
		{
			Forget(Index);
		}
		else if (!Car->HasTrafficDriver() || Car->IsWrecked())
		{
			Leave(Index); // Hasan has it, or it blew up
		}
	}
	UpdateCars(Viewer, DeltaSeconds);

	NextStart -= DeltaSeconds;
	if (NextStart <= 0.f)
	{
		NextStart = 0.25f;
		AddCar(Viewer);
	}

	// Nobody needs the wrecks for ever
	Left.RemoveAll([](const TWeakObjectPtr<AHasanCar>& Car) { return !Car.IsValid(); });
	for (int32 Index = 0; Index < Left.Num() && Left.Num() > MaxLeft; ++Index)
	{
		AHasanCar* Car = Left[Index].Get();
		if (!Car->HasDriver() && !Car->IsOwnedByHasan() && FVector::Dist2D(Map->MapPosition(Car->GetActorLocation()), Viewer) > 200.0)
		{
			Car->Destroy();
			Left.RemoveAt(Index);
			break;
		}
	}

	NextReport -= DeltaSeconds;
	if (NextReport <= 0.f && Cars.Num() > 0)
	{
		NextReport = 30.f;
		float Speed = 0.f, Longest = 0.f, Furthest = 0.f;
		for (const FTrafficDriver& Driver : Drivers.Drivers)
		{
			Speed += Driver.Speed * 3.6f / Drivers.Drivers.Num();
			Longest = FMath::Max(Longest, Driver.Waiting);
			Furthest = FMath::Max(Furthest, Driver.OffLane);
		}
		UE_LOG(LogAuto, Log, TEXT("Traffic: %d cars, %.0f km/h on average, longest wait %.0f s, furthest from the lane %.1f m, %d crashes so far, %d cars left behind"),
			Cars.Num(), Speed, Longest, Furthest, NumKnocks, Left.Num());
	}
}

void ATraffic::UpdateCars(const FVector& Viewer, float DeltaSeconds)
{
	// ---- What is on the road ----
	TArray<FTrafficThing> Things;
	TMap<const AHasanCar*, int32> Numbers;
	for (int32 Index = 0; Index < Cars.Num(); ++Index)
	{
		Numbers.Add(Cars[Index].Car.Get(), Index);
	}
	const AHasanCar* HasansCar = nullptr;
	TArray<int32> Sirens; // numbers in Things
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector Place = Map->MapPosition(It->GetActorLocation());
		if (FVector::Dist2D(Place, Viewer) > ForgetDistance + 60.0)
		{
			continue;
		}
		FTrafficThing& Thing = Things.AddDefaulted_GetRef();
		Thing.Place = Place + FVector(0.0, 0.0, HasanCarShape::GroundHeight * 0.01);
		Thing.Way = MapWay(It->GetActorForwardVector()).GetSafeNormal();
		Thing.Speed = MapWay(It->GetVelocity()) * 0.01;
		if (const int32* Number = Numbers.Find(*It))
		{
			Thing.Driver = *Number;
		}
		if (It->HasDriver())
		{
			HasansCar = *It;
		}
		const UPoliceCarComponent* Patrol = UPoliceCarComponent::Of(*It);
		if (Patrol && Patrol->HasLights() && Thing.Speed.Size() > 3.0)
		{
			Sirens.Add(Things.Num() - 1);
		}
	}
	const auto AddPerson = [&](const FVector& Feet, const FVector& Speed)
	{
		FTrafficThing& Thing = Things.AddDefaulted_GetRef();
		Thing.Place = Map->MapPosition(Feet);
		Thing.Speed = MapWay(Speed) * 0.01;
		Thing.bPerson = true;
	};
	AHasanCharacter* Hasan = nullptr;
	if (const AStreetPeople* People = AStreetPeople::Find(GetWorld()))
	{
		Hasan = People->GetHasan();
		for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
		{
			if (IsValid(Somebody.Get()))
			{
				AddPerson(Somebody->GetMiddle() - FVector(0.0, 0.0, 50.0), Somebody->GetVelocity());
			}
		}
	}
	if (Hasan && !HasansCar)
	{
		AddPerson(Hasan->GetActorLocation() - FVector(0.0, 0.0, 90.0), Hasan->GetVelocity());
	}

	if (const ATrains* Trains = ATrains::Find(GetWorld()))
	{
		Trains->AddGates(Things);
	}

	// ---- What the drivers see, and what they do ----
	for (int32 Index = 0; Index < Cars.Num(); ++Index)
	{
		FTrafficDriver& Driver = Drivers.Drivers[Index];
		const AHasanCar& Car = *Cars[Index].Car;
		Driver.Place = Map->MapPosition(Car.GetActorLocation()) + FVector(0.0, 0.0, HasanCarShape::GroundHeight * 0.01);
		Driver.Facing = MapWay(Car.GetActorForwardVector()).GetSafeNormal();
		Driver.Speed = FMath::Max(0.f, Car.GetSpeedKmh() / 3.6f);
		Driver.bResting = Cars[Index].Shock > 0.f;
		// A siren from behind, on the same road
		Driver.bMakesRoom = false;
		for (const int32 Number : Sirens)
		{
			const FTrafficThing& Siren = Things[Number];
			const FVector2D Way(Siren.Place.X - Driver.Place.X, Siren.Place.Y - Driver.Place.Y);
			const double Ahead = FVector2D::DotProduct(Way, Driver.Facing);
			Driver.bMakesRoom |= Ahead < 4.0 && Ahead > -70.0 && FMath::Abs(FVector2D::CrossProduct(Driver.Facing, Way)) < 12.0
				&& FMath::Abs(Siren.Place.Z - Driver.Place.Z) < 5.0 && FVector2D::DotProduct(Siren.Way, Driver.Facing) > 0.7;
		}
	}
	Drivers.Update(Lanes, Things, DeltaSeconds, Dice);
	const ADayTime* Clock = ADayTime::Find(GetWorld());
	const bool bDark = Clock && Clock->GetDarkness() > 0.2f;

	for (int32 Index = Cars.Num() - 1; Index >= 0; --Index)
	{
		FTrafficCar& Entry = Cars[Index];
		FTrafficDriver& Driver = Drivers.Drivers[Index];
		AHasanCar& Car = *Entry.Car;
		Car.DriveTraffic(Driver.Throttle, Driver.Brake, Driver.SteerDegrees, Driver.bHold);

		const double Far = FVector::Dist2D(Driver.Place, Viewer);
		ShowBody(Entry, Far < BodyDistance);

		Car.Electrics->SetIndicator(Driver.Indicator);
		Car.Electrics->SetHeadlights(bDark ? EHeadlights::Dipped : EHeadlights::Off);

		// ---- Crashes ----
		const float Knock = Car.TakeKnock();
		const bool bNearHasan = Hasan && FVector::Dist(HasansCar ? HasansCar->GetActorLocation() : Hasan->GetActorLocation(), Car.GetActorLocation()) < 900.0;
		if (Knock > ShockKnock)
		{
			if (Entry.Shock <= 0.f)
			{
				++NumKnocks;
			}
			Entry.bHurt = true;
			Driver.Anger = bNearHasan ? FMath::Min(1.f, Driver.Anger + 0.6f) : Driver.Anger;
			Entry.Shock = FMath::Max(Entry.Shock, FMath::Min(1.5f + Knock / 400.f, 6.f));
			if (Knock < 900.f)
			{
				Entry.HornTime = 0.7f;
			}
		}
		const bool bWasShocked = Entry.Shock > 0.f;
		Entry.Shock = FMath::Max(0.f, Entry.Shock - DeltaSeconds);

		// ---- Can this car still drive? ----
		const bool bBroken = Car.Damage->GetEngineSmoke() > 0.35f || FMath::Max(Car.GetFlat(0), Car.GetFlat(1)) > 0.5f || Car.GetActorUpVector().Z < 0.5;
		const FVector2D LaneWay = [&Driver]()
		{
			const TArray<FTrafficPoint>& Points = Driver.Way.Points;
			int32 Next = 1;
			while (Next + 1 < Points.Num() && Points[Next].Along < Driver.Along)
			{
				++Next;
			}
			const FVector Step = Points[Next].Place - Points[Next - 1].Place;
			return FVector2D(Step.X, Step.Y).GetSafeNormal();
		}();
		const bool bLost = Driver.OffLane > 3.5f || (Entry.bHurt && Driver.Speed < 1.f && FVector2D::DotProduct(LaneWay, Driver.Facing) < 0.1);
		Entry.Lost = bLost || (bBroken && Driver.Speed < 1.f) ? Entry.Lost + DeltaSeconds : 0.f;
		const bool bAngry = bWasShocked && Entry.Shock <= 0.f && bNearHasan && Driver.Speed < 1.f && Dice.FRand() < 0.4f;
		if (bAngry || Entry.Lost > 4.f)
		{
			if (Far < 120.0)
			{
				StepOut(Car, Entry.Kind, Entry.Look, bNearHasan && Entry.bHurt ? Hasan : nullptr);
				Leave(Index);
			}
			else
			{
				Car.Destroy();
				Forget(Index);
			}
			continue;
		}

		// ---- "Move!" ----
		Entry.HornPause -= DeltaSeconds;
		if ((Driver.Blocked > 1.8f || (Driver.HeldUp > 2.5f && Driver.Anger > 0.15f)) && Entry.HornPause <= 0.f)
		{
			Entry.HornTime = Dice.FRandRange(0.25f, 0.9f);
			Entry.HornPause = Dice.FRandRange(2.5f, 6.f) * (1.2f - 0.7f * Driver.Anger);
		}
		if (Entry.HornTime > 0.f || Entry.HornPause > 0.f)
		{
			Entry.HornTime -= DeltaSeconds;
			Car.Electrics->SetHorn(Entry.HornTime > 0.f);
		}
	}
}

void ATraffic::AddCar(const FVector& Viewer)
{
	const int32 Asked = CVarTraffic.GetValueOnGameThread();
	const int32 Wanted = Asked >= 0 ? FMath::Min(Asked, 40) : MaxCars;

	// Far away, or stuck where nobody looks: that car is needed somewhere else
	for (int32 Index = 0; Index < Cars.Num(); ++Index)
	{
		const FTrafficDriver& Driver = Drivers.Drivers[Index];
		const double Far = FVector::Dist2D(Driver.Place, Viewer);
		const bool bUseless = Far > ForgetDistance
			|| (Far > 60.0 && (Driver.Waiting > 30.f || (Driver.Way.bFinished && Driver.Speed < 0.5f)) && !CanSee(Cars[Index].Car->GetActorLocation()));
		if (!bUseless)
		{
			continue;
		}
		if (Cars[Index].bHurt || Cars.Num() > Wanted)
		{
			Cars[Index].Car->Destroy();
			Forget(Index);
			return;
		}
		if (PutOnRoad(Index, Viewer, false))
		{
			return;
		}
	}
	if (Cars.Num() >= Wanted)
	{
		bFirstCars = false;
		return;
	}
	Cars.AddDefaulted();
	Drivers.Drivers.AddDefaulted();
	if (!PutOnRoad(Cars.Num() - 1, Viewer, true))
	{
		Forget(Cars.Num() - 1);
	}
}

bool ATraffic::PutOnRoad(int32 Index, const FVector& Viewer, bool bNew)
{
	for (int32 Try = 0; Try < 6; ++Try)
	{
		int32 Road = INDEX_NONE;
		float Along = 0.f;
		FVector Middle;
		FTrafficDriver Driver;
		if (!Lanes.FindPlace(Viewer, bFirstCars ? 40.0 : NearestStart, FurthestStart, Dice, Road, Along, Middle) || !Lanes.Start(Road, Dice.FRand() < 0.5f, Along, Dice, Driver.Way) || Driver.Way.Points.Num() < 3)
		{
			continue;
		}
		Driver.Place = Driver.Way.Points[0].Place;
		const FVector Step = Driver.Way.Points[1].Place - Driver.Place;
		Driver.Facing = FVector2D(Step.X, Step.Y).GetSafeNormal();
		Driver.Speed = Driver.Way.Points[0].Pace * 0.85f;
		Driver.Style = Dice.FRandRange(0.88f, 1.14f);

		bool bTaken = false;
		for (TActorIterator<AHasanCar> It(GetWorld()); It && !bTaken; ++It)
		{
			if (*It == Cars[Index].Car.Get())
			{
				continue;
			}
			// Not onto somebody, and not right behind something that stands on the lane
			const FVector Other = Map->MapPosition(It->GetActorLocation());
			bTaken = FVector::Dist(Other, Driver.Place) < (It->HasTrafficDriver() ? 22.0 : 9.0);
			for (const FTrafficPoint& Point : Driver.Way.Points)
			{
				bTaken = bTaken || (Point.Along < 45.f && FVector::Dist(Other, Point.Place) < 2.4);
			}
		}
		double Height = 0.0;
		if (bTaken || !Map->FindSolidGround(Driver.Place, Height))
		{
			continue;
		}
		Driver.Place.Z = Height;
		const FVector Ground = WorldPlace(Driver.Place);
		const double Far = FVector::Dist2D(Driver.Place, Viewer);
		if (Far < 200.0 && CanSee(Ground + FVector(0.0, 0.0, 100.0)))
		{
			continue;
		}

		const FVector Ahead = WorldPlace(Driver.Place + Step) - Ground;
		const FRotator Turn(Ahead.Rotation().Pitch, Ahead.Rotation().Yaw, 0.0);
		const FVector Place = Ground + Turn.RotateVector(FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight));
		FTrafficCar& Entry = Cars[Index];
		if (bNew)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Entry.Car = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place, Turn, Params);
			AHasanCar* Car = Entry.Car.Get();
			if (!Car)
			{
				return false;
			}
			Car->MakeOrdinary(AutoModels::ToLinear(TrafficPaints[Dice.RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(TrafficPaints)) - 1)]));
			Entry.Kind = Dice.RandRange(0, PersonModels::Num - 1);
			Entry.Look = Dice.RandRange(0, FMath::Max(PersonModels::Get(Entry.Kind).NumLooks - 1, 0));
			Car->OnTrafficDriverOut = [Weak = TWeakObjectPtr<ATraffic>(this), Kind = Entry.Kind, Look = Entry.Look](AHasanCar& Stolen, AHasanCharacter&)
			{
				if (ATraffic* Traffic = Weak.Get())
				{
					Traffic->HandOver(Stolen, Kind, Look);
				}
			};
			Car->SetTrafficDriver(true);
		}
		else
		{
			Entry.Car->Chassis->SetSimulatePhysics(false);
			Entry.Car->SetActorLocationAndRotation(Place, Turn, false, nullptr, ETeleportType::ResetPhysics);
		}
		Entry.Car->Chassis->SetSimulatePhysics(true);
		Entry.Car->Chassis->SetPhysicsLinearVelocity(Ahead.GetSafeNormal() * (Driver.Speed * 100.0));
		Entry.Car->Chassis->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		Entry.Car->TakeKnock();
		Entry.Shock = 0.f;
		Entry.Lost = 0.f;
		Drivers.Drivers[Index] = Driver;
		return true;
	}
	return false;
}

void ATraffic::Forget(int32 Index)
{
	Cars.RemoveAt(Index);
	Drivers.Drivers.RemoveAt(Index);
}

void ATraffic::Leave(int32 Index)
{
	ShowBody(Cars[Index], false);
	if (AHasanCar* Car = Cars[Index].Car.Get())
	{
		Car->Electrics->SetHorn(false);
		Car->Electrics->SetIndicator(0);
		if (Car->HasTrafficDriver())
		{
			Car->SetTrafficDriver(false);
		}
		Left.Add(Car);
	}
	Forget(Index);
}

void ATraffic::StepOut(AHasanCar& Car, int32 Kind, int32 Look, AActor* Culprit)
{
	AStreetPeople* People = AStreetPeople::Get(GetWorld());
	if (!People)
	{
		return;
	}
	// Beside the driver's door, on the ground
	const FVector Aside = -Car.GetActorRightVector().GetSafeNormal2D();
	const FVector Beside = Car.GetActorLocation() - Car.GetActorForwardVector() * 40.0 + Aside * 165.0;
	FHitResult Floor;
	if (!GetWorld()->LineTraceSingleByObjectType(Floor, Beside + FVector(0.0, 0.0, 150.0), Beside - FVector(0.0, 0.0, 250.0), FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(TrafficStepOut), /*bTraceComplex*/ false)))
	{
		return;
	}
	const ETemper Temper = Dice.FRand() < 0.5f ? ETemper::Aggressive : ETemper::Brave;
	if (ACitizen* Somebody = People->Make(Floor.ImpactPoint, static_cast<float>(Aside.Rotation().Yaw), Kind, Look, static_cast<int32>(Temper), 0))
	{
		const TCHAR* const Text = CrashLines[Dice.RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(CrashLines)) - 1)];
		if (Culprit)
		{
			Somebody->GetAngryAt(Culprit, Text);
		}
		else
		{
			Somebody->WaitHere(6.f);
			Somebody->Say(Text, 3.5f);
		}
	}
}

void ATraffic::HandOver(AHasanCar& Car, int32 Kind, int32 Look)
{
	const int32 Index = Cars.IndexOfByPredicate([&Car](const FTrafficCar& Entry) { return Entry.Car.Get() == &Car; });
	if (Index != INDEX_NONE)
	{
		ShowBody(Cars[Index], false);
	}
	if (AStreetPeople* People = AStreetPeople::Get(GetWorld()))
	{
		Car.SeatDriver(People->Make(Car.GetActorLocation(), static_cast<float>(Car.GetActorRotation().Yaw), Kind, Look, Dice.RandRange(0, 3), 0));
	}
}

ATraffic* ATraffic::Find(const UWorld* World)
{
	for (TActorIterator<ATraffic> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool ATraffic::FindPlaceOnLane(const FVector& Near, double Nearest, double Furthest, FTransform& Out)
{
	const FVector Place = Map->MapPosition(Near);
	for (int32 Try = 0; Try < 8; ++Try)
	{
		int32 Road = INDEX_NONE;
		float Along = 0.f;
		double Height = 0.0;
		FVector Middle;
		FTrafficWay Way;
		if (!Lanes.FindPlace(Place, Nearest, Furthest, Dice, Road, Along, Middle) || !Lanes.Start(Road, Dice.FRand() < 0.5f, Along, Dice, Way) || !Map->FindSolidGround(Way.Points[0].Place, Height))
		{
			continue;
		}
		FVector Start = Way.Points[0].Place;
		const FVector Step = Way.Points[1].Place - Start;
		Start.Z = Height;
		const FVector Ground = WorldPlace(Start);
		Out = FTransform((WorldPlace(Start + Step) - Ground).Rotation(), Ground);
		return true;
	}
	return false;
}

bool ATraffic::FindRoute(const FVector& From, const FVector& Facing, const FVector& To, TArray<FVector>& OutPoints, TArray<float>& OutPaces) const
{
	OutPoints.Reset();
	OutPaces.Reset();
	FTrafficWay Way;
	if (!Lanes.FindRoute(Map->MapPosition(From), MapWay(Facing), Map->MapPosition(To), Way))
	{
		return false;
	}
	for (const FTrafficPoint& Point : Way.Points)
	{
		OutPoints.Add(WorldPlace(Point.Place));
		OutPaces.Add(Point.Pace * 100.f);
	}
	return true;
}

bool ATraffic::FindLimit(const FVector& Place, const FVector& Facing, float& OutKmh, FString& OutName) const
{
	int32 Road = INDEX_NONE;
	bool bForward = true;
	float Along = 0.f;
	if (!Data || !Map || !Lanes.FindLane(Map->MapPosition(Place), MapWay(Facing), 14.0, Road, bForward, Along))
	{
		return false;
	}
	// As on the signs (Tools/Map/street.py)
	const FIslandRoad& Under = Data->Roads[Road];
	OutKmh = Under.Kind == EIslandRoad::Motorway ? 120.f : Under.Kind != EIslandRoad::Link && Under.bUrban ? 50.f : 80.f;
	OutName = Under.Name;
	return true;
}

void ATraffic::ShowBody(FTrafficCar& Entry, bool bShow)
{
	AHasanCar* Car = Entry.Car.Get();
	if (UCitizenBodyComponent* Body = Entry.Body.Get())
	{
		if (!bShow)
		{
			Body->DestroyComponent();
			Entry.Body = nullptr;
		}
		return;
	}
	if (!bShow || !Car)
	{
		return;
	}
	UCitizenBodyComponent* Body = NewObject<UCitizenBodyComponent>(Car);
	Body->SetupAttachment(Car->Chassis);
	Body->SetRelativeLocation(FVector(Car->SeatOffset.X, Car->SeatOffset.Y, SeatBottom));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->PrimaryComponentTick.TickInterval = 0.1f; // sits still
	Body->RegisterComponent();
	Body->SetPerson(Entry.Kind, Entry.Look, 0.95f);
	Body->Acting.SetAct(EPersonAct::Sit);
	Entry.Body = Body;
}

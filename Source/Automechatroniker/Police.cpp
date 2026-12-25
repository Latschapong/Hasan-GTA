// Grand Theft Automechatroniker

#include "Police.h"
#include "ArmyTank.h"
#include "Automechatroniker.h"
#include "CarDamage.h"
#include "Citizen.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWeapons.h"
#include "Officer.h"
#include "Helicopter.h"
#include "PoliceCar.h"
#include "Spikes.h"
#include "StreetPeople.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace
{
	FAutoConsoleCommandWithWorldAndArgs StarsCommand(
		TEXT("auto.Stars"),
		TEXT("So many wanted stars at once, 0 to 6. 0 sends the police home."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APolice* Police = APolice::Get(World);
			if (Police && Args.Num() > 0)
			{
				Police->SetStars(FCString::Atoi(*Args[0]));
			}
		}));

	constexpr int32 MaxStars = 6;
	/** So bad must it be for one star, two stars ... */
	constexpr float StarHeat[MaxStars] = { 5.f, 30.f, 90.f, 180.f, 320.f, 520.f };
	constexpr int32 PatrolsByStars[MaxStars + 1] = { 0, 1, 2, 3, 4, 5, 6 };
	/** From here on they come in black */
	constexpr int32 SpecialFrom = 5;
	constexpr int32 HelicopterFrom = 4;
	/** And from here on it is not the police any more */
	constexpr int32 ArmyFrom = 6;
	constexpr int32 MostTanks = 2;

	struct FCrimeInfo
	{
		float Points;
		/** How far away people notice it (cm), and must they look at it? */
		double Reach;
		bool bLoud;
		/** The same again does not count for so long (seconds) */
		float Pause;
	};
	const FCrimeInfo Crimes[static_cast<int32>(ECrime::Num)] = {
		{ 8.f, 2200.0, false, 4.f },     // Fight
		{ 7.f, 2200.0, false, 9.f },     // Gun
		{ 11.f, 4200.0, true, 0.9f },    // Shot
		{ 10.f, 2600.0, false, 3.f },    // Theft
		{ 14.f, 3200.0, true, 1.f },     // RunOver
		{ 34.f, 7000.0, true, 1.f },     // Blast
		{ 30.f, 3500.0, true, 0.f },     // Kill
		{ 24.f, 4000.0, true, 0.6f },    // OfficerHurt
		{ 60.f, 4000.0, true, 0.f }      // OfficerKilled
	};

	constexpr double CarEyes = 7500.0;
	/** On foot a car stops this far from him */
	constexpr double StopDistance = 850.0;
	/** With the siren on they go this much faster than the traffic */
	constexpr double SirenHurry = 1.5;

	EPoliceUnit FindUnit(int32 OfStars)
	{
		return OfStars >= ArmyFrom ? EPoliceUnit::Army : OfStars >= SpecialFrom ? EPoliceUnit::Special : EPoliceUnit::Patrol;
	}
	double GetSearchRadius(int32 OfStars)
	{
		return 4500.0 + 2500.0 * OfStars;
	}
	float GetEscapeTime(int32 OfStars)
	{
		return 12.f + 8.f * OfStars;
	}
}

APolice::APolice()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

APolice* APolice::Find(const UWorld* World)
{
	for (TActorIterator<APolice> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

APolice* APolice::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	if (APolice* Already = Find(World))
	{
		return Already;
	}
	return World->SpawnActor<APolice>(APolice::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
}

void APolice::SetRoads(const FPoliceFindPlace& NewFindPlace, const FPoliceFindRoute& NewFindRoute, bool bOnlyIfNone)
{
	if (bOnlyIfNone && FindPlace && !bRoadsAreSpare)
	{
		return;
	}
	bRoadsAreSpare = bOnlyIfNone;
	FindPlace = NewFindPlace;
	FindRoute = NewFindRoute;
}

void APolice::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	Hasan = People ? People->GetHasan() : nullptr;
	if (!Hasan.IsValid())
	{
		return;
	}
	HisPlace = People->GetHasanPlace();
	HisCar = People->IsHasanDriving() ? Cast<AHasanCar>(Hasan->GetAttachParentActor()) : nullptr;
	HisSpeed = HisCar.IsValid() ? HisCar->GetVelocity() : Hasan->GetVelocity();
	ShootTime = FMath::Max(0.f, ShootTime - DeltaSeconds);
	SinceHeld += DeltaSeconds;
	if (SinceHeld > 0.35f)
	{
		HoldTime = FMath::Max(0.f, HoldTime - DeltaSeconds);
	}

	// ---- Knocked out or arrested: that was it. While the picture is black everybody goes home ----
	const bool bDown = Hasan->GetDownTime() >= 0.f;
	if (bDown)
	{
		bWasDown = true;
		Pending = 0.f;
		for (FPatrol& Patrol : Patrols)
		{
			if (AHasanCar* Car = Patrol.Car.Get())
			{
				Steer(Patrol, *Car, Car->GetActorLocation() + Car->GetActorForwardVector() * 1000.0, 0.0, nullptr, DeltaSeconds);
			}
		}
		return;
	}
	if (bWasDown)
	{
		bWasDown = false;
		EndHunt();
		for (FPatrol& Patrol : Patrols)
		{
			Remove(Patrol);
		}
		Patrols.Reset();
		for (const TWeakObjectPtr<AArmyTank>& Tank : Tanks)
		{
			if (Tank.IsValid())
			{
				Tank->Destroy();
			}
		}
		Tanks.Reset();
	}

	UpdateCalls(DeltaSeconds);
	UpdatePatrols(DeltaSeconds);
	UpdateHelicopter(DeltaSeconds);
	UpdateTanks(DeltaSeconds);
	UpdateSearch(DeltaSeconds);
}

// ---------------------------------------------------------------------------------------------
// Who saw it, and who phones
// ---------------------------------------------------------------------------------------------

bool APolice::IsWallBetween(const FVector& From, const FVector& To) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PoliceEyes), /*bTraceComplex*/ false);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
}

bool APolice::Recognises(const FVector& Eye, const FVector& Way, double Reach) const
{
	if (!Hasan.IsValid())
	{
		return false;
	}
	const bool bJustSeen = SinceSeen < 2.f;
	if (HisCar.IsValid())
	{
		if (HisCar != KnownCar && !bJustSeen)
		{
			// They look for another car. Only somebody who looks right into this one knows him
			Reach = FMath::Min(Reach, HisSpeed.Size() < 800.0 ? 1000.0 : 450.0);
		}
	}
	else if (Hasan->IsSneaking() && !bJustSeen)
	{
		Reach = FMath::Min(Reach, 900.0);
	}
	const FVector Head = HisPlace + FVector(0.0, 0.0, HisCar.IsValid() ? 45.0 : 50.0);
	const FVector ToHim = Head - Eye;
	const double Far = ToHim.Size();
	if (Far > Reach)
	{
		return false;
	}
	if (Far > 500.0 && !bJustSeen && FVector::DotProduct(ToHim.GetSafeNormal2D(), Way.GetSafeNormal2D()) < 0.15)
	{
		return false;
	}
	return !IsWallBetween(Eye, Head);
}

void APolice::NoteCrime(ECrime Kind, const FVector& Place, const ACitizen* Victim)
{
	const int32 Index = static_cast<int32>(Kind);
	const float Now = GetWorld()->GetTimeSeconds();
	if (bHoliday || !Hasan.IsValid() || Hasan->GetDownTime() >= 0.f || (CrimeTimes[Index] > 0.f && Now - CrimeTimes[Index] < Crimes[Index].Pause))
	{
		return;
	}
	CrimeTimes[Index] = Now;
	static_assert(static_cast<int32>(EDeed::OfficerKilled) == static_cast<int32>(ECrime::OfficerKilled) + 1);
	UHasanPhoneComponent::Report(GetWorld(), static_cast<EDeed>(Index + 1), Place);
	const float Points = Crimes[Index].Points;

	// ---- Right in front of the police ----
	bool bKnown = Kind == ECrime::OfficerHurt || Kind == ECrime::OfficerKilled || bHelicopterSees;
	for (const FPatrol& Patrol : Patrols)
	{
		if (bKnown)
		{
			break;
		}
		const AHasanCar* Car = Patrol.Car.Get();
		bKnown = Car && Patrol.Inside > 0 && Recognises(Car->GetActorLocation() + FVector(0.0, 0.0, 60.0), Car->GetActorForwardVector(), CarEyes);
		for (const TWeakObjectPtr<AOfficer>& Officer : Patrol.OnFoot)
		{
			bKnown = bKnown || (Officer.IsValid() && Officer->IsFit() && Officer->HasHimInView());
		}
	}
	if (bKnown)
	{
		AddHeat(Points);
		SetSeen();
		return;
	}
	FindWitnesses(Kind, Place, Victim, Points);
}

void APolice::TakeAlarm(const FVector& Place)
{
	if (bHoliday || !Hasan.IsValid() || Hasan->GetDownTime() >= 0.f)
	{
		return;
	}
	const bool bNew = Stars == 0;
	AddHeat(FMath::Max(12.f, StarHeat[0] - Heat));
	if (bNew || SinceSeen > 5.f)
	{
		LastPlace = Place;
	}
}

void APolice::FindWitnesses(ECrime Kind, const FVector& Place, const ACitizen* Victim, float Points)
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!People)
	{
		return;
	}
	const FCrimeInfo& Info = Crimes[static_cast<int32>(Kind)];
	bool bSomebody = false;
	for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
	{
		if (!IsValid(Somebody.Get()) || !Somebody->IsUpright() || Somebody->IsOfficer() || Somebody->IsFriend() || Somebody->GetState() == ECitizenState::Held)
		{
			continue;
		}
		const FVector ToHim = HisPlace - Somebody->GetActorLocation();
		const double Far = ToHim.Size();
		const bool bLooks = Somebody.Get() == Victim || Far < 350.0 || FVector::DotProduct(ToHim.GetSafeNormal2D(), Somebody->GetActorForwardVector()) > 0.0;
		// A bang makes everybody turn round. But they have to see him, not only the place
		if (Far > Info.Reach || (!Info.bLoud && !bLooks) || !Somebody->Sees(HisPlace))
		{
			continue;
		}
		bSomebody = true;
		// Some handle it themselves, and some want nothing to do with it
		const ETemper Temper = Somebody->GetTemper();
		const float Chance = Temper == ETemper::Nosy ? 1.f : Temper == ETemper::Scared ? 0.8f : Temper == ETemper::Brave ? 0.55f : 0.2f;
		if (Stars == 0 && FMath::FRand() < Chance * (Kind == ECrime::Fight ? 0.6f : 1.f))
		{
			Witnesses.AddUnique(Somebody.Get());
		}
	}
	if (!bSomebody)
	{
		return; // nobody saw it, nothing happens
	}
	if (Stars > 0)
	{
		// The phones ring all the time anyway
		AddHeat(0.5f * Points);
		LastPlace = Place;
		LastWay = HisSpeed;
		Hidden = 0.f;
		return;
	}
	if (Witnesses.Num() == 0)
	{
		return;
	}
	if (Pending <= 0.f)
	{
		CallPause = FMath::FRandRange(1.f, 2.2f);
	}
	Pending += Points;
	PendingPlace = HisPlace;
	PendingTime = 0.f;
	if (HisCar.IsValid())
	{
		KnownCar = HisCar; // "a red one, with a spoiler!"
	}
}

void APolice::UpdateCalls(float DeltaSeconds)
{
	for (int32 Index = Callers.Num() - 1; Index >= 0; --Index)
	{
		ACitizen* Caller = Callers[Index].Get();
		if (Caller && Caller->IsCalling())
		{
			continue;
		}
		if (Caller && Caller->TakeCallDone() && Pending > 0.f)
		{
			UE_LOG(LogAuto, Log, TEXT("Police: somebody phoned"));
			LastPlace = PendingPlace;
			AddHeat(FMath::Max(Pending, StarHeat[0]));
			Pending = 0.f;
			Witnesses.Reset();
		}
		else
		{
			CallPause = FMath::Max(CallPause, 2.5f); // he stopped that one. Somebody else takes a moment to dare
		}
		Callers.RemoveAt(Index);
	}
	if (Pending <= 0.f)
	{
		return;
	}
	PendingTime += DeltaSeconds;
	CallPause -= DeltaSeconds;
	if (PendingTime > 50.f)
	{
		Pending = 0.f;
		Witnesses.Reset();
		return;
	}
	// Two at the same time if it is really bad
	if (CallPause > 0.f || Callers.Num() >= (Pending > 40.f ? 2 : 1))
	{
		return;
	}
	CallPause = 1.f;
	int32 Best = -1;
	double BestScore = -1.0;
	for (int32 Index = Witnesses.Num() - 1; Index >= 0; --Index)
	{
		const ACitizen* Somebody = Witnesses[Index].Get();
		if (!Somebody || !Somebody->IsUpright())
		{
			Witnesses.RemoveAt(Index);
			Best = Best > Index ? Best - 1 : Best;
			continue;
		}
		// Not right beside him, and not at the other end of the street: he must have a chance
		const double Far = (Somebody->GetActorLocation() - HisPlace).Size2D();
		const double Score = Somebody->IsCalling() || Somebody->IsFighting() ? -1.0 : Far < 300.0 ? 0.1 : 1.0 / (1.0 + FMath::Abs(Far - 1200.0) / 1000.0);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Index;
		}
	}
	if (Best >= 0 && BestScore > 0.0)
	{
		ACitizen* Caller = Witnesses[Best].Get();
		if (Caller->StartCall(HisPlace))
		{
			Callers.Add(Caller);
			CallPause = 5.f;
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Stars
// ---------------------------------------------------------------------------------------------

void APolice::AddHeat(float Points)
{
	if (Stars == 0)
	{
		Hidden = 0.f;
		HuntTime = 0.f;
		SendPause = FMath::FRandRange(1.5f, 3.f);
		SinceSeen = 1000.f;
	}
	Heat += Points;
	int32 Now = 0;
	while (Now < MaxStars && Heat >= StarHeat[Now])
	{
		++Now;
	}
	if (Now > Stars)
	{
		UE_LOG(LogAuto, Log, TEXT("Police: %d stars"), Now);
		Stars = Now;
		SendPause = FMath::Min(SendPause, 3.f);
	}
}

void APolice::SetStars(int32 Num)
{
	EndHunt();
	if (Num > 0 && Hasan.IsValid())
	{
		LastPlace = HisPlace;
		KnownCar = HisCar;
		AddHeat(StarHeat[FMath::Min(Num, MaxStars) - 1]);
		SendPause = 0.f;
	}
}

void APolice::EndHunt()
{
	Stars = 0;
	MostStars = 0;
	Heat = 0.f;
	Hidden = 0.f;
	HuntTime = 0.f;
	SinceSeen = 1000.f;
	ShootTime = 0.f;
	HoldTime = 0.f;
	Pending = 0.f;
	Witnesses.Reset();
	Callers.Reset();
	KnownCar = nullptr;
	for (FPatrol& Patrol : Patrols)
	{
		Patrol.bHasGoal = false;
		Patrol.Points.Reset();
		Patrol.RoutePause = 0.f;
	}
}

void APolice::TakeTip(const FVector& Place)
{
	if (Stars == 0 || bHoliday || SinceSeen < 0.6f)
	{
		return; // they see him themselves
	}
	LastPlace = Place;
	LastWay = HisSpeed;
	Hidden *= 0.3f;
}

void APolice::SetSeen()
{
	SinceSeen = 0.f;
	Hidden = 0.f;
	LastPlace = HisPlace;
	LastWay = HisSpeed;
	bKnownOnFoot = !HisCar.IsValid();
	if (HisCar.IsValid())
	{
		KnownCar = HisCar;
	}
}

float APolice::GetEscapePart() const
{
	return Stars > 0 ? FMath::Clamp(Hidden / GetEscapeTime(Stars), 0.f, 1.f) : 0.f;
}

bool APolice::GetSearch(FVector& OutMiddle, double& OutRadius) const
{
	OutMiddle = LastPlace;
	OutRadius = GetSearchRadius(Stars);
	return Stars > 0 && !IsSeen();
}

void APolice::GetEyes(TArray<FPoliceEye>& OutEyes) const
{
	OutEyes.Reset();
	if (Helicopter.IsValid() && Helicopter->IsFlying())
	{
		OutEyes.Add({ Helicopter->GetSpot(), Helicopter->GetActorForwardVector(), 450.0, false, true });
	}
	for (const TWeakObjectPtr<AArmyTank>& Tank : Tanks)
	{
		if (Tank.IsValid() && Tank->IsFit())
		{
			OutEyes.Add({ Tank->GetActorLocation(), Tank->GetGunWay(), CarEyes, true });
		}
	}
	for (const FPatrol& Patrol : Patrols)
	{
		if (Patrol.Car.IsValid() && Patrol.Inside > 0)
		{
			OutEyes.Add({ Patrol.Car->GetActorLocation(), Patrol.Car->GetActorForwardVector(), CarEyes, true });
		}
		for (const TWeakObjectPtr<AOfficer>& Officer : Patrol.OnFoot)
		{
			if (Officer.IsValid() && Officer->IsFit())
			{
				OutEyes.Add({ Officer->GetActorLocation(), Officer->GetActorForwardVector(), 6000.0, false });
			}
		}
	}
}

bool APolice::MayShoot() const
{
	return Stars > 0 && Hasan.IsValid() && !Hasan->HasSurrendered() && (Stars >= 3 || ShootTime > 0.f || (IsSeen() && !HisCar.IsValid() && Hasan->Weapons->HasFirearm()));
}

void APolice::HoldHim(float DeltaSeconds)
{
	if (!Hasan.IsValid() || Stars == 0 || Hasan->GetDownTime() >= 0.f)
	{
		return;
	}
	SinceHeld = 0.f;
	HoldTime += DeltaSeconds * (Hasan->HasSurrendered() ? 1.4f : 1.f);
	if (HoldTime >= HoldLength)
	{
		HoldTime = 0.f;
		UE_LOG(LogAuto, Log, TEXT("Police: arrested"));
		Hasan->GetArrested();
	}
}

void APolice::UpdateSearch(float DeltaSeconds)
{
	if (Stars == 0)
	{
		return;
	}
	HuntTime += DeltaSeconds;
	MostStars = FMath::Max(MostStars, Stars);
	SinceSeen += DeltaSeconds;
	bool bSomebodyNear = Helicopter.IsValid() && Helicopter->IsFlying() && (Helicopter->GetActorLocation() - LastPlace).Size2D() < 9000.0;
	bool bSeen = bHelicopterSees;
	for (const TWeakObjectPtr<AArmyTank>& Tank : Tanks)
	{
		bSeen = bSeen || (Tank.IsValid() && Tank->SeesHim());
	}
	const double Radius = GetSearchRadius(Stars);
	for (const FPatrol& Patrol : Patrols)
	{
		bSeen = bSeen || (Patrol.bInView && Patrol.Inside > 0);
		bSomebodyNear = bSomebodyNear || (Patrol.Car.IsValid() && (Patrol.Car->GetActorLocation() - LastPlace).Size2D() < Radius);
		for (const TWeakObjectPtr<AOfficer>& Officer : Patrol.OnFoot)
		{
			bSeen = bSeen || (Officer.IsValid() && Officer->IsFit() && Officer->HasHimInView());
		}
	}
	if (bSeen)
	{
		SetSeen();
		return;
	}
	// The clock runs as soon as they are there and find nobody
	if (bSomebodyNear || HuntTime > 25.f)
	{
		const bool bOutside = (HisPlace - LastPlace).Size2D() > Radius;
		Hidden += DeltaSeconds * (bOutside ? 2.f : 1.f);
	}
	if (Hidden > GetEscapeTime(Stars))
	{
		UE_LOG(LogAuto, Log, TEXT("Police: lost him"));
		if (MostStars >= 3)
		{
			UHasanPhoneComponent::Report(GetWorld(), EDeed::Escape, HisPlace);
		}
		EndHunt();
	}
}

// ---------------------------------------------------------------------------------------------
// Patrols
// ---------------------------------------------------------------------------------------------

void APolice::SendPatrol()
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!FindPlace || !People)
	{
		return;
	}
	for (int32 Try = 0; Try < 4; ++Try)
	{
		FTransform Place;
		// Not out of nothing right in front of him
		if (!FindPlace(IsSeen() ? HisPlace : LastPlace, 80.0, 190.0, Place) || (Place.GetLocation() - HisPlace).Size2D() < 6000.0 || People->IsInView(Place.GetLocation() + FVector(0.0, 0.0, 100.0)))
		{
			continue;
		}
		MakePatrol(Place.GetLocation(), Place.Rotator().Yaw, true);
		return;
	}
}

AHasanCar* APolice::MakePatrol(const FVector& Road, double Yaw, bool bCrew)
{
	const EPoliceUnit Unit = FindUnit(Stars);
	AHasanCar* Car = UPoliceCarComponent::Make(GetWorld(), Road + FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight), FRotator(0.0, Yaw, 0.0), Unit);
	if (!Car)
	{
		return nullptr;
	}
	FPatrol& Patrol = Patrols.AddDefaulted_GetRef();
	Patrol.Car = Car;
	Patrol.bBlock = !bCrew;
	if (bCrew)
	{
		Patrol.Inside = Unit == EPoliceUnit::Patrol ? 2 : 4;
		Patrol.Number = NumSent++;
		UPoliceCarComponent::Of(Car)->SetCrew(Patrol.Inside);
		Car->SetTrafficDriver(true);
	}
	// Hasan takes their car while they still sit in it: out with the one behind the wheel, and the others follow
	Car->OnTrafficDriverOut = [this](AHasanCar& Taken, AHasanCharacter& By)
	{
		for (FPatrol& Mine : Patrols)
		{
			if (Mine.Car.Get() == &Taken && Mine.Inside > 0)
			{
				for (int32 Seat = Mine.Inside - 1; Seat > 0; --Seat)
				{
					Mine.OnFoot.Add(AOfficer::StepOut(&Taken, Seat, UPoliceCarComponent::Of(&Taken)->GetUnit()));
				}
				if (AStreetPeople* Street = AStreetPeople::Get(GetWorld()))
				{
					AOfficer* AtTheWheel = AOfficer::StepOut(&Taken, 0, UPoliceCarComponent::Of(&Taken)->GetUnit());
					if (AtTheWheel)
					{
						AtTheWheel->StaySeated();
						Taken.SeatDriver(AtTheWheel);
						Mine.OnFoot.Add(AtTheWheel);
					}
				}
				Mine.Inside = 0;
				UPoliceCarComponent::Of(&Taken)->SetCrew(0);
			}
		}
	};
	return Car;
}

void APolice::PutRoadblock(const FVector& Place, const FVector& Way)
{
	const FVector Right(-Way.Y, Way.X, 0.0);
	const double Yaw = Way.Rotation().Yaw;
	// One in his lane, one in the other. Not quite across, and with a gap that a brave one can aim for
	AHasanCar* First = MakePatrol(Place + Right * 60.0, Yaw + 68.0, false);
	AHasanCar* Second = MakePatrol(Place - Right * 390.0 + Way * 130.0, Yaw - 74.0, false);
	const EPoliceUnit Unit = FindUnit(Stars);
	for (FPatrol& Patrol : Patrols)
	{
		AHasanCar* Car = Patrol.Car.Get();
		if (Car && (Car == First || Car == Second))
		{
			// Behind the car, seen from him
			const FVector Behind = Car->GetActorTransform().InverseTransformVectorNoScale(Way);
			for (const double Side : { -110.0, 110.0 })
			{
				Patrol.OnFoot.Add(AOfficer::Post(Car, Behind.GetSafeNormal2D() * 190.0 + FVector(Side, 0.0, HasanCarShape::GroundHeight + 92.0), Unit));
			}
		}
	}
	const FVector Strip = Place - Way * 1500.0 - Right * 160.0;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PoliceStrip), /*bTraceComplex*/ false);
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByObjectType(Floor, Strip + FVector(0.0, 0.0, 200.0), Strip - FVector(0.0, 0.0, 300.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams) && Floor.ImpactNormal.Z > 0.95)
	{
		Strips.Add(ASpikes::Lay(GetWorld(), Floor.ImpactPoint, static_cast<float>(Yaw)));
	}
}

bool APolice::BuildRoadblock()
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!FindPlace || !FindRoute || !People || !HisCar.IsValid())
	{
		return false;
	}
	// Along the road he is on, to somewhere ahead: the block stands on the way there
	const FVector Way = HisSpeed.GetSafeNormal2D();
	FTransform Ahead;
	TArray<FVector> Points;
	TArray<float> Paces;
	if (!FindPlace(HisPlace + Way * 22000.0, 0.0, 130.0, Ahead) || !FindRoute(HisPlace, Way, Ahead.GetLocation(), Points, Paces))
	{
		return false;
	}
	double Along = 0.0;
	for (int32 Index = 1; Index + 6 < Points.Num(); ++Index)
	{
		Along += (Points[Index] - Points[Index - 1]).Size2D();
		if (Along < 9500.0)
		{
			continue;
		}
		if (Along > 24000.0)
		{
			return false;
		}
		// On a straight piece, and not where he can watch them build it
		const FVector Road = (Points[Index + 1] - Points[Index - 1]).GetSafeNormal2D();
		const FVector Later = (Points[Index + 6] - Points[Index + 5]).GetSafeNormal2D();
		if (FVector::DotProduct(Road, Later) < 0.985 || (Points[Index] - HisPlace).Size2D() < 7000.0 || (People->IsInView(Points[Index] + FVector(0.0, 0.0, 120.0)) && Along < 16000.0))
		{
			continue;
		}
		PutRoadblock(Points[Index], Road);
		UE_LOG(LogAuto, Log, TEXT("Police: roadblock %.0f m ahead"), 0.01 * Along);
		return true;
	}
	return false;
}

void APolice::Remove(FPatrol& Patrol)
{
	for (const TWeakObjectPtr<AOfficer>& Officer : Patrol.OnFoot)
	{
		if (Officer.IsValid() && !Officer->IsDead())
		{
			Officer->Destroy();
		}
	}
	Patrol.OnFoot.Reset();
	if (Patrol.Car.IsValid() && !Patrol.Car->HasDriver())
	{
		Patrol.Car->Destroy();
	}
	Patrol.Car = nullptr;
}

void APolice::UpdatePatrols(float DeltaSeconds)
{
	int32 Working = 0;
	for (int32 Index = Patrols.Num() - 1; Index >= 0; --Index)
	{
		if (!UpdatePatrol(Patrols[Index], DeltaSeconds))
		{
			Patrols.RemoveAt(Index);
			continue;
		}
		Working += Patrols[Index].bDone || Patrols[Index].bBlock ? 0 : 1;
	}
	SendPause -= DeltaSeconds;
	if (Stars > 0 && SendPause <= 0.f && Working < PatrolsByStars[Stars])
	{
		SendPause = FMath::Max(2.5f, 7.f - 0.8f * Stars);
		SendPatrol();
	}

	// ---- Roadblocks: from three stars on, only for somebody who drives away ----
	BlockPause -= DeltaSeconds;
	if (Stars >= 3 && IsSeen() && HisCar.IsValid() && HisSpeed.Size2D() > 900.0 && BlockPause <= 0.f)
	{
		BlockPause = BuildRoadblock() ? FMath::FRandRange(26.f, 40.f) - 3.f * Stars : 1.5f;
	}
	Strips.RemoveAll([this](const TWeakObjectPtr<ASpikes>& Strip)
	{
		if (Strip.IsValid() && (Strip->GetActorLocation() - HisPlace).Size2D() > (Stars > 0 ? 26000.0 : 6000.0))
		{
			Strip->Destroy();
			return true;
		}
		return !Strip.IsValid();
	});
}

void APolice::UpdateHelicopter(float DeltaSeconds)
{
	bHelicopterSees = false;
	AHelicopter* Heli = Helicopter.Get();
	if (Heli && !Heli->IsFlying())
	{
		// Shot down. The next one needs a while, and they are very angry
		Helicopter = nullptr;
		HelicopterPause = 75.f;
		NoteCrime(ECrime::OfficerKilled, Heli->GetActorLocation(), nullptr);
		return;
	}
	HelicopterPause = FMath::Max(0.f, HelicopterPause - DeltaSeconds);
	if (Stars < HelicopterFrom)
	{
		if (Heli && !Heli->IsGoingHome())
		{
			Heli->SendHome();
			Helicopter = nullptr;
		}
		HelicopterPause = FMath::Max(HelicopterPause, 4.f);
		return;
	}
	if (!Heli)
	{
		if (HelicopterPause <= 0.f)
		{
			Helicopter = AHelicopter::Send(GetWorld(), LastPlace);
			UE_LOG(LogAuto, Log, TEXT("Police: a helicopter is on its way"));
		}
		return;
	}

	// ---- It sees him in its light, if nothing is above him. Another car than the one they look for does not tell them anything ----
	const FVector Head = HisPlace + FVector(0.0, 0.0, HisCar.IsValid() ? 45.0 : 50.0);
	const bool bUnknown = HisCar.IsValid() && HisCar != KnownCar && SinceSeen > 2.f;
	bHelicopterSees = !bUnknown && Heli->IsLit(Head) && !(IsCovered && IsCovered(Head)) && !IsWallBetween(Heli->GetEye(), Head);
	if (bHelicopterSees || IsSeen())
	{
		Heli->Watch(HisPlace, HisSpeed, 0.0);
	}
	else
	{
		Heli->Watch(LastPlace, FVector::ZeroVector, GetSearchRadius(Stars));
	}
}

void APolice::UpdateTanks(float DeltaSeconds)
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	int32 Working = 0;
	for (int32 Index = Tanks.Num() - 1; Index >= 0; --Index)
	{
		AArmyTank* Tank = Tanks[Index].Get();
		if (!Tank)
		{
			Tanks.RemoveAt(Index);
			continue;
		}
		const double Far = (Tank->GetActorLocation() - HisPlace).Size2D();
		const bool bVisible = People && People->IsInView(Tank->GetActorLocation() + FVector(0.0, 0.0, 100.0));
		if (!Tank->IsFit() && !Tank->bCounted)
		{
			// The army sends another one, but it has to fill in a form first
			Tank->bCounted = true;
			TankPause = 50.f;
			NoteCrime(ECrime::OfficerKilled, Tank->GetActorLocation(), nullptr);
		}
		if (Stars < ArmyFrom && Tank->IsFit())
		{
			Tank->SendHome();
		}
		const bool bOver = Stars < ArmyFrom || !Tank->IsFit();
		if ((bOver && Far > 9000.0 && !bVisible) || Far > (bOver ? 26000.0 : 42000.0))
		{
			Tank->Destroy();
			Tanks.RemoveAt(Index);
			continue;
		}
		Working += Tank->IsFit() ? 1 : 0;
	}
	if (Stars < ArmyFrom)
	{
		TankPause = 5.f;
		return;
	}
	TankPause -= DeltaSeconds;
	if (TankPause > 0.f || Working >= MostTanks || !FindPlace || !People)
	{
		return;
	}
	TankPause = 1.f;
	FTransform Place;
	if (FindPlace(IsSeen() ? HisPlace : LastPlace, 90.0, 200.0, Place) && (Place.GetLocation() - HisPlace).Size2D() > 7000.0 && !People->IsInView(Place.GetLocation() + FVector(0.0, 0.0, 150.0)))
	{
		UE_LOG(LogAuto, Log, TEXT("Police: here comes the army"));
		Tanks.Add(AArmyTank::Send(GetWorld(), Place.GetLocation(), static_cast<float>(Place.Rotator().Yaw)));
		TankPause = 22.f;
	}
}

bool APolice::UpdatePatrol(FPatrol& Patrol, float DeltaSeconds)
{
	AHasanCar* Car = Patrol.Car.Get();
	UPoliceCarComponent* Kit = UPoliceCarComponent::Of(Car);
	if (!Car || !Kit)
	{
		return false;
	}
	Patrol.Age += DeltaSeconds;

	// ---- Who is where ----
	for (int32 Index = Patrol.OnFoot.Num() - 1; Index >= 0; --Index)
	{
		AOfficer* Officer = Patrol.OnFoot[Index].Get();
		if (!Officer || Officer->IsDead())
		{
			Patrol.OnFoot.RemoveAt(Index);
		}
		else if (Officer->IsBack() && !Car->HasDriver())
		{
			Officer->Destroy();
			Patrol.OnFoot.RemoveAt(Index);
			Kit->SetCrew(++Patrol.Inside);
			Patrol.bBlock = false;
			Patrol.StillTime = 0.f;
			Patrol.OutPause = 1.f;
		}
	}
	const double Far = (Car->GetActorLocation() - HisPlace).Size2D();
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	const bool bVisible = People && People->IsInView(Car->GetActorLocation() + FVector(0.0, 0.0, 60.0));
	if (Car->HasDriver())
	{
		Patrol.bDone = true; // Hasan has it now
		Kit->SetAlarm(Kit->HasLights(), false);
		return Patrol.OnFoot.Num() > 0;
	}
	if (Car->IsWrecked())
	{
		if (Patrol.Inside > 0)
		{
			Patrol.Inside = 0;
			Kit->SetCrew(0);
			NoteCrime(ECrime::OfficerKilled, Car->GetActorLocation(), nullptr);
		}
		Kit->SetAlarm(false, false);
	}
	Patrol.bDone = Patrol.bDone || (Patrol.Inside == 0 && Patrol.OnFoot.Num() == 0) || (Stars > 0 && Far > 45000.0);
	if ((Patrol.bDone || Stars == 0 || (Patrol.bBlock && Far > 24000.0)) && ((Far > 9000.0 && !bVisible) || Far > 26000.0))
	{
		Remove(Patrol);
		return false;
	}

	// ---- Eyes ----
	Patrol.LookPause -= DeltaSeconds;
	if (Patrol.LookPause <= 0.f)
	{
		Patrol.LookPause = 0.15f;
		Patrol.bInView = Stars > 0 && Patrol.Inside > 0 && Recognises(Car->GetActorLocation() + FVector(0.0, 0.0, 65.0), Car->GetActorForwardVector(), CarEyes);
	}

	const bool bDrives = Patrol.Inside > 0 && !Car->IsWrecked();
	if (Car->HasTrafficDriver() != bDrives)
	{
		Car->SetTrafficDriver(bDrives);
	}
	Kit->SetAlarm(Stars > 0 && !Car->IsWrecked(), Stars > 0 && bDrives && !Patrol.bDone);
	if (bDrives)
	{
		Drive(Patrol, *Car, DeltaSeconds);
	}
	return true;
}

void APolice::LetOut(FPatrol& Patrol, AHasanCar& Car)
{
	UPoliceCarComponent* Kit = UPoliceCarComponent::Of(&Car);
	// The two in front first go last: the picture of the crew empties from the back
	const int32 Leaving = FMath::Min(2, Patrol.Inside);
	for (int32 Count = 0; Count < Leaving; ++Count)
	{
		--Patrol.Inside;
		Kit->SetCrew(Patrol.Inside);
		if (AOfficer* Officer = AOfficer::StepOut(&Car, Patrol.Inside, Kit->GetUnit()))
		{
			Patrol.OnFoot.Add(Officer);
		}
	}
	Patrol.OutPause = 0.5f;
}

bool APolice::PlanRoute(FPatrol& Patrol, const AHasanCar& Car, const FVector& Goal, float DeltaSeconds)
{
	Patrol.RoutePause -= DeltaSeconds;
	const bool bMoved = !Patrol.bHasGoal || (Goal - Patrol.Goal).Size2D() > 1200.0;
	if (Patrol.RoutePause <= 0.f && (bMoved || Patrol.Points.Num() == 0))
	{
		Patrol.RoutePause = 1.6f + 0.2f * (Patrol.Number % 4);
		TArray<FVector> Points;
		TArray<float> Paces;
		if (FindRoute && FindRoute(Car.GetActorLocation(), Car.GetActorForwardVector(), Goal, Points, Paces) && Points.Num() > 1)
		{
			Patrol.Points = MoveTemp(Points);
			Patrol.Paces = MoveTemp(Paces);
			Patrol.Paces.SetNum(Patrol.Points.Num());
			Patrol.Next = 0;
			Patrol.Goal = Goal;
			Patrol.bHasGoal = true;
		}
	}
	return Patrol.Points.Num() > 0;
}

void APolice::Drive(FPatrol& Patrol, AHasanCar& Car, float DeltaSeconds)
{
	const FVector Here = Car.GetActorLocation();
	const FVector Forward = Car.GetActorForwardVector().GetSafeNormal2D();
	const double Speed = Car.GetVelocity().Size2D();
	const FVector ToHim = HisPlace - Here;
	const double Far = ToHim.Size2D();
	const bool bSeen = IsSeen();
	Patrol.OutPause -= DeltaSeconds;
	Patrol.WallTime -= DeltaSeconds;

	// ---- Upside down, or it does not go any further: out ----
	const bool bOnRoof = Car.GetActorUpVector().Z < 0.3 && Speed < 200.0;
	Patrol.StillTime = Speed < 170.0 ? Patrol.StillTime + DeltaSeconds : 0.f;
	if (Patrol.OutPause <= 0.f && ((bOnRoof && Patrol.StillTime > 1.5f) || (Patrol.StillTime > 9.f && Stars > 0 && Far < 6000.0)))
	{
		LetOut(Patrol, Car);
		return;
	}

	if (Stars == 0)
	{
		// Back to the station, without a hurry. Somebody of them is still outside: waits
		bool bWaits = false;
		for (const TWeakObjectPtr<AOfficer>& Officer : Patrol.OnFoot)
		{
			bWaits = bWaits || (Officer.IsValid() && Officer->IsFit() && Officer->GetCar() == &Car);
		}
		if (bWaits)
		{
			Steer(Patrol, Car, Here + Forward * 1000.0, 0.0, nullptr, DeltaSeconds);
			return;
		}
		FTransform Away;
		if (!Patrol.bHasGoal && Patrol.RoutePause <= 0.f && FindPlace && FindPlace(HisPlace, 180.0, 290.0, Away))
		{
			PlanRoute(Patrol, Car, Away.GetLocation(), DeltaSeconds);
		}
		Patrol.RoutePause -= DeltaSeconds;
		if (!Patrol.bHasGoal)
		{
			Steer(Patrol, Car, Here + Forward * 1000.0, 0.0, nullptr, DeltaSeconds);
			return;
		}
	}

	// ---- He is in front of them ----
	const AHasanCar* His = HisCar.Get();
	const double HisPace = HisSpeed.Size2D();
	if (Stars > 0 && bSeen && Far < 5500.0 && FMath::Abs(ToHim.Z) < 350.0 && Patrol.WallTime <= 0.f)
	{
		if (IsWallBetween(Here + FVector(0.0, 0.0, 10.0), HisPlace - FVector(0.0, 0.0, 10.0)))
		{
			Patrol.WallTime = 0.8f;
		}
		else
		{
			const bool bStands = !His || HisPace < 170.0;
			if (bStands && Far < 2100.0 && Speed < 260.0 && Patrol.OutPause <= 0.f && (His ? Far < 1500.0 : true))
			{
				Steer(Patrol, Car, Here + Forward * 1000.0, 0.0, nullptr, DeltaSeconds);
				if (Speed < 120.0)
				{
					LetOut(Patrol, Car);
				}
				return;
			}
			if (!His)
			{
				Steer(Patrol, Car, HisPlace + HisSpeed * 0.4, FMath::Min(2600.0, FMath::Sqrt(2.0 * 650.0 * FMath::Max(0.0, Far - StopDistance))), nullptr, DeltaSeconds);
				return;
			}

			// ---- Car against car ----
			const FVector HisWay = HisPace > 200.0 ? HisSpeed.GetSafeNormal2D() : His->GetActorForwardVector().GetSafeNormal2D();
			const FVector HisSide(-HisWay.Y, HisWay.X, 0.0);
			const double Behind = -FVector::DotProduct(Here - HisPlace, HisWay); // + = behind him
			const double Beside = FVector::DotProduct(Here - HisPlace, HisSide);
			const double Hand = Beside > 0.0 ? 1.0 : -1.0;
			const double Fastest = 3300.0 + 350.0 * Stars;
			FVector Aim = HisPlace;
			double Pace = Fastest;
			const AHasanCar* Prey = nullptr;
			if (Stars == 1)
			{
				// Stays behind him with the siren on until he stops
				Pace = HisPace + (Far - 750.0) * 0.8;
			}
			else if (Patrol.Number % 2 == 1)
			{
				// Past him, and then across the road
				Aim = Behind > -500.0 ? HisPlace + HisWay * (500.0 + 0.5 * HisPace) + HisSide * (230.0 * Hand) : HisPlace + HisWay * 600.0;
				Pace = Behind > -500.0 ? HisPace + 900.0 : FMath::Max(0.0, HisPace - 500.0);
			}
			else if (Behind > 380.0 || FMath::Abs(Beside) > 420.0)
			{
				// Comes up beside his rear wheel
				Aim = HisPlace - HisWay * 120.0 + HisSpeed * FMath::Min(0.9, Far / 3000.0) + HisSide * (190.0 * Hand);
				Pace = HisPace + FMath::Clamp((Behind - 60.0) * 0.9, 150.0, 1600.0);
			}
			else
			{
				// And now a push there: his tail goes round
				Aim = HisPlace - HisWay * 40.0 + HisSpeed * 0.35;
				Pace = HisPace + 350.0;
				Prey = His;
			}
			Steer(Patrol, Car, Aim, FMath::Clamp(Pace, 0.0, Fastest), Stars > 1 ? His : Prey, DeltaSeconds);
			return;
		}
	}

	// ---- Along the roads: to where he was last seen, and then up and down around there ----
	if (Stars > 0)
	{
		FVector Goal = bSeen ? HisPlace : Patrol.bHasGoal ? Patrol.Goal : LastPlace;
		const double ToGoal = Patrol.bHasGoal ? (Patrol.Goal - Here).Size2D() : 1.0e9;
		if (!bSeen && (ToGoal < 900.0 || (Patrol.Points.Num() > 0 && Patrol.Next >= Patrol.Points.Num() - 2)))
		{
			// Somewhere else in the circle. He ran on foot: two of them get out and look there
			if (bKnownOnFoot && (LastPlace - Here).Size2D() < 1500.0 && Hidden < 6.f && Patrol.OnFoot.Num() == 0 && Patrol.OutPause <= 0.f)
			{
				Steer(Patrol, Car, Here + Forward * 1000.0, 0.0, nullptr, DeltaSeconds);
				if (Speed < 120.0)
				{
					LetOut(Patrol, Car);
				}
				return;
			}
			FTransform Spot;
			if (Patrol.RoutePause <= 0.f && FindPlace && FindPlace(LastPlace + LastWay.GetSafeNormal2D() * 1500.0, 0.0, 0.0075 * GetSearchRadius(Stars), Spot))
			{
				Goal = Spot.GetLocation();
			}
		}
		else if (!bSeen && (LastPlace - Patrol.Goal).Size2D() > GetSearchRadius(Stars))
		{
			Goal = LastPlace; // somebody has seen him somewhere else
		}
		if (!PlanRoute(Patrol, Car, Goal, DeltaSeconds))
		{
			// No road there: straight on, carefully
			Steer(Patrol, Car, Goal, FMath::Min(900.0, (Goal - Here).Size2D() * 0.7), nullptr, DeltaSeconds);
			return;
		}
	}

	const double Reach = 380.0 + 0.42 * Speed;
	while (Patrol.Next < Patrol.Points.Num() - 1 && ((Patrol.Points[Patrol.Next] - Here).Size2D() < Reach || (Patrol.Next + 1 < Patrol.Points.Num() && (Patrol.Points[Patrol.Next + 1] - Here).Size2D() < (Patrol.Points[Patrol.Next] - Here).Size2D())))
	{
		++Patrol.Next;
	}
	if (!Patrol.Points.IsValidIndex(Patrol.Next))
	{
		Patrol.bHasGoal = false;
		return;
	}
	// As fast as the next curve allows
	const double Hurry = Stars > 0 ? SirenHurry : 1.0;
	double Pace = Stars > 0 ? 4400.0 : 1400.0;
	double Along = (Patrol.Points[Patrol.Next] - Here).Size2D();
	double Reached = FMath::Max(0.0, Along - 1.2 * Reach);
	for (int32 Index = Patrol.Next; Index < Patrol.Points.Num() && Reached < 7000.0; ++Index)
	{
		if (Index > Patrol.Next)
		{
			Reached += (Patrol.Points[Index] - Patrol.Points[Index - 1]).Size2D();
		}
		const double Curve = Index == Patrol.Points.Num() - 1 && !bSeen ? 0.0 : Patrol.Paces[Index] * Hurry;
		Pace = FMath::Min(Pace, FMath::Sqrt(Curve * Curve + 2.0 * 800.0 * Reached));
	}
	const bool bAtEnd = Patrol.Next >= Patrol.Points.Num() - 1 && Along < 500.0;
	if (bAtEnd)
	{
		if (Stars == 0)
		{
			Patrol.bHasGoal = false;
			Patrol.Points.Reset();
		}
		Pace = 0.0;
	}
	Steer(Patrol, Car, Patrol.Points[Patrol.Next], Pace, nullptr, DeltaSeconds);
}

void APolice::Steer(FPatrol& Patrol, AHasanCar& Car, const FVector& Aim, double Pace, const AHasanCar* Prey, float DeltaSeconds)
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
	if (Patrol.ReverseTime > 0.f)
	{
		Patrol.ReverseTime -= DeltaSeconds;
		Car.DriveTraffic(0.f, 0.85f, Patrol.ReverseSteer, false);
		return;
	}
	if (Pace > 200.0 && FMath::Abs(Forward) < 70.0)
	{
		Patrol.StuckTime += DeltaSeconds;
		if (Patrol.StuckTime > 1.5f)
		{
			Patrol.StuckTime = 0.f;
			Patrol.ReverseTime = FMath::FRandRange(1.f, 1.7f);
			Patrol.ReverseSteer = Local.Y > 0.0 ? -34.f : 34.f;
			Patrol.RoutePause = 0.f;
		}
	}
	else
	{
		Patrol.StuckTime = FMath::Max(0.f, Patrol.StuckTime - DeltaSeconds);
	}

	// ---- Around other cars, and carefully past people ----
	double Aside = 0.0;
	double Nearest = 450.0 + 1.1 * FMath::Max(0.0, Forward);
	const double AimWay = Local.Y / FMath::Max(300.0, FMath::Abs(Local.X));
	for (TActorIterator<AHasanCar> It(GetWorld()); It && Pace > 50.0; ++It)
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
		Pace = FMath::Min(Pace, FMath::Max(Its, 0.0) + 250.0 + 0.9 * FMath::Max(0.0, Other.X - 420.0));
		Aside = Other.X > 900.0 ? Aside : Aside * 1.25;
	}
	if (const AStreetPeople* People = AStreetPeople::Find(GetWorld()))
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
		if (Local.X < -300.0 && FMath::Abs(Forward) < 300.0 && Pace > 200.0 && Patrol.StuckTime > 0.8f)
		{
			Patrol.StuckTime = 2.f;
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

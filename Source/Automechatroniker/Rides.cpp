// Grand Theft Automechatroniker

#include "Rides.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "Bank.h"
#include "CarElectrics.h"
#include "CarNitrous.h"
#include "CarWash.h"
#include "GameClock.h"
#include "Gym.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHome.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "ImpoundYard.h"
#include "JobBoard.h"
#include "KebabStand.h"
#include "Laedeli.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonModels.h"
#include "Police.h"
#include "StreetBin.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/TaxiSign.inl"

namespace
{
	constexpr int32 MostRideGoals = 9;
	/** Nearer than this he can walk (cm) */
	constexpr double RideLeast = 5000.0;
	/** Francs for getting in, and for every kilometre */
	constexpr double RideFirstFrancs = 6.8;
	constexpr double RideKilometreFrancs = 4.6;
	/** For not having to watch, and for a heavy foot */
	constexpr double RideSkipTimes = 1.6;
	constexpr int32 RideHurryFrancs = 20;
	constexpr float RideWaits = 75.f;
	/** cm/s: how fast time goes by if one does not watch */
	constexpr double RideAverage = 1250.0;
	/** Real seconds that one hour in the game takes */
	constexpr double RideHour = 120.0;
	/** On the roof, measured from the middle of the car */
	const FVector TaxiSignPlace(-42.0, 0.0, 141.5 + HasanCarShape::GroundHeight);

	const FTalkLine CabWhereLines[][1] = {
		{ { ESpeaker::Driver, TEXT("Good day. Where to? And please, no eating. The last one had fondue.") } },
		{ { ESpeaker::Driver, TEXT("Where to? If you say \"follow that car\", you get out again.") } },
		{ { ESpeaker::Driver, TEXT("Seatbelt. Shoes off the dashboard. Where to?") } } };
	const FTalkLine CabGoLines[][3] = {
		{ { ESpeaker::Driver, TEXT("I studied philosophy for nine years. And now I know where every pothole is. That is also a truth.") },
			{ ESpeaker::Hasan, TEXT("I am a mechanic. Your left shock absorber is dead.") },
			{ ESpeaker::Driver, TEXT("Everything is dead, my friend. The question is only since when.") } },
		{ { ESpeaker::Driver, TEXT("You know what a parking space costs in Züri? With that money my cousin has bought a house. With parking spaces.") },
			{ ESpeaker::Hasan, TEXT("My flat IS a parking space.") },
			{ ESpeaker::Driver, TEXT("So you are rich.") } },
		{ { ESpeaker::Driver, TEXT("Yesterday I had a banker in here. He cried the whole way. Good tip.") },
			{ ESpeaker::Hasan, TEXT("I can cry too.") },
			{ ESpeaker::Driver, TEXT("With you I believe it, that is the problem.") } } };
	const FTalkLine CabThereLines[][1] = {
		{ { ESpeaker::Driver, TEXT("Here we are. The door is not a gate. Close it like a refrigerator.") } },
		{ { ESpeaker::Driver, TEXT("Arrived. Five stars, please. I also have a mother.") } } };
	const FTalkLine CabFastLines[] = {
		{ ESpeaker::Driver, TEXT("Twenty more and I do not see the limit. I see it, but I do not look.") } };
	const FTalkLine CabPoliceLines[] = {
		{ ESpeaker::Driver, TEXT("Is that for YOU? Out! Out of my taxi! I have two children and a dashcam!") } };
	const FTalkLine CabStopLines[] = {
		{ ESpeaker::Driver, TEXT("Here? In the middle of nothing? Your money.") } };

	const FTalkLine KevinWhereLines[][1] = {
		{ { ESpeaker::Kevin, TEXT("Get in, Brüetsch! Where to? Say it fast, the brake is only a suggestion!") } },
		{ { ESpeaker::Kevin, TEXT("Passenger seat! Today Papa Kevin drives. Where to? I know a shortcut. It is not a road, but it is short.") } } };
	const FTalkLine KevinGoLines[][3] = {
		{ { ESpeaker::Kevin, TEXT("I have not slept since Tuesday and I have never felt so much CAR!") },
			{ ESpeaker::Hasan, TEXT("Kevin. The road goes left.") },
			{ ESpeaker::Kevin, TEXT("The road can go where it wants, we live in a democracy!") } },
		{ { ESpeaker::Kevin, TEXT("You see the bins? Every bin is a man from the tax office.") },
			{ ESpeaker::Hasan, TEXT("They are bins, Kevin.") },
			{ ESpeaker::Kevin, TEXT("That is what they WANT.") } },
		{ { ESpeaker::Kevin, TEXT("They took my licence, but not my feet!") },
			{ ESpeaker::Hasan, TEXT("Since when don't you have a licence?") },
			{ ESpeaker::Kevin, TEXT("Since before I had one!") } } };
	const TCHAR* const KevinBinLines[] = {
		TEXT("BIN! Got it! In the face!"),
		TEXT("Recycling, Brüetsch! I do that for the environment!"),
		TEXT("Strike! All of it on Tuesday, although it is collected on Friday!"),
		TEXT("It looked at me! You have seen it! It looked at me first!"),
		TEXT("Another one! Heidi would be so proud of me!") };
	const FTalkLine KevinThereLines[][1] = {
		{ { ESpeaker::Kevin, TEXT("Here! New record. The car also says so. It says it with smoke.") } },
		{ { ESpeaker::Kevin, TEXT("Out you go, Brüetsch. I still have to look for a mirror. I think it is in Dietikon.") } } };
	const FTalkLine KevinManyBinsLines[] = {
		{ ESpeaker::Kevin, TEXT("So many bins! They will put up a statue of me. And I will drive into that as well.") } };
	const FTalkLine KevinFastLines[][1] = {
		{ { ESpeaker::Kevin, TEXT("FASTER? You say that to ME? I love you, man!") } },
		{ { ESpeaker::Kevin, TEXT("There is no faster any more, Brüetsch. That is the wall of the possible!") } } };
	const FTalkLine KevinSkipLines[] = {
		{ ESpeaker::Kevin, TEXT("Skip? You do not skip me! I am the film!") } };
	const FTalkLine KevinPoliceLines[] = {
		{ ESpeaker::Kevin, TEXT("They want to race! Finally somebody with manners! Take the gun, open the window, I drive!") } };
	const FTalkLine KevinStopLines[] = {
		{ ESpeaker::Kevin, TEXT("You want to get out? Now? It is just getting good!") } };

	TFunction<void(const UWorld* World, const FVector& Here, TArray<FRideGoal>& OutGoals)>& RideGoalFinder()
	{
		static TFunction<void(const UWorld* World, const FVector& Here, TArray<FRideGoal>& OutGoals)> Finder;
		return Finder;
	}

	/** The nearest one of its kind that is not right here */
	template <class T>
	void AddRideGoal(const UWorld* World, const FVector& Here, const TCHAR* Name, TArray<FRideGoal>& Out)
	{
		const T* Best = nullptr;
		for (TActorIterator<T> It(World); It; ++It)
		{
			const double Far = (It->GetActorLocation() - Here).Size2D();
			if (Far > RideLeast && (!Best || Far < (Best->GetActorLocation() - Here).Size2D()))
			{
				Best = *It;
			}
		}
		if (Best)
		{
			Out.Add({ Name, Best->GetActorLocation() });
		}
	}

	template <int32 Count, int32 Num>
	TArrayView<const FTalkLine> PickTalk(const FTalkLine (&Talks)[Count][Num], int32 Topic)
	{
		return TArrayView<const FTalkLine>(Talks[Topic % Count], Num);
	}
}

void ARides::SetGoalFinder(const TFunction<void(const UWorld* World, const FVector& Here, TArray<FRideGoal>& OutGoals)>& Finder)
{
	RideGoalFinder() = Finder;
}

int32 ARides::GetPrice(double InMetres)
{
	return FMath::RoundToInt32(RideFirstFrancs + RideKilometreFrancs * 0.001 * InMetres);
}

ARides::ARides()
{
	PrimaryActorTick.bCanEverTick = true;
}

ARides* ARides::Find(const UWorld* World)
{
	for (TActorIterator<ARides> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

ARides* ARides::Get(UWorld* World)
{
	ARides* Rides = World ? Find(World) : nullptr;
	return Rides || !World ? Rides : World->SpawnActor<ARides>();
}

void ARides::BeginPlay()
{
	Super::BeginPlay();
	const TWeakObjectPtr<ARides> Self(this);
	FUsePlace Wave;
	Wave.Owner = this;
	Wave.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		return Self.IsValid() && Self->CanWave(Hasan) ? FString(TEXT("E / D-pad right: wave down the taxi")) : FString();
	};
	Wave.Use = [Self](AHasanCharacter& Hasan)
	{
		if (!Self.IsValid() || !Self->CanWave(Hasan))
		{
			return false;
		}
		Self->Step = EStep::Comes;
		Self->StepTime = 0.f;
		Self->RoutePause = 0.f;
		Hasan.Weapons->Say(TEXT("The taxi has seen you"));
		return true;
	};
	UsePlaces::Add(Wave);
}

bool ARides::CanWave(const AHasanCharacter& Hasan) const
{
	return Step == EStep::Cruise && Car.IsValid() && !Hasan.GetAttachParentActor() && Hasan.GetDownTime() < 0.f
		&& Missions.IsValid() && Missions->GetPhase() == EMissionPhase::Free && (Car->GetActorLocation() - Hasan.GetActorLocation()).Size() < 3000.0;
}

void ARides::Say(const TCHAR* Name, TArrayView<const FTalkLine> Lines)
{
	if (Missions.IsValid() && !Missions->IsInScene() && Missions->GetPhase() == EMissionPhase::Free)
	{
		Missions->Talk.SetActor(IsTaxi() ? ESpeaker::Driver : ESpeaker::Kevin, Driver.Get());
		Missions->Talk.Start(Name, Lines);
	}
}

// ---------------------------------------------------------------------------------------------
// The car, and who drives it
// ---------------------------------------------------------------------------------------------

void ARides::Clear()
{
	FListMenu::Show(this, nullptr);
	Pilot = FCarPilot();
	Car = nullptr;
	Driver = nullptr;
	Step = EStep::None;
	StepTime = 0.f;
	bThrownOut = false;
	bHurry = false;
	bHonked = false;
	NumBins = 0;
	Bin = nullptr;
	CruisePause = FMath::FRandRange(40.f, 90.f);
}

void ARides::GiveUp()
{
	if (Car.IsValid())
	{
		Car->SetChauffeur(nullptr);
		Car->Nitrous->Press(false);
		Car->SetTrafficDriver(false);
	}
	Clear();
}

void ARides::LoseCar(AHasanCar& Taken)
{
	if (Car.Get() != &Taken)
	{
		return;
	}
	// From now on he is somebody like everybody else: scared, or angry, and he phones the police
	AStreetPeople* People = AStreetPeople::Get(GetWorld());
	ACitizen* Victim = People ? People->Make(Taken.GetActorLocation(), static_cast<float>(Taken.GetActorRotation().Yaw), PersonModels::Senior, 0, static_cast<int32>(ETemper::Scared), 0) : nullptr;
	if (Driver.IsValid())
	{
		Driver->Destroy();
	}
	Taken.SetChauffeur(nullptr);
	Taken.SeatDriver(Victim);
	Clear();
}

bool ARides::Bring(ERideKind NewKind, double Nearest, double Furthest)
{
	APolice* Police = APolice::Get(GetWorld());
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!Police || !People)
	{
		return false;
	}
	FTransform Road;
	bool bFound = false;
	for (int32 Try = 0; Try < 14 && !bFound; ++Try)
	{
		bFound = Police->FindRoad(People->GetHasanPlace(), Nearest, Furthest, Road) && !People->IsInView(Road.GetLocation() + FVector(0.0, 0.0, 100.0));
		for (TActorIterator<AHasanCar> It(GetWorld()); It && bFound; ++It)
		{
			bFound = (It->GetActorLocation() - Road.GetLocation()).Size2D() > 700.0;
		}
	}
	if (!bFound)
	{
		return false;
	}
	Clear();
	Kind = NewKind;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Turn(0.0, Road.Rotator().Yaw, 0.0);
	AHasanCar* New = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Road.GetLocation() + FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight), Turn, Params);
	AMate* Mate = New ? AMate::Make(GetWorld(), IsTaxi() ? static_cast<int32>(PersonModels::Senior) : static_cast<int32>(PersonModels::Kevin), Road.GetLocation(), static_cast<float>(Turn.Yaw)) : nullptr;
	if (!Mate)
	{
		if (New)
		{
			New->Destroy();
		}
		return false;
	}
	Car = New;
	Driver = Mate;
	Mate->TakeWheel(New);
	const TWeakObjectPtr<ARides> Self(this);
	New->OnTrafficDriverOut = [Self](AHasanCar& Taken, AHasanCharacter&)
	{
		if (Self.IsValid())
		{
			Self->LoseCar(Taken);
		}
	};
	New->SetChauffeur(Mate);
	New->SetTrafficDriver(true);
	Pilot.bReckless = !IsTaxi();
	if (IsTaxi())
	{
		New->SetBodyColor(FLinearColor(0.72f, 0.7f, 0.62f));
		UProceduralMeshComponent* Sign = NewObject<UProceduralMeshComponent>(New);
		Sign->SetupAttachment(New->BodyMesh);
		Sign->SetRelativeLocation(TaxiSignPlace);
		Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sign->RegisterComponent();
		AutoModels::Build(Sign, AutoData_TaxiSign::Model);
	}
	else
	{
		New->SetBodyColor(FLinearColor(0.16f, 0.6f, 0.02f));
		New->Nitrous->Fit(true);
	}
	return true;
}

const TCHAR* ARides::Order(ERideKind NewKind)
{
	const AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	const APolice* Police = APolice::Find(GetWorld());
	const bool bByTaxi = NewKind == ERideKind::Taxi;
	if (!Hasan || Missions->GetPhase() != EMissionPhase::Free || Missions->IsInScene())
	{
		return bByTaxi ? TEXT("You are busy, we see that. Call again later.") : TEXT("You have something to do, Brüetsch. First work, then death.");
	}
	if (IsBusy())
	{
		return Kind == NewKind ? (bByTaxi ? TEXT("Your car is already on the way.") : TEXT("I AM COMING. I write this with my knee.")) : (bByTaxi ? TEXT("Somebody else already drives you.") : TEXT("You take a TAXI? And ask ME? I am hurt."));
	}
	if (bByTaxi && Police && Police->GetStars() > 0)
	{
		return TEXT("We listen to the police radio too. No.");
	}
	if (Step == EStep::Cruise && bByTaxi)
	{
		Step = EStep::Comes;
		StepTime = 0.f;
		RoutePause = 0.f;
		return TEXT("One is right around the corner.");
	}
	// Whoever is still driving away disappears now
	if (Car.IsValid() && !Car->HasDriver())
	{
		if (AStreetPeople::Find(GetWorld())->IsInView(Car->GetActorLocation()) && !IsFar(6000.0))
		{
			return bByTaxi ? TEXT("One moment, all cars are taken. Try again in a minute.") : TEXT("Give me one minute. I still have to wash something off the car.");
		}
		if (Driver.IsValid())
		{
			Driver->Destroy();
		}
		Car->Destroy();
		Clear();
	}
	if (!Bring(NewKind, 60.0, 170.0) && !Bring(NewKind, 45.0, 400.0))
	{
		return bByTaxi ? TEXT("There is no road where you stand. Walk to one.") : TEXT("Where ARE you? There is no road there. Not even for me.");
	}
	Step = EStep::Comes;
	return bByTaxi ? TEXT("Car 14 is on the way. White, with a sign on the roof. Please do not hit it.") : TEXT("ON MY WAY!! Stand at the road. Not ON the road. Learned from last time.");
}

bool ARides::IsFar(double Distance) const
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	return !People || !Car.IsValid() || (Car->GetActorLocation() - People->GetHasanPlace()).Size2D() > Distance;
}

bool ARides::PlanTo(const FVector& NewGoal)
{
	const APolice* Police = APolice::Find(GetWorld());
	TArray<FVector> Points;
	TArray<float> Paces;
	if (!Police || !Car.IsValid() || !Police->FindWay(Car->GetActorLocation(), Car->GetActorForwardVector(), NewGoal, Points, Paces) || Points.Num() < 2)
	{
		return false;
	}
	Pilot.SetRoute(MoveTemp(Points), MoveTemp(Paces));
	Goal = NewGoal;
	return true;
}

// ---------------------------------------------------------------------------------------------
// Without him
// ---------------------------------------------------------------------------------------------

void ARides::DriveRandomly(float DeltaSeconds)
{
	RoutePause -= DeltaSeconds;
	if ((!Pilot.HasRoute() || Pilot.bBlocked) && RoutePause <= 0.f)
	{
		RoutePause = 2.f;
		Pilot.bBlocked = false;
		FTransform Somewhere;
		const APolice* Police = APolice::Find(GetWorld());
		if (Police && Police->FindRoad(Car->GetActorLocation(), 60.0, 400.0, Somewhere))
		{
			PlanTo(Somewhere.GetLocation());
		}
	}
	if (!Pilot.HasRoute())
	{
		Pilot.Steer(*Car, Car->GetActorLocation() + Car->GetActorForwardVector() * 1000.0, 0.0, nullptr, DeltaSeconds);
	}
	else if (Pilot.Follow(*Car, IsTaxi() ? 1350.0 : 3000.0, IsTaxi() ? 1.0 : 1.4, /*bStops*/ false, DeltaSeconds))
	{
		Pilot.ClearRoute();
	}
}

void ARides::Come(AHasanCharacter& Hasan, float DeltaSeconds)
{
	const FVector His = Hasan.GetActorLocation();
	const FVector Here = Car->GetActorLocation();
	const double Far = (His - Here).Size2D();
	RoutePause -= DeltaSeconds;
	if (RoutePause <= 0.f && (!Pilot.HasRoute() || Pilot.bBlocked || (Goal - His).Size2D() > 1200.0))
	{
		RoutePause = 2.f;
		Pilot.bBlocked = false;
		PlanTo(His);
	}
	const double Pace = Car->GetVelocity().Size2D();
	const FVector Local = Car->GetActorTransform().InverseTransformPosition(His);
	// Near him, or as near as the road goes. Not on top of him
	bool bThere = !Pilot.HasRoute() || (Far < 750.0 + 0.45 * Pace && (Local.X < 700.0 + 0.3 * Pace || Far < 600.0));
	if (!bThere)
	{
		bThere = Pilot.Follow(*Car, IsTaxi() ? 1500.0 : 3600.0, IsTaxi() ? 1.05 : 1.6, /*bStops*/ true, DeltaSeconds);
	}
	else
	{
		Pilot.Steer(*Car, Here + Car->GetActorForwardVector() * 1000.0, 0.0, nullptr, DeltaSeconds);
	}
	if (bThere && Pace < 60.0 && Far < 6000.0)
	{
		Step = EStep::Waits;
		StepTime = 0.f;
		Pilot.ClearRoute();
	}
	else if (StepTime > 150.f)
	{
		Hasan.Weapons->Say(IsTaxi() ? TEXT("The taxi did not find you") : TEXT("Kevin has found something more interesting"));
		Step = EStep::Leaves;
		StepTime = 0.f;
	}
}

// ---------------------------------------------------------------------------------------------
// Where to?
// ---------------------------------------------------------------------------------------------

void ARides::ShowGoals(AHasanCharacter& Hasan)
{
	const FVector Here = Car->GetActorLocation();
	Goals.Reset();
	if (RideGoalFinder())
	{
		RideGoalFinder()(GetWorld(), Here, Goals);
	}
	// The places of the map come first, but there has to be room for home and the garage
	if (Goals.Num() > MostRideGoals - 2)
	{
		Goals.SetNum(MostRideGoals - 2);
	}
	AddRideGoal<AHasanHome>(GetWorld(), Here, TEXT("Home"), Goals);
	AddRideGoal<AJobBoard>(GetWorld(), Here, TEXT("Garage Bünzli"), Goals);
	AddRideGoal<ACarWash>(GetWorld(), Here, TEXT("Cousin Edi's car wash"), Goals);
	AddRideGoal<AGym>(GetWorld(), Here, TEXT("The gym"), Goals);
	AddRideGoal<AKebabStand>(GetWorld(), Here, TEXT("The nearest kebab"), Goals);
	AddRideGoal<ALaedeli>(GetWorld(), Here, TEXT("Lädeli 24"), Goals);
	AddRideGoal<ABank>(GetWorld(), Here, TEXT("The bank"), Goals);
	AddRideGoal<AImpoundYard>(GetWorld(), Here, TEXT("The yard of the police"), Goals);
	if (Goals.Num() > MostRideGoals)
	{
		Goals.SetNum(MostRideGoals);
	}
	Menu = FListMenu();
	Menu.Title = IsTaxi() ? TEXT("Taxi: where to?") : TEXT("Kevin: where to?");
	Menu.Keys = TEXT("Enter / A: go      Backspace / B: get out");
	DescribeGoal(Hasan);
}

void ARides::DescribeGoal(const AHasanCharacter& Hasan)
{
	const int32 Money = Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount();
	Menu.Purse = UHasanWalletComponent::ToText(Money);
	Menu.Rows.Reset();
	const APolice* Police = APolice::Find(GetWorld());
	for (const FRideGoal& Each : Goals)
	{
		// The roads are longer than the bee flies. The real price comes when the way is known
		const double Bee = 0.01 * (Each.Place - Car->GetActorLocation()).Size2D();
		const int32 Francs = GetPrice(1.35 * Bee);
		FListRow Row;
		Row.Name = Each.Name;
		Row.State = IsTaxi() ? FString::Printf(TEXT("ca. %s"), *UHasanWalletComponent::ToText(Francs)) : FString::Printf(TEXT("%.1f km"), 0.00135 * Bee);
		Row.Look = IsTaxi() && Francs > Money ? EListLook::Red : EListLook::Normal;
		Menu.Rows.Add(Row);
	}
	Menu.Text = !IsTaxi() ? TEXT("Kevin drives for free. He has no licence, no insurance and no fear.")
		: Police && Police->GetStars() > 0 ? TEXT("He looks at the blue lights and then at you.")
		: TEXT("A calm ride, and he keeps to the limit. Space / RB on the way: skip it for a bit more money.");
}

void ARides::Ask(AHasanCharacter& Hasan)
{
	Car->Hold(0.2f);
	const EListKey Key = StepTime > 0.3f ? FListMenu::ReadKeyOrLeave(Hasan) : EListKey::None;
	if (Key == EListKey::Up || Key == EListKey::Down)
	{
		Menu.Step(Key == EListKey::Up ? -1 : 1);
		DescribeGoal(Hasan);
	}
	else if (Key == EListKey::Ok && Goals.IsValidIndex(Menu.Row))
	{
		Begin(Hasan);
	}
	else if (Key == EListKey::Back)
	{
		StopHere();
		Price = 0;
	}
}

void ARides::Begin(AHasanCharacter& Hasan)
{
	const FRideGoal& Chosen = Goals[Menu.Row];
	const APolice* Police = APolice::Find(GetWorld());
	if (IsTaxi() && Police && Police->GetStars() > 0)
	{
		Say(TEXT("TaxiPolice"), CabPoliceLines);
		Price = 0;
		StopHere();
		return;
	}
	if (!PlanTo(Chosen.Place))
	{
		Menu.Text = TEXT("No road goes there. Somewhere else?");
		return;
	}
	Metres = 0.01 * Pilot.GetLeft(Car->GetActorLocation());
	Price = IsTaxi() ? GetPrice(Metres) : 0;
	if (Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount() < Price)
	{
		Menu.Text = FString::Printf(TEXT("That costs %s. He wants to see the money first."), *UHasanWalletComponent::ToText(Price));
		Pilot.ClearRoute();
		return;
	}
	FListMenu::Show(this, nullptr);
	Step = EStep::Drives;
	StepTime = 0.f;
	RoutePause = 2.f;
	bHurry = false;
	NumBins = 0;
	++Topic;
	Car->TakeRideAsk();
	if (IsTaxi())
	{
		Say(TEXT("TaxiGo"), PickTalk(CabGoLines, Topic));
		Hasan.Weapons->Say(*FString::Printf(TEXT("Space / RB: skip the ride (%s)     W / RT: faster (+%d)     F / Y: stop"), *UHasanWalletComponent::ToText(FMath::RoundToInt32(RideSkipTimes * Price)), RideHurryFrancs));
	}
	else
	{
		Say(TEXT("KevinGo"), PickTalk(KevinGoLines, Topic));
		Hasan.Weapons->Say(TEXT("E / Q: radio     LB or right mouse button: gun out of the window     F / Y: stop"));
	}
}

// ---------------------------------------------------------------------------------------------
// With him
// ---------------------------------------------------------------------------------------------

void ARides::StopHere()
{
	FListMenu::Show(this, nullptr);
	Step = EStep::Stops;
	StepTime = 0.f;
}

void ARides::Pay(AHasanCharacter& Hasan, int32 Francs)
{
	if (Francs <= 0)
	{
		return;
	}
	if (Hasan.Wallet->Pay(Francs))
	{
		Hasan.Weapons->Say(*FString::Printf(TEXT("The ride: %s"), *UHasanWalletComponent::ToText(Francs)));
	}
	else if (Driver.IsValid())
	{
		// He has spent it on the way. That is a case for the police
		Hasan.Weapons->Say(TEXT("You cannot pay. He takes out his phone"));
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->TakeAlarm(Car->GetActorLocation());
		}
	}
	Price = 0;
}

bool ARides::ChaseBin(float DeltaSeconds)
{
	const FTransform& Place = Car->GetActorTransform();
	BinPause -= DeltaSeconds;
	if (AStreetBin* Old = Bin.Get())
	{
		const FVector Local = Place.InverseTransformPosition(Old->GetActorLocation());
		if (!Old->IsStanding())
		{
			++NumBins;
			Bin = nullptr;
			BinPause = 0.7f;
			if (Missions.IsValid())
			{
				const TCHAR* Text = KevinBinLines[NumBins % UE_ARRAY_COUNT(KevinBinLines)];
				if (!Missions->Talk.Interrupt(ESpeaker::Kevin, Text) && !Missions->Talk.IsBusy() && LinePause <= 0.f)
				{
					LinePause = 7.f;
					const FTalkLine Lines[] = { { ESpeaker::Kevin, Text } };
					Say(TEXT("KevinBin"), Lines);
				}
			}
		}
		else if (Local.X < 40.0)
		{
			Bin = nullptr; // missed. It will get what it deserves one day
			BinPause = 0.7f;
		}
	}
	if (!Bin.IsValid() && BinPause <= 0.f)
	{
		BinPause = 0.2f;
		double Best = 1.0e9;
		for (TActorIterator<AStreetBin> It(GetWorld()); It; ++It)
		{
			const FVector Local = Place.InverseTransformPosition(It->GetActorLocation());
			// Only what he can reach without turning round
			if (It->IsStanding() && Local.X > 700.0 && Local.X < 3600.0 && FMath::Abs(Local.Y) < 0.28 * Local.X && FMath::Abs(Local.Z) < 250.0 && Local.X < Best)
			{
				Best = Local.X;
				Bin = *It;
			}
		}
	}
	if (!Bin.IsValid())
	{
		return false;
	}
	Pilot.Steer(*Car, Bin->GetActorLocation(), 1900.0, nullptr, DeltaSeconds);
	return true;
}

void ARides::Ride(AHasanCharacter& Hasan, float DeltaSeconds)
{
	// ---- What he wants ----
	const ERideAsk Wish = Car->TakeRideAsk();
	if (Wish == ERideAsk::Stop)
	{
		Say(IsTaxi() ? TEXT("TaxiStop") : TEXT("KevinStop"), IsTaxi() ? TArrayView<const FTalkLine>(CabStopLines) : TArrayView<const FTalkLine>(KevinStopLines));
		// Only what he has seen of the way
		const double Left = 0.01 * Pilot.GetLeft(Car->GetActorLocation());
		Price = IsTaxi() ? FMath::Min(Price, GetPrice(FMath::Max(0.0, Metres - Left)) + (bHurry ? RideHurryFrancs : 0)) : 0;
		StopHere();
		return;
	}
	if (Wish == ERideAsk::Skip)
	{
		if (IsTaxi())
		{
			SkipRide(Hasan);
			return;
		}
		if (LinePause <= 0.f)
		{
			LinePause = 6.f;
			Say(TEXT("KevinSkip"), KevinSkipLines);
		}
	}
	if (Wish == ERideAsk::Faster && LinePause <= 0.f && StepTime > 1.f)
	{
		LinePause = 9.f;
		if (!IsTaxi())
		{
			Say(TEXT("KevinFaster"), PickTalk(KevinFastLines, Topic + FMath::RoundToInt32(StepTime)));
		}
		else if (!bHurry)
		{
			bHurry = true;
			Price += RideHurryFrancs;
			Say(TEXT("TaxiFaster"), CabFastLines);
		}
	}

	// ---- Blue lights behind them ----
	const APolice* Police = APolice::Find(GetWorld());
	NearPolice = Police && Police->IsSeen() ? NearPolice + DeltaSeconds : 0.f;
	if (NearPolice > 1.2f && NearPolice - DeltaSeconds <= 1.2f)
	{
		Say(IsTaxi() ? TEXT("TaxiPolice") : TEXT("KevinPolice"), IsTaxi() ? TArrayView<const FTalkLine>(CabPoliceLines) : TArrayView<const FTalkLine>(KevinPoliceLines));
		if (IsTaxi())
		{
			Price = 0;
			StopHere();
			return;
		}
	}

	// ---- The way ----
	RoutePause -= DeltaSeconds;
	if (Pilot.bBlocked && RoutePause <= 0.f)
	{
		RoutePause = 2.f;
		Pilot.bBlocked = false;
		PlanTo(Goal);
	}
	if (!IsTaxi() && ChaseBin(DeltaSeconds))
	{
		Car->Nitrous->Press(false);
		return;
	}
	const bool bThere = IsTaxi() ? Pilot.Follow(*Car, bHurry ? 2500.0 : 1450.0, bHurry ? 1.35 : 1.0, true, DeltaSeconds) : Pilot.Follow(*Car, 4200.0, 1.7, true, DeltaSeconds);
	if (!IsTaxi())
	{
		// On the straights he remembers the bottle
		bool bStraight = !bThere && Pilot.GetLeft(Car->GetActorLocation()) > 9000.0;
		for (int32 Index = Pilot.Next; bStraight && Index < FMath::Min(Pilot.Next + 14, Pilot.Paces.Num()); ++Index)
		{
			bStraight = Pilot.Paces[Index] > 1300.f;
		}
		Car->Nitrous->Press(bStraight);
	}
	if (bThere && Car->GetVelocity().Size2D() < 90.0)
	{
		if (IsTaxi())
		{
			Say(TEXT("TaxiThere"), PickTalk(CabThereLines, Topic));
		}
		else if (NumBins >= 5)
		{
			Say(TEXT("KevinManyBins"), KevinManyBinsLines);
		}
		else
		{
			Say(TEXT("KevinThere"), PickTalk(KevinThereLines, Topic));
		}
		StopHere();
	}
}

void ARides::SkipRide(AHasanCharacter& Hasan)
{
	const int32 Francs = FMath::RoundToInt32(RideSkipTimes * Price);
	if (Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount() < Francs)
	{
		Hasan.Weapons->Say(TEXT("Not enough money to skip it"));
		return;
	}
	const int32 Last = Pilot.Points.Num() - 1;
	if (Last < 1)
	{
		return;
	}
	const FVector Way = (Pilot.Points[Last] - Pilot.Points[Last - 1]).GetSafeNormal2D();
	// On the pavement beside the road, on the right
	const FVector Place = Pilot.Points[Last] + FVector(-Way.Y, Way.X, 0.0) * 340.0 + FVector(0.0, 0.0, 110.0);
	const float Yaw = static_cast<float>(FVector(-Way.Y, Way.X, 0.0).Rotation().Yaw);
	const double Hours = Pilot.GetLeft(Car->GetActorLocation()) / RideAverage / RideHour;
	const TWeakObjectPtr<ARides> Self(this);
	const bool bFades = Missions->FadeThrough([Self, Place, Yaw, Hours, Francs]()
	{
		AHasanCharacter* Him = Self.IsValid() && Self->Missions.IsValid() ? Self->Missions->GetHasan() : nullptr;
		if (!Him || !Self->Car.IsValid())
		{
			return;
		}
		Self->Pay(*Him, Francs);
		Self->Missions->Talk.Stop();
		if (Self->Car->HasDriver())
		{
			Self->Car->DropDriver();
		}
		AutoSaves::PutThere(*Him, Place, Yaw);
		GameClock::SetHour(Self->GetWorld(), FMath::Fmod(GameClock::GetHour(Self->GetWorld()) + Hours, 24.0));
		if (Self->Driver.IsValid())
		{
			Self->Driver->Destroy();
		}
		Self->Car->Destroy();
		Self->Clear();
	});
	if (bFades)
	{
		// Goes on driving behind the black picture
		Price = 0;
		LinePause = 5.f;
	}
}

// ---------------------------------------------------------------------------------------------

void ARides::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Missions.IsValid())
	{
		Missions = AMissions::Find(GetWorld());
	}
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (!Hasan)
	{
		return;
	}
	StepTime += DeltaSeconds;
	LinePause = FMath::Max(0.f, LinePause - DeltaSeconds);

	// ---- Now and then a free taxi comes along ----
	if (Step == EStep::None)
	{
		const bool bOnFoot = !Hasan->GetAttachParentActor() && Hasan->GetDownTime() < 0.f && !Hasan->IsFrozen();
		const APolice* Police = APolice::Find(GetWorld());
		CruisePause -= bOnFoot && Missions->GetPhase() == EMissionPhase::Free && !(Police && Police->GetStars() > 0) ? DeltaSeconds : 0.f;
		if (CruisePause <= 0.f)
		{
			CruisePause = 15.f;
			if (Bring(ERideKind::Taxi, 70.0, 180.0))
			{
				Step = EStep::Cruise;
			}
		}
		return;
	}

	// ---- Somebody is dead, or the car is ----
	const bool bDriverGone = !Driver.IsValid() || Driver->GetRide() != Car.Get() || Driver->GetState() != ECitizenState::Held;
	if (!Car.IsValid())
	{
		if (Driver.IsValid())
		{
			Driver->Destroy();
		}
		Clear();
		return;
	}
	if (bDriverGone || Car->IsWrecked() || !Car->HasTrafficDriver())
	{
		GiveUp();
		return;
	}
	const bool bInside = Car->IsRidingAlong();
	if (bInside && Hasan->GetDownTime() >= 0.f)
	{
		GiveUp();
		return;
	}
	Car->SetChauffeur(Driver.Get(), !IsTaxi() || (Step != EStep::Cruise && Step != EStep::Leaves));
	if (bInside && (Step == EStep::Cruise || Step == EStep::Comes || (Step == EStep::Leaves && StepTime > 1.f)))
	{
		// He has simply got in
		Step = EStep::Waits;
		StepTime = 0.f;
		Pilot.ClearRoute();
	}
	const FVector Straight = Car->GetActorLocation() + Car->GetActorForwardVector() * 1000.0;

	switch (Step)
	{
	case EStep::Cruise:
		DriveRandomly(DeltaSeconds);
		if (StepTime > 60.f && IsFar(9000.0) && !AStreetPeople::Find(GetWorld())->IsInView(Car->GetActorLocation()))
		{
			Driver->Destroy();
			Car->Destroy();
			Clear();
		}
		break;

	case EStep::Comes:
		Come(*Hasan, DeltaSeconds);
		break;

	case EStep::Waits:
		if (!bHonked)
		{
			bHonked = StepTime > 0.5f;
			Car->Electrics->SetHorn(StepTime < 0.35f);
		}
		break;

	case EStep::Asks:
		Ask(*Hasan);
		break;

	case EStep::Drives:
		if (!bInside)
		{
			// He has jumped out. The taxi driver would like to have his money
			if (IsTaxi() && Price > 0)
			{
				Pay(*Hasan, Price);
			}
			Step = EStep::Leaves;
			StepTime = 0.f;
			break;
		}
		if (Car->IsSettled() && !Car->IsHeld())
		{
			Ride(*Hasan, DeltaSeconds);
			return;
		}
		break;

	case EStep::Stops:
		if (bInside && Car->IsSettled() && StepTime > 0.4f && FMath::Abs(Car->GetSpeedKmh()) < 2.f)
		{
			Pay(*Hasan, Price);
			Car->ExitCar();
		}
		if (!bInside)
		{
			Step = EStep::Leaves;
			StepTime = 0.f;
			Pilot.ClearRoute();
			RoutePause = 1.f;
		}
		break;

	case EStep::Leaves:
		if (StepTime > 1.2f)
		{
			DriveRandomly(DeltaSeconds);
		}
		if (IsFar(IsTaxi() ? 7000.0 : 9000.0) && (IsFar(26000.0) || !AStreetPeople::Find(GetWorld())->IsInView(Car->GetActorLocation())))
		{
			Driver->Destroy();
			Car->Destroy();
			Clear();
		}
		break;

	case EStep::None:
		break;
	}
	if (Step != EStep::Waits && Step != EStep::Asks && Step != EStep::Stops && !(Step == EStep::Leaves && StepTime <= 1.2f))
	{
		return;
	}

	// ---- Stands with the engine running ----
	Car->Nitrous->Press(false);
	Pilot.Steer(*Car, Straight, 0.0, nullptr, DeltaSeconds);
	if (Step != EStep::Waits)
	{
		return;
	}
	if (bInside)
	{
		if (Car->IsSettled())
		{
			ShowGoals(*Hasan);
			++Topic;
			Say(IsTaxi() ? TEXT("TaxiWhere") : TEXT("KevinWhere"), IsTaxi() ? PickTalk(CabWhereLines, Topic) : PickTalk(KevinWhereLines, Topic));
			FListMenu::Show(this, &Menu);
			Step = EStep::Asks;
			StepTime = 0.f;
		}
	}
	else if (!Car->HasDriver() && StepTime > 1.f && IsFar(4500.0))
	{
		Step = EStep::Comes;
		StepTime = 0.f;
		RoutePause = 0.f;
	}
	else if (!Car->HasDriver() && StepTime > RideWaits)
	{
		Hasan->Weapons->Say(IsTaxi() ? TEXT("The taxi does not wait any longer") : TEXT("Kevin is bored and drives away"));
		Step = EStep::Leaves;
		StepTime = 0.f;
	}
}

// Grand Theft Automechatroniker

#include "GarageJobs.h"
#include "AutoModel.h"
#include "CarDamage.h"
#include "CarElectrics.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWeapons.h"
#include "JobBoard.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "StreetPeople.h"
#include "TowCrane.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/PizzaBox.inl"

namespace
{
	struct FJobCustomer
	{
		const TCHAR* Name;
		int32 Kind;
	};

	const FJobCustomer JobCustomers[] = {
		{ TEXT("Herr Abegg"), PersonModels::Senior },
		{ TEXT("Frau Odermatt"), PersonModels::Grandma },
		{ TEXT("Herr Nötzli from the tax office"), PersonModels::Office },
		{ TEXT("Reto, on a diet"), PersonModels::Gym },
		{ TEXT("Nadia"), PersonModels::Casual },
		{ TEXT("Frau Dr. Stähli"), PersonModels::Manager },
		{ TEXT("Herr Gwerder"), PersonModels::Heavy },
		{ TEXT("the building site"), PersonModels::Worker },
	};

	constexpr int32 NumJobCustomers = UE_ARRAY_COUNT(JobCustomers);

	/** People come to life when he is so near (cm) */
	constexpr double CustomerNear = 13000.0;
	/** Beside the middle of a lane begins the pavement (cm) */
	constexpr double BesideTheLane = 320.0;
	/** Hasan's wage grows by one franc after this many shifts, but not for ever */
	constexpr int32 ShiftsPerFranc = 4;
	constexpr int32 MaxRaise = 4;

	// ---- Pizza ----
	const FTalkLine PizzaBeginLines[] = {
		{ ESpeaker::Hasan, TEXT("Three years of training. Engines, gearboxes, electronics. And now: Quattro Formaggi.") },
	};
	const FTalkLine PizzaShakenLines[] = {
		{ ESpeaker::Hasan, TEXT("That was the Quattro Stagioni. Now it is one Stagione.") },
		{ ESpeaker::Hasan, TEXT("Calzone. It was always a calzone. Nobody can prove anything.") },
		{ ESpeaker::Hasan, TEXT("The cheese is on the lid. Then they eat the lid.") },
	};
	const FTalkLine PizzaGoodLines[] = {
		{ ESpeaker::Customer, TEXT("Still warm! And it smells only a little of gear oil.") },
		{ ESpeaker::Customer, TEXT("Do you also change winter tyres? You do? At the same time?") },
		{ ESpeaker::Customer, TEXT("Here, for you. But do not tell your boss, he takes half.") },
	};
	const FTalkLine PizzaBadLines[] = {
		{ ESpeaker::Customer, TEXT("Is this a pizza or an accident report?") },
		{ ESpeaker::Customer, TEXT("I ordered it round.") },
		{ ESpeaker::Customer, TEXT("There is a tyre print on it. I respect that, but I do not pay for it.") },
	};
	constexpr float HandOverTime = 1.5f;

	// ---- Taxi ----
	const FTalkLine TaxiBeginLines[] = {
		{ ESpeaker::Hasan, TEXT("I have no taxi licence. Herr Bünzli says I am not a taxi, I am a \"customer moving service\".") },
	};
	const FTalkLine TaxiInLines[] = {
		{ ESpeaker::Customer, TEXT("Finally. The bus was four minutes late, I have written to the canton.") },
		{ ESpeaker::Customer, TEXT("Is the seat supposed to be wet?") },
		{ ESpeaker::Customer, TEXT("I pay by app. No? By card? No? What is this, 1994?") },
		{ ESpeaker::Customer, TEXT("Please no music. And no talking. And no breathing through the mouth.") },
	};
	const FTalkLine TaxiChatLines[] = {
		{ ESpeaker::Customer, TEXT("My nephew is also an apprentice. In a bank. He has a car that starts.") },
		{ ESpeaker::Customer, TEXT("There, a new building again. Four and a half rooms, 3800 francs. Without a kitchen.") },
		{ ESpeaker::Customer, TEXT("Why is there an exhaust on the back seat?") },
		{ ESpeaker::Customer, TEXT("I once drove through Dietikon without stopping. Best day of my life.") },
	};
	const FTalkLine TaxiKnockLines[] = {
		{ ESpeaker::Customer, TEXT("That was a CAR! You hit a CAR!") },
		{ ESpeaker::Customer, TEXT("My coffee! My trousers! In this order!") },
		{ ESpeaker::Customer, TEXT("I will now hold on to everything that is screwed on. So nothing.") },
	};
	const FTalkLine TaxiFastLines[] = {
		{ ESpeaker::Customer, TEXT("That sign said fifty. That was the fifth sign that said fifty.") },
		{ ESpeaker::Customer, TEXT("I see my grandmother. She waves.") },
		{ ESpeaker::Customer, TEXT("Slow down! I have a subscription for the theatre until June!") },
	};
	const FTalkLine TaxiGoodLines[] = {
		{ ESpeaker::Customer, TEXT("Thank you. I have only been afraid twice.") },
		{ ESpeaker::Customer, TEXT("Correct driving, honest price. Suspicious. But thank you.") },
	};
	const FTalkLine TaxiBadLines[] = {
		{ ESpeaker::Customer, TEXT("One star. And only because zero does not work.") },
		{ ESpeaker::Customer, TEXT("Next time I walk. On the motorway, if I have to.") },
	};
	/** Fast enough for those who are afraid of it */
	constexpr float TaxiFastKmh = 72.f;

	// ---- Tow job ----
	const FTalkLine TowBeginLines[] = {
		{ ESpeaker::Hasan, TEXT("Tow car. Herr Bünzli has welded the crane himself. It says \"max. 800 kg\". A car weighs 1200.") },
	};
	const FTalkLine TowMeetLines[] = {
		{ ESpeaker::Customer, TEXT("It made \"tock\", then \"tock tock\", and then smoke. Is that expensive?") },
		{ ESpeaker::Hasan, TEXT("\"Tock\" is fifty francs. \"Tock tock\" is a new engine.") },
		{ ESpeaker::Customer, TEXT("I still have a warranty until yesterday.") },
	};
	const FTalkLine TowDriveLines[] = {
		{ ESpeaker::Hasan, TEXT("Slowly, slowly. Everything you break back there, you repair yourself.") },
	};
	const FTalkLine TowGoodLines[] = {
		{ ESpeaker::Hasan, TEXT("There. Not a scratch. Not a NEW scratch.") },
	};
	const FTalkLine TowBadLines[] = {
		{ ESpeaker::Hasan, TEXT("It was like that before. All of it. Also the tree.") },
	};
	constexpr double TowGoalReach = 700.0;

	// ---- Repairs ----
	const FTalkLine RepairBeginLines[] = {
		{ ESpeaker::Hasan, TEXT("Hold it, turn, and when it clicks: let go. Not before, not after. Like boiling eggs, says Herr Bünzli. He owns three egg timers.") },
	};
	const FTalkLine RepairSnapLines[] = {
		{ ESpeaker::Hasan, TEXT("After \"tight\" comes \"off\". Classic.") },
		{ ESpeaker::Hasan, TEXT("That bolt was old. That bolt was from yesterday.") },
		{ ESpeaker::Hasan, TEXT("Four bolts, three bolts. Who counts?") },
	};
	const FTalkLine RepairDoneLines[] = {
		{ ESpeaker::Hasan, TEXT("Finished. One screw is left over. There is always one left over.") },
	};
	constexpr double RepairReach = 95.0;
	/** Seconds from loose to off */
	constexpr float TorqueLength = 2.6f;
	/** After the click he has this long, as a part of it */
	constexpr float ClickRoom = 0.17f;
}

void GarageJobs::AddAll(TArray<TSharedRef<FMission>>& Missions)
{
	Missions.Add(MakeShared<FPizzaJob>());
	Missions.Add(MakeShared<FTaxiJob>());
	Missions.Add(MakeShared<FTowJob>());
	Missions.Add(MakeShared<FRepairJob>());
}

// ---------------------------------------------------------------------------------------------
// What all of them share
// ---------------------------------------------------------------------------------------------

AJobBoard* FGarageJob::GetBoard() const
{
	return AJobBoard::Find(Missions->GetWorld());
}

bool FGarageJob::FindStart(UWorld& World, FVector& OutPlace) const
{
	const AJobBoard* Board = AJobBoard::Find(&World);
	if (Board)
	{
		OutPlace = Board->GetCardPlace(Card);
	}
	return Board != nullptr;
}

FVector FGarageJob::AtYard(double X, double Y) const
{
	const AJobBoard* Board = GetBoard();
	return Board ? Missions->FindGround(Board->GetYard().TransformPosition(FVector(X, Y, 0.0))) : FVector::ZeroVector;
}

float FGarageJob::GetYardYaw() const
{
	const AJobBoard* Board = GetBoard();
	return Board ? static_cast<float>(Board->GetYard().Rotator().Yaw) : 0.f;
}

void FGarageJob::Enter(int32 Part, bool bFresh)
{
	CleanUp(false);
	TimeLeft = -1.f;
	if (!GetBoard())
	{
		Missions->Fail(TEXT("The board is gone, and with it the job."));
		return;
	}
	Begin();
}

void FGarageJob::CleanUp(bool bPassed)
{
	for (const TWeakObjectPtr<AMate>& Somebody : Everybody)
	{
		// Whoever is on the way home may finish that
		if (Somebody.IsValid() && !bPassed)
		{
			Somebody->Destroy();
		}
	}
	Everybody.Reset();
}

bool FGarageJob::FindStop(const FVector& Near, double Low, double High, FStop& Out) const
{
	const APolice* Roads = APolice::Get(Missions->GetWorld());
	if (!Roads)
	{
		return false;
	}
	const int32 LastWho = Out.Who;
	// On a small map nearer, on a map with few roads further away
	for (const FVector2D& Range : { FVector2D(1.0, 1.0), FVector2D(0.6, 1.0), FVector2D(0.35, 1.0), FVector2D(0.15, 1.0), FVector2D(0.15, 2.5) })
	{
		for (int32 Try = 0; Try < 4; ++Try)
		{
			if (Roads->FindRoad(Near, Low * Range.X, High * Range.Y, Out.Road))
			{
				Out.Walk = Out.Road.TransformPosition(FVector(0.0, BesideTheLane, 0.0));
				Out.Who = (LastWho + FMath::RandRange(1, NumJobCustomers - 1)) % NumJobCustomers;
				Out.Customer = nullptr;
				return true;
			}
		}
	}
	return false;
}

bool FGarageJob::UpdateStop(FStop& Stop)
{
	if (AMate* Customer = Stop.Customer.Get())
	{
		if (Customer->IsDead() || Customer->GetState() == ECitizenState::Wounded)
		{
			Missions->Fail(TEXT("The customer is lying down. They will not recommend the garage."));
			return false;
		}
		return true;
	}
	const AHasanCharacter* Hasan = Missions->GetHasan();
	if (!Hasan || (Hasan->GetActorLocation() - Stop.Walk).Size2D() > CustomerNear)
	{
		return true;
	}
	// On the pavement, if there is one near
	FWalkway Way;
	int32 Point = 0;
	const AStreetPeople* Street = AStreetPeople::Get(Missions->GetWorld());
	if (Street && Street->FindNearestWay(Stop.Walk, Way, Point) && (Way.Points[Point] - Stop.Walk).Size2D() < 650.0)
	{
		Stop.Walk = Way.Points[Point];
	}
	Stop.Walk = Missions->FindGround(Stop.Walk);
	const float Yaw = static_cast<float>((Stop.Road.GetLocation() - Stop.Walk).Rotation().Yaw);
	Stop.Customer = AMate::Make(Missions->GetWorld(), JobCustomers[Stop.Who].Kind, Stop.Walk, Yaw);
	if (Stop.Customer.IsValid())
	{
		Everybody.Add(Stop.Customer);
		Missions->Talk.SetActor(ESpeaker::Customer, Stop.Customer.Get());
	}
	return true;
}

void FGarageJob::SendAway(FStop& Stop) const
{
	if (AMate* Customer = Stop.Customer.Get())
	{
		const FVector Along = Stop.Road.GetRotation().GetForwardVector();
		const FVector Aside = Stop.Road.GetRotation().GetRightVector();
		Customer->WalkTo({ Customer->GetActorLocation() + Aside * 150.0 + Along * 60.0, Stop.Walk + Along * 2600.0 }, 150.f);
		Customer->SetLifeSpan(24.f);
	}
}

const TCHAR* FGarageJob::GetCustomerName(const FStop& Stop)
{
	return JobCustomers[Stop.Who].Name;
}

void FGarageJob::Say(const TCHAR* Name, TArrayView<const FTalkLine> Lines)
{
	const int32 Which = FMath::RandRange(0, Lines.Num() - 1);
	Missions->Talk.Start(*FString::Printf(TEXT("%s%d"), Name, Which + 1), MakeArrayView(&Lines[Which], 1));
}

float FGarageJob::TakeKnock() const
{
	AHasanCar* His = Missions->GetHisCar();
	return His ? His->TakeKnock() : 0.f;
}

bool FGarageJob::TickClock(float DeltaSeconds, const TCHAR* TooLate)
{
	TimeLeft -= DeltaSeconds;
	Missions->SetClock(FMath::Max(0.f, TimeLeft));
	if (TimeLeft <= 0.f)
	{
		Missions->Fail(TooLate);
		return false;
	}
	return true;
}

void FGarageJob::Finish(int32 Francs, const TCHAR* Extra)
{
	const int32 Shifts = Missions->GetDecision(TEXT("Shifts")) + 1;
	Missions->Decide(TEXT("Shifts"), Shifts);
	const int32 Raise = FMath::Min(MaxRaise, Shifts / ShiftsPerFranc);
	if (AHasanCharacter* Hasan = Shifts % ShiftsPerFranc == 0 && Shifts / ShiftsPerFranc <= MaxRaise ? Missions->GetHasan() : nullptr)
	{
		Hasan->Phone->Bring(EContact::Buenzli, TEXT("Dear Hasan. You have been diligent. From today you earn one franc more per shift. Please do not buy a yacht. W. Bünzli"));
	}
	Missions->Pass(Francs + Raise, Extra);
}

// ---------------------------------------------------------------------------------------------
// Pizza
// ---------------------------------------------------------------------------------------------

void FPizzaJob::Begin()
{
	Door = 0;
	Tips = 0;
	Shaken = 0.f;
	Handing = -1.f;
	TimeLeft = 45.f;
	if (!bButton)
	{
		bButton = true;
		FUsePlace Hand;
		Hand.Owner = Missions;
		const auto IsAtDoor = [this](const AHasanCharacter& Hasan)
		{
			return Stop.Customer.IsValid() && Handing < 0.f && Missions->GetPhase() == EMissionPhase::Running && Door < NumDoors && (Stop.Customer->GetActorLocation() - Hasan.GetActorLocation()).Size() < 210.0;
		};
		Hand.GetHint = [IsAtDoor](const AHasanCharacter& Hasan) { return IsAtDoor(Hasan) ? FString(TEXT("E / D-pad right: hand over the pizza")) : FString(); };
		Hand.Use = [this, IsAtDoor](AHasanCharacter& Hasan)
		{
			if (!IsAtDoor(Hasan))
			{
				return false;
			}
			Handing = 0.f;
			return true;
		};
		UsePlaces::Add(Hand);
	}
	Say(TEXT("JobPizzaBegin"), PizzaBeginLines);
	NextDoor();
}

void FPizzaJob::NextDoor()
{
	const FVector From = Door == 0 ? AtYard(0.0, 0.0) : Stop.Walk;
	if (!FindStop(From, 180.0, 480.0, Stop))
	{
		Missions->Fail(TEXT("Nobody here eats pizza."));
		return;
	}
	TimeLeft += 26.f + static_cast<float>((Stop.Walk - From).Size2D()) / 750.f;
}

void FPizzaJob::HandOver(float DeltaSeconds)
{
	AHasanCharacter* Hasan = Missions->GetHasan();
	AMate* Customer = Stop.Customer.Get();
	if (!Customer || (Customer->GetActorLocation() - Hasan->GetActorLocation()).Size() > 330.0)
	{
		Handing = -1.f; // he has walked off with it
		if (Box.IsValid())
		{
			Box->DestroyComponent();
		}
		return;
	}
	Handing += DeltaSeconds;
	const FVector Him = Hasan->GetActorLocation();
	const FVector Them = Customer->GetActorLocation();
	const FVector Way = (Them - Him).GetSafeNormal2D();
	Customer->Stay(&Him);
	Customer->Play(EPersonAct::Fiddle);
	if (Handing < 0.7f * HandOverTime)
	{
		Hasan->WorkOn(Them + FVector(0.0, 0.0, 25.0));
	}
	if (!Box.IsValid())
	{
		UProceduralMeshComponent* New = NewObject<UProceduralMeshComponent>(Customer);
		New->SetupAttachment(Customer->GetRootComponent());
		New->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		New->RegisterComponent();
		AutoModels::Build(New, AutoData_PizzaBox::Model);
		Box = New;
	}
	const double Over = FMath::SmoothStep(0.3f, 0.75f, Handing / HandOverTime);
	// A pizza that has seen a lot does not lie flat in its box
	Box->SetWorldLocationAndRotation(FMath::Lerp(Him + Way * 42.0, Them - Way * 42.0, Over) + FVector(0.0, 0.0, 21.0), FRotator(0.0, Way.Rotation().Yaw, 9.0 * Shaken).Quaternion());
	if (Handing < HandOverTime)
	{
		return;
	}
	const bool bGood = Shaken < 0.45f;
	Say(bGood ? TEXT("JobPizzaGood") : TEXT("JobPizzaBad"), bGood ? TArrayView<const FTalkLine>(PizzaGoodLines) : TArrayView<const FTalkLine>(PizzaBadLines));
	Tips += Shaken < 0.12f ? 2 : bGood ? 1 : 0;
	Customer->SetLifeSpan(20.f);
	Box = nullptr;
	Shaken = 0.f; // the next box lay below this one
	Handing = -1.f;
	if (++Door >= NumDoors)
	{
		Finish(3 * NumDoors + Tips, Tips >= 5 ? TEXT("gross. The tip is taxed, says Herr Bünzli") : TEXT("gross. The microwave is not free, says Herr Bünzli"));
		return;
	}
	NextDoor();
}

void FPizzaJob::Tick(float DeltaSeconds)
{
	if (!UpdateStop(Stop))
	{
		return;
	}
	const float Knock = TakeKnock();
	if (Knock > 260.f)
	{
		Shaken = FMath::Min(1.f, Shaken + Knock / 2600.f);
		if (Knock > 500.f && !Missions->Talk.IsBusy())
		{
			Say(TEXT("JobPizzaShaken"), PizzaShakenLines);
		}
	}
	if (Handing >= 0.f)
	{
		HandOver(DeltaSeconds);
		return;
	}
	if (TickClock(DeltaSeconds, TEXT("Cold. A cold pizza is a violation of the peace.")))
	{
		Missions->SetGoal(FString::Printf(TEXT("Pizza %d of %d: %s"), Door + 1, NumDoors, GetCustomerName(Stop)), Stop.Walk);
	}
}

// ---------------------------------------------------------------------------------------------
// Taxi
// ---------------------------------------------------------------------------------------------

void FTaxiJob::Begin()
{
	Trip = 0;
	Tips = 0;
	Say(TEXT("JobTaxiBegin"), TaxiBeginLines);
	NextTrip();
}

void FTaxiJob::NextTrip()
{
	const FVector From = Trip == 0 ? AtYard(0.0, 0.0) : Goal.Walk;
	Stop.Who = Goal.Who;
	if (!FindStop(From, 120.0, 380.0, Stop) || !FindStop(Stop.Walk, 350.0, 950.0, Goal))
	{
		Missions->Fail(TEXT("Everybody here takes the bus."));
		return;
	}
	Goal.Who = Stop.Who;
	bRides = false;
	Mood = 1.f;
	bAfraid = Stop.Who == 0 || Stop.Who == 1 || FMath::RandBool();
	TimeLeft = 60.f + static_cast<float>((Stop.Walk - From).Size2D()) / 700.f;
}

void FTaxiJob::Tick(float DeltaSeconds)
{
	if (!UpdateStop(Stop))
	{
		return;
	}
	AHasanCar* His = Missions->GetHisCar();
	AMate* Customer = Stop.Customer.Get();
	const bool bIn = Customer && Customer->IsRiding() && His && Customer->GetRide() == His;
	const float Knock = TakeKnock();

	// ---- To the one who waits ----
	if (!bRides)
	{
		if (!TickClock(DeltaSeconds, TEXT("They have called a real taxi.")))
		{
			return;
		}
		if (bIn)
		{
			bRides = true;
			ChatPause = 7.f;
			TimeLeft = 32.f + static_cast<float>((Goal.Walk - Stop.Walk).Size2D()) / (bAfraid ? 620.f : 900.f);
			Say(TEXT("JobTaxiIn"), TaxiInLines);
			return;
		}
		const bool bNear = Customer && His && (His->GetActorLocation() - Customer->GetActorLocation()).Size2D() < 1100.0;
		if (bNear && FMath::Abs(His->GetSpeedKmh()) < 9.f)
		{
			Customer->Follow();
		}
		else if (Customer && !bNear)
		{
			const FVector Road = His ? His->GetActorLocation() : Stop.Road.GetLocation();
			Customer->Stay(&Road);
		}
		if (!His)
		{
			Missions->SetGoal(TEXT("Take a car. A clean one, if possible"));
		}
		else if (UTowCraneComponent::Of(His) && UTowCraneComponent::Of(His)->GetLoad())
		{
			Missions->SetGoal(TEXT("Nobody gets into a taxi with a car on the hook"), Stop.Road.GetLocation());
		}
		else
		{
			const TCHAR* const Name = GetCustomerName(Stop);
			Missions->SetGoal(bNear ? FString::Printf(TEXT("Stop and let %s get in"), Name) : FString::Printf(TEXT("Trip %d of %d: pick up %s"), Trip + 1, NumTrips, Name), Stop.Road.GetLocation());
		}
		return;
	}

	// ---- On the way ----
	if (!TickClock(DeltaSeconds, TEXT("Too late. The appointment was with a dentist. The waiting list is two years.")))
	{
		return;
	}
	if (!Customer)
	{
		Missions->Fail(TEXT("The passenger is no longer in the car. Nor anywhere else."));
		return;
	}
	if (!bIn)
	{
		Missions->SetGoal(FString::Printf(TEXT("Wait for %s"), GetCustomerName(Stop)), Customer->GetActorLocation() - FVector(0.0, 0.0, 92.0));
		return;
	}
	Missions->SetGoal(bAfraid ? FString::Printf(TEXT("Drive %s there, gently"), GetCustomerName(Stop)) : FString::Printf(TEXT("Drive %s there, quickly"), GetCustomerName(Stop)), Goal.Road.GetLocation());
	ChatPause -= DeltaSeconds;
	const float Kmh = FMath::Abs(His->GetSpeedKmh());
	if (Knock > 260.f)
	{
		Mood -= FMath::Clamp(Knock / 2400.f, 0.08f, 0.5f);
		if (Knock > 420.f && ChatPause < 9.f)
		{
			ChatPause = 12.f;
			Say(TEXT("JobTaxiKnock"), TaxiKnockLines);
		}
	}
	if (bAfraid && Kmh > TaxiFastKmh)
	{
		Mood -= 0.05f * DeltaSeconds;
		if (ChatPause < 4.f && !Missions->Talk.IsBusy())
		{
			ChatPause = 12.f;
			Say(TEXT("JobTaxiFast"), TaxiFastLines);
		}
	}
	if (ChatPause <= 0.f && !Missions->Talk.IsBusy())
	{
		ChatPause = 22.f;
		Say(TEXT("JobTaxiChat"), TaxiChatLines);
	}
	if (Mood <= 0.f)
	{
		Missions->Fail(TEXT("The passenger wants to get out and never hear the word \"Bünzli\" again."));
		return;
	}
	if ((His->GetActorLocation() - Goal.Road.GetLocation()).Size2D() > 900.0 || Kmh > 5.f)
	{
		return;
	}

	// ---- There ----
	Customer->GetOut();
	Stop.Road = Goal.Road;
	Stop.Walk = Goal.Walk;
	SendAway(Stop);
	const bool bGood = Mood > 0.6f;
	Say(bGood ? TEXT("JobTaxiGood") : TEXT("JobTaxiBad"), bGood ? TArrayView<const FTalkLine>(TaxiGoodLines) : TArrayView<const FTalkLine>(TaxiBadLines));
	Tips += Mood > 0.88f ? 3 : bGood ? 1 : 0;
	if (++Trip >= NumTrips)
	{
		Finish(5 * NumTrips + Tips, TEXT("gross. The passengers paid 84. Do not calculate"));
		return;
	}
	NextTrip();
}

// ---------------------------------------------------------------------------------------------
// The tow car
// ---------------------------------------------------------------------------------------------

void FTowJob::CleanUp(bool bPassed)
{
	FGarageJob::CleanUp(bPassed);
	if (AHasanCar* Car = Broken.Get())
	{
		if (UTowCraneComponent* Crane = UTowCraneComponent::Of(Truck.Get()))
		{
			if (Crane->GetLoad() == Car)
			{
				Crane->LetGo();
			}
		}
		if (!bPassed)
		{
			if (Car->HasDriver())
			{
				Car->DropDriver();
			}
			Car->Destroy();
		}
		else
		{
			Car->SetLifeSpan(90.f); // Herr Buenzli takes care of it. In a way
		}
	}
	Broken = nullptr;
}

void FTowJob::Begin()
{
	bGreeted = false;
	bHooked = false;
	DamageBefore = 0.f;
	Truck = GetBoard()->NeedTowCar();
	if (!Truck.IsValid() || !FindStop(AtYard(0.0, 0.0), 160.0, 600.0, Stop))
	{
		Missions->Fail(TEXT("All cars are running today. A black day for the garage."));
		return;
	}
	Say(TEXT("JobTowBegin"), TowBeginLines);
}

void FTowJob::Tick(float DeltaSeconds)
{
	if (!UpdateStop(Stop))
	{
		return;
	}
	const AHasanCharacter* Hasan = Missions->GetHasan();
	UTowCraneComponent* Crane = UTowCraneComponent::Of(Truck.Get());
	if (!Crane || Truck->IsWrecked())
	{
		Missions->Fail(TEXT("The tow car needs a tow car now."));
		return;
	}
	if ((Truck->GetActorLocation() - Hasan->GetActorLocation()).Size2D() > 25000.0)
	{
		Missions->Fail(TEXT("You have left the tow car standing somewhere. With the keys in it."));
		return;
	}

	// ---- The broken car stands there as soon as he comes near, half on the pavement, with its lights blinking ----
	if (!Broken.IsValid())
	{
		if (Stop.Customer.IsValid())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Ground = Missions->FindGround(Stop.Road.TransformPosition(FVector(0.0, 95.0, 0.0)));
			AHasanCar* Car = Missions->GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Ground + FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight), FRotator(0.0, Stop.Road.Rotator().Yaw, 0.0), Params);
			if (!Car)
			{
				return;
			}
			const FLinearColor Colors[] = { FLinearColor(0.04f, 0.09f, 0.22f), FLinearColor(0.35f, 0.3f, 0.2f), FLinearColor(0.05f, 0.16f, 0.09f), FLinearColor(0.3f, 0.3f, 0.32f) };
			Car->SetBodyColor(Colors[FMath::RandRange(0, 3)]);
			Car->GiveKey();
			Broken = Car;
			// Beside its nose, away from the road
			const FVector Aside = Missions->FindGround(Stop.Road.TransformPosition(FVector(190.0, 290.0, 0.0)));
			const FVector Look = Car->GetActorLocation();
			Stop.Customer->PutAt(Aside, static_cast<float>(Stop.Road.Rotator().Yaw - 90.0));
			Stop.Customer->Stay(&Look);
		}
	}
	else if (Broken->IsWrecked())
	{
		Missions->Fail(TEXT("The car is a total loss. The \"tock\" is gone, though."));
		return;
	}
	else if (!Broken->IsDriven())
	{
		SmokePause -= DeltaSeconds;
		ACrashEffects* Effects = SmokePause <= 0.f ? ACrashEffects::Get(Missions->GetWorld()) : nullptr;
		if (Effects)
		{
			SmokePause = FMath::FRandRange(0.12f, 0.3f);
			Effects->AddSmoke(Broken->GetActorTransform().TransformPosition(FVector(150.0, FMath::FRandRange(-40.0, 40.0), 35.0)), Broken->GetVelocity(), 0.25f);
		}
		if (!Broken->Electrics->IsAlarmOn())
		{
			// Left and right in turn: both at once is not built into a Goeppel
			Broken->Electrics->SetIndicator(FMath::Fmod(Missions->GetWorld()->GetTimeSeconds(), 1.6) < 0.8 ? -1 : 1);
		}
	}

	if (!bGreeted && Stop.Customer.IsValid() && (Stop.Customer->GetActorLocation() - Hasan->GetActorLocation()).Size() < 1100.0)
	{
		bGreeted = true;
		Missions->Talk.Start(TEXT("JobTowMeet"), TowMeetLines);
	}
	const bool bOnHook = Broken.IsValid() && Crane->GetLoad() == Broken.Get();
	if (bOnHook && !bHooked)
	{
		bHooked = true;
		DamageBefore = Broken->Damage->GetAmount();
		Say(TEXT("JobTowDrive"), TowDriveLines);
		SendAway(Stop);
		Stop.Customer = nullptr; // can no longer spoil it, and not come back either
		Stop.Walk = FVector(0.0, 0.0, -1.0e7);
	}

	const FVector Goal = AtYard(-560.0, -560.0);
	const bool bInTruck = Missions->GetHisCar() == Truck.Get();
	if (!bOnHook)
	{
		const bool bBack = Broken.IsValid() && (Broken->GetActorLocation() - Goal).Size2D() < TowGoalReach;
		if (bHooked && bBack)
		{
			const float More = Broken->Damage->GetAmount() - DamageBefore;
			Say(More < 0.06f ? TEXT("JobTowGood") : TEXT("JobTowBad"), More < 0.06f ? TArrayView<const FTalkLine>(TowGoodLines) : TArrayView<const FTalkLine>(TowBadLines));
			Finish(FMath::Max(2, 11 - FMath::RoundToInt32(30.f * More)), More < 0.06f ? TEXT("gross. The customer pays 480") : TEXT("gross. The new dents are taken off"));
			return;
		}
		const FVector There = Broken.IsValid() ? Broken->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight) : Stop.Road.GetLocation();
		if (!bInTruck && (Truck->GetActorLocation() - There).Size2D() > 1500.0)
		{
			Missions->SetGoal(TEXT("Take the tow car with the crane"), Truck->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
		}
		else if ((Truck->GetActorLocation() - There).Size2D() > 1500.0)
		{
			Missions->SetGoal(FString::Printf(TEXT("Drive to %s, whose car has broken down"), GetCustomerName(Stop)), There);
		}
		else
		{
			Missions->SetGoal(TEXT("Back up to the car, get out and hook it up at the crane"), There);
		}
		return;
	}
	if (!bInTruck && (Truck->GetActorLocation() - Goal).Size2D() > TowGoalReach)
	{
		Missions->SetGoal(TEXT("Get into the tow car"), Truck->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
	}
	else if ((Broken->GetActorLocation() - Goal).Size2D() > 0.8 * TowGoalReach)
	{
		Missions->SetGoal(TEXT("Bring the car to the garage. In one piece"), Goal);
	}
	else
	{
		Missions->SetGoal(TEXT("Get out and let the car down at the crane"), Broken->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
	}
}

// ---------------------------------------------------------------------------------------------
// Repairs
// ---------------------------------------------------------------------------------------------

void FRepairJob::CleanUp(bool bPassed)
{
	FGarageJob::CleanUp(bPassed);
	if (AHasanCar* Car = Client.Get())
	{
		if (!bPassed && Car->HasDriver())
		{
			Car->DropDriver();
		}
		if (!bPassed)
		{
			Car->Destroy();
		}
		else
		{
			Car->SetLifeSpan(60.f); // somebody fetches it
		}
	}
	Client = nullptr;
	Faults.Reset();
}

void FRepairJob::Begin()
{
	// Wherever his own car does not stand in the way
	FVector Place = AtYard(-560.0, -560.0);
	for (const FVector2D& Try : { FVector2D(-560.0, -560.0), FVector2D(-560.0, -150.0), FVector2D(100.0, -560.0) })
	{
		bool bFree = true;
		Place = AtYard(Try.X, Try.Y);
		for (TActorIterator<AHasanCar> It(Missions->GetWorld()); It; ++It)
		{
			if ((It->GetActorLocation() - Place).Size2D() < 430.0)
			{
				if (It->IsOwnedByHasan() || It->IsDriven() || It->Crane)
				{
					bFree = false;
				}
				else
				{
					It->Destroy();
				}
			}
		}
		if (bFree)
		{
			break;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHasanCar* Car = Missions->GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place + FVector(0.0, 0.0, 2.0 - HasanCarShape::GroundHeight), FRotator(0.0, GetYardYaw(), 0.0), Params);
	if (!Car)
	{
		Missions->Fail(TEXT("No customer today."));
		return;
	}
	Client = Car;
	Car->GiveKey();
	const FLinearColor Colors[] = { FLinearColor(0.42f, 0.24f, 0.03f), FLinearColor(0.03f, 0.13f, 0.2f), FLinearColor(0.22f, 0.03f, 0.05f), FLinearColor(0.12f, 0.14f, 0.13f) };
	Car->SetBodyColor(Colors[FMath::RandRange(0, 3)]);

	Faults.Reset();
	const int32 First = FMath::RandRange(0, 3);
	Faults.Add({ EFault::Tyre, First, 2 });
	if (FMath::RandBool())
	{
		Faults.Add({ EFault::Tyre, (First + FMath::RandRange(1, 3)) % 4, 2 });
		Faults.Add({ FMath::RandBool() ? EFault::Engine : EFault::Exhaust, 0, 2 });
	}
	else
	{
		Faults.Add({ EFault::Engine, 0, 2 });
		Faults.Add({ EFault::Exhaust, 0, 2 });
	}
	for (const FFault& Fault : Faults)
	{
		if (Fault.Kind == EFault::Tyre)
		{
			Car->SetFlatTyre(Fault.Wheel, true);
		}
	}
	WorksOn = -1;
	Torque = 0.f;
	Snapped = 0;
	bClicked = false;
	bWaitsForRelease = false;
	ClickAt = FMath::FRandRange(0.45f, 0.78f);
	if (!bButton)
	{
		bButton = true;
		FUsePlace Work;
		Work.Owner = Missions;
		Work.GetHint = [this](const AHasanCharacter& Hasan) { return GetHint(); };
		Work.Use = [this](AHasanCharacter& Hasan) { return FindFaultHere() >= 0; };
		Work.GetPart = [this]() { return WorksOn >= 0 ? Torque : -1.f; };
		UsePlaces::Add(Work);
	}
	Say(TEXT("JobRepairBegin"), RepairBeginLines);
}

FVector FRepairJob::GetFaultPlace(const FFault& Fault, bool bStand) const
{
	FVector Local;
	switch (Fault.Kind)
	{
	case EFault::Tyre:
	{
		const FVector& Mount = HasanCarShape::WheelMounts[Fault.Wheel];
		Local = FVector(Mount.X, FMath::Sign(Mount.Y) * (bStand ? 145.0 : 84.0), HasanCarShape::GroundHeight + (bStand ? 0.0 : HasanCarShape::WheelRadius));
		break;
	}
	case EFault::Engine:
		Local = bStand ? FVector(246.0, 0.0, HasanCarShape::GroundHeight) : FVector(165.0, 0.0, 20.0);
		break;
	default:
		Local = bStand ? FVector(-262.0, -46.0, HasanCarShape::GroundHeight) : FVector(-204.0, -46.0, -36.0);
		break;
	}
	return Client->GetActorTransform().TransformPosition(Local);
}

int32 FRepairJob::FindFaultHere() const
{
	const AHasanCharacter* Hasan = Missions->GetHasan();
	if (!Client.IsValid() || !Hasan || Missions->GetPhase() != EMissionPhase::Running || Hasan->IsFrozen())
	{
		return -1;
	}
	int32 Best = -1;
	double Nearest = RepairReach;
	for (int32 Index = 0; Index < Faults.Num(); ++Index)
	{
		const double Far = (GetFaultPlace(Faults[Index], true) - Hasan->GetActorLocation()).Size2D();
		if (Faults[Index].Bolts > 0 && Far < Nearest)
		{
			Nearest = Far;
			Best = Index;
		}
	}
	return Best;
}

FString FRepairJob::GetHint() const
{
	const int32 Here = FindFaultHere();
	if (Here < 0)
	{
		return FString();
	}
	if (WorksOn == Here)
	{
		return bClicked ? TEXT("CLICK! Let go!") : TEXT("Turn, turn ... until it clicks");
	}
	if (bWaitsForRelease)
	{
		return TEXT("Let go");
	}
	switch (Faults[Here].Kind)
	{
	case EFault::Tyre: return Faults[Here].Bolts > 1 ? TEXT("Hold E / D-pad right: put on the new wheel") : TEXT("Hold E / D-pad right: the last bolt");
	case EFault::Engine: return Faults[Here].Bolts > 1 ? TEXT("Hold E / D-pad right: change the hose that smokes") : TEXT("Hold E / D-pad right: tighten the clamp");
	default: return Faults[Here].Bolts > 1 ? TEXT("Hold E / D-pad right: push the exhaust back in") : TEXT("Hold E / D-pad right: tighten the clamp");
	}
}

void FRepairJob::Tighten(float DeltaSeconds)
{
	AHasanCharacter* Hasan = Missions->GetHasan();
	const int32 Here = FindFaultHere();
	const bool bHeld = Missions->IsUseHeld() && Hasan->GetController();
	if (!bHeld)
	{
		bWaitsForRelease = false;
	}
	UWorld* World = Missions->GetWorld();
	const auto Next = [this]()
	{
		WorksOn = -1;
		Torque = 0.f;
		bClicked = false;
		ClickAt = FMath::FRandRange(0.45f, 0.78f);
	};
	if (WorksOn >= 0 && (!bHeld || Here != WorksOn))
	{
		// ---- He lets go: tight, or still loose ----
		FFault& Fault = Faults[WorksOn];
		if (bClicked && !bHeld)
		{
			--Fault.Bolts;
			UHasanWeaponsComponent::PlayAt(World, EGunSound::Pump, GetFaultPlace(Fault, false), 0.4f);
			if (Fault.Bolts == 0 && Fault.Kind == EFault::Tyre)
			{
				Client->SetFlatTyre(Fault.Wheel, false);
			}
		}
		Next();
		return;
	}
	if (Here < 0 || !bHeld || bWaitsForRelease || Hasan->GetVelocity().Size2D() > 60.0)
	{
		return;
	}
	WorksOn = Here;
	const FVector Place = GetFaultPlace(Faults[Here], false);
	Hasan->WorkOn(Place);
	Torque += DeltaSeconds / TorqueLength;
	RatchetPause -= DeltaSeconds;
	if (RatchetPause <= 0.f && !bClicked)
	{
		RatchetPause = FMath::Lerp(0.16f, 0.4f, Torque);
		UHasanWeaponsComponent::PlayAt(World, EGunSound::Click, Place, 0.35f);
	}
	if (!bClicked && Torque >= ClickAt)
	{
		bClicked = true;
		UHasanWeaponsComponent::PlayAt(World, EGunSound::ToolHit, Place, 0.45f);
		AHasanCharacter::Rumble(World, 0.5f, 0.15f);
	}
	if (bClicked && Torque >= ClickAt + ClickRoom)
	{
		// ---- After tight comes off ----
		++Snapped;
		bWaitsForRelease = true;
		UHasanWeaponsComponent::PlayAt(World, EGunSound::HitMetal, Place, 0.8f);
		if (ACrashEffects* Effects = ACrashEffects::Get(World))
		{
			Effects->AddSparks(Place, (Hasan->GetActorLocation() - Place).GetSafeNormal(), FVector::ZeroVector, 6, 0.5f);
		}
		if (!Missions->Talk.IsBusy())
		{
			Say(TEXT("JobRepairSnap"), RepairSnapLines);
		}
		Next();
	}
}

void FRepairJob::Tick(float DeltaSeconds)
{
	if (!Client.IsValid() || Client->IsWrecked())
	{
		Missions->Fail(TEXT("The customer wanted it repaired. Not cremated."));
		return;
	}
	const AHasanCharacter* Hasan = Missions->GetHasan();
	if ((Hasan->GetActorLocation() - Client->GetActorLocation()).Size2D() > 4000.0 || Client->HasDriver())
	{
		Missions->Fail(Client->HasDriver() ? TEXT("A test drive comes after the repair.") : TEXT("Herr Bünzli has seen you leave. He sees everything."));
		return;
	}
	Tighten(DeltaSeconds);

	int32 Left = 0;
	const FFault* Nearest = nullptr;
	double Best = 1.0e9;
	for (const FFault& Fault : Faults)
	{
		if (Fault.Bolts <= 0)
		{
			continue;
		}
		++Left;
		const double Far = (GetFaultPlace(Fault, true) - Hasan->GetActorLocation()).Size2D();
		if (Far < Best)
		{
			Best = Far;
			Nearest = &Fault;
		}
		if (Fault.Kind == EFault::Engine)
		{
			SmokePause -= DeltaSeconds;
			ACrashEffects* Effects = SmokePause <= 0.f ? ACrashEffects::Get(Missions->GetWorld()) : nullptr;
			if (Effects)
			{
				SmokePause = 0.16f;
				Effects->AddSmoke(GetFaultPlace(Fault, false) + FVector(0.0, 0.0, 16.0), FVector::ZeroVector, 0.1f);
			}
		}
	}
	if (!Nearest)
	{
		Client->Electrics->Greet();
		Say(TEXT("JobRepairDone"), RepairDoneLines);
		Finish(FMath::Max(1, 9 - Snapped), Snapped == 0 ? TEXT("gross. The customer pays 740") : TEXT("gross. The bolts are taken off"));
		return;
	}
	Missions->SetGoal(FString::Printf(TEXT("Repair the car (%d of %d done)"), Faults.Num() - Left, Faults.Num()), GetFaultPlace(*Nearest, true));
}

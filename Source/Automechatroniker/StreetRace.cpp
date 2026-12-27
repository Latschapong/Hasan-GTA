// Grand Theft Automechatroniker

#include "StreetRace.h"
#include "CarPilot.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "ListMenu.h"
#include "MissionCast.h"
#include "PersonModels.h"
#include "Police.h"
#include "StreetPeople.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	constexpr double RaceHostNear = 9000.0;
	constexpr double RaceHostGone = 12000.0;
	/** His car has to stand somewhere around (cm) */
	constexpr double RaceCarNear = 6000.0;
	/** One has to come so near to a checkpoint */
	constexpr double RaceGate = 1400.0;
	/** Further away than this the ground may not be there: such a rival only drives on paper until he is near again */
	constexpr double RaceAway = 15000.0;
	constexpr double RaceBack = 12500.0;
	/** Seconds after the last rival, or without his car */
	constexpr float RacePatience = 30.f;

	struct FRaceRivalLook
	{
		const TCHAR* Name;
		int32 Kind;
		FLinearColor Paint;
		/** Top speed (cm/s) and how brave in the curves */
		double Fastest;
		double Hurry;
	};

	const FRaceRivalLook RaceRivals[] = {
		{ TEXT("Tanja Turbo"), PersonModels::Casual, FLinearColor(0.55f, 0.02f, 0.3f), 4000.0, 1.4 },
		{ TEXT("Reto Rallye"), PersonModels::Gym, FLinearColor(0.02f, 0.12f, 0.6f), 3700.0, 1.32 },
		{ TEXT("Leasing-Luca"), PersonModels::Office, FLinearColor(0.75f, 0.6f, 0.02f), 3500.0, 1.22 },
	};
	constexpr int32 NumRaceRivals = UE_ARRAY_COUNT(RaceRivals);

	const int32 RaceBets[] = { 50, 200, 1000 };
	constexpr int32 NumRaceBets = UE_ARRAY_COUNT(RaceBets);

	const TCHAR* const RacePlaceNames[] = { TEXT("1st"), TEXT("2nd"), TEXT("3rd"), TEXT("4th") };

	const FTalkLine RaceBetLines[] = {
		{ ESpeaker::Customer, TEXT("Money on the bonnet, elbows out of the window. No brakes, no crying, no dash cam.") },
		{ ESpeaker::Customer, TEXT("Tanja Turbo. I have never lost. Except my licence. Twice.") },
		{ ESpeaker::Customer, TEXT("The rules: there are none. But whoever hits my door pays my door.") },
	};
	const FTalkLine RaceWonLines[] = {
		{ ESpeaker::Hasan, TEXT("FIRST! And I had the air conditioning on!") },
		{ ESpeaker::Hasan, TEXT("That was a customer's oil in there. Mine would have been faster.") },
		{ ESpeaker::Hasan, TEXT("Three years of training. In the end it is only: right foot down.") },
	};
	const FTalkLine RaceLostLines[] = {
		{ ESpeaker::Hasan, TEXT("The tyres were cold. The driver was hungry. It was the wind.") },
		{ ESpeaker::Hasan, TEXT("I let them win. That is called customer service.") },
		{ ESpeaker::Hasan, TEXT("Somebody had a kebab in the footwell. Fine. It was me.") },
	};
	const FTalkLine RaceCarLostLines[] = {
		{ ESpeaker::Customer, TEXT("Papers, key, and take the little tree off the mirror. It stinks.") },
		{ ESpeaker::Hasan, TEXT("There is still half a pizza under the seat. That one is MINE.") },
	};
}

namespace
{
	/** Rolls out in a straight line, and then stands there. Brakes alone would drive it backwards */
	void BringToStop(AHasanCar& Car)
	{
		const bool bSlow = Car.GetSpeedKmh() < 10.f;
		Car.DriveTraffic(0.f, bSlow ? 0.f : 0.55f, 0.f, bSlow);
	}
}

/** Three rivals, one bet, and traffic. The bet is gone as soon as the race begins. */
class FStreetRace : public FMission
{
public:
	virtual const TCHAR* GetName() const override { return TEXT("StreetRace"); }
	virtual const TCHAR* GetTitle() const override { return TEXT("Street race"); }
	virtual int32 GetNumParts() const override { return 1; }
	virtual bool MayRepeat() const override { return true; }
	virtual const TCHAR* GetPassedHead() const override { return TEXT("FIRST!"); }

	virtual bool FindStart(UWorld& World, FVector& OutPlace) const override
	{
		const AStreetRace* Race = AStreetRace::FindNearest(&World);
		if (Race)
		{
			OutPlace = Race->GetActorTransform().TransformPosition(FVector(130.0, 0.0, 92.0));
		}
		return Race != nullptr;
	}

	virtual void Enter(int32 Part, bool bFresh) override
	{
		RemoveRivals();
		Place = AStreetRace::FindNearest(Missions->GetWorld());
		AHasanCharacter* Hasan = Missions->GetHasan();
		His = nullptr;
		if (!Place.IsValid() || !Hasan)
		{
			Missions->Fail(TEXT("Everybody has gone home."));
			return;
		}
		double Nearest = RaceCarNear;
		for (TActorIterator<AHasanCar> It(Missions->GetWorld()); It; ++It)
		{
			const double Far = (It->GetActorLocation() - Place->GetActorLocation()).Size2D();
			if (It->HasKey() && !It->IsWrecked() && !It->HasTrafficDriver() && Far < Nearest)
			{
				Nearest = Far;
				His = *It;
			}
		}
		if (!His.IsValid())
		{
			Missions->Fail(TEXT("Without a car this is only a jog. Come back with one."));
			return;
		}
		Missions->Talk.SetActor(ESpeaker::Customer, Place->GetHost());
		SayOne(TEXT("RaceBet"), RaceBetLines);
		Step = EStep::Bets;
		StepTime = 0.f;
		OpenList(*Hasan);
	}

	virtual void Tick(float DeltaSeconds) override
	{
		AHasanCharacter* Hasan = Missions->GetHasan();
		if (!Hasan || !Place.IsValid())
		{
			return;
		}
		StepTime += DeltaSeconds;
		if (Step == EStep::Bets)
		{
			ReadList(*Hasan);
			return;
		}
		if (Step == EStep::None)
		{
			return;
		}
		if (!His.IsValid() || His->IsWrecked())
		{
			Lose(TEXT("The car is scrap"));
			return;
		}
		if (Step == EStep::GetsIn)
		{
			His->Hold(0.3f);
			HoldRivals(DeltaSeconds);
			if (His->IsDrivenBy(Hasan) && His->IsSettled())
			{
				Step = EStep::Counts;
				StepTime = 0.f;
				LastCount = 4;
			}
			else if (StepTime > 2.f && !Hasan->GetCar())
			{
				His->EnterCar(Hasan);
			}
			return;
		}
		if (Step == EStep::Counts)
		{
			Count(DeltaSeconds);
			return;
		}
		Race(*Hasan, DeltaSeconds);
	}

	virtual void CleanUp(bool bPassed) override
	{
		CloseList();
		Step = EStep::None;
		// Those who are still there roll out, and disappear when nobody looks
		for (FRacer& Racer : Racers)
		{
			AHasanCar* Car = Racer.Car.Get();
			if (Car && !Racer.bAway && Place.IsValid() && (!Car->HasDriver() || Car->HasTrafficDriver()))
			{
				Place->SendHome(Car, Racer.Driver.Get());
				Racer = FRacer();
			}
		}
		RemoveRivals();
	}

private:
	enum class EStep : uint8
	{
		None,
		Bets,
		GetsIn,
		Counts,
		Races
	};

	struct FRacer
	{
		TWeakObjectPtr<AHasanCar> Car;
		TWeakObjectPtr<AMate> Driver;
		FCarPilot Pilot;
		/** Point of the route that he has passed, and centimetres until there */
		int32 Index = 0;
		double Along = 0.0;
		bool bAway = false;
		bool bFinished = false;
		float StuckTime = 0.f;
	};

	// ---- The bet ----

	void OpenList(AHasanCharacter& Hasan)
	{
		Menu = FListMenu();
		Menu.Title = Place->GetRaceName();
		Menu.Keys = TEXT("W S / D-pad: choose     E / A: yes     Backspace / B: leave");
		Menu.Purse = UHasanWalletComponent::ToText(Hasan.Wallet->GetCash());
		for (const int32 Each : RaceBets)
		{
			Menu.Rows.Add({ FString::Printf(TEXT("Bet %s"), *UHasanWalletComponent::ToText(Each)), FString::Printf(TEXT("win %s"), *UHasanWalletComponent::ToText(3 * Each)), Hasan.Wallet->GetCash() < Each ? EListLook::Red : EListLook::Normal });
		}
		Menu.Rows.Add({ TEXT("Bet the car"), TEXT("win hers"), EListLook::Normal });
		Describe();
		Hasan.Freeze(true);
		FListMenu::Show(Missions, &Menu);
		bList = true;
	}

	void Describe()
	{
		const int32 Metres = FMath::RoundToInt32(MeasureRoute() / 10000.0) * 100;
		Menu.Text = FString::Printf(TEXT("%d laps, about %d m, three rivals, normal traffic. "), Place->GetLaps(), Metres);
		if (Place->GetLaps() == 1)
		{
			Menu.Text = FString::Printf(TEXT("About %d m, three rivals, normal traffic. "), Metres);
		}
		Menu.Text += Menu.Row < NumRaceBets ? TEXT("Second place gets the bet back.")
			: His.IsValid() && His->IsOwnedByHasan() ? TEXT("First place: her car. Everything else: a long walk home.")
			: TEXT("It is not even his. She does not need to know that.");
	}

	double MeasureRoute()
	{
		if (Route.Num() == 0)
		{
			PlanRoute();
		}
		return Lengths.Num() > 0 ? Lengths.Last() : 0.0;
	}

	void CloseList()
	{
		if (!bList)
		{
			return;
		}
		bList = false;
		FListMenu::Show(nullptr, nullptr);
		if (AHasanCharacter* Hasan = Missions->GetHasan())
		{
			Hasan->Freeze(false);
		}
	}

	void ReadList(AHasanCharacter& Hasan)
	{
		const EListKey Key = StepTime > 0.3f ? FListMenu::ReadKeyOrLeave(Hasan) : EListKey::None;
		if (Key == EListKey::Up || Key == EListKey::Down)
		{
			Menu.Step(Key == EListKey::Up ? -1 : 1);
			Describe();
		}
		else if (Key == EListKey::Back)
		{
			CloseList();
			Missions->Leave();
		}
		else if (Key == EListKey::Ok)
		{
			bPinkSlip = Menu.Row >= NumRaceBets;
			Bet = bPinkSlip ? 0 : RaceBets[Menu.Row];
			if (Hasan.Wallet->GetCash() < Bet)
			{
				Menu.Said = TEXT("\"That is a very small pile. My cat has more.\"");
				return;
			}
			if (Route.Num() < 2)
			{
				Menu.Said = TEXT("\"The road is closed. Building site. Until 2031.\"");
				return;
			}
			CloseList();
			Hasan.Wallet->AddCash(-Bet);
			Step = EStep::None;
			Missions->FadeThrough([this]() { LineUp(); });
		}
	}

	// ---- The way ----

	void PlanRoute()
	{
		Route.Reset();
		Paces.Reset();
		Lengths.Reset();
		GateAlong.Reset();
		const APolice* Police = APolice::Find(Missions->GetWorld());
		if (!Police || !Place.IsValid())
		{
			return;
		}
		FVector From = Place->GetStart().GetLocation();
		FVector Way = Place->GetStart().GetUnitAxis(EAxis::X);
		for (int32 Lap = 0; Lap < Place->GetLaps(); ++Lap)
		{
			for (const FVector& Point : Place->GetCheckpoints())
			{
				TArray<FVector> Points;
				TArray<float> Fast;
				if (!Police->FindWay(From, Way, Point, Points, Fast) || Points.Num() < 2)
				{
					Route.Reset();
					return;
				}
				Fast.SetNum(Points.Num());
				for (int32 Index = 0; Index < Points.Num(); ++Index)
				{
					// Where two pieces meet there may be a point twice, or one behind the other
					if (Route.Num() > 0 && ((Points[Index] - Route.Last()).Size2D() < 60.0 || (Index < 3 && FVector::DotProduct(Points[Index] - Route.Last(), Way) < 0.0)))
					{
						continue;
					}
					Lengths.Add(Route.Num() > 0 ? Lengths.Last() + (Points[Index] - Route.Last()).Size2D() : 0.0);
					Route.Add(Points[Index]);
					Paces.Add(Fast[Index]);
				}
				From = Points.Last();
				Way = (Points.Last() - Points[Points.Num() - 2]).GetSafeNormal2D();
				GateAlong.Add(Lengths.Last());
			}
		}
	}

	/** Goes on from Index to the point that is nearest now. Does not jump over to the next lap */
	void Follow(const FVector& Here, int32& Index, double& Along) const
	{
		int32 Best = Index;
		for (int32 Next = Index; Next < Route.Num() && Lengths[Next] < Lengths[Index] + 6000.0; ++Next)
		{
			Best = (Route[Next] - Here).SizeSquared2D() < (Route[Best] - Here).SizeSquared2D() ? Next : Best;
		}
		Index = Best;
		Along = Lengths[Index];
		if (Index + 1 < Route.Num())
		{
			Along += FMath::Clamp(FVector::DotProduct(Here - Route[Index], (Route[Index + 1] - Route[Index]).GetSafeNormal2D()), -100.0, Lengths[Index + 1] - Lengths[Index]);
		}
	}

	// ---- The start ----

	FTransform GetGridPlace(int32 Number) const
	{
		// Two and two, one of them on the wrong side of the road
		const FTransform& Start = Place->GetStart();
		const FVector Local(-(Number / 2) * 640.0 - (Number % 2) * 120.0, -(Number % 2) * 380.0, 3.0 - HasanCarShape::GroundHeight);
		FTransform Spot(FRotator(0.0, Start.Rotator().Yaw, 0.0), Start.TransformPosition(Local));
		Spot.SetLocation(Missions->FindGround(Spot.GetLocation()) + FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight));
		return Spot;
	}

	void LineUp()
	{
		UWorld* World = Missions->GetWorld();
		AHasanCharacter* Hasan = Missions->GetHasan();
		if (!Place.IsValid() || !His.IsValid() || !Hasan)
		{
			return;
		}
		for (int32 Number = 0; Number <= NumRaceRivals; ++Number)
		{
			const FTransform Spot = GetGridPlace(Number);
			// Whoever stands there is asked to park somewhere else
			for (TActorIterator<AHasanCar> It(World); It; ++It)
			{
				if (*It != His.Get() && (It->GetActorLocation() - Spot.GetLocation()).Size2D() < 480.0 && !IsRival(*It) && !It->IsOwnedByHasan())
				{
					It->Destroy();
				}
			}
			if (Number == NumRaceRivals)
			{
				// He is the last one, that is more fun
				His->Park(Spot);
				const FVector Door = Spot.TransformPosition(FVector(-40.0, -190.0, 0.0));
				Missions->PutHasan(Missions->FindGround(Door), static_cast<float>(Spot.Rotator().Yaw + 90.0));
				continue;
			}
			const FRaceRivalLook& Look = RaceRivals[Number];
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AHasanCar* Car = World->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Spot.GetLocation(), Spot.Rotator(), Params);
			AMate* Driver = Car ? AMate::Make(World, Look.Kind, Spot.GetLocation(), static_cast<float>(Spot.Rotator().Yaw)) : nullptr;
			FRacer& Racer = Racers[Number];
			Racer = FRacer();
			Racer.Car = Car;
			Racer.Driver = Driver;
			if (Driver)
			{
				Car->SetBodyColor(Look.Paint);
				Driver->TakeWheel(Car);
				Car->SetTrafficDriver(true);
				Car->OnTrafficDriverOut = [Out = TWeakObjectPtr<AMate>(Driver)](AHasanCar&, AHasanCharacter&)
				{
					if (Out.IsValid())
					{
						Out->Destroy(); // runs home, and tells nobody what she was doing there
					}
				};
				Racer.Pilot.bReckless = true;
				TArray<FVector> Points = Route;
				TArray<float> Fast = Paces;
				Racer.Pilot.SetRoute(MoveTemp(Points), MoveTemp(Fast));
				Racer.Along = -(Number / 2) * 640.0;
			}
		}
		HisIndex = 0;
		HisAlong = 0.0;
		Gate = 0;
		NumFinished = 0;
		WithoutCar = 0.f;
		LateTime = 0.f;
		Step = EStep::GetsIn;
		StepTime = 1.7f;
		Missions->SetGoal(TEXT("Get in"), His->GetActorLocation());
	}

	bool IsRival(const AHasanCar* Car) const
	{
		for (const FRacer& Racer : Racers)
		{
			if (Racer.Car.Get() == Car)
			{
				return true;
			}
		}
		return false;
	}

	void HoldRivals(float DeltaSeconds)
	{
		for (FRacer& Racer : Racers)
		{
			if (Racer.Car.IsValid())
			{
				Racer.Car->DriveTraffic(0.f, 0.f, 0.f, true);
			}
		}
	}

	void Count(float DeltaSeconds)
	{
		const int32 Left = 3 - FMath::FloorToInt32(StepTime);
		if (Left > 0)
		{
			His->Hold(0.2f);
			HoldRivals(DeltaSeconds);
			if (Left < LastCount)
			{
				LastCount = Left;
				Missions->Shout(FString::Printf(TEXT("%d"), Left), 0.95f);
				UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Beep, His->GetActorLocation(), 1.f);
			}
			return;
		}
		Missions->Shout(TEXT("LOS!"), 1.2f);
		UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Pistol, Place->GetActorLocation(), 0.7f);
		Step = EStep::Races;
		StepTime = 0.f;
	}

	// ---- The race ----

	void Race(AHasanCharacter& Hasan, float DeltaSeconds)
	{
		if (!His->IsDrivenBy(&Hasan))
		{
			WithoutCar += DeltaSeconds;
			if (WithoutCar > RacePatience)
			{
				Lose(TEXT("On foot one does not win"));
				return;
			}
		}
		else
		{
			WithoutCar = 0.f;
		}
		const FVector Here = His->GetActorLocation();
		Follow(Here, HisIndex, HisAlong);

		int32 Rank = 1;
		for (int32 Number = 0; Number < NumRaceRivals; ++Number)
		{
			DriveRival(Racers[Number], RaceRivals[Number], DeltaSeconds);
			Rank += Racers[Number].bFinished || Racers[Number].Along > HisAlong ? 1 : 0;
		}
		LateTime = NumFinished == NumRaceRivals ? LateTime + DeltaSeconds : 0.f;
		if (LateTime > RacePatience)
		{
			Lose(TEXT("Everybody has gone home already"));
			return;
		}

		// ---- The next gate ----
		const TArray<FVector>& Gates = Place->GetCheckpoints();
		const FVector& Next = Gates[Gate % Gates.Num()];
		if ((Here - Next).Size2D() < RaceGate && FMath::Abs(Here.Z - Next.Z) < 1200.0)
		{
			// Whoever cuts across the grass is further than he looks
			while (HisIndex + 1 < Route.Num() && Lengths[HisIndex] < GateAlong[Gate] - RaceGate)
			{
				++HisIndex;
			}
			++Gate;
			UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Beep, Here, 0.8f);
			if (Gate >= GateAlong.Num())
			{
				Arrive(Hasan, NumFinished + 1);
				return;
			}
		}
		const FVector& Aim = Gates[Gate % Gates.Num()];
		FString Text = FString::Printf(TEXT("%s of %d     %d of %d"), RacePlaceNames[FMath::Clamp(Rank - 1, 0, 3)], NumRaceRivals + 1, Gate + 1, GateAlong.Num());
		if (WithoutCar > 0.f)
		{
			Text = FString::Printf(TEXT("Back into the car: %d"), FMath::CeilToInt32(RacePatience - WithoutCar));
		}
		Missions->SetGoal(Text, Aim);
	}

	void DriveRival(FRacer& Racer, const FRaceRivalLook& Look, float DeltaSeconds)
	{
		AHasanCar* Car = Racer.Car.Get();
		if (!Car || Racer.bFinished)
		{
			if (Car && !Racer.bAway)
			{
				BringToStop(*Car);
			}
			return;
		}
		// Nobody drives away from everybody, and nobody is left behind: that is no secret since 1997
		const double Ahead = (Racer.Along - HisAlong) / 10000.0;
		const double Band = FMath::Clamp(1.0 - 0.16 * Ahead, 0.78, 1.22);
		if (Racer.bAway)
		{
			Racer.Along += 0.72 * Look.Fastest * Band * DeltaSeconds;
			while (Racer.Index + 1 < Route.Num() && Lengths[Racer.Index + 1] < Racer.Along)
			{
				++Racer.Index;
			}
			ComeBack(Racer, *Car);
		}
		else if (Car->IsWrecked() || !Car->HasTrafficDriver())
		{
			return; // that one is out
		}
		else
		{
			Follow(Car->GetActorLocation(), Racer.Index, Racer.Along);
			Racer.Pilot.Next = FMath::Max(Racer.Pilot.Next, Racer.Index);
			Racer.Pilot.Follow(*Car, Look.Fastest * Band, Look.Hurry * FMath::Min(Band, 1.1), /*bStops*/ false, DeltaSeconds);
			Racer.StuckTime = Car->GetVelocity().Size() < 250.0 ? Racer.StuckTime + DeltaSeconds : 0.f;
			const double Far = (Car->GetActorLocation() - His->GetActorLocation()).Size2D();
			const bool bSeen = AStreetPeople::Get(Missions->GetWorld())->IsInView(Car->GetActorLocation());
			if (Far > RaceAway || (Racer.StuckTime > 6.f && Far > 4000.0 && !bSeen))
			{
				GoAway(Racer, *Car);
			}
		}
		if (Racer.Along > Lengths.Last() - 900.0)
		{
			Racer.bFinished = true;
			++NumFinished;
		}
	}

	/** From now on he is only a number */
	void GoAway(FRacer& Racer, AHasanCar& Car)
	{
		Racer.bAway = true;
		Racer.StuckTime = 0.f;
		Car.Park(Car.GetActorTransform());
		ShowRacer(Racer, Car, false);
	}

	void ComeBack(FRacer& Racer, AHasanCar& Car)
	{
		const FVector Point = Route[Racer.Index];
		const double Far = (Point - His->GetActorLocation()).Size2D();
		if (Far > RaceBack || Far < 4500.0 || Racer.Index + 1 >= Route.Num() || AStreetPeople::Get(Missions->GetWorld())->IsInView(Point + FVector(0.0, 0.0, 80.0)))
		{
			return;
		}
		for (TActorIterator<AHasanCar> It(Missions->GetWorld()); It; ++It)
		{
			if (*It != &Car && (It->GetActorLocation() - Point).Size2D() < 700.0)
			{
				return;
			}
		}
		FHitResult Floor;
		const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(RaceFloor), /*bTraceComplex*/ false);
		if (!Missions->GetWorld()->LineTraceSingleByChannel(Floor, Point + FVector(0.0, 0.0, 250.0), Point - FVector(0.0, 0.0, 300.0), ECC_Visibility, TraceParams))
		{
			return; // not loaded yet
		}
		const FVector Way = (Route[Racer.Index + 1] - Point).GetSafeNormal();
		Racer.bAway = false;
		Car.Park(FTransform(FRotator(0.0, Way.Rotation().Yaw, 0.0), Floor.ImpactPoint + FVector(0.0, 0.0, 4.0 - HasanCarShape::GroundHeight)));
		ShowRacer(Racer, Car, true);
		Car.Chassis->SetSimulatePhysics(true);
		Car.Chassis->SetPhysicsLinearVelocity(Way * FMath::Min(1600.0, static_cast<double>(Paces[Racer.Index])));
		Racer.Pilot.Next = Racer.Index;
	}

	static void ShowRacer(FRacer& Racer, AHasanCar& Car, bool bShow)
	{
		Car.SetActorHiddenInGame(!bShow);
		Car.SetActorEnableCollision(bShow);
		if (Racer.Driver.IsValid())
		{
			Racer.Driver->SetActorHiddenInGame(!bShow);
		}
	}

	// ---- The end ----

	void Arrive(AHasanCharacter& Hasan, int32 Rank)
	{
		const FString Took = FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt32(StepTime / 60.f), FMath::FloorToInt32(StepTime) % 60);
		if (Rank == 1)
		{
			if (bPinkSlip)
			{
				LeaveHerCar();
			}
			SayOne(TEXT("RaceWon"), RaceWonLines);
			Missions->Pass(3 * Bet + Bet, *(Took + (bPinkSlip ? TEXT("     Her car is yours. Edi pays for such things") : TEXT(""))));
			return;
		}
		if (Rank == 2 && !bPinkSlip)
		{
			Hasan.Wallet->AddCash(Bet);
			SayOne(TEXT("RaceLost"), RaceLostLines);
			Missions->Announce(TEXT("SECOND"), Place->GetRaceName(), Took + TEXT("     the bet comes back"));
			Missions->Leave();
			return;
		}
		Lose(*FString::Printf(TEXT("%s of %d in %s"), RacePlaceNames[FMath::Clamp(Rank - 1, 0, 3)], NumRaceRivals + 1, *Took));
	}

	void Lose(const TCHAR* Why)
	{
		const FString Title = Place->GetRaceName();
		const FString Text = FString(Why) + (bPinkSlip ? FString(TEXT("     The car is hers now")) : TEXT("     minus ") + UHasanWalletComponent::ToText(Bet));
		Step = EStep::None;
		if (!bPinkSlip || !His.IsValid())
		{
			SayOne(TEXT("RaceLost"), RaceLostLines);
			Missions->Announce(TEXT("LOST"), Title, Text);
			Missions->Leave();
			return;
		}
		// Out of the car, and it is gone
		Missions->FadeThrough([this, Title, Text]()
		{
			if (AHasanCar* Car = His.Get())
			{
				if (Car->HasDriver())
				{
					Car->DropDriver();
				}
				Car->Destroy();
			}
			Missions->Talk.Start(TEXT("RaceCarLost"), RaceCarLostLines);
			Missions->Announce(TEXT("LOST"), Title, Text);
			Missions->Leave();
		});
	}

	/** It stays where it is, with the key in it */
	void LeaveHerCar()
	{
		FRacer& Tanja = Racers[0];
		AHasanCar* Car = Tanja.Car.Get();
		if (!Car || Car->IsWrecked())
		{
			return;
		}
		if (Tanja.Driver.IsValid())
		{
			Tanja.Driver->Destroy();
		}
		if (Tanja.bAway)
		{
			ShowRacer(Tanja, *Car, true);
		}
		// Beside the finish line, a bit further on
		const FVector End = Route.Last();
		const FVector Way = (End - Route[Route.Num() - 2]).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Way);
		if ((Car->GetActorLocation() - His->GetActorLocation()).Size2D() > 6000.0)
		{
			const FVector Spot = Missions->FindGround(End + Way * 900.0 + Side * 130.0);
			Car->Park(FTransform(FRotator(0.0, Way.Rotation().Yaw, 0.0), Spot + FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight)));
		}
		Car->SetTrafficDriver(false);
		Car->GiveKey();
		Tanja.Car = nullptr;
	}

	void RemoveRivals()
	{
		for (FRacer& Racer : Racers)
		{
			AHasanCar* Car = Racer.Car.Get();
			if (Racer.Driver.IsValid())
			{
				Racer.Driver->Destroy();
			}
			if (Car && !Car->HasDriver())
			{
				Car->Destroy();
			}
			Racer = FRacer();
		}
	}

	void SayOne(const TCHAR* Name, TArrayView<const FTalkLine> Lines) const
	{
		const int32 Which = FMath::RandRange(0, static_cast<int32>(Lines.Num()) - 1);
		Missions->Talk.Start(*FString::Printf(TEXT("%s%d"), Name, Which + 1), MakeArrayView(&Lines[Which], 1));
	}

	TWeakObjectPtr<AStreetRace> Place;
	TWeakObjectPtr<AHasanCar> His;
	EStep Step = EStep::None;
	float StepTime = 0.f;
	int32 LastCount = 4;

	FListMenu Menu;
	bool bList = false;
	int32 Bet = 0;
	/** Car against car */
	bool bPinkSlip = false;

	/** All laps, one after the other */
	TArray<FVector> Route;
	TArray<float> Paces;
	TArray<double> Lengths;
	TArray<double> GateAlong;

	FRacer Racers[NumRaceRivals];
	int32 HisIndex = 0;
	double HisAlong = 0.0;
	int32 Gate = 0;
	int32 NumFinished = 0;
	float WithoutCar = 0.f;
	float LateTime = 0.f;
};

void StreetRaces::AddAll(TArray<TSharedRef<FMission>>& Missions)
{
	Missions.Add(MakeShared<FStreetRace>());
}

// ---------------------------------------------------------------------------------------------
// Where they meet
// ---------------------------------------------------------------------------------------------

AStreetRace::AStreetRace()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AStreetRace* AStreetRace::Put(UWorld* World, const FString& Name, const FVector& Ground, float Yaw, const FTransform& Start, const TArray<FVector>& NewCheckpoints, int32 NewLaps)
{
	AStreetRace* Race = World && NewCheckpoints.Num() > 0 ? World->SpawnActor<AStreetRace>(AStreetRace::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), FActorSpawnParameters()) : nullptr;
	if (Race)
	{
		Race->RaceName = Name;
		Race->StartPlace = Start;
		Race->Checkpoints = NewCheckpoints;
		Race->Laps = FMath::Max(1, NewLaps);
	}
	return Race;
}

AStreetRace* AStreetRace::FindNearest(const UWorld* World)
{
	const AStreetPeople* Street = AStreetPeople::Find(World);
	const FVector Hasan = Street ? Street->GetHasanPlace() : FVector::ZeroVector;
	AStreetRace* Best = nullptr;
	for (TActorIterator<AStreetRace> It(World); It; ++It)
	{
		if (!Best || FVector::DistSquared(It->GetActorLocation(), Hasan) < FVector::DistSquared(Best->GetActorLocation(), Hasan))
		{
			Best = *It;
		}
	}
	return Best;
}

void AStreetRace::SendHome(AHasanCar* Car, AMate* Driver)
{
	Leaving.Add(TPair<TWeakObjectPtr<AHasanCar>, TWeakObjectPtr<AMate>>(Car, Driver));
}

void AStreetRace::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AStreetPeople* Street = AStreetPeople::Get(GetWorld());
	const double Far = Street ? (Street->GetHasanPlace() - GetActorLocation()).Size() : RaceHostGone;
	if (!Host.IsValid())
	{
		FHitResult Floor;
		const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(RaceHostFloor), /*bTraceComplex*/ false);
		if (Far < RaceHostNear && GetWorld()->LineTraceSingleByChannel(Floor, GetActorLocation() + FVector(0.0, 0.0, 150.0), GetActorLocation() - FVector(0.0, 0.0, 150.0), ECC_Visibility, TraceParams))
		{
			Host = AMate::Make(GetWorld(), PersonModels::Manager, GetActorLocation(), static_cast<float>(GetActorRotation().Yaw));
		}
	}
	for (int32 Index = Leaving.Num() - 1; Index >= 0; --Index)
	{
		AHasanCar* Car = Leaving[Index].Key.Get();
		AMate* Driver = Leaving[Index].Value.Get();
		const bool bTaken = Car && (!Driver || !Car->HasTrafficDriver()); // somebody else wants it, or the driver is no more
		if (Car && !bTaken)
		{
			BringToStop(*Car);
		}
		if (!Car || bTaken || ((Car->GetActorLocation() - Street->GetHasanPlace()).Size2D() > 3500.0 && !Street->IsInView(Car->GetActorLocation())))
		{
			if (Driver)
			{
				Driver->Destroy();
			}
			if (Car && !bTaken)
			{
				Car->Destroy();
			}
			Leaving.RemoveAt(Index);
		}
	}
	if (Host.IsValid() && (Far > RaceHostGone || (!Host->IsUpright() && Far > 2500.0 && !Street->IsInView(Host->GetMiddle()))))
	{
		Host->Destroy();
		Host = nullptr;
	}
}

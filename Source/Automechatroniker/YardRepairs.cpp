// Grand Theft Automechatroniker

#include "YardRepairs.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "CarNitrous.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "JobBoard.h"
#include "Mission.h"
#include "PersonActing.h"
#include "Police.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	/** The parts from the shelf, and what they cost for a car that is all bent */
	constexpr float YardFirstFrancs = 20.f;
	constexpr float YardBodyFrancs = 340.f;
	constexpr float YardTyreFrancs = 25.f;
	constexpr double YardHoursOfWork = 2.0;

	const FTalkLine YardWheelLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("Come on. You were straight once. We were all straight once.") } },
		{ { ESpeaker::Hasan, TEXT("Where is my ten? There are forty tools here, and it is always the ten that is gone.") } },
		{ { ESpeaker::Hasan, TEXT("Herr Bünzli counts the screws. So I take the ones from his chair.") } } };
	const FTalkLine YardEngineLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("This hose does not belong here. This one does. Or the other way round.") } },
		{ { ESpeaker::Hasan, TEXT("If it rattles, louder music. First rule of the trade.") } },
		{ { ESpeaker::Hasan, TEXT("Somebody has repaired this with chewing gum. Was that me?") } } };
	const FTalkLine YardDoneLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("Like new. Two hours, one thumb.") } },
		{ { ESpeaker::Hasan, TEXT("And for customers this takes three weeks.") } },
		{ { ESpeaker::Hasan, TEXT("Finished. Nobody would say that this was ever a hedge trimmer.") } } };

	/** The bottle of laughing gas, from Kevin's cousin */
	const FTalkLine YardTankWheelLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("Tyres first. Whoever saves on tyres does not need a tank, he needs a coffin.") } } };
	const FTalkLine YardTankEngineLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("It says here: only for whipped cream. Well. The Göppel is going to be cream, then.") } } };
	const FTalkLine YardTankDoneLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("Not on the papers, not in the logbook, and Herr Bünzli thinks that it is a fire extinguisher.") } } };

	/** The next talk in turn, for the whole game */
	int32 YardTopic = 0;

	template <int32 Count, int32 Num>
	void YardSay(FSceneShot& Shot, const TCHAR* Voice, const FTalkLine (&Lines)[Count][Num])
	{
		Shot.Voice = FString::Printf(TEXT("%s%d"), Voice, YardTopic % Count + 1);
		Shot.Lines = TArray<FTalkLine>(Lines[YardTopic % Count], Num);
	}

	/** The car whose front he stands at, or null */
	AHasanCar* FindYardCar(const AJobBoard& Board, const AHasanCharacter& Hasan)
	{
		const AMissions* Missions = AMissions::Find(Board.GetWorld());
		if (!Missions || Missions->GetPhase() != EMissionPhase::Free || Missions->IsInScene() || Hasan.GetDownTime() >= 0.f || Hasan.IsFrozen())
		{
			return nullptr;
		}
		for (TActorIterator<AHasanCar> It(Board.GetWorld()); It; ++It)
		{
			const FVector There = It->GetActorTransform().InverseTransformPosition(Hasan.GetActorLocation());
			if (There.X < 40.0 || There.X > 330.0 || FMath::Abs(There.Y) > 190.0 || FMath::Abs(There.Z) > 200.0)
			{
				continue;
			}
			const FVector Yard = Board.GetYard().InverseTransformPosition(It->GetActorLocation());
			if (Yard.X > -900.0 && Yard.X < 1700.0 && Yard.Y > -1100.0 && Yard.Y < 700.0 && FMath::Abs(Yard.Z) < 300.0
				&& It->HasKey() && !It->IsWrecked() && !It->PoliceKit && !It->IsDriven() && !It->HasDriver() && !It->IsTowed() && FMath::Abs(It->GetSpeedKmh()) < 2.f)
			{
				return *It;
			}
		}
		return nullptr;
	}

	bool AreTheyComing(const UWorld* World)
	{
		const APolice* Police = APolice::Find(World);
		return Police && Police->GetStars() > 0;
	}

	/** Nothing to repair, but there is still room behind the back seat */
	bool CanFitTank(const AHasanCar& Car)
	{
		return Car.IsOwnedByHasan() && !Car.Nitrous->IsFitted() && YardRepairs::GetPrice(Car) == 0;
	}

	void RepairInYard(AJobBoard& Board, AHasanCar& Car, AHasanCharacter& Hasan)
	{
		AMissions* Missions = AMissions::Get(Board.GetWorld());
		const bool bTank = CanFitTank(Car);
		if (!Missions || !Hasan.Wallet->Pay(bTank ? UCarNitrousComponent::Price : YardRepairs::GetPrice(Car)))
		{
			return;
		}
		const TWeakObjectPtr<AMissions> Story(Missions);
		const TWeakObjectPtr<AHasanCar> Patient(&Car);
		// On the side where there is more room: away from the garage
		const FTransform Place(FRotator(0.0, Car.GetActorRotation().Yaw, 0.0), Missions->FindGround(Car.GetActorLocation()));
		const FVector Away = Place.InverseTransformVectorNoScale(Board.GetYard().TransformVectorNoScale(FVector(0.0, 1.0, 0.0)));
		const double Side = Away.Y < 0.0 ? -1.0 : 1.0;
		const float Yaw = static_cast<float>(Place.Rotator().Yaw);
		const auto At = [Place, Side](double X, double Y, double Z) { return Place.TransformPosition(FVector(X, Y * Side, Z)); };
		const auto MakeShot = [&At](const FVector& From, const FVector& To, const FVector& Look, float FieldOfView)
		{
			FSceneShot Shot;
			Shot.From = At(From.X, From.Y, From.Z);
			Shot.To = At(To.X, To.Y, To.Z);
			Shot.Look = Shot.LookTo = At(Look.X, Look.Y, Look.Z);
			Shot.FieldOfView = FieldOfView;
			Shot.Seconds = 3.f;
			return Shot;
		};
		/** The ratchet, every now and then */
		const auto Ratchet = [Story, Pause = 0.f](float Time) mutable
		{
			if (Time > Pause && Story.IsValid() && Story->GetHasan())
			{
				Pause = Time + FMath::FRandRange(0.18f, 0.5f);
				UHasanWeaponsComponent::PlayAt(Story->GetWorld(), EGunSound::Click, Story->GetHasan()->GetActorLocation(), 0.3f);
			}
		};

		FMissionScene Scene;
		Scene.Name = TEXT("YardRepair");
		Scene.Begin = [Story, At, Yaw, Side]()
		{
			if (Story.IsValid() && Story->GetHasan())
			{
				Story->PutHasan(At(HasanCarShape::WheelMounts[0].X, 145.0, 0.0), Yaw - 90.f * static_cast<float>(Side));
			}
		};
		FSceneShot Wheel = MakeShot(FVector(420.0, 330.0, 130.0), FVector(390.0, 350.0, 120.0), FVector(115.0, 115.0, 70.0), 44.f);
		Wheel.Run = Ratchet;
		Wheel.Begin = [Story]()
		{
			if (Story.IsValid() && Story->GetHasan())
			{
				Story->GetHasan()->ActOut(EPersonAct::Wrench);
			}
		};
		if (bTank)
		{
			YardSay(Wheel, TEXT("YardTankWheel"), YardTankWheelLines);
		}
		else
		{
			YardSay(Wheel, TEXT("YardWheel"), YardWheelLines);
		}
		Scene.Shots.Add(Wheel);

		FSceneShot Engine = MakeShot(FVector(330.0, 330.0, 165.0), FVector(350.0, 300.0, 170.0), FVector(200.0, 0.0, 100.0), 46.f);
		Engine.Run = Ratchet;
		Engine.Begin = [Story, At, Yaw]()
		{
			if (Story.IsValid() && Story->GetHasan())
			{
				Story->PutHasan(At(246.0, 0.0, 0.0), Yaw + 180.f);
				Story->GetHasan()->ActOut(EPersonAct::BendOver);
			}
		};
		if (bTank)
		{
			YardSay(Engine, TEXT("YardTankEngine"), YardTankEngineLines);
		}
		else
		{
			YardSay(Engine, TEXT("YardEngine"), YardEngineLines);
		}
		Scene.Shots.Add(Engine);

		FSceneShot Done = MakeShot(FVector(480.0, 380.0, 140.0), FVector(440.0, 420.0, 135.0), FVector(90.0, 40.0, 75.0), 50.f);
		Done.Begin = [Story, Patient, At, Yaw, Side, bTank]()
		{
			if (Patient.IsValid())
			{
				if (bTank)
				{
					Patient->Nitrous->Fit(true);
				}
				else
				{
					Patient->Repair();
				}
			}
			if (Story.IsValid() && Story->GetHasan())
			{
				UWorld* World = Story->GetWorld();
				GameClock::SetHour(World, FMath::Fmod(GameClock::GetHour(World) + YardHoursOfWork, 24.0));
				Story->GetHasan()->ActOut(EPersonAct::None);
				Story->PutHasan(At(170.0, 170.0, 0.0), Yaw - 120.f * static_cast<float>(Side));
				UHasanWeaponsComponent::PlayAt(World, EGunSound::HitMetal, At(150.0, 90.0, 60.0), 0.4f);
			}
		};
		if (bTank)
		{
			YardSay(Done, TEXT("YardTankDone"), YardTankDoneLines);
		}
		else
		{
			YardSay(Done, TEXT("YardDone"), YardDoneLines);
		}
		Scene.Shots.Add(Done);

		Scene.End = [Story, bTank]()
		{
			if (Story.IsValid() && Story->GetHasan())
			{
				Story->GetHasan()->ActOut(EPersonAct::None);
				if (bTank)
				{
					Story->GetHasan()->Weapons->Say(TEXT("Nitrous: hold Shift / A while driving"));
				}
			}
		};
		++YardTopic;
		Missions->PlayScene(MoveTemp(Scene));
	}
}

int32 YardRepairs::GetPrice(const AHasanCar& Car)
{
	const FCarFacts Facts = Car.GetFacts();
	if (Facts.Damage < 0.01f && Facts.FlatTyres == 0)
	{
		return 0;
	}
	return 5 * FMath::RoundToInt32((YardFirstFrancs + YardBodyFrancs * Facts.Damage + YardTyreFrancs * Facts.FlatTyres) / 5.f);
}

void YardRepairs::Open(AJobBoard* Board)
{
	if (!Board)
	{
		return;
	}
	const TWeakObjectPtr<AJobBoard> Self(Board);
	FUsePlace Work;
	Work.Owner = Board;
	Work.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		const AHasanCar* Car = Self.IsValid() ? FindYardCar(*Self, Hasan) : nullptr;
		const bool bTank = Car && CanFitTank(*Car);
		const int32 Price = bTank ? UCarNitrousComponent::Price : Car ? GetPrice(*Car) : 0;
		if (Price == 0)
		{
			return FString();
		}
		if (AreTheyComing(Self->GetWorld()))
		{
			return FString(TEXT("Not now: first get rid of the police"));
		}
		const FString Francs = UHasanWalletComponent::ToText(Price);
		return Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount() < Price ? FString::Printf(TEXT("The parts cost %s, and he does not have that"), *Francs)
			: bTank ? FString::Printf(TEXT("E / D-pad right: fit a nitrous tank (%s, two hours)"), *Francs)
			: FString::Printf(TEXT("E / D-pad right: repair it (parts: %s, two hours)"), *Francs);
	};
	Work.Use = [Self](AHasanCharacter& Hasan)
	{
		AHasanCar* Car = Self.IsValid() ? FindYardCar(*Self, Hasan) : nullptr;
		const int32 Price = !Car ? 0 : CanFitTank(*Car) ? UCarNitrousComponent::Price : GetPrice(*Car);
		if (Price == 0 || AreTheyComing(Self->GetWorld()) || Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount() < Price)
		{
			return false;
		}
		RepairInYard(*Self, *Car, Hasan);
		return true;
	};
	UsePlaces::Add(Work);
}

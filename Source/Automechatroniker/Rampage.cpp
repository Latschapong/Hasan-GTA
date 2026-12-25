// Grand Theft Automechatroniker

#include "Rampage.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWeapons.h"
#include "MissionCast.h"
#include "PersonModels.h"
#include "Police.h"
#include "Rowdy.h"
#include "StreetPeople.h"

#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	/** Kevin is only there while Hasan is not too far away (cm) */
	constexpr double RampageNear = 9000.0;
	constexpr double RampageGone = 12000.0;
	/** Where Hasan stands while Kevin explains it, seen from him */
	constexpr double RampageTalkPlace = 135.0;
	/** Whoever runs away from it has lost (cm) */
	constexpr double RampageEnd = 16000.0;
	/** Something to drink from Kevin after so many of them */
	constexpr int32 RampageDrink = 4;
	constexpr float RampageDrinkHealth = 30.f;

	struct FRampageIdea
	{
		const TCHAR* Name;
		const TCHAR* Title;
		/** Of UHasanWeaponsComponent */
		int32 Gun;
		int32 Goal;
		float Seconds;
		int32 AtOnce;
		int32 Kinds[2];
		/** How many of ten have a pistol */
		int32 Armed;
		TArrayView<const FTalkLine> Lines;
	};

	const FTalkLine MusclesLines[] = {
		{ ESpeaker::Kevin, TEXT("Brüetsch! See those steroid chickens? They call you \"the spare tyre\".") },
		{ ESpeaker::Hasan, TEXT("The spare tyre? WHICH spare tyre?") },
		{ ESpeaker::Kevin, TEXT("The one above your belt, bro. Here, the pump gun. The police are busy, I have reported a cow on the A3.") },
	};
	const FTalkLine AgentsLines[] = {
		{ ESpeaker::Kevin, TEXT("Estate agents. A whole nest of them. Two and a half rooms, 3800 francs, and the window is a photo.") },
		{ ESpeaker::Hasan, TEXT("Does it at least have a cellar?") },
		{ ESpeaker::Kevin, TEXT("THEY will soon need one. Here, the small one with the big appetite.") },
	};
	const FTalkLine ClubLines[] = {
		{ ESpeaker::Kevin, TEXT("My old football club. They threw me out because of three little fireworks.") },
		{ ESpeaker::Hasan, TEXT("You lit them in the bus, Kevin.") },
		{ ESpeaker::Kevin, TEXT("It was a HOME game! Take the wrench. Today we settle it like plumbers.") },
	};
	const FTalkLine RampageCheers[] = {
		{ ESpeaker::Kevin, TEXT("YES! That one still owed me twenty francs!") },
		{ ESpeaker::Kevin, TEXT("Beautiful! I'm filming, but only your good side! So from above!") },
		{ ESpeaker::Kevin, TEXT("My therapist will HATE this!") },
		{ ESpeaker::Kevin, TEXT("Heidi would be so proud! She also likes to kick!") },
		{ ESpeaker::Kevin, TEXT("Here, an energy drink! Only opened a little!") },
		{ ESpeaker::Kevin, TEXT("Not the shoes! Leave me the shoes, size 43!") },
	};
	const FTalkLine RampageGood[] = {
		{ ESpeaker::Kevin, TEXT("Brüetsch. I have something in my eye. It is an ear.") },
		{ ESpeaker::Kevin, TEXT("Better than the first of August. And nobody had to bring a sausage.") },
		{ ESpeaker::Kevin, TEXT("And THAT is why I may not go to parents' evenings any more. Super job.") },
	};

	const FRampageIdea RampageIdeas[] = {
		{ TEXT("RampageMuscles"), TEXT("Kevin: leg day"), 3, 15, 100.f, 6, { PersonModels::Gym, PersonModels::Gym }, 0, MusclesLines },
		{ TEXT("RampageAgents"), TEXT("Kevin: flat viewing"), 2, 16, 110.f, 5, { PersonModels::Office, PersonModels::Manager }, 5, AgentsLines },
		{ TEXT("RampageClub"), TEXT("Kevin: away match"), 9, 10, 120.f, 4, { PersonModels::Worker, PersonModels::Heavy }, 0, ClubLines },
	};
	static_assert(UE_ARRAY_COUNT(RampageIdeas) == static_cast<int32>(ERampage::Num));
}

/** One weapon, one clock, and so many people who come running. Can be done again and again. */
class FRampage : public FMission
{
public:
	explicit FRampage(ERampage InKind) : Kind(InKind), Idea(RampageIdeas[static_cast<int32>(InKind)]) {}

	virtual const TCHAR* GetName() const override { return Idea.Name; }
	virtual const TCHAR* GetTitle() const override { return Idea.Title; }
	virtual int32 GetNumParts() const override { return 1; }
	virtual bool MayRepeat() const override { return true; }
	virtual const TCHAR* GetPassedHead() const override { return TEXT("KEVIN IS PROUD"); }

	virtual bool FindStart(UWorld& World, FVector& OutPlace) const override
	{
		const ARampageSpot* Here = ARampageSpot::Find(&World, Kind);
		if (Here)
		{
			OutPlace = Here->GetActorTransform().TransformPosition(FVector(RampageTalkPlace, 0.0, 92.0));
		}
		return Here != nullptr;
	}

	virtual void Enter(int32 Part, bool bFresh) override
	{
		bFights = false;
		SendAway(true);
		Beaten = 0;
		TimeLeft = Idea.Seconds;
		SendPause = 0.f;
		Spot = ARampageSpot::Find(Missions->GetWorld(), Kind);
		AMate* Kevin = Spot.IsValid() ? Spot->NeedKevin() : nullptr;
		if (!Kevin)
		{
			Missions->Fail(TEXT("Kevin has gone home."));
			return;
		}
		if (APolice* Police = APolice::Get(Missions->GetWorld()))
		{
			Police->SetOnHoliday(true);
		}
		const FTransform Place = Spot->GetActorTransform();
		const float Yaw = static_cast<float>(Spot->GetActorRotation().Yaw);
		Missions->Talk.SetActor(ESpeaker::Kevin, Kevin);
		if (bTold)
		{
			// He knows the story already
			Missions->PutHasan(Place.TransformPosition(FVector(RampageTalkPlace + 60.0, 0.0, 0.0)), Yaw);
			Begin();
			return;
		}
		bTold = true;

		FMissionScene Scene;
		Scene.Name = Idea.Name;
		Scene.Begin = [this, Place, Yaw]() { Missions->PutHasan(Place.TransformPosition(FVector(RampageTalkPlace, 0.0, 0.0)), Yaw + 180.f); };
		FSceneShot& Both = Scene.Shots.AddDefaulted_GetRef();
		Both.From = Place.TransformPosition(FVector(75.0, -330.0, 150.0));
		Both.To = Place.TransformPosition(FVector(75.0, -270.0, 152.0));
		Both.Look = Both.LookTo = Place.TransformPosition(FVector(68.0, 0.0, 138.0));
		Both.FieldOfView = 48.f;
		Both.Lines.Append(Idea.Lines.GetData(), 2);
		FSceneShot& Close = Scene.Shots.AddDefaulted_GetRef();
		Close.From = Place.TransformPosition(FVector(190.0, 62.0, 168.0));
		Close.To = Place.TransformPosition(FVector(165.0, 56.0, 167.0));
		Close.Look = Close.LookTo = Place.TransformPosition(FVector(0.0, -4.0, 158.0));
		Close.FieldOfView = 40.f;
		Close.Lines.Append(Idea.Lines.GetData() + 2, 1);
		Scene.End = [this, Place, Yaw]()
		{
			Missions->PutHasan(Place.TransformPosition(FVector(RampageTalkPlace + 60.0, 0.0, 0.0)), Yaw);
			Begin();
		};
		Missions->PlayScene(MoveTemp(Scene));
	}

	virtual void Tick(float DeltaSeconds) override
	{
		AHasanCharacter* Hasan = Missions->GetHasan();
		if (!bFights || !Hasan || !Spot.IsValid())
		{
			return;
		}
		TimeLeft -= DeltaSeconds;
		Missions->SetClock(TimeLeft);
		Count(*Hasan);
		if (Beaten >= Idea.Goal)
		{
			Finish();
			return;
		}
		if (TimeLeft <= 0.f)
		{
			Missions->Fail(*FString::Printf(TEXT("Time is up: %d of %d. Kevin is not angry, only disappointed."), Beaten, Idea.Goal));
			End();
			return;
		}
		if ((Hasan->GetActorLocation() - Spot->GetActorLocation()).Size2D() > RampageEnd)
		{
			Missions->Fail(TEXT("Hasan has run away. From people who were running away from Kevin."));
			End();
			return;
		}
		SendPause -= DeltaSeconds;
		if (SendPause <= 0.f)
		{
			SendPause = 0.25f;
			SendNext();
		}
	}

	virtual void CleanUp(bool bPassed) override
	{
		End();
		bTold = false;
	}

private:
	void Begin()
	{
		bFights = true;
		if (AHasanCharacter* Hasan = Missions->GetHasan())
		{
			Hasan->Weapons->Lend(Idea.Gun);
			Hasan->Health->Restore(100.f, 100.f * Hasan->Health->GetVest());
		}
		ShowGoal();
	}

	void ShowGoal() const
	{
		Missions->SetGoal(FString::Printf(TEXT("Kevin's list: %d of %d"), Beaten, Idea.Goal));
	}

	void Count(AHasanCharacter& Hasan)
	{
		for (int32 Index = Foes.Num() - 1; Index >= 0; --Index)
		{
			ARowdy* Foe = Foes[Index].Get();
			if (!Foe)
			{
				Foes.RemoveAt(Index);
				continue;
			}
			if (Foe->IsBeaten())
			{
				Foes.RemoveAt(Index);
				++Beaten;
				ShowGoal();
				if (Beaten % RampageDrink == 0 && Beaten < Idea.Goal)
				{
					Hasan.Health->Restore(FMath::Min(100.f, 100.f * Hasan.Health->GetPart() + RampageDrinkHealth), 100.f * Hasan.Health->GetVest());
					Cheer(TEXT("RampageCheer"), RampageCheers);
				}
				continue;
			}
			if (Foe->IsLost() && !AStreetPeople::Get(Missions->GetWorld())->IsInView(Foe->GetActorLocation()))
			{
				Foe->Destroy();
				Foes.RemoveAt(Index);
			}
		}
	}

	void SendNext()
	{
		const AStreetPeople* Street = AStreetPeople::Get(Missions->GetWorld());
		FVector Ground;
		float Yaw = 0.f;
		if (Foes.Num() >= FMath::Min(Idea.AtOnce, Idea.Goal - Beaten) || !Street->FindSpot(900.0, 3800.0, Ground, Yaw))
		{
			return;
		}
		const int32 Gun = FMath::RandRange(0, 9) < Idea.Armed ? 1 : 0;
		if (ARowdy* Foe = ARowdy::Send(Missions->GetWorld(), Ground, Idea.Kinds[FMath::RandRange(0, 1)], Gun))
		{
			Foes.Add(Foe);
		}
	}

	void Cheer(const TCHAR* Name, TArrayView<const FTalkLine> Lines) const
	{
		const int32 Which = FMath::RandRange(0, static_cast<int32>(Lines.Num()) - 1);
		Missions->Talk.Start(*FString::Printf(TEXT("%s%d"), Name, Which + 1), MakeArrayView(&Lines[Which], 1));
	}

	void Finish()
	{
		// The first time he pays with money that nobody should ask about
		const FString Record = FString(Idea.Name) + TEXT("Seconds");
		const int32 Best = Missions->GetDecision(Record);
		const int32 Needed = FMath::Max(1, FMath::RoundToInt32(Idea.Seconds - TimeLeft));
		const bool bRecord = Best == 0 || Needed < Best;
		if (bRecord)
		{
			Missions->Decide(Record, Needed);
		}
		const int32 Francs = Best == 0 ? 250 : bRecord ? 80 : 30;
		const FString Extra = FString::Printf(TEXT("%d in %d seconds%s"), Idea.Goal, Needed, bRecord && Best > 0 ? TEXT(", a new record") : TEXT(""));
		Missions->Pass(Francs, *Extra);
		Cheer(TEXT("RampageGood"), RampageGood);
	}

	void SendAway(bool bAtOnce)
	{
		for (const TWeakObjectPtr<ARowdy>& Foe : Foes)
		{
			if (Foe.IsValid())
			{
				if (bAtOnce)
				{
					Foe->Destroy();
				}
				else
				{
					Foe->CalmDown();
				}
			}
		}
		Foes.Reset();
	}

	void End()
	{
		bFights = false;
		SendAway(false);
		if (AHasanCharacter* Hasan = Missions->GetHasan())
		{
			Hasan->Weapons->EndLending();
		}
		if (APolice* Police = APolice::Find(Missions->GetWorld()))
		{
			Police->SetOnHoliday(false);
		}
	}

	ERampage Kind;
	const FRampageIdea& Idea;
	TWeakObjectPtr<ARampageSpot> Spot;
	TArray<TWeakObjectPtr<ARowdy>> Foes;
	int32 Beaten = 0;
	float TimeLeft = 0.f;
	float SendPause = 0.f;
	bool bFights = false;
	/** Has heard the story: not again when it goes wrong */
	bool bTold = false;
};

void Rampages::AddAll(TArray<TSharedRef<FMission>>& Missions)
{
	for (int32 Index = 0; Index < static_cast<int32>(ERampage::Num); ++Index)
	{
		Missions.Add(MakeShared<FRampage>(static_cast<ERampage>(Index)));
	}
}

// ---------------------------------------------------------------------------------------------
// Where Kevin stands
// ---------------------------------------------------------------------------------------------

ARampageSpot::ARampageSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ARampageSpot* ARampageSpot::Put(UWorld* World, ERampage NewKind, const FVector& Ground, float Yaw)
{
	ARampageSpot* Spot = World ? World->SpawnActor<ARampageSpot>(ARampageSpot::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), FActorSpawnParameters()) : nullptr;
	if (Spot)
	{
		Spot->Kind = NewKind;
	}
	return Spot;
}

ARampageSpot* ARampageSpot::Find(const UWorld* World, ERampage OfKind)
{
	const AStreetPeople* Street = AStreetPeople::Find(World);
	const FVector Hasan = Street ? Street->GetHasanPlace() : FVector::ZeroVector;
	ARampageSpot* Best = nullptr;
	for (TActorIterator<ARampageSpot> It(World); It; ++It)
	{
		if (It->Kind == OfKind && (!Best || FVector::DistSquared(It->GetActorLocation(), Hasan) < FVector::DistSquared(Best->GetActorLocation(), Hasan)))
		{
			Best = *It;
		}
	}
	return Best;
}

AMate* ARampageSpot::NeedKevin()
{
	for (TActorIterator<ARampageSpot> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Kevin.IsValid())
		{
			It->Kevin->Destroy();
			It->Kevin = nullptr;
		}
	}
	if (!Kevin.IsValid() || !Kevin->IsUpright())
	{
		if (Kevin.IsValid())
		{
			Kevin->Destroy();
		}
		Kevin = AMate::Make(GetWorld(), PersonModels::Kevin, GetActorLocation(), static_cast<float>(GetActorRotation().Yaw));
	}
	else
	{
		Kevin->PutAt(GetActorLocation(), static_cast<float>(GetActorRotation().Yaw));
	}
	return Kevin.Get();
}

void ARampageSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AMissions* Missions = AMissions::Get(GetWorld());
	const AHasanCharacter* Hasan = Missions ? Missions->GetHasan() : nullptr;
	if (!Hasan || Missions->GetPhase() != EMissionPhase::Free)
	{
		return;
	}
	const double Far = (AStreetPeople::Get(GetWorld())->GetHasanPlace() - GetActorLocation()).Size();
	if (!Kevin.IsValid())
	{
		if (Far > RampageNear)
		{
			return;
		}
		// Not before the ground is there
		const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(RampageFloor), /*bTraceComplex*/ false);
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, GetActorLocation() + FVector(0.0, 0.0, 150.0), GetActorLocation() - FVector(0.0, 0.0, 150.0), ECC_Visibility, TraceParams))
		{
			return;
		}
		// There is only one of him. He may wait at another place, and walk over here while nobody looks
		for (TActorIterator<AMate> It(GetWorld()); It; ++It)
		{
			if (!It->IsKevin())
			{
				continue;
			}
			bool bComes = false;
			for (TActorIterator<ARampageSpot> Other(GetWorld()); Other; ++Other)
			{
				const double OtherFar = (AStreetPeople::Get(GetWorld())->GetHasanPlace() - Other->GetActorLocation()).Size();
				bComes = bComes || (Other->Kevin.Get() == *It && OtherFar > Far + 500.0 && OtherFar > 2000.0 && !AStreetPeople::Get(GetWorld())->IsInView(It->GetMiddle()));
			}
			if (!bComes)
			{
				return;
			}
			break;
		}
		NeedKevin(); // takes him away from there
		return;
	}
	const FVector Him = Kevin->GetMiddle();
	if (Far > RampageGone || ((!Kevin->IsUpright() || (Him - GetActorLocation()).Size2D() > 600.0) && Far > 2500.0 && !AStreetPeople::Get(GetWorld())->IsInView(Him)))
	{
		Kevin->Destroy();
		Kevin = nullptr;
		return;
	}
	LookPause -= DeltaSeconds;
	if (LookPause <= 0.f)
	{
		LookPause = FMath::FRandRange(1.5f, 4.f);
		if (Far < 1500.0)
		{
			Kevin->LookTo(Hasan->GetActorLocation() + FVector(0.0, 0.0, 60.0), 2.f);
		}
	}
}

// Grand Theft Automechatroniker

#include "StreetEvents.h"
#include "AutoModel.h"
#include "Automechatroniker.h"
#include "Brawler.h"
#include "HasanCharacter.h"
#include "HasanDrunk.h"
#include "HasanSkills.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Pickpocket.h"
#include "Police.h"
#include "StreetPeople.h"
#include "StreetProp.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

#include "ModelData/BarBoard.inl"
#include "ModelData/BarTable.inl"
#include "ModelData/HandBag.inl"

namespace
{
	/** Further away than this nobody remembers it (cm) */
	constexpr double EventForgets = 9000.0;

	/** Off until all four are tested: then nothing happens by itself, only with auto.Event */
	TAutoConsoleVariable<int32> EventsByThemselves(TEXT("auto.EventsByThemselves"), 0, TEXT("1 = things happen on the street by themselves"));

	FAutoConsoleCommandWithWorldAndArgs EventCommand(TEXT("auto.Event"), TEXT("Something happens near Hasan: auto.Event bag, fight, car or hitch"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Which = Args.Num() > 0 ? Args[0] : FString(TEXT("bag"));
			AStreetEvents* Events = AStreetEvents::Get(World);
			const bool bBegun = Events && Events->Start(Which == TEXT("fight") ? EStreetEvent::BarFight : Which == TEXT("car") ? EStreetEvent::Breakdown : Which == TEXT("hitch") ? EStreetEvent::Hitchhiker : EStreetEvent::Bag);
			UE_LOG(LogAuto, Log, TEXT("Event %s: %s"), *Which, bBegun ? TEXT("begins") : TEXT("no place for it here"));
		}));
}

// ---------------------------------------------------------------------------------------------
// The bag
// ---------------------------------------------------------------------------------------------

/** APickpocket does the running, and AStreetLife the giving back. */
class FBagEvent : public FStreetEvent
{
public:
	explicit FBagEvent(AStreetEvents& InEvents) : FStreetEvent(InEvents) {}

	virtual bool Begin(const FTransform& Ground) override
	{
		static const int32 Kinds[] = { PersonModels::Grandma, PersonModels::Manager, PersonModels::Grandma };
		AStreetPeople* Street = Events.GetStreet();
		Place = Ground.GetLocation();
		ACitizen* Owner = Street->Make(Place, static_cast<float>(Ground.Rotator().Yaw), Kinds[FMath::RandRange(0, 2)], FMath::RandRange(0, 2), static_cast<int32>(ETemper::Nosy), 0);
		if (!Owner)
		{
			return false;
		}
		Owner->Occupy(Ground.TransformPosition(FVector(400.0, 260.0, 150.0)), EPersonAct::Scold, 240.f);
		Owner->SetPurse(20 * FMath::RandRange(6, 24), Owner);
		Victim = Owner;
		Along = Ground.GetRotation().GetForwardVector();
		Bag = AStreetProp::Put(Events.GetWorld(), AutoData_HandBag::Model, Ground);
		return Bag.IsValid();
	}

	virtual void Tick(float DeltaSeconds) override
	{
		Time += DeltaSeconds;
		ACitizen* Owner = Victim.Get();
		const FVector Him = Events.GetStreet()->GetHasanPlace();
		switch (Step)
		{
		case EStep::Waits:
			if (!Owner || !Owner->IsOccupied())
			{
				bOver = true;
				return;
			}
			Carry(*Owner);
			if ((Him - Owner->GetActorLocation()).Size() < 2300.0)
			{
				// From behind, and from not too far away
				const FVector Behind = Events.GetStory()->FindGround(Owner->GetActorLocation() - Owner->GetActorForwardVector() * 1100.0);
				Thief = APickpocket::Send(Events.GetWorld(), Behind, Owner);
				Step = EStep::Sneaks;
				Time = 0.f;
			}
			return;
		case EStep::Sneaks:
			if (Thief.IsValid() && Thief->HasLoot())
			{
				Step = EStep::Runs;
				Time = 0.f;
				Events.GetHasan()->Weapons->Say(TEXT("\"Mini TÄSCHE!\" Somebody runs away with a handbag"));
				return;
			}
			if (Owner)
			{
				Carry(*Owner);
			}
			bOver = !Thief.IsValid() || !Thief->IsBusy() || !Owner;
			return;
		case EStep::Runs:
			if (!Thief.IsValid())
			{
				bOver = true;
				return;
			}
			if (Thief->HasLoot())
			{
				Carry(*Thief);
				return;
			}
			// Whoever lets go of the money lets go of the bag, too
			Bag->MoveTo(FTransform(FRotator(82.0, Thief->GetActorRotation().Yaw + 40.0, 0.0), Events.GetStory()->FindGround(Thief->GetMiddle() + Thief->GetActorForwardVector() * 40.0) + FVector(0.0, 0.0, 7.0)));
			Step = EStep::Lies;
			Time = 0.f;
			return;
		case EStep::Lies:
			if (Bag.IsValid() && (Him - Bag->GetActorLocation()).Size2D() < 130.0 && Time > 0.6f)
			{
				Bag->Destroy();
			}
			bOver = !Bag.IsValid() || Time > 90.f;
			return;
		}
	}

	virtual void End() override
	{
		if (Bag.IsValid())
		{
			Bag->Destroy();
		}
	}

	virtual FVector GetPlace() const override { return Step == EStep::Runs && Thief.IsValid() ? Thief->GetActorLocation() : Place; }

private:
	enum class EStep : uint8
	{
		Waits,
		Sneaks,
		Runs,
		Lies
	};

	void Carry(const ACitizen& Who) const
	{
		if (Bag.IsValid())
		{
			const FTransform Hand = Who.Body->GetRightHand();
			Bag->MoveTo(FTransform(FRotator(0.0, Who.GetActorRotation().Yaw + 90.0, 0.0), Hand.GetLocation() + FVector(0.0, 0.0, -2.0)));
		}
	}

	EStep Step = EStep::Waits;
	float Time = 0.f;
	FVector Place = FVector::ZeroVector;
	FVector Along = FVector::ForwardVector;
	TWeakObjectPtr<ACitizen> Victim;
	TWeakObjectPtr<APickpocket> Thief;
	TWeakObjectPtr<AStreetProp> Bag;
};

// ---------------------------------------------------------------------------------------------
// The fight outside the bar
// ---------------------------------------------------------------------------------------------

namespace
{
	constexpr int32 BarBet = 20;
	constexpr double BarReach = 420.0;

	const FTalkLine BarCalmLines[] = {
		{ ESpeaker::Hasan, TEXT("Gentlemen. GENTLEMEN. What is it about?") },
		{ ESpeaker::Stranger, TEXT("He puts ketchup on Älplermagronen!") },
		{ ESpeaker::Hasan, TEXT("...I hold your jacket.") } };
	const FTalkLine BarCalmGoodLines[] = {
		{ ESpeaker::Hasan, TEXT("Look at me. I weigh 110 kilos and I am between you. Do the maths.") },
		{ ESpeaker::Stranger, TEXT("...He is right. Sorry, Urs. Come, we drink one. You too, big one!") } };
	const FTalkLine BarCalmBadLines[] = {
		{ ESpeaker::Hasan, TEXT("Peace, my friends. Violence is never the...") },
		{ ESpeaker::Stranger, TEXT("Who asked the FATTY?!") } };
	const FTalkLine BarProvokeLines[] = {
		{ ESpeaker::Hasan, TEXT("Did you hear what he said about your mother's fondue?") },
		{ ESpeaker::Stranger, TEXT("ABOUT THE FONDUE?!") } };
	const FTalkLine BarWonLines[] = { { ESpeaker::Hasan, TEXT("And THAT is why I never invest in shares.") } };
	const FTalkLine BarLostLines[] = { { ESpeaker::Hasan, TEXT("Twenty francs. Stand UP, you investment!") } };

	const TCHAR* const BarWatcherLines[] = { TEXT("Uf d Nase, Urs!"), TEXT("Ich film das. Für d Verwaltig."), TEXT("Händ Sie e Bewilligung für das?"), TEXT("Früener isch me für das is Militär."), TEXT("Nöd uf de Tisch! DE TISCH!") };
}

class FBarFightEvent : public FStreetEvent
{
public:
	explicit FBarFightEvent(AStreetEvents& InEvents) : FStreetEvent(InEvents) {}

	virtual bool Begin(const FTransform& Ground) override
	{
		UWorld* World = Events.GetWorld();
		Place = Ground;
		const float Yaw = static_cast<float>(Ground.Rotator().Yaw);
		const FVector Middle = Ground.GetLocation();
		Props.Add(AStreetProp::Put(World, AutoData_BarTable::Model, FTransform(FRotator(0.0, Yaw, 0.0), Ground.TransformPosition(FVector(-190.0, 40.0, 0.0))), FVector(24.0, 24.0, 55.0)));
		Props.Add(AStreetProp::Put(World, AutoData_BarBoard::Model, FTransform(FRotator(0.0, Yaw + 180.0, 0.0), Ground.TransformPosition(FVector(-330.0, -30.0, 0.0))), FVector(20.0, 29.0, 46.0)));
		// A large one and one with ideas
		bBigFirst = FMath::RandBool();
		Fighters[0] = ABrawler::Send(World, Ground.TransformPosition(FVector(-70.0, 0.0, 0.0)), Yaw, PersonModels::Heavy, FMath::RandRange(0, 2), 1.25f);
		Fighters[1] = ABrawler::Send(World, Ground.TransformPosition(FVector(70.0, 0.0, 0.0)), Yaw + 180.f, PersonModels::Casual, FMath::RandRange(0, 2), 0.95f);
		if (!Fighters[0].IsValid() || !Fighters[1].IsValid())
		{
			return false;
		}
		Fighters[0]->Brawl(Fighters[1].Get());
		Fighters[1]->Brawl(Fighters[0].Get());
		for (int32 Index = 0; Index < 3; ++Index)
		{
			static const FVector Around[] = { FVector(60.0, 270.0, 0.0), FVector(310.0, 60.0, 0.0), FVector(-120.0, -250.0, 0.0) };
			ACitizen* Somebody = Events.GetStreet()->Make(Events.GetStory()->FindGround(Ground.TransformPosition(Around[Index])), Yaw, FMath::RandRange(0, PersonModels::Num - 1), FMath::RandRange(0, 2), static_cast<int32>(ETemper::Nosy), 0);
			if (Somebody)
			{
				Somebody->SetActorRotation(FRotator(0.0, (Middle - Somebody->GetActorLocation()).Rotation().Yaw, 0.0));
				Somebody->Occupy(Middle + FVector(0.0, 0.0, 130.0), Index == 1 ? EPersonAct::Scold : EPersonAct::None, 300.f);
				Watchers.Add(Somebody);
			}
		}
		return true;
	}

	virtual void Tick(float DeltaSeconds) override
	{
		Time += DeltaSeconds;
		AStreetPeople* Street = Events.GetStreet();
		if (bDone)
		{
			bOver = Time > 25.f && !Street->IsInView(Place.GetLocation());
			return;
		}
		ABrawler* Big = Fighters[0].Get();
		ABrawler* Small = Fighters[1].Get();
		if (!Big || !Small)
		{
			Settle(-1);
			return;
		}
		// The first two minutes happen without him: they hold back until somebody watches
		const double Far = (Street->GetHasanPlace() - Place.GetLocation()).Size();
		if (Far > 3500.0)
		{
			return;
		}
		LinePause -= DeltaSeconds;
		if (LinePause <= 0.f && Watchers.Num() > 0 && Street->MaySpeak() && Far < 1500.0)
		{
			LinePause = FMath::FRandRange(4.f, 8.f);
			ACitizen* Somebody = Watchers[FMath::RandRange(0, static_cast<int32>(Watchers.Num()) - 1)].Get();
			if (Somebody && Somebody->IsOccupied())
			{
				Somebody->Say(BarWatcherLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(BarWatcherLines)) - 1)]);
				Street->NoteSpeech(2.f);
			}
		}
		if (bWasHasan)
		{
			return;
		}
		if (Big->WasDisturbed() || Small->WasDisturbed())
		{
			// Somebody has shot, or Hasan has hit one of them: that one has a new problem now, and the other one has none
			for (const TWeakObjectPtr<ABrawler>& Each : Fighters)
			{
				Each->Stop(false);
			}
			Settle(-1);
			return;
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			if (!Fighters[Index]->IsBeaten())
			{
				continue;
			}
			ABrawler* Winner = Fighters[1 - Index].Get();
			ABrawler* Loser = Fighters[Index].Get();
			if (bProvoked && !bDrawn && Loser->IsUpright())
			{
				bDrawn = true; // that was one sentence too much
				Loser->DrawOn(Winner);
				return;
			}
			if (bDrawn && Loser->IsBrawling() && !Winner->IsDead())
			{
				return;
			}
			Loser->Stop(!bDrawn);
			Winner->Stop(!bDrawn);
			if (Winner->IsUpright())
			{
				Winner->Say(TEXT("Gwunne! Wer zahlt?"), 3.f);
			}
			Settle(1 - Index);
			return;
		}
	}

	virtual FString GetHint(const AHasanCharacter& Hasan) const override
	{
		const bool bHere = !bDone && !bProvoked && !bWasHasan && (Hasan.GetActorLocation() - Place.GetLocation()).Size() < BarReach && Fighters[0].IsValid() && Fighters[0]->IsBrawling();
		return bHere ? FString(TEXT("E / D-pad right: have an opinion")) : FString();
	}

	virtual bool Use(AHasanCharacter& Hasan) override
	{
		if (GetHint(Hasan).IsEmpty())
		{
			return false;
		}
		TArray<FListRow> Rows;
		Rows.Add({ TEXT("Step between them") });
		Rows.Add({ TEXT("Bet on the big one"), BetOn == 0 ? TEXT("done") : TEXT("CHF 20 : 30"), BetOn >= 0 ? EListLook::Grey : Hasan.Wallet->GetCash() < BarBet ? EListLook::Red : EListLook::Normal });
		Rows.Add({ TEXT("Bet on the other one"), BetOn == 1 ? TEXT("done") : TEXT("CHF 20 : 60"), BetOn >= 0 ? EListLook::Grey : Hasan.Wallet->GetCash() < BarBet ? EListLook::Red : EListLook::Normal });
		Rows.Add({ TEXT("Mention the fondue") });
		Rows.Add({ TEXT("Mind his own business") });
		TArray<FString> Texts;
		Texts.Add(TEXT("One belly, two fists. Mostly it works."));
		Texts.Add(TEXT("An old man with a notebook takes the money. He has done that before."));
		Texts.Add(TEXT("Smaller, but he does not stop talking. That makes people tired."));
		Texts.Add(TEXT("Nobody in this country stays calm after that."));
		Texts.Add(TEXT("The Swiss way."));
		Events.Ask(TEXT("Beiz zum Stutz"), Rows, Texts, [this](int32 Row) { Choose(Row); });
		return true;
	}

	virtual void End() override
	{
		for (const TWeakObjectPtr<AStreetProp>& Prop : Props)
		{
			if (Prop.IsValid())
			{
				Prop->Destroy();
			}
		}
		for (const TWeakObjectPtr<ABrawler>& Each : Fighters)
		{
			if (Each.IsValid())
			{
				Each->Stop(false);
			}
		}
		SendHome();
	}

	virtual FVector GetPlace() const override { return Place.GetLocation(); }

private:
	void Choose(int32 Row)
	{
		AHasanCharacter* Hasan = Events.GetHasan();
		if (!Hasan || bDone || !Fighters[0].IsValid() || !Fighters[1].IsValid())
		{
			return;
		}
		if (Row == 0)
		{
			if (!bAsked)
			{
				// First he wants to know what it is about
				bAsked = true;
				Events.Talk(TEXT("BarFightWhy"), BarCalmLines, nullptr);
				return;
			}
			const bool bWorks = FMath::FRand() < 0.6f;
			bWasHasan = true;
			for (const TWeakObjectPtr<ABrawler>& Each : Fighters)
			{
				Each->Stop(bWorks);
				if (!bWorks)
				{
					Each->Attack(Hasan);
				}
			}
			if (bWorks)
			{
				Events.Talk(TEXT("BarFightCalm"), BarCalmGoodLines, nullptr);
				Hasan->Drunk->Drink(1.f);
				Events.NoteGood(0, TEXT("Peace. And a beer from the house"));
			}
			else
			{
				Events.Talk(TEXT("BarFightAngry"), BarCalmBadLines, nullptr);
			}
			Settle(-1);
		}
		else if ((Row == 1 || Row == 2) && BetOn < 0)
		{
			if (Hasan->Wallet->GetCash() < BarBet)
			{
				Hasan->Weapons->Say(TEXT("The old man with the notebook only takes cash"));
				return;
			}
			Hasan->Wallet->AddCash(-BarBet);
			BetOn = Row - 1;
			Hasan->Weapons->Say(BetOn == 0 ? TEXT("CHF 20 on the big one") : TEXT("CHF 20 on the one with ideas"));
		}
		else if (Row == 3)
		{
			bProvoked = true;
			Events.Talk(TEXT("BarFightFondue"), BarProvokeLines, nullptr);
			Fighters[0]->Provoke();
			Fighters[1]->Provoke();
		}
	}

	/** Winner: 0, 1, or -1 if nobody has won */
	void Settle(int32 Winner)
	{
		bDone = true;
		Time = 0.f;
		if (BetOn >= 0)
		{
			AHasanCharacter* Hasan = Events.GetHasan();
			const bool bNear = Hasan && (Hasan->GetActorLocation() - Place.GetLocation()).Size() < 2500.0;
			if (Winner < 0)
			{
				Hasan->Wallet->AddCash(BarBet);
				Hasan->Weapons->Say(TEXT("No winner: he gives the CHF 20 back. In coins"));
			}
			else if (Winner == BetOn && bNear)
			{
				const int32 Won = BetOn == 0 ? 30 : 60;
				Hasan->Wallet->AddCash(Won);
				Hasan->Weapons->Say(*FString::Printf(TEXT("Won! %s"), *UHasanWalletComponent::ToText(Won)));
				Events.TalkOne(TEXT("BarFightWon"), BarWonLines, nullptr);
			}
			else
			{
				Events.TalkOne(TEXT("BarFightLost"), BarLostLines, nullptr);
			}
		}
		SendHome();
	}

	void SendHome()
	{
		for (const TWeakObjectPtr<ACitizen>& Somebody : Watchers)
		{
			if (Somebody.IsValid() && Somebody->IsOccupied())
			{
				Somebody->WaitHere(FMath::FRandRange(1.f, 5.f));
			}
		}
		Watchers.Reset();
	}

	FTransform Place;
	TWeakObjectPtr<ABrawler> Fighters[2];
	TArray<TWeakObjectPtr<ACitizen>> Watchers;
	TArray<TWeakObjectPtr<AStreetProp>> Props;
	float Time = 0.f;
	float LinePause = 2.f;
	int32 BetOn = -1;
	bool bBigFirst = false;
	bool bAsked = false;
	bool bProvoked = false;
	bool bDrawn = false;
	bool bWasHasan = false;
	bool bDone = false;
};

TUniquePtr<FStreetEvent> StreetEvents::MakeBag(AStreetEvents& Events)
{
	return MakeUnique<FBagEvent>(Events);
}

TUniquePtr<FStreetEvent> StreetEvents::MakeBarFight(AStreetEvents& Events)
{
	return MakeUnique<FBarFightEvent>(Events);
}

// ---------------------------------------------------------------------------------------------
// Whoever lets them begin
// ---------------------------------------------------------------------------------------------

AStreetEvents::AStreetEvents()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AStreetEvents* AStreetEvents::Find(const UWorld* World)
{
	for (TActorIterator<AStreetEvents> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AStreetEvents* AStreetEvents::Get(UWorld* World)
{
	AStreetEvents* Already = World ? Find(World) : nullptr;
	if (Already || !World)
	{
		return Already;
	}
	AStreetEvents* New = World->SpawnActor<AStreetEvents>(AStreetEvents::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	if (New)
	{
		const TWeakObjectPtr<AStreetEvents> Self(New);
		FUsePlace Button;
		Button.Owner = New;
		Button.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() && Self->Now && !Self->bAsks ? Self->Now->GetHint(Hasan) : FString(); };
		Button.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Now && !Self->bAsks && Self->Now->Use(Hasan); };
		UsePlaces::Add(Button);
	}
	return New;
}

AStreetPeople* AStreetEvents::GetStreet() const
{
	return AStreetPeople::Get(GetWorld());
}

AHasanCharacter* AStreetEvents::GetHasan() const
{
	return GetStreet()->GetHasan();
}

AMissions* AStreetEvents::GetStory() const
{
	return AMissions::Get(GetWorld());
}

bool AStreetEvents::IsFree() const
{
	const AHasanCharacter* Hasan = GetHasan();
	const AMissions* Story = GetStory();
	const APolice* Police = APolice::Find(GetWorld());
	return Hasan && Hasan->GetDownTime() < 0.f && !Hasan->IsFrozen() && !Story->IsInScene() && Story->GetPhase() == EMissionPhase::Free && !(Police && Police->GetStars() > 0);
}

bool AStreetEvents::StartAt(EStreetEvent Kind, const FTransform& Ground)
{
	Finish();
	switch (Kind)
	{
	case EStreetEvent::Bag: Now = StreetEvents::MakeBag(*this); break;
	case EStreetEvent::BarFight: Now = StreetEvents::MakeBarFight(*this); break;
	case EStreetEvent::Breakdown: Now = StreetEvents::MakeBreakdown(*this); break;
	case EStreetEvent::Hitchhiker: Now = StreetEvents::MakeHitchhiker(*this); break;
	default: return false;
	}
	if (!Now->Begin(Ground))
	{
		Finish();
		return false;
	}
	Last = Kind;
	return true;
}

bool AStreetEvents::Start(EStreetEvent Kind)
{
	AStreetPeople* Street = GetStreet();
	const APolice* Police = APolice::Find(GetWorld());
	if (!Street->GetHasan())
	{
		return false;
	}
	if (Kind == EStreetEvent::Breakdown || Kind == EStreetEvent::Hitchhiker)
	{
		const FVector Him = Street->GetHasanPlace();
		FTransform Road;
		// Metres. In a car he comes further in the same time
		const bool bFound = Police && (Police->FindRoad(Him, Street->IsHasanDriving() ? 90.0 : 45.0, Street->IsHasanDriving() ? 260.0 : 110.0, Road) || Police->FindRoad(Him, 30.0, 300.0, Road));
		return bFound && !Street->IsInView(Road.GetLocation() + FVector(0.0, 0.0, 100.0)) && StartAt(Kind, Road);
	}
	FVector Ground;
	float Yaw = 0.f;
	return Street->FindSpot(2800.0, 7000.0, Ground, Yaw) && StartAt(Kind, FTransform(FRotator(0.0, Yaw, 0.0), Ground));
}

void AStreetEvents::Finish()
{
	if (bAsks)
	{
		WhenChosen = nullptr;
		UpdateMenu();
	}
	if (Now)
	{
		Now->End();
		Now.Reset();
	}
	NextPause = FMath::FRandRange(100.f, 220.f);
}

void AStreetEvents::EndPlay(const EEndPlayReason::Type Reason)
{
	Now.Reset();
	Super::EndPlay(Reason);
}

bool AStreetEvents::GetMarker(FMissionMarker& Out) const
{
	return Now && Now->GetMarker(Out);
}

void AStreetEvents::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AStreetPeople* Street = AStreetPeople::Find(GetWorld());
	if (!Street || !Street->GetHasan())
	{
		return;
	}
	if (bAsks)
	{
		AskTime += DeltaSeconds;
		UpdateMenu();
	}
	if (Now)
	{
		Now->Tick(DeltaSeconds);
		if (Now->bOver || (Now->GetPlace() - Street->GetHasanPlace()).Size() > (Street->IsHasanDriving() ? 4.0 : 1.0) * EventForgets)
		{
			Finish();
		}
		return;
	}
	if (EventsByThemselves.GetValueOnGameThread() == 0 || !IsFree())
	{
		return;
	}
	NextPause -= DeltaSeconds;
	if (NextPause <= 0.f)
	{
		// What one meets on foot is something else than what one meets on the road
		const bool bRoad = Street->IsHasanDriving() ? FMath::FRand() < 0.85f : FMath::FRand() < 0.3f;
		const int32 Dice = FMath::RandRange(0, 1);
		EStreetEvent Kind = static_cast<EStreetEvent>((bRoad ? 2 : 0) + Dice);
		if (Kind == Last)
		{
			Kind = static_cast<EStreetEvent>((bRoad ? 2 : 0) + 1 - Dice);
		}
		if (!Start(Kind))
		{
			NextPause = 4.f;
		}
	}
}

// ---------------------------------------------------------------------------------------------
// What they all need
// ---------------------------------------------------------------------------------------------

void AStreetEvents::Talk(const TCHAR* Name, TArrayView<const FTalkLine> Lines, AMate* Who)
{
	AMissions* Story = GetStory();
	Story->Talk.SetActor(ESpeaker::Stranger, Who);
	Story->Talk.Start(Name, Lines);
}

void AStreetEvents::TalkOne(const TCHAR* Name, TArrayView<const FTalkLine> Lines, AMate* Who)
{
	const int32 Which = FMath::RandRange(0, static_cast<int32>(Lines.Num()) - 1);
	Talk(*FString::Printf(TEXT("%s%d"), Name, Which + 1), MakeArrayView(&Lines[Which], 1), Who);
}

void AStreetEvents::Ask(const FString& Title, const TArray<FListRow>& Rows, const TArray<FString>& Texts, TFunction<void(int32 Row)>&& Chosen)
{
	AHasanCharacter* Hasan = GetHasan();
	Menu = FListMenu();
	Menu.Title = Title;
	Menu.Purse = UHasanWalletComponent::ToText(Hasan->Wallet->GetCash());
	Menu.Rows = Rows;
	Menu.Keys = TEXT("Enter / A: that one      Backspace / B: leave");
	RowTexts = Texts;
	Menu.Text = RowTexts.Num() > 0 ? RowTexts[0] : FString();
	WhenChosen = MoveTemp(Chosen);
	bAsks = true;
	AskTime = 0.f;
	Hasan->Freeze(true);
	FListMenu::Show(this, &Menu);
}

void AStreetEvents::UpdateMenu()
{
	AHasanCharacter* Hasan = GetHasan();
	const EListKey Key = !WhenChosen || !Hasan ? EListKey::Back : AskTime > 0.2f ? FListMenu::ReadKeyOrLeave(*Hasan) : EListKey::None;
	if (Key == EListKey::Up || Key == EListKey::Down)
	{
		Menu.Step(Key == EListKey::Up ? -1 : 1);
		Menu.Text = RowTexts.IsValidIndex(Menu.Row) ? RowTexts[Menu.Row] : FString();
	}
	else if (Key == EListKey::Ok || Key == EListKey::Back)
	{
		bAsks = false;
		FListMenu::Show(this, nullptr);
		if (Hasan)
		{
			Hasan->Freeze(false);
		}
		const TFunction<void(int32 Row)> Answer = MoveTemp(WhenChosen);
		WhenChosen = nullptr;
		if (Answer)
		{
			Answer(Key == EListKey::Ok ? Menu.Row : -1);
		}
	}
}

void AStreetEvents::NoteGood(int32 Francs, const TCHAR* Text)
{
	if (AHasanCharacter* Hasan = GetHasan())
	{
		Hasan->Skills->Count(EHasanCount::GoodDeeds);
		if (Francs > 0)
		{
			Hasan->Wallet->AddCash(Francs);
		}
		if (Text)
		{
			Hasan->Weapons->Say(Text);
		}
	}
}

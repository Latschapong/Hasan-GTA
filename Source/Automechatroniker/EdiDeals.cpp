// Grand Theft Automechatroniker

#include "EdiDeals.h"
#include "AutoSave.h"
#include "CarWash.h"
#include "GunCounter.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Haul.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	enum class EWish : uint8
	{
		/** See AHasanCar::GetPaintName */
		Paint,
		BuiltBefore,
		BuiltAfter,
		KilometresBelow,
		KilometresAbove,
		NoScratch
	};

	struct FEdiWish
	{
		EWish Kind;
		const TCHAR* Paint;
		int32 Number;
		const TCHAR* Text;
	};

	/** Saved games know them by their number: only add new ones at the end */
	const FEdiWish EdiWishes[] = {
		{ EWish::Paint, TEXT("red"), 0, TEXT("a red one, for a wedding in Struga") },
		{ EWish::Paint, TEXT("blue"), 0, TEXT("a blue one. The buyer has told his wife about a blue one") },
		{ EWish::Paint, TEXT("green"), 0, TEXT("a green one, because he does something for the environment") },
		{ EWish::Paint, TEXT("silver"), 0, TEXT("a silver one. Nobody ever remembers a silver one") },
		{ EWish::Paint, TEXT("white"), 0, TEXT("a white one, for a taxi company that does not exist") },
		{ EWish::Paint, TEXT("black"), 0, TEXT("a black one. Do not ask, I did not ask either") },
		{ EWish::BuiltBefore, nullptr, 2004, TEXT("one from 2004 or older. No computer, no questions") },
		{ EWish::BuiltAfter, nullptr, 2012, TEXT("one from 2012 or newer, for the school run in Erlenbach") },
		{ EWish::KilometresBelow, nullptr, 100000, TEXT("one with less than 100'000 km. A real one, not one of mine") },
		{ EWish::KilometresAbove, nullptr, 200000, TEXT("one with more than 200'000 km. I make 80'000 out of it") },
		{ EWish::NoScratch, nullptr, 9000, TEXT("an expensive one without any scratch. The man is a collector, and he counts") },
	};
	constexpr int32 NumEdiWishes = UE_ARRAY_COUNT(EdiWishes);

	/** What he pays, as a part of what the car would cost with papers */
	constexpr float EdiShare = 0.15f;
	constexpr float EdiTrackerShare = 0.3f;
	constexpr float EdiWishShare = 0.6f;
	/** For the metal */
	constexpr int32 EdiScrapFrancs = 20;
	/** Every car makes the next one cheaper, and after so many seconds one of them is forgotten */
	constexpr float EdiFloodShare = 0.12f;
	constexpr float EdiFloodLength = 480.f;
	/** What he thinks of Hasan since the night in the Tiefgarage */
	constexpr float EdiFriendShare = 0.12f;

	constexpr double EdiComes = 7000.0;
	constexpr double EdiGoes = 9000.0;
	constexpr float EdiHealTime = 240.f;

	/** For what does not have wheels */
	const TCHAR* const EdiGoodsLines[] = {
		TEXT("Good, good. My living room has nineteen televisions now. I have no aerial."),
		TEXT("Is there still coffee in it? No? Then ten francs less. I am joking. Or am I."),
		TEXT("Art! I love art. By the metre."),
		TEXT("Did they sleep well? Good. Sleep is important.") };

	const FTalkLine EdiHelloLines[][1] = {
		{ { ESpeaker::Edi, TEXT("Cousin! Coffee? The machine is broken. But I offered.") } },
		{ { ESpeaker::Edi, TEXT("Look who comes. Stand there, then the camera of the neighbour sees me and not you.") } },
		{ { ESpeaker::Edi, TEXT("Hasan! Do you need a phone? A television? A second passport?") } },
		{ { ESpeaker::Edi, TEXT("The car wash is closed. For you: also closed. But sit down.") } } };

	const FTalkLine EdiStopLines[][1] = {
		{ { ESpeaker::Edi, TEXT("Stop, stop, stop. Get out, let me look at it. The engine stays warm, the mouth stays shut.") } },
		{ { ESpeaker::Edi, TEXT("Oh, what a nice surprise that I do not know anything about. Get out.") } },
		{ { ESpeaker::Edi, TEXT("There, between the lines. We are criminals, not animals.") } } };

	const FTalkLine EdiGoodLines[][3] = {
		{ { ESpeaker::Edi, TEXT("Hm. Hmm. No scratch. Who drove it here, your mother?") },
			{ ESpeaker::Hasan, TEXT("I indicated the whole way.") },
			{ ESpeaker::Edi, TEXT("A thief who indicates. Switzerland has broken you.") } },
		{ { ESpeaker::Edi, TEXT("Clean. It still smells of the owner. Peppermint and mortgage.") },
			{ ESpeaker::Hasan, TEXT("There is a child seat in the back.") },
			{ ESpeaker::Edi, TEXT("Extra equipment! I sell that separately.") } } };

	const FTalkLine EdiBentLines[][3] = {
		{ { ESpeaker::Edi, TEXT("What is this? And this? And where is the rest of this?") },
			{ ESpeaker::Hasan, TEXT("It was like that before.") },
			{ ESpeaker::Edi, TEXT("Cousin, there is still a hedge in it.") } },
		{ { ESpeaker::Edi, TEXT("You are a mechanic. You repair cars. And then you bring me THIS.") },
			{ ESpeaker::Hasan, TEXT("I had a small meeting with a bus stop.") },
			{ ESpeaker::Edi, TEXT("Every dent is money. I see at least four dinners here.") } } };

	const FTalkLine EdiScrapLines[] = {
		{ ESpeaker::Edi, TEXT("What is that?") },
		{ ESpeaker::Hasan, TEXT("A car.") },
		{ ESpeaker::Edi, TEXT("No. That is a barbecue. I give you twenty francs, and I do it for your mother.") } };

	const FTalkLine EdiTrackerLines[] = {
		{ ESpeaker::Edi, TEXT("Wait. It blinks under the seat. Hasan, it BLINKS under the seat!") },
		{ ESpeaker::Hasan, TEXT("Maybe it is happy.") },
		{ ESpeaker::Edi, TEXT("Somebody is looking at us on a map right now. Into the tunnel with it. That costs you extra.") } };

	const FTalkLine EdiWishLines[] = {
		{ ESpeaker::Edi, TEXT("Exactly this one! I have a man for it. He has already paid, and I have already spent it.") },
		{ ESpeaker::Hasan, TEXT("So you need it badly.") },
		{ ESpeaker::Edi, TEXT("I need it NORMALLY. Forget what I said. Here is your price.") } };

	const FTalkLine EdiPriceLines[][1] = {
		{ { ESpeaker::Edi, TEXT("My last price. I say that every time, but today it is even true.") } },
		{ { ESpeaker::Edi, TEXT("Family price. For strangers it would be the same, but without the hug.") } },
		{ { ESpeaker::Edi, TEXT("In cash, without a receipt, without a warranty, and we have never seen each other.") } } };

	const FTalkLine EdiFloodLines[] = {
		{ ESpeaker::Edi, TEXT("Cousin, one more car? I am a car wash, not a car park. The price goes down, that is physics.") } };

	const FTalkLine EdiSoldLines[][2] = {
		{ { ESpeaker::Edi, TEXT("Tomorrow it is yellow, and on Friday it has three new brothers.") },
			{ ESpeaker::Hasan, TEXT("I do not want to know.") } },
		{ { ESpeaker::Edi, TEXT("Count it. No, do not count it. Trust me.") },
			{ ESpeaker::Hasan, TEXT("...There is a voucher for a car wash in here.") } },
		{ { ESpeaker::Edi, TEXT("Greet your mother. Say I have a job now.") },
			{ ESpeaker::Hasan, TEXT("She will ask which one.") } } };

	const FTalkLine EdiKeepsLines[][1] = {
		{ { ESpeaker::Edi, TEXT("Then not. Drive it back and say sorry. See what THAT pays.") } },
		{ { ESpeaker::Edi, TEXT("As you like. I am not insulted. I am only never going to forget it.") } } };

	template <int32 Num>
	void EdiSay(FSceneShot& Shot, const TCHAR* Voice, const FTalkLine (&Lines)[Num])
	{
		Shot.Voice = Voice;
		Shot.Lines = TArray<FTalkLine>(Lines, Num);
	}

	/** One of several, by turns. The recordings are called EdiGood1_01 and so on */
	template <int32 Count, int32 Num>
	void EdiSayOne(FSceneShot& Shot, const TCHAR* Voice, const FTalkLine (&Lines)[Count][Num], int32 Which)
	{
		EdiSay(Shot, *FString::Printf(TEXT("%s%d"), Voice, Which % Count + 1), Lines[Which % Count]);
	}

	template <int32 Count, int32 Num>
	void EdiStartOne(FMissionTalk& Talk, const TCHAR* Voice, const FTalkLine (&Lines)[Count][Num], int32 Which)
	{
		Talk.Start(*FString::Printf(TEXT("%s%d"), Voice, Which % Count + 1), Lines[Which % Count]);
	}

	FSceneShot EdiShot(const FVector& From, const FVector& To, const FVector& Look, float FieldOfView)
	{
		FSceneShot Shot;
		Shot.From = From;
		Shot.To = To;
		Shot.Look = Look;
		Shot.LookTo = Look;
		Shot.FieldOfView = FieldOfView;
		return Shot;
	}

	int32 RoundToTens(float Francs)
	{
		return 10 * FMath::RoundToInt32(Francs / 10.f);
	}
}

AEdiDeals::AEdiDeals()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AEdiDeals* AEdiDeals::Put(ACarWash* InWash)
{
	if (!InWash)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEdiDeals* Deals = InWash->GetWorld()->SpawnActor<AEdiDeals>(AEdiDeals::StaticClass(), InWash->GetActorLocation(), InWash->GetActorRotation(), Params);
	if (Deals)
	{
		Deals->Wash = InWash;
	}
	return Deals;
}

AEdiDeals* AEdiDeals::Find(const UWorld* World)
{
	for (TActorIterator<AEdiDeals> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AEdiDeals::BeginPlay()
{
	Super::BeginPlay();
	for (int32& Wish : Wishes)
	{
		Wish = INDEX_NONE;
	}
	for (int32 Index = 0; Index < NumWishes; ++Index)
	{
		NewWish(Index);
	}

	const TWeakObjectPtr<AEdiDeals> Self(this);
	// ---- First what comes out of other people's houses ----
	const auto FindGoods = [Self](const AHasanCharacter& Hasan, int32& OutNumber)
	{
		OutNumber = 0;
		const int32 Francs = Self.IsValid() && Self->CanTalk(Hasan) ? Hasan.Haul->GetValueNear(Self->Wash->GetDropPlace(), OutNumber) : 0;
		// For friends a little more
		return 10 * FMath::RoundToInt32(0.1f * Francs * (1.f + 0.1f * (Self.IsValid() && Self->Missions.IsValid() ? Self->Missions->GetDecision(TEXT("EdiFriend")) : 0)));
	};
	FUsePlace Goods;
	Goods.Owner = this;
	Goods.GetHint = [Self, FindGoods](const AHasanCharacter& Hasan)
	{
		int32 Number = 0;
		const int32 Francs = FindGoods(Hasan, Number);
		if (Number == 0)
		{
			return FString();
		}
		const APolice* Police = APolice::Find(Self->GetWorld());
		return Police && Police->GetStars() > 0 ? FString(TEXT("Edi: \"Not while the police are looking for you\""))
			: FString::Printf(TEXT("E / D-pad right: sell Edi %s for %s"), Number == 1 ? TEXT("what he has with him") : *FString::Printf(TEXT("all %d things"), Number), *UHasanWalletComponent::ToText(Francs));
	};
	Goods.Use = [Self, FindGoods](AHasanCharacter& Hasan)
	{
		int32 Number = 0;
		const int32 Francs = FindGoods(Hasan, Number);
		const APolice* Police = APolice::Find(Hasan.GetWorld());
		if (Number == 0 || (Police && Police->GetStars() > 0))
		{
			return false;
		}
		Hasan.Haul->RemoveNear(Self->Wash->GetDropPlace());
		Hasan.Wallet->AddCash(Francs);
		UHasanWeaponsComponent::PlayAt(Self->GetWorld(), EGunSound::Click, Self->Edi->GetActorLocation(), 0.5f);
		Self->Edi->Say(EdiGoodsLines[Self->GoodsLine++ % UE_ARRAY_COUNT(EdiGoodsLines)], 4.f);
		return true;
	};
	UsePlaces::Add(Goods);

	FUsePlace Deal;
	Deal.Owner = this;
	Deal.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		const AHasanCar* Car = Self.IsValid() && Self->CanTalk(Hasan) ? Self->FindCar() : nullptr;
		if (!Car)
		{
			return FString();
		}
		const APolice* Police = APolice::Find(Self->GetWorld());
		return FString(Police && Police->GetStars() > 0 ? TEXT("Edi: \"Not while the police are looking for you\"")
			: Car->PoliceKit ? TEXT("Edi: \"A PATROL CAR?! I have never seen you. Drive!\"")
			: Car->IsTowed() ? TEXT("Let the car down first")
			: TEXT("E / D-pad right: show Edi the car"));
	};
	Deal.Use = [Self](AHasanCharacter& Hasan)
	{
		AHasanCar* Car = Self.IsValid() && Self->CanTalk(Hasan) ? Self->FindCar() : nullptr;
		const APolice* Police = Car ? APolice::Find(Self->GetWorld()) : nullptr;
		if (!Car || Car->PoliceKit || Car->IsTowed() || (Police && Police->GetStars() > 0))
		{
			return false;
		}
		Self->ShowCar(Car);
		return true;
	};
	UsePlaces::Add(Deal);

	// ---- And without a car: what he has below his table ----
	const auto FindCounter = [Self](const AHasanCharacter& Hasan) -> AGunCounter*
	{
		const bool bThere = Self.IsValid() && Self->CanTalk(Hasan) && !Self->FindCar() && (Hasan.GetActorLocation() - Self->Wash->GetTablePlace()).Size2D() < 260.0;
		AGunCounter* Counter = bThere ? AGunCounter::Find(Self->GetWorld()) : nullptr;
		return Counter && !Counter->IsOpen() ? Counter : nullptr;
	};
	FUsePlace Table;
	Table.Owner = this;
	Table.GetHint = [FindCounter](const AHasanCharacter& Hasan)
	{
		if (!FindCounter(Hasan))
		{
			return FString();
		}
		const APolice* Police = APolice::Find(Hasan.GetWorld());
		return FString(Police && Police->GetStars() > 0 ? TEXT("Edi: \"Not while the police are looking for you\"") : TEXT("E / D-pad right: look below Edi's table"));
	};
	Table.Use = [Self, FindCounter](AHasanCharacter& Hasan)
	{
		AGunCounter* Counter = FindCounter(Hasan);
		const APolice* Police = APolice::Find(Hasan.GetWorld());
		if (!Counter || (Police && Police->GetStars() > 0))
		{
			return false;
		}
		Counter->Open(Self->Missions.Get(), Self->Missions->GetDecision(TEXT("EdiFriend")));
		return true;
	};
	UsePlaces::Add(Table);

	AutoSaves::AddPart(TEXT("Edi"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(TEXT("Edi.Sold"), Self->Sold);
				for (int32 Index = 0; Index < NumWishes; ++Index)
				{
					Game.Numbers.Add(FString::Printf(TEXT("Edi.Wish%d"), Index), Self->Wishes[Index]);
				}
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid() && Game.Numbers.Contains(TEXT("Edi.Sold")))
			{
				Self->Sold = FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Edi.Sold")));
				for (int32 Index = 0; Index < NumWishes; ++Index)
				{
					Self->Wishes[Index] = FMath::Clamp(FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Edi.Wish%d"), Index))), 0, NumEdiWishes - 1);
				}
			}
		});
}

FVector AEdiDeals::At(double X, double Y, double Z) const
{
	return Wash.IsValid() ? Wash->ToWorld(FVector(X, Y, Z)) : GetActorLocation();
}

// ---------------------------------------------------------------------------------------------
// The list and the price
// ---------------------------------------------------------------------------------------------

void AEdiDeals::NewWish(int32 Index)
{
	const int32 First = FMath::RandRange(0, NumEdiWishes - 1);
	for (int32 Step = 0; Step < NumEdiWishes; ++Step)
	{
		const int32 Wish = (First + Step) % NumEdiWishes;
		bool bThere = false;
		for (const int32 Other : Wishes)
		{
			bThere |= Other == Wish;
		}
		if (!bThere)
		{
			Wishes[Index] = Wish;
			return;
		}
	}
}

FString AEdiDeals::GetList() const
{
	return FString::Printf(TEXT("I look for: %s. And %s. And %s. Without dents. Delete this and eat the phone."), EdiWishes[Wishes[0]].Text, EdiWishes[Wishes[1]].Text, EdiWishes[Wishes[2]].Text);
}

bool AEdiDeals::FitsWish(const AHasanCar& Car, int32 Wish) const
{
	const FEdiWish& Wanted = EdiWishes[Wish];
	const FCarFacts Facts = Car.GetFacts();
	switch (Wanted.Kind)
	{
	case EWish::Paint:
		return FString(Car.GetPaintName()) == Wanted.Paint;
	case EWish::BuiltBefore:
		return Facts.Year <= Wanted.Number;
	case EWish::BuiltAfter:
		return Facts.Year >= Wanted.Number;
	case EWish::KilometresBelow:
		return Facts.Kilometres < Wanted.Number;
	case EWish::KilometresAbove:
		return Facts.Kilometres > Wanted.Number;
	default:
		return Facts.Worth >= Wanted.Number && Facts.Damage < 0.01f && Facts.FlatTyres == 0;
	}
}

FEdiOffer AEdiDeals::MakeOffer(const AHasanCar& Car) const
{
	FEdiOffer Offer;
	const FCarFacts Facts = Car.GetFacts();
	if (Car.IsWrecked())
	{
		Offer.Francs = EdiScrapFrancs;
		return Offer;
	}
	const int32 Mood = Missions.IsValid() ? Missions->GetDecision(TEXT("EdiFriend")) : 0;
	const float Share = EdiShare * (1.f + EdiFriendShare * Mood) * FMath::Pow(1.f - EdiFloodShare, Flood);
	const int32 Whole = FMath::Max(40, RoundToTens(Share * Facts.Worth));
	Offer.Dents = RoundToTens(Share * (Facts.Worth - Facts.Value));
	Offer.Tracker = Facts.bTracker ? RoundToTens(EdiTrackerShare * (Whole - Offer.Dents)) : 0;
	for (int32 Index = 0; Index < NumWishes; ++Index)
	{
		if (Offer.WishIndex == INDEX_NONE && FitsWish(Car, Wishes[Index]))
		{
			Offer.WishIndex = Index;
			Offer.Wish = RoundToTens(EdiWishShare * (Whole - Offer.Dents));
		}
	}
	Offer.Francs = FMath::Max(EdiScrapFrancs, Whole - Offer.Dents - Offer.Tracker + Offer.Wish);
	return Offer;
}

bool AEdiDeals::WantsCar(const AHasanCar& Car, FVector& OutPlace) const
{
	if (!Wash.IsValid() || Car.IsOwnedByHasan() || Car.PoliceKit || Car.Crane)
	{
		return false;
	}
	OutPlace = Wash->GetDropPlace();
	return true;
}

// ---------------------------------------------------------------------------------------------
// Edi himself
// ---------------------------------------------------------------------------------------------

AHasanCar* AEdiDeals::FindCar() const
{
	AHasanCar* Best = nullptr;
	double Nearest = 480.0;
	for (TActorIterator<AHasanCar> It(GetWorld()); It && Wash.IsValid(); ++It)
	{
		const double Far = (It->GetActorLocation() - Wash->GetDropPlace()).Size2D();
		if (Far < Nearest && !It->IsOwnedByHasan() && !It->Crane && !It->IsDriven() && !It->HasDriver() && FMath::Abs(It->GetSpeedKmh()) < 3.f)
		{
			Nearest = Far;
			Best = *It;
		}
	}
	return Best;
}

bool AEdiDeals::CanTalk(const AHasanCharacter& Hasan) const
{
	return Edi.IsValid() && Edi->IsUpright() && Missions.IsValid() && Missions->GetPhase() == EMissionPhase::Free && !Missions->IsInScene()
		&& Hasan.GetDownTime() < 0.f && !Hasan.IsFrozen()
		&& ((Hasan.GetActorLocation() - Wash->GetDropPlace()).Size2D() < 420.0 || (Hasan.GetActorLocation() - Wash->GetEdiPlace()).Size2D() < 330.0);
}

void AEdiDeals::UpdateEdi(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	const bool bFree = Missions->GetPhase() == EMissionPhase::Free;
	const double Far = (Hasan.GetActorLocation() - Wash->GetActorLocation()).Size2D();
	AwayTime = FMath::Max(0.f, AwayTime - DeltaSeconds);
	if (AMate* Mate = Edi.Get())
	{
		if (!bFree || Far > EdiGoes)
		{
			// In a mission he belongs to the mission. And after a beating he stays with his mother for a while
			AwayTime = Mate->IsUpright() ? 0.f : EdiHealTime;
			Mate->Destroy();
			Edi = nullptr;
			bGreeted = false;
			bTold = false;
		}
		return;
	}
	if (bFree && Far < EdiComes && AwayTime <= 0.f)
	{
		Edi = AMate::Make(GetWorld(), PersonModels::Edi, At(-215.0, 300.0, 0.0), static_cast<float>(Wash->GetActorRotation().Yaw));
		Missions->Talk.SetActor(ESpeaker::Edi, Edi.Get());
		if (Edi.IsValid())
		{
			const FVector Table = Wash->GetTablePlace();
			Edi->Stay(&Table);
			Edi->Play(EPersonAct::Fiddle);
		}
	}
}

void AEdiDeals::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Missions.IsValid())
	{
		Missions = AMissions::Find(GetWorld());
	}
	const AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (!Hasan || !Wash.IsValid())
	{
		return;
	}
	Flood = FMath::Max(0.f, Flood - DeltaSeconds / EdiFloodLength);
	UpdateEdi(*Hasan, DeltaSeconds);
	if (!Edi.IsValid() || !Edi->IsUpright() || Missions->IsInScene() || Missions->Talk.IsBusy())
	{
		return;
	}
	// ---- He says hello, and what to do with the car ----
	const AHasanCar* Driven = Missions->GetHisCar();
	FVector Drop;
	if (Driven && WantsCar(*Driven, Drop))
	{
		if (!bTold && (Driven->GetActorLocation() - Drop).Size2D() < 480.0 && FMath::Abs(Driven->GetSpeedKmh()) < 5.f)
		{
			bTold = bGreeted = true;
			EdiStartOne(Missions->Talk, TEXT("EdiStop"), EdiStopLines, Topic++);
			Edi->LookTo(Driven->GetActorLocation(), 4.f);
			Hasan->Weapons->Say(TEXT("Get out and show Edi the car"));
		}
	}
	else if (!Driven && !bGreeted && (Hasan->GetActorLocation() - Edi->GetActorLocation()).Size2D() < 650.0)
	{
		bGreeted = true;
		EdiStartOne(Missions->Talk, TEXT("EdiHello"), EdiHelloLines, Topic++);
		Edi->LookTo(Hasan->GetActorLocation() + FVector(0.0, 0.0, 60.0), 4.f);
	}
}

// ---------------------------------------------------------------------------------------------
// The deal
// ---------------------------------------------------------------------------------------------

void AEdiDeals::ShowCar(AHasanCar* Car)
{
	const FEdiOffer Offer = MakeOffer(*Car);
	const FCarFacts Facts = Car->GetFacts();
	const TWeakObjectPtr<AHasanCar> Thing(Car);
	const float Yaw = static_cast<float>(Wash->GetActorRotation().Yaw);

	FMissionScene Scene;
	Scene.Name = TEXT("EdiDeal");
	Scene.Begin = [this, Thing, Yaw]()
	{
		if (Thing.IsValid())
		{
			Thing->Park(FTransform(FRotator(0.0, Yaw + 180.0, 0.0), At(380.0, 90.0, 3.0 - HasanCarShape::GroundHeight)));
		}
		Missions->PutHasan(At(130.0, 345.0, 0.0), Yaw - 30.f);
		if (Edi.IsValid())
		{
			// Once along the whole side
			Edi->PutAt(At(160.0, 235.0, 0.0), Yaw);
			Edi->Play(EPersonAct::None);
			Edi->WalkTo({ At(420.0, 235.0, 0.0) }, 75.f);
		}
	};

	// ---- What he thinks of it ----
	FSceneShot Looks = EdiShot(At(760.0, 560.0, 185.0), At(700.0, 590.0, 175.0), At(255.0, 190.0, 95.0), 50.f);
	Looks.LookTo = At(350.0, 180.0, 100.0);
	if (Car->IsWrecked())
	{
		EdiSay(Looks, TEXT("EdiScrap"), EdiScrapLines);
	}
	else if (Offer.WishIndex != INDEX_NONE)
	{
		EdiSay(Looks, TEXT("EdiWish"), EdiWishLines);
	}
	else if (Facts.bTracker)
	{
		EdiSay(Looks, TEXT("EdiTracker"), EdiTrackerLines);
	}
	else if (Facts.Damage > 0.08f || Facts.FlatTyres > 0)
	{
		EdiSayOne(Looks, TEXT("EdiBent"), EdiBentLines, Sold);
	}
	else
	{
		EdiSayOne(Looks, TEXT("EdiGood"), EdiGoodLines, Sold);
	}
	Scene.Shots.Add(Looks);

	// ---- What he pays for it ----
	FSceneShot Asks = EdiShot(At(420.0, 560.0, 168.0), At(395.0, 545.0, 166.0), At(180.0, 300.0, 140.0), 46.f);
	Asks.Begin = [this, Yaw]()
	{
		if (Edi.IsValid())
		{
			const FVector Him = At(130.0, 345.0, 150.0);
			Edi->PutAt(At(235.0, 262.0, 0.0), Yaw + 140.f);
			Edi->Stay(&Him);
		}
	};
	if (Flood > 1.5f)
	{
		EdiSay(Asks, TEXT("EdiFlood"), EdiFloodLines);
	}
	else
	{
		EdiSayOne(Asks, TEXT("EdiPrice"), EdiPriceLines, Sold);
	}
	FString Why;
	const auto AddWhy = [&Why](int32 Francs, const TCHAR* Text)
	{
		if (Francs > 0)
		{
			Why += FString::Printf(TEXT("%s%s%d"), Why.IsEmpty() ? TEXT("") : TEXT(", "), Text, Francs);
		}
	};
	AddWhy(Offer.Wish, TEXT("on the list: +"));
	AddWhy(Offer.Dents, TEXT("dents: -"));
	AddWhy(Offer.Tracker, TEXT("tracker: -"));
	Asks.Options[0] = FString::Printf(TEXT("Sell it for %s"), *UHasanWalletComponent::ToText(Offer.Francs)) + (Why.IsEmpty() ? FString() : FString::Printf(TEXT(" (%s)"), *Why));
	Asks.Options[1] = TEXT("Keep it");
	Asks.Chosen = [this, Thing, Offer](int32 Choice)
	{
		FSceneShot Last = EdiShot(At(60.0, 470.0, 163.0), At(72.0, 464.0, 162.0), At(235.0, 262.0, 146.0), 44.f);
		if (Choice == 0)
		{
			Sell(Thing.Get(), Offer);
			EdiSayOne(Last, TEXT("EdiSold"), EdiSoldLines, Sold);
		}
		else
		{
			EdiSayOne(Last, TEXT("EdiKeeps"), EdiKeepsLines, Topic++);
		}
		TArray<FSceneShot> More;
		More.Add(Last);
		Missions->AddShots(MoveTemp(More));
	};
	Scene.Shots.Add(Asks);

	Scene.End = [this, Yaw]()
	{
		if (Edi.IsValid())
		{
			const FVector Table = Wash->GetTablePlace();
			Edi->PutAt(At(-215.0, 300.0, 0.0), Yaw);
			Edi->Stay(&Table);
			Edi->Play(EPersonAct::Fiddle);
		}
		if (Bought.IsValid())
		{
			Bought->Destroy(); // yellow by tomorrow
		}
		Bought = nullptr;
		Missions->PutHasan(At(60.0, 345.0, 0.0), Yaw);
	};
	Missions->PlayScene(MoveTemp(Scene));
}

void AEdiDeals::Sell(AHasanCar* Car, const FEdiOffer& Offer)
{
	AHasanCharacter* Hasan = Missions->GetHasan();
	if (!Car || !Hasan)
	{
		return;
	}
	Hasan->Wallet->AddCash(Offer.Francs);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan->GetActorLocation(), 0.5f);
	Bought = Car;
	++Sold;
	Flood += 1.f;
	if (Offer.WishIndex != INDEX_NONE)
	{
		NewWish(Offer.WishIndex);
		Hasan->Phone->Bring(EContact::Edi, *GetList());
	}
	UE_LOG(LogAuto, Log, TEXT("Edi pays %d for a car (%d sold)"), Offer.Francs, Sold);
}

// Grand Theft Automechatroniker

#include "StreetEvents.h"
#include "AutoModel.h"
#include "CarDamage.h"
#include "CarPilot.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanSkills.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "StreetPeople.h"
#include "StreetProp.h"

#include "Engine/World.h"

#include "ModelData/SignAway.inl"
#include "ModelData/SignBern.inl"
#include "ModelData/SignHospital.inl"
#include "ModelData/SignSea.inl"

// ---------------------------------------------------------------------------------------------
// The car that does not start
// ---------------------------------------------------------------------------------------------

namespace
{
	enum EFix : int32
	{
		FixBattery,
		FixHose,
		FixCoil,
		FixFuse,
		FixPark,
		FixPetrol,
		NumFixes
	};

	struct FRoadFix
	{
		const TCHAR* Name;
		const TCHAR* Text;
		/** What the owner says, if it is that */
		FTalkLine Symptom;
		/** When it was right */
		FTalkLine Done;
	};

	const FRoadFix RoadFixes[NumFixes] = {
		{ TEXT("Jump-start the battery"), TEXT("Red to plus, black to metal. Not the other way round. Not again."),
			{ ESpeaker::Stranger, TEXT("It goes klack, klack, klack. And then nothing. And the lamps are as dark as my mood.") }, { ESpeaker::Hasan, TEXT("The battery. You left the light on. For three days, says the light.") } },
		{ TEXT("Tape the cooling hose"), TEXT("Holds until Sunday. Nobody asks on a Sunday."),
			{ ESpeaker::Stranger, TEXT("It hisses and steams like my mother-in-law! And it smells of sugar!") }, { ESpeaker::Hasan, TEXT("A hole in the hose. Now there is tape on the hole. Herr Bünzli calls that a repair.") } },
		{ TEXT("Change the ignition coil"), TEXT("Three of four cylinders are not enough, not even in a village."),
			{ ESpeaker::Stranger, TEXT("First it shook like a wet dog and a yellow lamp blinked. I blinked back. Then it died.") }, { ESpeaker::Hasan, TEXT("Coil number three. It has given up. I know the feeling.") } },
		{ TEXT("Change the main fuse"), TEXT("Ten centimes. The bill says something else."),
			{ ESpeaker::Stranger, TEXT("The engine turns and turns, but no radio, no wipers, no lamps. I plugged in a raclette oven. Is that bad?") }, { ESpeaker::Hasan, TEXT("The fuse. Your car is not a chalet.") } },
		{ TEXT("Put the lever in P"), TEXT("Look serious while doing it."),
			{ ESpeaker::Stranger, TEXT("Not a sound! And everything lights up! I have tried it in D, in R, and in D again, but with feeling.") }, { ESpeaker::Hasan, TEXT("It only starts in P. I have... recalibrated the lever.") } },
		{ TEXT("Fill in petrol"), TEXT("There is a can in every trunk in this game."),
			{ ESpeaker::Stranger, TEXT("It got quieter and quieter. No noise, no smoke. Only a small lamp, with a picture of a petrol pump.") }, { ESpeaker::Hasan, TEXT("It was... empty. The tank was empty. You are welcome.") } } };

	const FTalkLine RoadHelloLines[] = {
		{ ESpeaker::Hasan, TEXT("I am a mechanic. Nearly. What does it do?") },
		{ ESpeaker::Hasan, TEXT("Step aside, I have seen the first half of a video about this. What does it do?") },
		{ ESpeaker::Hasan, TEXT("Good evening. Or whatever it is for you now. What does it do?") } };
	const FTalkLine RoadWrongLines[] = {
		{ ESpeaker::Stranger, TEXT("That was it? It does the same as before. And now it smells.") },
		{ ESpeaker::Stranger, TEXT("Are you SURE that you are a mechanic?") } };
	const FTalkLine RoadRuinedLines[] = {
		{ ESpeaker::Hasan, TEXT("Good news. Now I know what it was not.") },
		{ ESpeaker::Stranger, TEXT("It was BROKEN before! Now it is ART!") } };
	const FTalkLine RoadThanksLines[] = {
		{ ESpeaker::Stranger, TEXT("It runs! You are an angel! In a very dirty hoodie!") },
		{ ESpeaker::Stranger, TEXT("The breakdown service said four hours. You needed four seconds! Here, for you.") } };
	const FTalkLine RoadRipLines[] = {
		{ ESpeaker::Hasan, TEXT("Oh. Oh no. The flux bearing of the cocoa pump. 380 francs. Cash, because of... the bearing.") } };
	const FTalkLine RoadRipGoodLines[] = {
		{ ESpeaker::Stranger, TEXT("The cocoa pump! I KNEW it! My garage wanted 900 for that!") } };
	const FTalkLine RoadRipBadLines[] = {
		{ ESpeaker::Stranger, TEXT("I teach physics, young man. COCOA PUMP?!") } };

	constexpr int32 RoadRipPrice = 380;
	/** Measured from the middle of the car */
	const FVector RoadEngine(128.0, 0.0, 22.0);
	const FVector RoadWorkPlace(252.0, -18.0, 0.0);
	const FVector RoadOwnerPlace(225.0, 122.0, 0.0);
	constexpr float RoadWorkTime = 3.2f;
}

class FBreakdownEvent : public FStreetEvent
{
public:
	explicit FBreakdownEvent(AStreetEvents& InEvents) : FStreetEvent(InEvents) {}

	virtual bool Begin(const FTransform& Ground) override
	{
		static const int32 Kinds[] = { PersonModels::Office, PersonModels::Manager, PersonModels::Senior, PersonModels::Grandma, PersonModels::Casual };
		static const uint32 Paints[] = { 0x7f8f9b, 0x8d2a22, 0xc9c4b4, 0x27483a };
		UWorld* World = Events.GetWorld();
		// With two wheels nearly on the pavement
		const FTransform Side(Ground.GetRotation(), Ground.TransformPosition(FVector(0.0, 105.0, 0.0)));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Where = Side.GetLocation() + FVector(0.0, 0.0, 3.0 - HasanCarShape::GroundHeight);
		AHasanCar* New = World->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Where, FRotator(0.0, Side.Rotator().Yaw, 0.0), Params);
		if (!New)
		{
			return false;
		}
		Car = New;
		New->Park(FTransform(FRotator(0.0, Side.Rotator().Yaw, 0.0), Where));
		New->SetBodyColor(AutoModels::ToLinear(Paints[FMath::RandRange(0, 3)]));
		New->Unlock();
		New->SetBrokenDown(true);
		New->Damage->PropBonnet(true);
		Kind = Kinds[FMath::RandRange(0, 4)];
		Fault = FMath::RandRange(0, NumFixes - 1);
		AMate* Somebody = AMate::Make(World, Kind, Events.GetStory()->FindGround(OnCar(RoadOwnerPlace)), static_cast<float>(Side.Rotator().Yaw) + 180.f);
		if (!Somebody)
		{
			New->Destroy();
			return false;
		}
		Owner = Somebody;
		return true;
	}

	virtual void Tick(float DeltaSeconds) override
	{
		Time += DeltaSeconds;
		AHasanCar* His = Car.Get();
		AMate* Somebody = Owner.Get();
		AHasanCharacter* Hasan = Events.GetHasan();
		if (!His || !Somebody || Somebody->IsDead())
		{
			bOver = !His || !Events.GetStreet()->IsInView(His->GetActorLocation());
			return;
		}
		const FVector Him = Events.GetStreet()->GetHasanPlace();
		const double Far = (Him - His->GetActorLocation()).Size();
		if (His->Damage->IsBonnetOpen() && Fault == FixHose)
		{
			SteamPause -= DeltaSeconds;
			ACrashEffects* Effects = SteamPause <= 0.f ? ACrashEffects::Get(Events.GetWorld()) : nullptr;
			if (Effects && Far < 6000.0)
			{
				SteamPause = FMath::FRandRange(0.12f, 0.3f);
				Effects->AddSmoke(His->GetActorTransform().TransformPosition(RoadEngine + FVector(FMath::FRandRange(-15.0, 15.0), FMath::FRandRange(-20.0, 20.0), 20.0)), FVector(0.0, 0.0, 60.0), 0.03f);
			}
		}

		// ---- Somebody takes it ----
		if (Step != EStep::Leaves && His->GetHasan())
		{
			if (!bStolen)
			{
				bStolen = true;
				Somebody->Stay(&Him);
				Somebody->Play(EPersonAct::Scold);
				Somebody->Say(His->IsBrokenDown() ? TEXT("Hallo?! Das Auto isch KAPUTT! Wer chlaut es kaputts Auto?!") : TEXT("HE! Zerscht flicke und dänn chlaue?!"), 4.f);
			}
			His->Damage->PropBonnet(false);
			bOver = Far < 1.0e9 && (Somebody->GetActorLocation() - Him).Size() > 5000.0;
			return;
		}

		switch (Step)
		{
		case EStep::Waits:
		{
			const bool bHere = Far < 420.0;
			const FVector Look = bHere ? Him : OnCar(FVector(-1500.0, -150.0, 100.0));
			Somebody->Stay(&Look);
			Somebody->Play(bHere || Far > 5500.0 ? EPersonAct::None : EPersonAct::Wave);
			if (Far < 1500.0 && !bCalled)
			{
				bCalled = true;
				Somebody->Say(TEXT("Hallo! Sie! Verstönd Sie öppis vo Autos?"), 4.f);
			}
			return;
		}
		case EStep::Works:
		{
			if (!Hasan || (Hasan->GetActorLocation() - OnCar(RoadWorkPlace)).Size2D() > 260.0)
			{
				Step = EStep::Waits;
				return;
			}
			const FVector Engine = His->GetActorTransform().TransformPosition(RoadEngine);
			Hasan->WorkOn(Engine);
			Somebody->Stay(&Engine);
			Somebody->Play(EPersonAct::None);
			if (FMath::Fmod(Time, 0.8f) < DeltaSeconds)
			{
				UHasanWeaponsComponent::PlayAt(Events.GetWorld(), EGunSound::Click, Engine, 0.7f);
			}
			if (Time > RoadWorkTime)
			{
				Judge();
			}
			return;
		}
		case EStep::Thanks:
			if (Time > 5.f)
			{
				DriveAway();
			}
			return;
		case EStep::Angry:
			bOver = Time > 20.f && !Events.GetStreet()->IsInView(His->GetActorLocation());
			return;
		case EStep::Leaves:
			if (His->HasTrafficDriver())
			{
				Pilot.Follow(*His, 1250.0, 1.0, /*bStops*/ false, DeltaSeconds);
				bOver = !Pilot.HasRoute() || (Far > 5000.0 && !Events.GetStreet()->IsInView(His->GetActorLocation()));
			}
			else
			{
				bOver = true; // he has pulled them out of it
			}
			return;
		}
	}

	virtual FString GetHint(const AHasanCharacter& Hasan) const override
	{
		if (Step != EStep::Waits || !Car.IsValid() || Car->GetHasan() || !Owner.IsValid() || !Owner->IsUpright())
		{
			return FString();
		}
		const bool bHere = (Hasan.GetActorLocation() - OnCar(RoadWorkPlace)).Size2D() < 150.0;
		return bHere ? FString(TEXT("E / D-pad right: look below the bonnet")) : FString();
	}

	virtual bool Use(AHasanCharacter& Hasan) override
	{
		if (GetHint(Hasan).IsEmpty())
		{
			return false;
		}
		if (!bAsked)
		{
			bAsked = true;
			const int32 Hello = FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(RoadHelloLines)) - 1);
			const FTalkLine Lines[] = { RoadHelloLines[Hello], RoadFixes[Fault].Symptom };
			Events.Talk(*FString::Printf(TEXT("RoadHello%d_%d"), Hello + 1, Fault + 1), Lines, Owner.Get());
		}
		TArray<FListRow> Rows;
		TArray<FString> Texts;
		for (int32 Index = 0; Index < NumFixes; ++Index)
		{
			Rows.Add({ RoadFixes[Index].Name, (Tried & (1 << Index)) != 0 ? TEXT("no") : TEXT(""), (Tried & (1 << Index)) != 0 ? EListLook::Grey : EListLook::Normal });
			Texts.Add(RoadFixes[Index].Text);
		}
		Rows.Add({ TEXT("\"The cocoa pump is broken\""), TEXT("CHF 380") });
		Texts.Add(TEXT("There is no cocoa pump. There may be 380 francs."));
		// What they have said stays there to be read
		Texts.Add(FString());
		Events.Ask(TEXT("What is wrong with it?"), Rows, Texts, [this](int32 Row) { Choose(Row); });
		return true;
	}

	virtual void End() override
	{
		AHasanCar* His = Car.Get();
		if (Owner.IsValid())
		{
			Owner->Destroy();
		}
		if (His && !His->GetHasan())
		{
			if (Events.GetStreet()->IsInView(His->GetActorLocation()) || bStolen)
			{
				His->Damage->PropBonnet(false);
				His->SetTrafficDriver(false);
				His->OnTrafficDriverOut = nullptr;
				His->SetBrokenDown(false);
			}
			else
			{
				His->Destroy();
			}
		}
	}

	virtual FVector GetPlace() const override { return Car.IsValid() ? Car->GetActorLocation() : FVector::ZeroVector; }

	/** For tests: which one it is */
	int32 GetFault() const { return Fault; }

private:
	enum class EStep : uint8
	{
		Waits,
		Works,
		Thanks,
		Angry,
		Leaves
	};

	/** From the space of the car, on the road */
	FVector OnCar(const FVector& Local) const
	{
		return Car->GetActorTransform().TransformPosition(FVector(Local.X, Local.Y, Local.Z + HasanCarShape::GroundHeight));
	}

	void Choose(int32 Row)
	{
		if (Row < 0 || !Owner.IsValid() || !Car.IsValid())
		{
			return;
		}
		if (Row < NumFixes && (Tried & (1 << Row)) != 0)
		{
			return;
		}
		Choice = Row;
		Step = EStep::Works;
		Time = 0.f;
		if (Row == NumFixes)
		{
			Events.Talk(TEXT("RoadRip"), RoadRipLines, Owner.Get());
		}
	}

	void Judge()
	{
		AHasanCharacter* Hasan = Events.GetHasan();
		Time = 0.f;
		if (Choice == NumFixes)
		{
			// Whoever wears a tie knows least about cars
			const float Chance = Kind == PersonModels::Manager || Kind == PersonModels::Office ? 0.75f : 0.4f;
			if (FMath::FRand() < Chance)
			{
				Events.Talk(TEXT("RoadRipGood"), RoadRipGoodLines, Owner.Get());
				Hasan->Wallet->AddCash(RoadRipPrice);
				Repaired();
				return;
			}
			Events.Talk(TEXT("RoadRipBad"), RoadRipBadLines, Owner.Get());
			GetAngry();
			return;
		}
		if (Choice == Fault)
		{
			const FTalkLine Lines[] = { RoadFixes[Fault].Done, RoadThanksLines[FMath::RandRange(0, 1)] };
			Events.Talk(*FString::Printf(TEXT("RoadDone%d"), Fault + 1), Lines, Owner.Get());
			// The first idea is worth more than the third one
			Events.NoteGood(Tried == 0 ? 10 * FMath::RandRange(5, 9) : 20, nullptr);
			Hasan->Weapons->Say(Tried == 0 ? TEXT("Repaired at the first try. Herr Bünzli would nearly say something nice") : TEXT("Repaired. In the end"));
			Repaired();
			return;
		}
		Tried |= 1 << Choice;
		const FVector Engine = Car->GetActorTransform().TransformPosition(RoadEngine);
		if (ACrashEffects* Effects = ACrashEffects::Get(Events.GetWorld()))
		{
			Effects->AddSparks(Engine + FVector(0.0, 0.0, 20.0), FVector::UpVector, FVector::ZeroVector, 14);
			Effects->AddSmoke(Engine + FVector(0.0, 0.0, 30.0), FVector::ZeroVector, 0.5f);
		}
		UHasanWeaponsComponent::PlayAt(Events.GetWorld(), EGunSound::Zap, Engine, 0.8f);
		if (++Mistakes < 2)
		{
			Events.TalkOne(TEXT("RoadWrong"), RoadWrongLines, Owner.Get());
			Step = EStep::Waits;
			return;
		}
		Events.Talk(TEXT("RoadRuined"), RoadRuinedLines, Owner.Get());
		if (ACrashEffects* Effects = ACrashEffects::Get(Events.GetWorld()))
		{
			for (int32 Index = 0; Index < 5; ++Index)
			{
				Effects->AddFlame(Engine + FMath::VRand() * 25.0, FVector(0.0, 0.0, 180.0), 26.f);
			}
		}
		GetAngry();
	}

	void Repaired()
	{
		Step = EStep::Thanks;
		Car->SetBrokenDown(false);
		Car->Damage->PropBonnet(false);
		Owner->Play(EPersonAct::None);
	}

	void GetAngry()
	{
		Step = EStep::Angry;
		Time = 0.f;
		// Somebody from the story does not hit anybody. Somebody from the street does
		AHasanCharacter* Hasan = Events.GetHasan();
		const FVector Here = Owner->GetActorLocation() - FVector(0.0, 0.0, 92.0);
		const float Yaw = static_cast<float>(Owner->GetActorRotation().Yaw);
		Owner->Destroy();
		if (ACitizen* Furious = Events.GetStreet()->Make(Here, Yaw, Kind, 0, static_cast<int32>(ETemper::Brave), 0))
		{
			Furious->GetAngryAt(Hasan, TEXT("Ich will min Götti-Bueb gseh: dä isch Awalt!"));
		}
	}

	void DriveAway()
	{
		TArray<FVector> Points;
		TArray<float> Paces;
		FTransform Somewhere;
		const APolice* Police = APolice::Find(Events.GetWorld());
		AHasanCar* His = Car.Get();
		if (!Police || !Police->FindRoad(His->GetActorLocation(), 90.0, 500.0, Somewhere) || !Police->FindWay(His->GetActorLocation(), His->GetActorForwardVector(), Somewhere.GetLocation(), Points, Paces) || Points.Num() < 2)
		{
			Step = EStep::Angry; // stays there, and is happy anyway
			Time = 0.f;
			return;
		}
		Step = EStep::Leaves;
		Pilot.SetRoute(MoveTemp(Points), MoveTemp(Paces));
		Owner->TakeWheel(His);
		AStreetEvents* Director = &Events;
		const TWeakObjectPtr<AMate> Somebody = Owner;
		const int32 Who = Kind;
		His->OnTrafficDriverOut = [Director, Somebody, Who](AHasanCar& Taken, AHasanCharacter&)
		{
			ACitizen* Victim = Director->GetStreet()->Make(Taken.GetActorLocation(), static_cast<float>(Taken.GetActorRotation().Yaw), Who, 0, static_cast<int32>(ETemper::Scared), 0);
			if (Somebody.IsValid())
			{
				Somebody->Destroy();
			}
			Taken.SetChauffeur(nullptr);
			Taken.SeatDriver(Victim);
		};
		His->SetTrafficDriver(true);
	}

	EStep Step = EStep::Waits;
	float Time = 0.f;
	float SteamPause = 0.f;
	int32 Kind = 0;
	int32 Fault = 0;
	int32 Choice = 0;
	int32 Tried = 0;
	int32 Mistakes = 0;
	bool bCalled = false;
	bool bAsked = false;
	bool bStolen = false;
	TWeakObjectPtr<AHasanCar> Car;
	TWeakObjectPtr<AMate> Owner;
	FCarPilot Pilot;
};

// ---------------------------------------------------------------------------------------------
// Hitchhikers
// ---------------------------------------------------------------------------------------------

namespace
{
	enum class EHitcher : uint8
	{
		/** Wants to go to Bern, or anywhere */
		Student,
		/** Knows what the cows are up to */
		Prophet,
		/** Has a pistol below the sign */
		Robber,
		/** There are nearly two of them */
		Mother,
		Num
	};

	struct FHitcher
	{
		int32 Kind;
		const FAutoModel* Sign;
		const TCHAR* Marker;
		TArrayView<const FTalkLine> In;
		TArrayView<const FTalkLine> Chat;
		TArrayView<const FTalkLine> Out;
	};

	const FTalkLine StudentIn[] = {
		{ ESpeaker::Stranger, TEXT("Merci! I stand here since Tuesday. Is it still Tuesday?") },
		{ ESpeaker::Hasan, TEXT("Where do you have to go?") },
		{ ESpeaker::Stranger, TEXT("Bern. Or that way. I study philosophy, it does not matter.") } };
	const FTalkLine StudentChat[] = {
		{ ESpeaker::Stranger, TEXT("If nobody sees us overtake on the right, did we overtake on the right?") },
		{ ESpeaker::Hasan, TEXT("Yes. 250 francs, says the camera.") },
		{ ESpeaker::Stranger, TEXT("The camera is only an opinion.") },
		{ ESpeaker::Hasan, TEXT("Do you have money for petrol?") },
		{ ESpeaker::Stranger, TEXT("I have a very good question instead.") } };
	const FTalkLine StudentOut[] = {
		{ ESpeaker::Stranger, TEXT("Here is good. Everywhere is good. Take this, it is half a sandwich and a five-franc coin. In this order.") } };

	const FTalkLine ProphetIn[] = {
		{ ESpeaker::Stranger, TEXT("Drive. Do not look at the cows.") },
		{ ESpeaker::Hasan, TEXT("What about the cows?") },
		{ ESpeaker::Stranger, TEXT("They all look in the same direction. ALWAYS. Ask yourself who tells them.") } };
	const FTalkLine ProphetChat[] = {
		{ ESpeaker::Stranger, TEXT("The holes in the cheese get smaller. Where do the holes go? WHO HAS THE HOLES?") },
		{ ESpeaker::Hasan, TEXT("I am going to turn the radio on.") },
		{ ESpeaker::Stranger, TEXT("The mountains are hollow, that is official. But why do they never say what is in there?") },
		{ ESpeaker::Hasan, TEXT("The army. And cheese.") },
		{ ESpeaker::Stranger, TEXT("...You know too much. I like you.") } };
	const FTalkLine ProphetOut[] = {
		{ ESpeaker::Stranger, TEXT("Here. The bell signal is weak here. Take these 20 francs, but do not fold them. They can hear it.") } };

	const FTalkLine RobberIn[] = {
		{ ESpeaker::Stranger, TEXT("Nice car. Very nice. Is it yours?") },
		{ ESpeaker::Hasan, TEXT("It is complicated.") },
		{ ESpeaker::Stranger, TEXT("I like complicated.") } };
	const FTalkLine RobberDraws[] = {
		{ ESpeaker::Stranger, TEXT("So. This here is a pistol. You stop at the side now, nice and slowly, and I take your wallet.") },
		{ ESpeaker::Hasan, TEXT("There are eleven francs in it and a loyalty card for kebab.") },
		{ ESpeaker::Stranger, TEXT("How many stamps?") } };
	const FTalkLine RobberFast[] = {
		{ ESpeaker::Stranger, TEXT("What are you doing? SLOW DOWN! I SHOOT!") },
		{ ESpeaker::Hasan, TEXT("Then shoot. And then you explain it to the tree.") } };
	const FTalkLine RobberGivesUp[] = {
		{ ESpeaker::Stranger, TEXT("OKAY! OKAY! It is not even loaded, it belongs to my brother! Let me OUT! Here, money! For the petrol!") } };
	const FTalkLine RobberWaits[] = { { ESpeaker::Stranger, TEXT("I count to three! One! ...Does two have a W?") } };
	const FTalkLine RobberOut[] = {
		{ ESpeaker::Stranger, TEXT("The wallet. Thank you. And drive carefully, there are a lot of criminals around.") } };

	const FTalkLine MotherIn[] = {
		{ ESpeaker::Stranger, TEXT("HOSPITAL! NOW! It is coming!") },
		{ ESpeaker::Hasan, TEXT("What is coming?") },
		{ ESpeaker::Stranger, TEXT("THE POST, YOU IDIOT! THE BABY!") } };
	const FTalkLine MotherChat[] = {
		{ ESpeaker::Stranger, TEXT("FASTER! There are no speed limits today!") },
		{ ESpeaker::Hasan, TEXT("That is what I always say! Breathe! In! Out! Or the other way round!") },
		{ ESpeaker::Stranger, TEXT("My husband takes the TRAIN! He has a half-fare card, he says! IT IS WORTH IT, he says!") } };
	const FTalkLine MotherOut[] = {
		{ ESpeaker::Stranger, TEXT("We are there! You are a hero! What is your name?") },
		{ ESpeaker::Hasan, TEXT("Hasan.") },
		{ ESpeaker::Stranger, TEXT("Then it is called Hasan. Even if it is a girl!") } };
	const FTalkLine MotherLate[] = {
		{ ESpeaker::Stranger, TEXT("Too late. It is here. It is a boy. And your seat is... do you have a towel?") },
		{ ESpeaker::Hasan, TEXT("That was MY seat.") },
		{ ESpeaker::Stranger, TEXT("We call him Stau. After the reason.") } };

	const FTalkLine HitchKnock[] = {
		{ ESpeaker::Stranger, TEXT("Where did you learn to drive? In a washing machine?") },
		{ ESpeaker::Stranger, TEXT("On foot I would be slower. But I would be THERE.") } };
	const FTalkLine HitchOnFoot[] = {
		{ ESpeaker::Hasan, TEXT("Where do you want to go?") },
		{ ESpeaker::Stranger, TEXT("There where a car goes. You do not have one. I see that from here.") } };
	const FTalkLine HitchPolice[] = { { ESpeaker::Stranger, TEXT("Is that blue light for US? ...I think I walk.") } };

	const FHitcher Hitchers[] = {
		{ PersonModels::Casual, &AutoData_SignBern::Model, TEXT("Bern, or here"), StudentIn, StudentChat, StudentOut },
		{ PersonModels::Senior, &AutoData_SignAway::Model, TEXT("Away from the cows"), ProphetIn, ProphetChat, ProphetOut },
		{ PersonModels::Worker, &AutoData_SignSea::Model, TEXT("The sea. He says"), RobberIn, RobberDraws, RobberOut },
		{ PersonModels::Manager, &AutoData_SignHospital::Model, TEXT("Hospital"), MotherIn, MotherChat, MotherOut } };
	static_assert(UE_ARRAY_COUNT(Hitchers) == static_cast<int32>(EHitcher::Num));

	constexpr double HitchStops = 1200.0;
	constexpr float RobberDrawsAt = 13.f;
	constexpr float RobberFastKmh = 85.f;
}

class FHitchEvent : public FStreetEvent
{
public:
	explicit FHitchEvent(AStreetEvents& InEvents) : FStreetEvent(InEvents) {}

	virtual bool Begin(const FTransform& Ground) override
	{
		static int32 LastWho = -1;
		const int32 Num = static_cast<int32>(EHitcher::Num);
		LastWho = LastWho < 0 ? FMath::RandRange(0, Num - 1) : (LastWho + FMath::RandRange(1, Num - 1)) % Num;
		return BeginAs(static_cast<EHitcher>(LastWho), Ground);
	}

	bool BeginAs(EHitcher NewWho, const FTransform& Ground)
	{
		Who = NewWho;
		UWorld* World = Events.GetWorld();
		Road = Ground;
		const FHitcher& Data = GetData();
		Place = Events.GetStory()->FindGround(Ground.TransformPosition(FVector(0.0, 325.0, 30.0)));
		Yaw = static_cast<float>(Ground.Rotator().Yaw) + 180.f;
		AMate* Somebody = AMate::Make(World, Data.Kind, Place, Yaw, Who == EHitcher::Robber ? 1 : 0);
		if (!Somebody)
		{
			return false;
		}
		Rider = Somebody;
		Sign = AStreetProp::Put(World, *Data.Sign, FTransform(FRotator(0.0, Yaw, 0.0), Place + FVector(0.0, 0.0, 110.0)));
		return true;
	}

	virtual void Tick(float DeltaSeconds) override
	{
		Time += DeltaSeconds;
		AMate* Somebody = Rider.Get();
		if (!Somebody || Somebody->IsDead() || Somebody->GetState() == ECitizenState::Wounded)
		{
			DropSign();
			bOver = true;
			return;
		}
		AHasanCar* His = Events.GetStory()->GetHisCar();
		if (Step == EStep::Waits)
		{
			Wait(*Somebody, His);
			return;
		}
		if (Step == EStep::Leaves)
		{
			bOver = Time > 14.f && !Events.GetStreet()->IsInView(Somebody->GetActorLocation());
			return;
		}
		Ride(*Somebody, His, DeltaSeconds);
	}

	virtual FString GetHint(const AHasanCharacter& Hasan) const override
	{
		const bool bHere = Step == EStep::Waits && !bToldNo && Rider.IsValid() && (Hasan.GetActorLocation() - Rider->GetActorLocation()).Size() < 220.0;
		return bHere ? FString(TEXT("E / D-pad right: ask")) : FString();
	}

	virtual bool Use(AHasanCharacter& Hasan) override
	{
		if (GetHint(Hasan).IsEmpty())
		{
			return false;
		}
		bToldNo = true;
		Events.Talk(TEXT("HitchOnFoot"), HitchOnFoot, Rider.Get());
		return true;
	}

	virtual bool GetMarker(FMissionMarker& Out) const override
	{
		if (Step != EStep::Rides || !bHasGoal || bDrawn)
		{
			return false;
		}
		Out.Place = Goal.GetLocation();
		Out.Name = Who == EHitcher::Mother ? FString::Printf(TEXT("Hospital, %d s"), FMath::Max(0, FMath::CeilToInt32(TimeLeft))) : FString(GetData().Marker);
		return true;
	}

	virtual void End() override
	{
		DropSign();
		if (Rider.IsValid())
		{
			Rider->Destroy();
		}
	}

	virtual FVector GetPlace() const override { return Rider.IsValid() ? Rider->GetActorLocation() : Place; }

private:
	enum class EStep : uint8
	{
		Waits,
		Rides,
		Leaves
	};

	const FHitcher& GetData() const { return Hitchers[static_cast<int32>(Who)]; }

	void DropSign()
	{
		if (Sign.IsValid())
		{
			Sign->Destroy();
		}
	}

	void Wait(AMate& Somebody, AHasanCar* His)
	{
		const APolice* Police = APolice::Find(Events.GetWorld());
		const bool bHunted = Police && Police->GetStars() > 0;
		if (Somebody.IsRiding() && His && Somebody.GetRide() == His)
		{
			DropSign();
			Step = EStep::Rides;
			Time = 0.f;
			ChatTime = 0.f;
			const double Far = Who == EHitcher::Mother ? 600.0 : 350.0;
			bHasGoal = Police && (Police->FindRoad(Place, Far, 1100.0, Goal) || Police->FindRoad(Place, 0.3 * Far, 1100.0, Goal) || Police->FindRoad(Place, 40.0, 1100.0, Goal));
			TimeLeft = 28.f + static_cast<float>((Goal.GetLocation() - Place).Size2D()) / 1050.f;
			His->TakeKnock();
			Events.Talk(*FString::Printf(TEXT("Hitch%dIn"), static_cast<int32>(Who) + 1), GetData().In, &Somebody);
			return;
		}
		const double Far = His ? (His->GetActorLocation() - Somebody.GetActorLocation()).Size2D() : 1.0e9;
		if (His && !bHunted && Far < HitchStops && FMath::Abs(His->GetSpeedKmh()) < 9.f && (!His->GetPassenger() || His->GetPassenger() == &Somebody) && !His->IsRidingAlong())
		{
			Somebody.Play(EPersonAct::None);
			Somebody.Follow();
			if (Sign.IsValid())
			{
				Sign->Show(false);
			}
			return;
		}
		if (Somebody.IsRiding() || Somebody.GetRide())
		{
			return; // on the way through the door
		}
		// ---- Stands there, and holds the sign up to every car ----
		const FVector Home = Place + FVector(0.0, 0.0, 92.0);
		if ((Somebody.GetActorLocation() - Home).Size2D() > 60.0)
		{
			Somebody.WalkTo({ Place }, 160.f);
			return;
		}
		const FVector Cars = Road.TransformPosition(FVector(-1500.0, 260.0, 120.0));
		Somebody.Stay(&Cars);
		Somebody.Play(EPersonAct::Thumb);
		if (Sign.IsValid())
		{
			Sign->Show(true);
			const FRotator Turn(4.0, Somebody.GetActorRotation().Yaw - 8.0, 0.0);
			Sign->MoveTo(FTransform(Turn, Somebody.GetActorLocation() + FRotator(0.0, Somebody.GetActorRotation().Yaw, 0.0).RotateVector(FVector(35.0, -6.0, 17.0))));
		}
		if (Who == EHitcher::Mother && !bCalled && (Events.GetStreet()->GetHasanPlace() - Home).Size() < 2500.0)
		{
			bCalled = true;
			Somebody.Say(TEXT("HALTE SIE AA! ES CHUNNT!"), 4.f);
		}
	}

	void Ride(AMate& Somebody, AHasanCar* His, float DeltaSeconds)
	{
		const AHasanCar* Seat = Somebody.GetRide();
		if (!Somebody.IsRiding() || !Seat || His != Seat)
		{
			// Hasan has left the car, or they have been thrown out of it
			AloneTime += DeltaSeconds;
			if (AloneTime > 12.f)
			{
				GoAway(Somebody, true);
			}
			return;
		}
		AloneTime = 0.f;
		TimeLeft -= DeltaSeconds;
		ChatTime += DeltaSeconds;
		FMissionTalk& Mouth = Events.GetStory()->Talk;
		const float Kmh = FMath::Abs(His->GetSpeedKmh());
		const float Knock = His->TakeKnock();
		if (Who == EHitcher::Robber)
		{
			Rob(Somebody, *His, Kmh, Knock, DeltaSeconds);
			return;
		}
		if (Knock > 420.f && ChatTime > 6.f && !Mouth.IsBusy())
		{
			ChatTime = 0.f;
			Events.TalkOne(TEXT("HitchKnock"), HitchKnock, &Somebody);
		}
		if (!bChatted && Time > 14.f && !Mouth.IsBusy())
		{
			bChatted = true;
			Events.Talk(*FString::Printf(TEXT("Hitch%dChat"), static_cast<int32>(Who) + 1), GetData().Chat, &Somebody);
		}
		const APolice* Police = APolice::Find(Events.GetWorld());
		if (Who != EHitcher::Mother && Police && Police->GetStars() > 1)
		{
			if (!bScared)
			{
				bScared = true;
				Events.Talk(TEXT("HitchPolice"), HitchPolice, &Somebody);
			}
			if (Kmh < 6.f)
			{
				GoAway(Somebody, false);
			}
			return;
		}
		if (Who == EHitcher::Mother && TimeLeft <= 0.f && !bLate)
		{
			bLate = true;
			Events.Talk(TEXT("Hitch4Late"), MotherLate, &Somebody);
		}
		if (!bHasGoal)
		{
			bHasGoal = Time > 40.f;
			Goal = His->GetActorTransform();
			return;
		}
		if (Kmh > 6.f || (!bLate && (His->GetActorLocation() - Goal.GetLocation()).Size2D() > 1100.0))
		{
			return;
		}

		// ---- There ----
		if (!bLate)
		{
			Events.Talk(*FString::Printf(TEXT("Hitch%dOut"), static_cast<int32>(Who) + 1), GetData().Out, &Somebody);
		}
		switch (Who)
		{
		case EHitcher::Student: Events.NoteGood(5, TEXT("CHF 5 and half a sandwich. The other half has thought about it")); break;
		case EHitcher::Prophet: Events.NoteGood(20, TEXT("CHF 20, not folded")); break;
		case EHitcher::Mother:
			if (bLate)
			{
				Events.NoteGood(0, TEXT("A healthy boy. The seat did not make it"));
			}
			else
			{
				Events.NoteGood(150, TEXT("CHF 150, and somebody has your name now"));
			}
			break;
		default: break;
		}
		GoAway(Somebody, false);
	}

	void Rob(AMate& Somebody, AHasanCar& His, float Kmh, float Knock, float DeltaSeconds)
	{
		AHasanCharacter* Hasan = Events.GetHasan();
		if (!bDrawn)
		{
			if (Time > RobberDrawsAt && !Events.GetStory()->Talk.IsBusy())
			{
				bDrawn = true;
				Time = 0.f;
				Events.Talk(TEXT("Hitch3Draws"), RobberDraws, &Somebody);
			}
			return;
		}
		if (!bGivesUp)
		{
			Somebody.AimAt(Hasan->GetActorLocation() + FVector(0.0, 0.0, 45.0), false);
		}

		// ---- He has not put his belt on ----
		if (Knock > 750.f)
		{
			His.Damage->SmashWindow(FVector(60.0, 0.0, 50.0));
			const FVector Out = His.GetActorTransform().TransformPosition(FVector(215.0, 30.0, 70.0));
			const FVector Speed = His.GetVelocity() * 0.4 + His.GetActorForwardVector() * 650.0 + FVector(0.0, 0.0, 260.0);
			const float Turn = static_cast<float>(His.GetActorRotation().Yaw);
			His.SetPassenger(nullptr);
			Somebody.Destroy();
			// From here on he is only somebody who lies on the road
			if (ACitizen* Flier = Events.GetStreet()->Make(Out - FVector(0.0, 0.0, 92.0), Turn, GetData().Kind, 0, static_cast<int32>(ETemper::Scared), 0))
			{
				Flier->SetPurse(60, nullptr);
				Flier->Toss(Speed);
			}
			UHasanWeaponsComponent::PlayAt(Events.GetWorld(), EGunSound::ScreamMale, Out, 1.f);
			Hasan->Weapons->Say(TEXT("Click it or ticket, says the poster"));
			Step = EStep::Leaves;
			Time = 100.f;
			return;
		}

		// ---- Nobody shoots a driver at that speed ----
		if (!bGivesUp)
		{
			FastTime = Kmh > RobberFastKmh ? FastTime + DeltaSeconds : FMath::Max(0.f, FastTime - DeltaSeconds);
			if (FastTime > 1.2f && !bShouted)
			{
				bShouted = true;
				Events.Talk(TEXT("Hitch3Fast"), RobberFast, &Somebody);
			}
			if (FastTime > 6.f)
			{
				bGivesUp = true;
				Somebody.Stay();
				Events.Talk(TEXT("Hitch3GivesUp"), RobberGivesUp, &Somebody);
				Hasan->Wallet->AddCash(80);
				Hasan->Weapons->Say(TEXT("CHF 80 for the petrol. Stop somewhere and let him out"));
			}
		}
		StandTime = Kmh < 6.f ? StandTime + DeltaSeconds : 0.f;
		if (StandTime > 1.2f)
		{
			if (!bGivesUp)
			{
				const int32 Taken = FMath::Min(300, FMath::RoundToInt32(0.5f * Hasan->Wallet->GetCash()));
				Events.Talk(TEXT("Hitch3Out"), RobberOut, &Somebody);
				if (Taken > 0)
				{
					Hasan->Wallet->AddCash(-Taken);
					Somebody.SetPurse(Taken, nullptr);
					Hasan->Weapons->Say(*FString::Printf(TEXT("He has %s of yours. He is on foot. You are not"), *UHasanWalletComponent::ToText(Taken)));
				}
			}
			GoAway(Somebody, true);
			return;
		}
		if (bGivesUp || FastTime > 0.5f)
		{
			return;
		}
		if (Time > 16.f && !bCounted)
		{
			bCounted = true;
			Events.Talk(TEXT("Hitch3Waits"), RobberWaits, &Somebody);
		}
		if (Time > 24.f)
		{
			Time = 19.f;
			UHasanWeaponsComponent::PlayAt(Events.GetWorld(), EGunSound::Pistol, Hasan->GetActorLocation(), 0.9f);
			Hasan->Health->Hurt(21.f);
			Hasan->ShakeCamera(0.5f);
		}
	}

	void GoAway(AMate& Somebody, bool bRuns)
	{
		Step = EStep::Leaves;
		Time = 0.f;
		const FTransform Here = Somebody.GetRide() ? Somebody.GetRide()->GetActorTransform() : Somebody.GetActorTransform();
		if (Somebody.IsRiding())
		{
			Somebody.GetOut();
		}
		const float Pace = bRuns ? 430.f : 150.f;
		Somebody.WalkTo({ Here.TransformPosition(FVector(-60.0, 330.0, 0.0)), Here.TransformPosition(FVector(-3500.0, 380.0, 0.0)) }, Pace);
		Somebody.Play(EPersonAct::None);
	}

	EHitcher Who = EHitcher::Student;
	EStep Step = EStep::Waits;
	FTransform Road;
	FVector Place = FVector::ZeroVector;
	float Yaw = 0.f;
	FTransform Goal;
	bool bHasGoal = false;
	float Time = 0.f;
	float TimeLeft = 0.f;
	float ChatTime = 0.f;
	float AloneTime = 0.f;
	float FastTime = 0.f;
	float StandTime = 0.f;
	bool bToldNo = false;
	bool bCalled = false;
	bool bChatted = false;
	bool bScared = false;
	bool bLate = false;
	bool bDrawn = false;
	bool bShouted = false;
	bool bGivesUp = false;
	bool bCounted = false;
	TWeakObjectPtr<AMate> Rider;
	TWeakObjectPtr<AStreetProp> Sign;
};

TUniquePtr<FStreetEvent> StreetEvents::MakeBreakdown(AStreetEvents& Events)
{
	return MakeUnique<FBreakdownEvent>(Events);
}

TUniquePtr<FStreetEvent> StreetEvents::MakeHitchhiker(AStreetEvents& Events)
{
	return MakeUnique<FHitchEvent>(Events);
}

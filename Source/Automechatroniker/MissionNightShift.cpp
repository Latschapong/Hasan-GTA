// Grand Theft Automechatroniker

#include "MissionNightShift.h"
#include "AutoGameMode.h"
#include "AutoModel.h"
#include "CarWash.h"
#include "CrashEffects.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWeapons.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "PoliceCar.h"
#include "Tiefgarage.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/RoofSign.inl"

namespace
{
	/** Seconds for one wheel with five nuts, and for the exhaust tip */
	constexpr float WheelWork = 6.f;
	constexpr float TipWork = 7.5f;
	/** The meter: 1 = she is awake. Per second while he works, in the dark */
	constexpr float WorkNoise = 0.013f;
	constexpr float DropNoise = 0.045f;
	constexpr float SqueakNoise = 0.075f;
	/** How long a squeak lasts, and how quickly one has to let go (s) */
	constexpr float SqueakLength = 1.f;
	constexpr float SqueakGrace = 0.42f;
	/** The patrol needs so long (s) */
	constexpr float PatrolTime = 60.f;
	constexpr double WorkReach = 95.0;

	const FTalkLine PlanLines1[] = {
		{ ESpeaker::Buenzli, TEXT("Ademi. The broom moves in straight lines. Like the Swiss railway. Not like a tram on Street Parade day.") },
		{ ESpeaker::Hasan, TEXT("Jawohl, Herr Bünzli.") } };
	const FTalkLine PlanLines2[] = {
		{ ESpeaker::Buenzli, TEXT("And Meier! If you bring the flamethrower to work again, I call the army. Again.") },
		{ ESpeaker::Kevin, TEXT("It's not a flamethrower, Herr Bünzli, it's a weed burner. For weeds.") },
		{ ESpeaker::Kevin, TEXT("...Human weeds.") } };
	const FTalkLine PlanLines3[] = {
		{ ESpeaker::Kevin, TEXT("Okay, Brüetsch. Side hustle. My guy in Dietikon pays 400 for Göppel R wheels. There's one in your Tiefgarage. Every night. Same spot.") },
		{ ESpeaker::Kevin, TEXT("Owner is a Schafseckel who parks across two spaces. God wants us to do this.") } };
	const FTalkLine PlanLines4[] = {
		{ ESpeaker::Hasan, TEXT("Kevin. That's my Tiefgarage. I sleep there. In my Opel.") },
		{ ESpeaker::Kevin, TEXT("Exactly. Home advantage.") },
		{ ESpeaker::Hasan, TEXT("If Frau Hufschmid hears one sound after 22:00 she calls the police. She called them on me for snoring. In my own car.") } };
	const FTalkLine PlanLines5[] = {
		{ ESpeaker::Kevin, TEXT("Relax. We're quiet. Swiss ninjas. I even brought a silencer. For the angle grinder. I made it myself. Out of a Thermos.") },
		{ ESpeaker::Hasan, TEXT("...400?") },
		{ ESpeaker::Kevin, TEXT("Each.") } };
	const FTalkLine PlanLines6[] = {
		{ ESpeaker::Hasan, TEXT("That's two months of Lehrlingslohn. For one night. We take Bünzli's courtesy car. He never checks the kilometres.") },
		{ ESpeaker::Kevin, TEXT("He checks the kilometres every morning, bro.") },
		{ ESpeaker::Hasan, TEXT("Then we bring it back before morning.") } };

	const FTalkLine DriveLines[] = {
		{ ESpeaker::Kevin, TEXT("Number 14. I love that house. It smells like floor polish and fear.") },
		{ ESpeaker::Hasan, TEXT("That's me. I smell like that.") },
		{ ESpeaker::Kevin, TEXT("Did you know that Heidi can open doors now? The goat. She let herself into the neighbour's kitchen.") },
		{ ESpeaker::Hasan, TEXT("Whose neighbour? You live in a caravan.") },
		{ ESpeaker::Kevin, TEXT("Exactly. Mystery, Brüetsch.") } };

	const FTalkLine ArriveLines[] = {
		{ ESpeaker::Kevin, TEXT("\"No repairs in the garage.\" We're not repairing. We're un-repairing.") },
		{ ESpeaker::Hasan, TEXT("Sneak below the light sensors. And turn off your phone.") },
		{ ESpeaker::Kevin, TEXT("I'm going live though. 212 followers, Hasan. They deserve to see history.") },
		{ ESpeaker::Hasan, TEXT("Kevin.") },
		{ ESpeaker::Kevin, TEXT("Fine. Story only. 24 hours. Then it's gone forever.") } };

	const FTalkLine WheelLines[4][1] = {
		{ { ESpeaker::Kevin, TEXT("This is the most Swiss crime ever, Brüetsch. We're using a torque wrench. I'm getting emotional.") } },
		{ { ESpeaker::Hasan, TEXT("This car has a nicer life than me. This car has a better pension than me.") } },
		{ { ESpeaker::Kevin, TEXT("Chat, if this guy comes down now, I'm stabbing his tyres AND his feelings.") } },
		{ { ESpeaker::Hasan, TEXT("Lefty loosey, Kevin. LEFTY. Gopferdammi, don't tighten it again!") } } };

	const FTalkLine LightLines[] = { { ESpeaker::Hasan, TEXT("The light. Now everything echoes twice as loud. Don't ask me why, it's a Swiss garage.") } };
	const FTalkLine FuseLines[] = { { ESpeaker::Kevin, TEXT("You turned off the fuse? Brüetsch. You could have been a real electrician.") } };
	const FTalkLine GrinderLines[] = {
		{ ESpeaker::Kevin, TEXT("The exhaust is mine. Watch this. German engineering, Swiss silence.") } };
	const FTalkLine GrinderTakenLines[] = {
		{ ESpeaker::Hasan, TEXT("Give me that. We do it by hand.") },
		{ ESpeaker::Kevin, TEXT("You never let me have a hobby.") } };
	const FTalkLine GrinderBangLines[] = { { ESpeaker::Kevin, TEXT("...Okay. That was loud.") } };
	const FTalkLine QuietLines[] = {
		{ ESpeaker::Hasan, TEXT("That's everything. Into the car. Close the door like it's a library.") },
		{ ESpeaker::Kevin, TEXT("(whispering) I have never been this quiet. I think I'm getting sick.") } };
	const FTalkLine HurryLines[] = {
		{ ESpeaker::Hasan, TEXT("She's awake! Get the rest off, it doesn't matter any more!") },
		{ ESpeaker::Kevin, TEXT("Finally! Jazz hands, Brüetsch!") } };

	const FTalkLine PhoneLines1[] = {
		{ ESpeaker::Hufschmid, TEXT("Grüezi, police? Hufschmid, number 14. I want to report a noise disturbance. It is 23:52. The Nachtruhe began at 22:00.") },
		{ ESpeaker::Hufschmid, TEXT("That is one hour and fifty-two minutes of violation.") },
		{ ESpeaker::Dispatcher, TEXT("Is anyone in danger, Frau Hufschmid?") } };
	const FTalkLine PhoneLines2[] = {
		{ ESpeaker::Hufschmid, TEXT("Somebody is using a tool in the Einstellhalle. On a weekday. I have written it in my book.") },
		{ ESpeaker::Dispatcher, TEXT("(sighs) We'll send a patrol.") },
		{ ESpeaker::Hufschmid, TEXT("Also, the Ademi boy put a PET bottle in the glass recycling in March. Please note that too.") } };

	const FTalkLine EscapeLines1[] = {
		{ ESpeaker::Braendli, TEXT("Police! Whoever is in there: you are parked in a visitor spot without a permit!") },
		{ ESpeaker::Kevin, TEXT("Bro, he's after the parking.") } };
	const FTalkLine EscapeLines2[] = {
		{ ESpeaker::Hasan, TEXT("Get in the car. Now.") },
		{ ESpeaker::Kevin, TEXT("Nah. I got this.") } };
	const FTalkLine EscapeLines3[] = { { ESpeaker::Kevin, TEXT("TRITTST IM MORGENROT DAHER!!!") } };
	const FTalkLine EscapeLines4[] = { { ESpeaker::Hufschmid, TEXT("NACHTRUHE!") } };
	const FTalkLine EscapeLines6[] = {
		{ ESpeaker::Hasan, TEXT("KEVIN. IN THE CAR. NOW. Pička ti materina!") },
		{ ESpeaker::Kevin, TEXT("Bro, did you see that?! That was the best night of my life!") } };

	const FTalkLine NightChaseLines[] = {
		{ ESpeaker::Kevin, TEXT("Left! No, Swiss left! The roundabout! Hit the roundabout! Drive THROUGH the roundabout!") },
		{ ESpeaker::Hasan, TEXT("Why do we have forty roundabouts in one Gemeinde?! Who builds this shit?!") },
		{ ESpeaker::Braendli, TEXT("Suspect vehicle: white, \"Garage Bünzli AG\" on the roof. Very hard to identify. Also the passenger was on fire.") },
		{ ESpeaker::Kevin, TEXT("I was only a little bit on fire!") },
		{ ESpeaker::Hasan, TEXT("She shot at us. With an army rifle. In a dressing gown.") },
		{ ESpeaker::Kevin, TEXT("I think I'm in love.") } };
	const FTalkLine NightLostLines[] = {
		{ ESpeaker::Kevin, TEXT("They're gone! Brüetsch, they're gone! To Edi!") },
		{ ESpeaker::Hasan, TEXT("I live there, Kevin. I LIVE there.") },
		{ ESpeaker::Kevin, TEXT("Then act surprised tomorrow.") } };
	const FTalkLine SilentDriveLines[] = {
		{ ESpeaker::Kevin, TEXT("We did it. Nobody saw us. No fire, no police, nothing.") },
		{ ESpeaker::Kevin, TEXT("That was the worst night of my life.") },
		{ ESpeaker::Hasan, TEXT("That's called a plan, Kevin. That's how it feels when it works.") },
		{ ESpeaker::Kevin, TEXT("Can I at least burn a bin on the way?") },
		{ ESpeaker::Hasan, TEXT("No.") } };

	const FTalkLine EdiLines1[] = {
		{ ESpeaker::Edi, TEXT("Hasan! Cousin! You never call, you never visit, and now you bring me wheels at one in the morning. Mama will be so proud.") },
		{ ESpeaker::Hasan, TEXT("Don't tell Mama.") } };
	const FTalkLine EdiLines2[] = {
		{ ESpeaker::Edi, TEXT("I tell Mama nothing. Mama finds out on her own. Like God.") } };
	const FTalkLine EdiLinesFull[] = {
		{ ESpeaker::Edi, TEXT("Four wheels, one exhaust tip. 1600. Minus my fee, minus the car wash, minus Kevin's influencer discount...") },
		{ ESpeaker::Kevin, TEXT("I didn't ask for that.") },
		{ ESpeaker::Edi, TEXT("That's why it's a discount. 400 for you, cousin.") } };
	const FTalkLine EdiLinesLess[] = {
		{ ESpeaker::Edi, TEXT("That's not everything, cousin. What is this, a tricycle? Minus my fee, minus the car wash, minus Kevin's influencer discount...") },
		{ ESpeaker::Kevin, TEXT("I didn't ask for that.") },
		{ ESpeaker::Edi, TEXT("That's why it's a discount. And I still say 400, because you are family. Minus what is missing.") } };
	const FTalkLine EdiLines4[] = {
		{ ESpeaker::Hasan, TEXT("It was 400 EACH.") },
		{ ESpeaker::Edi, TEXT("It was 400 each in Kevin's head. In my head, it's 400. Welcome to business.") } };
	const FTalkLine EdiKnifeLines1[] = {
		{ ESpeaker::Kevin, TEXT("Edi. Count again.") },
		{ ESpeaker::Edi, TEXT("...800. Final. And this psycho never comes to my car wash again.") } };
	const FTalkLine EdiKnifeLines2[] = {
		{ ESpeaker::Kevin, TEXT("Love you, Brüetsch.") } };
	const FTalkLine EdiFavourLines[] = {
		{ ESpeaker::Hasan, TEXT("Fine. 400. But you owe me one, Edi.") },
		{ ESpeaker::Edi, TEXT("(stops counting) Nobody ever said that to me. Usually I say that.") },
		{ ESpeaker::Edi, TEXT("Okay, cousin. One. When you need it, call me. Not at one in the morning.") } };

	const TCHAR* const NightCrashLines[] = {
		TEXT("Easy! That was a hydrant of the Gemeinde!"), TEXT("Bro! My vapes!"), TEXT("Was that a person or a bin? Don't tell me."), TEXT("Bünzli is going to cry. In front of us.") };
	const TCHAR* const NightWaitLines[] = {
		TEXT("Why are we standing here? This is not a photo spot."), TEXT("Brüetsch, the pedal on the right."), TEXT("Are you waiting for a sign? From who?") };

	const FTalkLine NewsLoud[] = {
		{ ESpeaker::Radio, TEXT("Good morning, it is six o'clock. In Schlieren the night's rest was disturbed. For almost two hours.") },
		{ ESpeaker::Radio, TEXT("According to the police, a parked car has parked itself in the air. The visitor permit was missing.") },
		{ ESpeaker::Radio, TEXT("A resident is reported to have shot \"in accordance with the house rules\". And now the weather: also a disturbance.") } };
	const FTalkLine NewsQuiet[] = {
		{ ESpeaker::Radio, TEXT("Good morning, it is six o'clock. A mystery in Schlieren: a car has lost all four wheels, but the garage was left tidy.") },
		{ ESpeaker::Radio, TEXT("The police speak of professionals from abroad. The house caretaker speaks of a nice change.") } };

	template <int32 Num>
	const TCHAR* AnyLineOf(const TCHAR* const (&Lines)[Num])
	{
		return Lines[FMath::RandRange(0, Num - 1)];
	}

	template <int32 Num>
	TArray<FTalkLine> ToList(const FTalkLine (&Lines)[Num])
	{
		return TArray<FTalkLine>(Lines, Num);
	}

	/** One picture: from, to, what it looks at (the same at the end), how wide, and what they say */
	template <int32 Num>
	FSceneShot MakeShot(const FVector& From, const FVector& To, const FVector& Look, float View, const FTalkLine (&Lines)[Num])
	{
		FSceneShot Shot;
		Shot.From = From;
		Shot.To = To;
		Shot.Look = Look;
		Shot.LookTo = Look;
		Shot.FieldOfView = View;
		Shot.Lines = ToList(Lines);
		Shot.Seconds = 1.5f * Num;
		return Shot;
	}
}

// ---------------------------------------------------------------------------------------------
// Who and what
// ---------------------------------------------------------------------------------------------

FTransform FMissionNightShift::GetYard() const
{
	const AAutoGameMode* Game = Missions->GetWorld()->GetAuthGameMode<AAutoGameMode>();
	const FTransform Start = Game ? Game->GetStartPlace() : FTransform::Identity;
	return FTransform(FRotator(0.0, Start.Rotator().Yaw, 0.0), Missions->FindGround(Start.GetLocation()));
}

bool FMissionNightShift::FindStart(UWorld& World, FVector& OutPlace) const
{
	if (!ATiefgarage::Find(&World) || !ACarWash::Find(&World))
	{
		return false;
	}
	OutPlace = GetYard().TransformPosition(FVector(330.0, -830.0, 0.0));
	return true;
}

AMate* FMissionNightShift::MakeMate(int32 Kind, ESpeaker Who, const FVector& Ground, float Yaw, int32 Gun)
{
	AMate* Mate = AMate::Make(Missions->GetWorld(), Kind, Ground, Yaw, Gun);
	Missions->Talk.SetActor(Who, Mate);
	return Mate;
}

void FMissionNightShift::Remove(TWeakObjectPtr<AMate>& Somebody)
{
	if (AMate* Mate = Somebody.Get())
	{
		Mate->Destroy();
	}
	Somebody = nullptr;
}

void FMissionNightShift::NeedKevin(const FVector& Ground, float Yaw)
{
	if (!Kevin.IsValid() || !Kevin->IsUpright())
	{
		Remove(Kevin);
		Kevin = MakeMate(PersonModels::Kevin, ESpeaker::Kevin, Ground, Yaw);
	}
	else
	{
		Kevin->PutAt(Ground, Yaw);
	}
	if (Kevin.IsValid())
	{
		Kevin->Hold(EMateThing::None);
		Kevin->Play(EPersonAct::None);
		Kevin->SetQuiet(false);
	}
}

void FMissionNightShift::MakeCourtesyCar(const FVector& Ground, float Yaw)
{
	if (AHasanCar* Old = Courtesy.Get())
	{
		if (Old->HasDriver())
		{
			Old->DropDriver();
		}
		Old->Destroy();
	}
	// Whoever parks in the wrong place is gone in the morning. In this case: now
	for (TActorIterator<AHasanCar> It(Missions->GetWorld()); It; ++It)
	{
		if ((It->GetActorLocation() - Ground).Size() < 480.0 && !It->HasDriver() && !It->IsOwnedByHasan() && *It != Target.Get())
		{
			It->Destroy();
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHasanCar* Car = Missions->GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Ground + FVector(0.0, 0.0, 2.0 - HasanCarShape::GroundHeight), FRotator(0.0, Yaw, 0.0), Params);
	Courtesy = Car;
	if (Car)
	{
		Car->SetBodyColor(FLinearColor(0.72f, 0.72f, 0.7f));
		Car->GiveKey();
		UProceduralMeshComponent* Sign = NewObject<UProceduralMeshComponent>(Car);
		Sign->SetupAttachment(Car->BodyMesh);
		Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sign->SetRelativeLocation(FVector(-20.0, 0.0, 77.0));
		Sign->RegisterComponent();
		AutoModels::Build(Sign, AutoData_RoofSign::Model);
	}
}

void FMissionNightShift::MakeTarget(int32 PiecesGone)
{
	for (TWeakObjectPtr<UProceduralMeshComponent>& Wheel : OnFloor)
	{
		if (Wheel.IsValid())
		{
			Wheel->DestroyComponent();
		}
		Wheel = nullptr;
	}
	if (AHasanCar* Old = Target.Get())
	{
		Old->Destroy();
	}
	// Across two places, and a bit crooked
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Turn(0.0, Hall->GetActorRotation().Yaw + 83.0, 0.0);
	const FVector Place = Hall->ToWorld(FVector(100.0, -480.0, 2.0 - HasanCarShape::GroundHeight));
	AHasanCar* Car = Missions->GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place, Turn, Params);
	Target = Car;
	if (!Car)
	{
		return;
	}
	Car->SetBodyColor(FLinearColor(0.8f, 0.8f, 0.8f));
	Car->Park(FTransform(Turn, Place));
	for (int32 Piece = 0; Piece < NumPieces; ++Piece)
	{
		bGone[Piece] = false;
		Progress[Piece] = 0.f;
	}
	for (int32 Piece = 0; Piece < PiecesGone; ++Piece)
	{
		TakeOff(Piece);
	}

	FUsePlace Work;
	Work.Owner = Car;
	Work.GetHint = [this](const AHasanCharacter& Hasan) { return GetWorkHint(Hasan); };
	Work.Use = [this](AHasanCharacter& Hasan) { return UseWork(Hasan); };
	Work.GetPart = [this]() { return WorksOn >= 0 ? Progress[WorksOn] : -1.f; };
	UsePlaces::Add(Work);
}

void FMissionNightShift::CleanUp(bool bPassed)
{
	Remove(Kevin);
	Remove(Boss);
	Remove(Neighbour);
	Remove(Braendli);
	Remove(Cousin);
	MakeAway(Patrol);
	for (TWeakObjectPtr<UProceduralMeshComponent>& Wheel : OnFloor)
	{
		if (Wheel.IsValid())
		{
			Wheel->DestroyComponent();
		}
		Wheel = nullptr;
	}
	if (!bPassed)
	{
		MakeAway(Courtesy);
		MakeAway(Target);
	}
	// Otherwise the one car stands there without wheels, and the other one brings him home
	Courtesy = nullptr;
	Target = nullptr;
}

void FMissionNightShift::MakeAway(TWeakObjectPtr<AHasanCar>& Car)
{
	if (Car.IsValid())
	{
		if (Car->HasDriver())
		{
			Car->DropDriver();
		}
		Car->Destroy();
	}
	Car = nullptr;
}

// ---------------------------------------------------------------------------------------------
// The parts
// ---------------------------------------------------------------------------------------------

void FMissionNightShift::Enter(int32 Part, bool bFresh)
{
	NowPart = Part;
	PartTime = 0.f;
	TalkStep = 0;
	KevinAway = 0.f;
	StandingStill = 0.f;
	ShotPause = 1.5f;
	Hall = ATiefgarage::Find(Missions->GetWorld());
	Wash = ACarWash::Find(Missions->GetWorld());
	if (!Hall.IsValid() || !Wash.IsValid())
	{
		Missions->Fail(TEXT("The house is gone."));
		return;
	}
	const float Out = static_cast<float>(Hall->GetActorRotation().Yaw);
	const FVector AtTheRoad = Hall->ToWorld(FVector(1255.0, 430.0, 0.0));
	if (bFresh)
	{
		Remove(Boss);
		Remove(Neighbour);
		Remove(Braendli);
		Remove(Cousin);
		MakeAway(Patrol);
		Hall->SetPower(true);
	}

	switch (Part)
	{
	case TheWay:
		if (bFresh)
		{
			MakeTarget(0);
			PlayTheWay();
		}
		break;

	case TheWheels:
		if (bFresh)
		{
			MakeCourtesyCar(AtTheRoad, Out - 90.f);
			MakeTarget(0);
			NeedKevin(Hall->ToWorld(FVector(1000.0, -90.0, 0.0)), Out + 180.f);
			Missions->PutHasan(Hall->ToWorld(FVector(1030.0, 60.0, 0.0)), Out + 180.f);
			GameClock::SetHour(Missions->GetWorld(), 23.6);
		}
		ToFetch.Reset();
		Fetching = -1;
		bFetched = false;
		InTrunk = 0;
		Grinder = EGrinder::NotYet;
		WorksOn = -1;
		SqueakPause = 2.5f;
		SqueakTime = -1.f;
		Noise = 0.f;
		bLoud = false;
		PoliceIn = -1.f;
		bLitBefore = false;
		Missions->SetNoise(0.f);
		Missions->Talk.Start(TEXT("NightShiftArrive"), ArriveLines);
		if (Kevin.IsValid())
		{
			Kevin->SetQuiet(true);
			Kevin->Follow();
		}
		break;

	case TheEscape:
		bLoud = true;
		if (bFresh)
		{
			MakeCourtesyCar(AtTheRoad, Out - 90.f);
			MakeTarget(NumPieces);
		}
		PlayTheEscape();
		break;

	case TheMoney:
		if (bFresh)
		{
			// Away from the house already
			MakeCourtesyCar(AtTheRoad, Out - 90.f);
			NeedKevin(Hall->ToWorld(FVector(1160.0, 560.0, 0.0)), Out);
			Missions->PutHasan(Hall->ToWorld(FVector(1130.0, 330.0, 0.0)), Out);
			Kevin->Follow();
		}
		if (Kevin.IsValid())
		{
			Kevin->SetQuiet(false);
		}
		Missions->Talk.Start(bLoud ? TEXT("NightShiftLost") : TEXT("NightShiftSilent"), bLoud ? TArrayView<const FTalkLine>(NightLostLines) : TArrayView<const FTalkLine>(SilentDriveLines));
		break;

	default:
		break;
	}
}

void FMissionNightShift::Tick(float DeltaSeconds)
{
	PartTime += DeltaSeconds;
	if (!CheckEverybody(DeltaSeconds))
	{
		return;
	}
	switch (NowPart)
	{
	case TheWay:
		TickTheWay(DeltaSeconds);
		break;
	case TheWheels:
		TickTheWheels(DeltaSeconds);
		break;
	case TheEscape:
		TickTheEscape(DeltaSeconds);
		break;
	default:
		TickTheMoney(DeltaSeconds);
		break;
	}
}

bool FMissionNightShift::CheckEverybody(float DeltaSeconds)
{
	if (!Courtesy.IsValid() || Courtesy->IsWrecked())
	{
		Missions->Fail(TEXT("The courtesy car is gone. Herr Bünzli counts the kilometres and cries."));
		return false;
	}
	if (!Kevin.IsValid() || Kevin->IsDead() || Kevin->GetState() == ECitizenState::Wounded)
	{
		Missions->Fail(TEXT("Kevin is down. Who feeds Heidi now?"));
		return false;
	}
	const bool bFar = !Kevin->IsRiding() && (Kevin->GetActorLocation() - Missions->GetHasan()->GetActorLocation()).Size() > 9000.0;
	KevinAway = bFar ? KevinAway + DeltaSeconds : 0.f;
	if (KevinAway > 10.f)
	{
		Missions->Fail(TEXT("You left Kevin behind. Alone. With a lighter."));
		return false;
	}
	return true;
}

bool FMissionNightShift::IsOnTheWay() const
{
	return Courtesy.IsValid() && Missions->GetHisCar() == Courtesy.Get() && Kevin.IsValid() && Kevin->IsRiding() && Kevin->GetRide() == Courtesy.Get();
}

void FMissionNightShift::RideAlong(float DeltaSeconds)
{
	AHasanCar* Car = Courtesy.Get();
	if (!Car || !IsOnTheWay())
	{
		return;
	}
	if (Car->TakeKnock() > 420.f)
	{
		Missions->Talk.Interrupt(ESpeaker::Kevin, AnyLineOf(NightCrashLines));
	}
	StandingStill = FMath::Abs(Car->GetSpeedKmh()) < 4.f ? StandingStill + DeltaSeconds : 0.f;
	if (StandingStill > 7.f && Missions->Talk.Interrupt(ESpeaker::Kevin, AnyLineOf(NightWaitLines)))
	{
		StandingStill = -8.f;
	}
}

// ---- The plan ----

void FMissionNightShift::PlayTheWay()
{
	const FTransform Yard = GetYard();
	const auto At = [Yard](double X, double Y, double Z) { return Yard.TransformPosition(FVector(X, Y, Z)); };
	const float Yaw = static_cast<float>(Yard.Rotator().Yaw);

	FMissionScene Scene;
	Scene.Name = TEXT("NightShiftPlan");
	Scene.Begin = [this, At, Yaw]()
	{
		GameClock::SetHour(Missions->GetWorld(), 18.5);
		MakeCourtesyCar(At(-560.0, -560.0, 0.0), Yaw);
		NeedKevin(At(170.0, -770.0, 0.0), Yaw + 30.f);
		Boss = MakeMate(PersonModels::Buenzli, ESpeaker::Buenzli, At(450.0, -720.0, 0.0), Yaw + 200.f);
		Missions->PutHasan(At(320.0, -900.0, 0.0), Yaw + 60.f);
		Missions->GetHasan()->ActOut(EPersonAct::Fiddle);
		const FVector Him = At(320.0, -900.0, 160.0);
		if (Boss.IsValid())
		{
			Boss->Stay(&Him);
		}
		if (Kevin.IsValid())
		{
			Kevin->Hold(EMateThing::Burner);
			Kevin->Stay(&Him);
		}
	};
	// Wide, then over the shoulder of Herr Buenzli, then the two alone
	Scene.Shots.Add(MakeShot(At(330.0, -330.0, 190.0), At(330.0, -430.0, 175.0), At(320.0, -850.0, 125.0), 55.f, PlanLines1));
	Scene.Shots.Add(MakeShot(At(560.0, -560.0, 178.0), At(540.0, -590.0, 176.0), At(210.0, -800.0, 138.0), 42.f, PlanLines2));
	FSceneShot Leaves = MakeShot(At(90.0, -560.0, 165.0), At(110.0, -610.0, 160.0), At(270.0, -840.0, 140.0), 42.f, PlanLines3);
	Leaves.Begin = [this, At]()
	{
		if (Boss.IsValid())
		{
			Boss->WalkTo({ At(700.0, -650.0, 0.0), At(1500.0, -300.0, 0.0) }, 170.f);
		}
		if (Kevin.IsValid())
		{
			Kevin->WalkTo({ At(230.0, -830.0, 0.0) }, 140.f);
		}
		Missions->GetHasan()->ActOut(EPersonAct::None);
	};
	Scene.Shots.Add(Leaves);
	FSceneShot Answers = MakeShot(At(150.0, -700.0, 172.0), At(165.0, -715.0, 170.0), At(320.0, -900.0, 150.0), 38.f, PlanLines4);
	Answers.Begin = [this, At]()
	{
		const FVector Him = At(320.0, -900.0, 160.0);
		if (Kevin.IsValid())
		{
			Kevin->PutAt(At(230.0, -830.0, 0.0), static_cast<float>((Him - At(230.0, -830.0, 160.0)).Rotation().Yaw));
			Kevin->Stay(&Him);
		}
	};
	Scene.Shots.Add(Answers);
	Scene.Shots.Add(MakeShot(At(400.0, -800.0, 170.0), At(385.0, -800.0, 170.0), At(230.0, -830.0, 152.0), 38.f, PlanLines5));
	Scene.Shots.Add(MakeShot(At(260.0, -480.0, 165.0), At(260.0, -400.0, 170.0), At(270.0, -860.0, 130.0), 45.f, PlanLines6));
	Scene.End = [this, At, Yaw]()
	{
		Remove(Boss);
		if (Kevin.IsValid())
		{
			Kevin->Hold(EMateThing::None);
			Kevin->PutAt(At(230.0, -800.0, 0.0), Yaw + 90.f);
			Kevin->Follow();
		}
		Missions->PutHasan(At(320.0, -860.0, 0.0), Yaw + 110.f);
		GameClock::SetHour(Missions->GetWorld(), 23.2);
	};
	Missions->PlayScene(MoveTemp(Scene));
}

void FMissionNightShift::TickTheWay(float DeltaSeconds)
{
	RideAlong(DeltaSeconds);
	const AHasanCar* His = Missions->GetHisCar();
	const FVector Gate = Hall->ToWorld(FVector(1250.0, 0.0, 0.0));
	if (IsOnTheWay())
	{
		if (TalkStep == 0)
		{
			TalkStep = 1;
			Missions->Talk.Start(TEXT("NightShiftDrive"), DriveLines);
		}
		Missions->SetGoal(TEXT("Drive to house number 14"), Gate);
	}
	else if (His == Courtesy.Get())
	{
		Missions->SetGoal(TEXT("Wait for Kevin"));
	}
	else
	{
		Missions->SetGoal(TEXT("Get into the courtesy car"), Courtesy->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
	}
	const double Far = (Courtesy->GetActorLocation() - Gate).Size2D();
	const bool bThere = Far < 750.0 || Hall->IsInside(Courtesy->GetActorLocation());
	if (bThere && FMath::Abs(Courtesy->GetSpeedKmh()) < 8.f)
	{
		GameClock::SetHour(Missions->GetWorld(), 23.6);
		Missions->EnterPart(TheWheels);
	}
}

// ---- Four wheels and an exhaust tip ----

FVector FMissionNightShift::GetPiecePlace(int32 Piece) const
{
	const FVector Local = Piece == Tip ? FVector(-204.0, -46.0, -36.0) : FVector(HasanCarShape::WheelMounts[Piece].X, FMath::Sign(HasanCarShape::WheelMounts[Piece].Y) * 84.0, HasanCarShape::GroundHeight + HasanCarShape::WheelRadius);
	return Target->GetActorTransform().TransformPosition(Local);
}

FVector FMissionNightShift::GetWorkPlace(int32 Piece) const
{
	const FVector Local = Piece == Tip ? FVector(-256.0, -46.0, HasanCarShape::GroundHeight) : FVector(HasanCarShape::WheelMounts[Piece].X, FMath::Sign(HasanCarShape::WheelMounts[Piece].Y) * 142.0, HasanCarShape::GroundHeight);
	return Target->GetActorTransform().TransformPosition(Local);
}

int32 FMissionNightShift::CountGone() const
{
	int32 Num = 0;
	for (const bool bThis : bGone)
	{
		Num += bThis ? 1 : 0;
	}
	return Num;
}

int32 FMissionNightShift::FindPieceHere(const AHasanCharacter& Hasan) const
{
	if (NowPart != TheWheels || !Target.IsValid() || Target->IsWrecked() || Hasan.IsFrozen())
	{
		return -1;
	}
	int32 Best = -1;
	double Nearest = WorkReach;
	for (int32 Piece = 0; Piece < NumPieces; ++Piece)
	{
		const bool bKevins = Piece == Tip && Grinder != EGrinder::Taken && !bLoud;
		const double Far = (GetWorkPlace(Piece) - Hasan.GetActorLocation()).Size2D();
		if (!bGone[Piece] && !bKevins && Far < Nearest)
		{
			Nearest = Far;
			Best = Piece;
		}
	}
	return Best;
}

FString FMissionNightShift::GetWorkHint(const AHasanCharacter& Hasan) const
{
	if (NowPart != TheWheels)
	{
		return FString();
	}
	if (Grinder == EGrinder::Starting && Kevin.IsValid() && (Kevin->GetActorLocation() - Hasan.GetActorLocation()).Size2D() < 230.0)
	{
		return TEXT("E / D-pad right: take the angle grinder away from Kevin");
	}
	const int32 Piece = FindPieceHere(Hasan);
	if (Piece < 0)
	{
		return FString();
	}
	if (SqueakTime >= 0.f && WorksOn == Piece && !bLoud)
	{
		return TEXT("It squeaks! Let go!");
	}
	return Piece == Tip ? TEXT("Hold E / D-pad right: unscrew the exhaust tip") : TEXT("Hold E / D-pad right: unscrew the wheel");
}

bool FMissionNightShift::UseWork(AHasanCharacter& Hasan)
{
	if (NowPart != TheWheels)
	{
		return false;
	}
	if (Grinder == EGrinder::Starting && Kevin.IsValid() && (Kevin->GetActorLocation() - Hasan.GetActorLocation()).Size2D() < 230.0)
	{
		Grinder = EGrinder::Taken;
		Kevin->Hold(EMateThing::None);
		Kevin->Play(EPersonAct::None);
		Missions->Talk.Start(TEXT("NightShiftGrinderTaken"), GrinderTakenLines);
		return true;
	}
	return FindPieceHere(Hasan) >= 0;
}

void FMissionNightShift::TakeOff(int32 Piece)
{
	bGone[Piece] = true;
	Progress[Piece] = 1.f;
	AHasanCar* Car = Target.Get();
	if (!Car || Piece == Tip)
	{
		return;
	}
	Car->WheelMeshes[Piece]->SetVisibility(false);
	// It stands on a piece of wood now, like at every good garage
	UProceduralMeshComponent* Wood = NewObject<UProceduralMeshComponent>(Car);
	Wood->SetupAttachment(Car->GetRootComponent());
	Wood->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wood->SetRelativeLocation(FVector(0.72 * HasanCarShape::WheelMounts[Piece].X, 0.72 * HasanCarShape::WheelMounts[Piece].Y, HasanCarShape::GroundHeight + 11.0));
	Wood->RegisterComponent();
	AutoModels::BuildBox(Wood, FVector(9.0, 16.0, 12.0), FLinearColor(0.23f, 0.13f, 0.06f));
}

void FMissionNightShift::AddNoise(float Amount)
{
	Noise = FMath::Clamp(Noise + Amount, 0.f, 1.f);
	if (!bLoud)
	{
		Missions->SetNoise(Noise);
	}
}

void FMissionNightShift::HearBang(const FVector& Place)
{
	if (NowPart == TheWheels && !bLoud && Hall.IsValid() && (Place - Hall->GetActorLocation()).Size() < 6000.0)
	{
		AddNoise(0.6f);
	}
}

void FMissionNightShift::Unscrew(float DeltaSeconds)
{
	AHasanCharacter* Hasan = Missions->GetHasan();
	const int32 Piece = FindPieceHere(*Hasan);
	const bool bWorks = Piece >= 0 && Missions->IsUseHeld() && Hasan->GetController() && Hasan->GetVelocity().Size2D() < 60.0;
	WorksOn = bWorks ? Piece : -1;
	const bool bLit = Hall->IsLit(Hasan->GetActorLocation());
	if (!bWorks)
	{
		SqueakTime = -1.f;
		Noise = FMath::Max(0.f, Noise - 0.004f * DeltaSeconds);
		if (Hall->IsInside(Hasan->GetActorLocation()) && Hasan->GetVelocity().Size2D() > 420.0)
		{
			AddNoise(0.035f * DeltaSeconds);
		}
		return;
	}
	Hasan->WorkOn(GetPiecePlace(Piece));
	Progress[Piece] += DeltaSeconds / (Piece == Tip ? TipWork : WheelWork);
	AddNoise((bLit ? 2.f : 1.f) * WorkNoise * DeltaSeconds);
	NutPause -= DeltaSeconds;
	if (NutPause <= 0.f)
	{
		NutPause = FMath::FRandRange(0.35f, 0.6f);
		UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Click, GetPiecePlace(Piece), 0.45f);
	}

	// ---- Now and then a nut squeaks: let go until it stops ----
	if (SqueakTime < 0.f)
	{
		SqueakPause -= DeltaSeconds;
		if (SqueakPause <= 0.f && !bLoud)
		{
			SqueakPause = FMath::FRandRange(2.2f, 4.2f);
			SqueakTime = 0.f;
			bSqueaked = false;
			UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::EngineCough, GetPiecePlace(Piece), 0.3f);
			AHasanCharacter::Rumble(Missions->GetWorld(), 0.5f, 0.3f);
		}
	}
	else
	{
		SqueakTime += DeltaSeconds;
		if (SqueakTime > SqueakGrace && !bSqueaked)
		{
			bSqueaked = true;
			AddNoise((bLit ? 2.f : 1.f) * SqueakNoise);
			UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::HitMetal, GetPiecePlace(Piece), 0.8f);
		}
		if (SqueakTime > SqueakLength)
		{
			SqueakTime = -1.f;
		}
	}

	if (Progress[Piece] < 1.f)
	{
		return;
	}
	TakeOff(Piece);
	WorksOn = -1;
	SqueakTime = -1.f;
	AddNoise(DropNoise);
	UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Bounce, GetPiecePlace(Piece), 0.6f);
	if (Piece == Tip)
	{
		return;
	}
	// The wheel lies beside the car until Kevin comes
	UProceduralMeshComponent* Wheel = NewObject<UProceduralMeshComponent>(Target.Get());
	Wheel->SetupAttachment(Target->GetRootComponent());
	Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector& Mount = HasanCarShape::WheelMounts[Piece];
	Wheel->SetRelativeLocationAndRotation(FVector(Mount.X * 0.62, FMath::Sign(Mount.Y) * 128.0, HasanCarShape::GroundHeight + 11.0), FRotator(0.0, 0.0, 90.0));
	Wheel->RegisterComponent();
	AutoModels::Build(Wheel, AutoModels::CarWheel());
	OnFloor[Piece] = Wheel;
	ToFetch.Add(Piece);
	const int32 Num = CountGone();
	if (Num >= 1 && Num <= 4 && !bLoud)
	{
		Missions->Talk.Start(*FString::Printf(TEXT("NightShiftWheel%d"), Num), WheelLines[Num - 1]);
	}
}

TArray<FVector> FMissionNightShift::MakeWay(const FVector& From, const FVector& To) const
{
	// The lane in the middle is always free, and there is only one gate
	const FVector Here = Hall->ToLocal(From);
	const FVector There = Hall->ToLocal(To);
	const bool bIn = Hall->IsInside(From);
	const bool bToIn = Hall->IsInside(To);
	TArray<FVector> Way;
	const auto Lane = [this, &Way](double X) { Way.Add(Hall->ToWorld(FVector(X, 0.0, 0.0))); };
	if (bIn && FMath::Abs(Here.Y) > 200.0)
	{
		Lane(Here.X);
	}
	if (bIn != bToIn)
	{
		Lane(ATiefgarage::HalfX + 110.0);
	}
	if (bToIn && FMath::Abs(There.Y) > 200.0)
	{
		Lane(There.X);
	}
	Way.Add(To);
	return Way;
}

void FMissionNightShift::UpdateKevinsWork(float DeltaSeconds)
{
	AMate* Him = Kevin.Get();
	const FVector Here = Him->GetActorLocation();
	const float Pace = bLoud ? 400.f : 260.f;
	if (Fetching < 0 && ToFetch.Num() > 0 && Grinder != EGrinder::Starting && Grinder != EGrinder::Coming)
	{
		Fetching = ToFetch[0];
		ToFetch.RemoveAt(0);
		bFetched = false;
		Him->WalkTo(MakeWay(Here, GetWorkPlace(Fetching)), Pace);
		return;
	}
	if (Fetching >= 0 && Him->IsThere())
	{
		if (!bFetched)
		{
			bFetched = true;
			if (OnFloor[Fetching].IsValid())
			{
				OnFloor[Fetching]->DestroyComponent();
			}
			Him->Hold(EMateThing::Wheel);
			Him->WalkTo(MakeWay(Here, Courtesy->GetTrunkPlace()), Pace);
			return;
		}
		// Into the trunk with it
		Him->Hold(EMateThing::None);
		UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Thud, Here, 0.5f);
		++InTrunk;
		Fetching = -1;
		if (ToFetch.Num() == 0)
		{
			Him->Follow();
		}
		return;
	}

	// ---- The angle grinder ----
	if (bLoud || bGone[Tip])
	{
		return;
	}
	if (Grinder == EGrinder::NotYet && CountGone() == Tip && Fetching < 0 && ToFetch.Num() == 0)
	{
		Grinder = EGrinder::Coming;
		Him->Hold(EMateThing::Grinder);
		Him->WalkTo(MakeWay(Here, GetWorkPlace(Tip)), 140.f);
		Missions->Talk.Start(TEXT("NightShiftGrinder"), GrinderLines);
	}
	else if (Grinder == EGrinder::Coming && Him->IsThere())
	{
		Grinder = EGrinder::Starting;
		GrinderTime = 0.f;
		const FVector Place = GetPiecePlace(Tip);
		Him->Stay(&Place);
		Him->Play(EPersonAct::Fiddle);
	}
	else if (Grinder == EGrinder::Starting)
	{
		GrinderTime += DeltaSeconds;
		ACrashEffects* Effects = ACrashEffects::Get(Missions->GetWorld());
		if (GrinderTime > 6.f && Effects && FMath::FRand() < 14.f * DeltaSeconds)
		{
			Effects->AddSparks(GetPiecePlace(Tip), Him->GetActorForwardVector() * -1.0, FVector::ZeroVector, 5, 0.6f);
			UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Zap, GetPiecePlace(Tip), 0.3f);
		}
		if (GrinderTime > 9.f)
		{
			// The silencer flies off
			Grinder = EGrinder::Done;
			TakeOff(Tip);
			if (Effects)
			{
				Effects->AddSparks(GetPiecePlace(Tip), FVector::UpVector, FVector::ZeroVector, 60, 1.4f);
				Effects->AddSmoke(GetPiecePlace(Tip), FVector::ZeroVector, 0.3f);
			}
			UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::Flashbang, GetPiecePlace(Tip), 0.8f);
			Him->Hold(EMateThing::None);
			Him->Play(EPersonAct::None);
			Him->Follow();
			AddNoise(1.f);
			Missions->Talk.Start(TEXT("NightShiftGrinderBang"), GrinderBangLines);
		}
	}
}

void FMissionNightShift::TickTheWheels(float DeltaSeconds)
{
	if (!Target.IsValid() || Target->IsWrecked())
	{
		Missions->Fail(TEXT("The Göppel R is scrap. Edi does not buy scrap. He sells it."));
		return;
	}
	Unscrew(DeltaSeconds);
	UpdateKevinsWork(DeltaSeconds);

	const bool bLit = Hall->IsLit(Missions->GetHasan()->GetActorLocation());
	if (!Missions->Talk.IsBusy() && !bLoud)
	{
		if (bLit && !bLitBefore)
		{
			bLitBefore = true;
			Missions->Talk.Start(TEXT("NightShiftLight"), LightLines);
		}
		else if (!Hall->HasPower() && TalkStep == 0)
		{
			TalkStep = 1;
			Missions->Talk.Start(TEXT("NightShiftFuse"), FuseLines);
		}
	}

	// ---- She is awake ----
	const bool bBang = Grinder == EGrinder::Done && !Missions->Talk.IsBusy(); // Kevin says one sentence about it first
	if (!bLoud && (bBang || (Noise >= 1.f && Grinder != EGrinder::Done)))
	{
		bLoud = true;
		Missions->SetNoise(-1.f);
		PlayThePhone();
		return;
	}
	if (bLoud)
	{
		PoliceIn -= DeltaSeconds;
		Missions->SetClock(FMath::Max(0.f, PoliceIn));
		const int32 Left = NumPieces - CountGone();
		Missions->SetGoal(Left > 0 ? FString::Printf(TEXT("Get the last %d off before the patrol is there"), Left) : FString(TEXT("Help Kevin with the wheels")), Target->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
		if (PoliceIn <= 0.f || (Left == 0 && Fetching < 0 && ToFetch.Num() == 0))
		{
			Missions->SetClock(-1.f);
			Missions->EnterPart(TheEscape);
		}
		return;
	}

	// ---- Nobody has noticed anything so far ----
	const int32 Gone = CountGone();
	if (Grinder == EGrinder::Done)
	{
		return; // only a moment, then she is on the phone
	}
	if (Gone < NumPieces)
	{
		if (Hall->IsInside(Missions->GetHasan()->GetActorLocation()))
		{
			Missions->SetGoal(Gone < Tip ? FString::Printf(TEXT("Unscrew the wheels of the white Göppel R (%d of 4)"), Gone) : FString(Grinder == EGrinder::Taken ? TEXT("Unscrew the exhaust tip") : Grinder == EGrinder::Starting ? TEXT("Stop Kevin before he starts the angle grinder") : TEXT("Only the exhaust tip is left. Keep an eye on Kevin")),
				Target->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
		}
		else
		{
			Missions->SetGoal(TEXT("Go into the garage. Sneak (C / left stick) and the light stays off"), Hall->ToWorld(FVector(880.0, 0.0, 0.0)));
		}
		return;
	}
	if (TalkStep < 2)
	{
		TalkStep = 2;
		Kevin->Follow();
		Missions->Talk.Start(TEXT("NightShiftQuiet"), QuietLines);
	}
	if (!IsOnTheWay())
	{
		Missions->SetGoal(TEXT("Get into the courtesy car. Quietly"), Courtesy->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
		return;
	}
	Missions->SetGoal(TEXT("Drive away as if nothing had happened"));
	if ((Courtesy->GetActorLocation() - Hall->GetActorLocation()).Size2D() > 3200.0)
	{
		Missions->EnterPart(TheMoney);
	}
}

void FMissionNightShift::PlayThePhone()
{
	const FVector Her = Hall->GetRoofPlace() + Hall->GetActorQuat().RotateVector(FVector(-900.0, -240.0, 0.0));
	const auto Near = [this, Her](double X, double Y, double Z) { return Her + Hall->GetActorQuat().RotateVector(FVector(X, Y, Z)); };
	const float Out = static_cast<float>(Hall->GetActorRotation().Yaw);

	FMissionScene Scene;
	Scene.Name = TEXT("NightShiftPhone");
	Scene.Begin = [this, Her, Out]()
	{
		Remove(Neighbour);
		Neighbour = MakeMate(PersonModels::Hufschmid, ESpeaker::Hufschmid, Her, Out + 20.f, 4);
		if (Neighbour.IsValid())
		{
			Neighbour->Play(EPersonAct::Phone);
		}
	};
	Scene.Shots.Add(MakeShot(Near(430.0, -120.0, 210.0), Near(300.0, -60.0, 180.0), Near(0.0, 0.0, 125.0), 42.f, PhoneLines1));
	Scene.Shots.Add(MakeShot(Near(150.0, 90.0, 158.0), Near(135.0, 70.0, 156.0), Near(0.0, 0.0, 146.0), 36.f, PhoneLines2));
	Scene.End = [this]()
	{
		ForgetHer();
		PoliceIn = PatrolTime;
		if (Kevin.IsValid())
		{
			Kevin->SetQuiet(false);
			if (Fetching < 0)
			{
				Kevin->Hold(EMateThing::None);
				Kevin->Play(EPersonAct::None);
				Kevin->Follow();
			}
		}
		if (CountGone() == NumPieces)
		{
			PoliceIn = 12.f; // the patrol was just round the corner
		}
		else
		{
			Missions->Talk.Start(TEXT("NightShiftHurry"), HurryLines);
		}
	};
	Missions->PlayScene(MoveTemp(Scene));
}

void FMissionNightShift::ForgetHer()
{
	Remove(Neighbour);
}

// ---- Away from there ----

void FMissionNightShift::PlayTheEscape()
{
	const auto At = [this](double X, double Y, double Z) { return Hall->ToWorld(FVector(X, Y, Z)); };
	const float Out = static_cast<float>(Hall->GetActorRotation().Yaw);
	// The patrol stops on that side of the gate where the courtesy car is not
	const double Side = Hall->ToLocal(Courtesy->GetActorLocation()).Y > 0.0 ? -1.0 : 1.0;
	Missions->SetNoise(-1.f);
	bThrown = false;
	ShotsDone = 0;

	FMissionScene Scene;
	Scene.Name = TEXT("NightShiftEscape");
	Scene.Begin = [this, At, Out, Side]()
	{
		GameClock::SetHour(Missions->GetWorld(), 23.95);
		Hall->SetPower(true);
		NeedKevin(At(690.0, -70.0, 0.0), Out);
		Missions->PutHasan(At(640.0, 60.0, 0.0), Out);
		const FVector Outside = At(1500.0, 260.0 * Side, 150.0);
		if (Kevin.IsValid())
		{
			Kevin->Stay(&Outside);
		}
		MakeAway(Patrol);
		Patrol = UPoliceCarComponent::Make(Missions->GetWorld(), At(1720.0, 560.0 * Side, 2.0 - HasanCarShape::GroundHeight), FRotator(0.0, Out - 90.0 * Side - 12.0 * Side, 0.0), EPoliceUnit::Patrol);
		if (Patrol.IsValid())
		{
			UPoliceCarComponent::Of(Patrol.Get())->SetAlarm(true, true);
		}
		Remove(Braendli);
		Braendli = MakeMate(PersonModels::Police, ESpeaker::Braendli, At(1400.0, 230.0 * Side, 0.0), Out + 180.f);
		const FVector Gate = At(700.0, 0.0, 150.0);
		if (Braendli.IsValid())
		{
			Braendli->Stay(&Gate);
		}
		Remove(Neighbour);
		Neighbour = MakeMate(PersonModels::Hufschmid, ESpeaker::Hufschmid, Hall->GetRoofPlace(), Out, 4);
	};

	Scene.Shots.Add(MakeShot(At(420.0, -110.0 * Side, 165.0), At(520.0, -90.0 * Side, 160.0), At(1400.0, 230.0 * Side, 120.0), 48.f, EscapeLines1));
	Scene.Shots.Add(MakeShot(At(900.0, 40.0, 155.0), At(880.0, 30.0, 155.0), At(660.0, -5.0, 145.0), 45.f, EscapeLines2));

	FSceneShot Attack = MakeShot(At(985.0, -215.0 * Side, 165.0), At(1010.0, -200.0 * Side, 160.0), At(1290.0, 190.0 * Side, 118.0), 62.f, EscapeLines3);
	Attack.Seconds = 4.4f;
	Attack.Begin = [this, At, Side]()
	{
		if (Kevin.IsValid())
		{
			Kevin->PutAt(At(900.0, 0.0, 0.0), static_cast<float>(Hall->GetActorRotation().Yaw));
			Kevin->Hold(EMateThing::Burner);
			Kevin->WalkTo({ At(1120.0, 80.0 * Side, 0.0) }, 420.f);
		}
	};
	Attack.Run = [this, At, Side](float Time)
	{
		const FVector Him = At(1400.0, 230.0 * Side, 130.0);
		if (Kevin.IsValid() && Time > 0.45f)
		{
			Kevin->Burn(&Him);
		}
		if (Braendli.IsValid() && Time > 0.7f && !bThrown)
		{
			// Into the hedge, if there were one
			bThrown = true;
			Braendli->Play(EPersonAct::Cower);
			Braendli->Knock(Hall->GetActorQuat().RotateVector(FVector(260.0, 420.0 * Side, 330.0)));
		}
	};
	Scene.Shots.Add(Attack);

	FSceneShot Shoots = MakeShot(At(1330.0, 330.0, 300.0), At(1270.0, 310.0, 320.0), Hall->GetRoofPlace() + FVector(0.0, 0.0, 100.0), 42.f, EscapeLines4);
	Shoots.Seconds = 3.f;
	Shoots.Begin = [this]()
	{
		if (Kevin.IsValid())
		{
			Kevin->Burn(nullptr);
		}
	};
	Shoots.Run = [this, At](float Time)
	{
		if (Neighbour.IsValid())
		{
			const bool bFire = ShotsDone < 4 && Time > 0.9f + 0.42f * ShotsDone;
			ShotsDone += bFire ? 1 : 0;
			Neighbour->AimAt(At(1900.0, -150.0, 60.0), bFire);
		}
	};
	Scene.Shots.Add(Shoots);

	FSceneShot Burns;
	Burns.From = At(620.0, 250.0, 175.0);
	Burns.To = At(650.0, 270.0, 170.0);
	Burns.Look = Burns.LookTo = At(100.0, -470.0, 90.0);
	Burns.FieldOfView = 55.f;
	Burns.Seconds = 2.7f;
	Burns.Begin = [this]()
	{
		if (Target.IsValid() && !Target->IsWrecked())
		{
			Target->TakeBlast(Target->GetActorLocation(), 1.f, 500.0);
		}
	};
	Scene.Shots.Add(Burns);

	Scene.Shots.Add(MakeShot(At(840.0, -60.0, 158.0), At(820.0, -50.0, 158.0), At(650.0, 40.0, 148.0), 45.f, EscapeLines6));

	Scene.End = [this, At, Out]()
	{
		if (Kevin.IsValid())
		{
			if (!Kevin->IsUpright())
			{
				NeedKevin(At(880.0, -80.0, 0.0), Out);
			}
			Kevin->Hold(EMateThing::None);
			Kevin->PutAt(At(880.0, -80.0, 0.0), Out);
			Kevin->Follow();
		}
		Missions->PutHasan(At(840.0, 60.0, 0.0), Out);
		if (Target.IsValid() && !Target->IsWrecked())
		{
			Target->TakeBlast(Target->GetActorLocation(), 1.f, 500.0);
		}
		if (Neighbour.IsValid())
		{
			Neighbour->Stay();
		}
		ShotPause = 1.f;
		if (APolice* Police = APolice::Get(Missions->GetWorld()))
		{
			Police->SetStars(2);
		}
	};
	Missions->PlayScene(MoveTemp(Scene));
}

void FMissionNightShift::TickTheEscape(float DeltaSeconds)
{
	RideAlong(DeltaSeconds);
	const FVector Him = Missions->GetHasan()->GetActorLocation();
	const double Far = (Him - Hall->GetActorLocation()).Size2D();

	// ---- She is still up there, and shoots at everything that breaks the rules of the house ----
	if (Neighbour.IsValid())
	{
		ShotPause -= DeltaSeconds;
		if (Far > 7000.0)
		{
			ForgetHer();
		}
		else if (!Hall->IsInside(Him) && Neighbour->IsUpright())
		{
			const FVector Beside = Him + FMath::VRand() * 130.0 + FVector(0.0, 0.0, -60.0);
			Neighbour->AimAt(Beside, ShotPause <= 0.f);
			ShotPause = ShotPause <= 0.f ? FMath::FRandRange(0.7f, 1.9f) : ShotPause;
		}
	}
	if (Far > 9000.0)
	{
		Remove(Braendli);
	}

	const APolice* Police = APolice::Find(Missions->GetWorld());
	const int32 Stars = Police ? Police->GetStars() : 0;
	if (IsOnTheWay())
	{
		if (TalkStep == 0 && FMath::Abs(Courtesy->GetSpeedKmh()) > 25.f)
		{
			TalkStep = 1;
			Missions->Talk.Start(TEXT("NightShiftChase"), NightChaseLines);
		}
		Missions->SetGoal(TEXT("Shake off the police"));
		if (Stars == 0 && Far > 3000.0)
		{
			Missions->EnterPart(TheMoney);
		}
	}
	else if (Missions->GetHisCar() == Courtesy.Get())
	{
		Missions->SetGoal(TEXT("Wait for Kevin"));
	}
	else
	{
		Missions->SetGoal(TEXT("Get into the courtesy car!"), Courtesy->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
	}
}

// ---- To Edi ----

void FMissionNightShift::TickTheMoney(float DeltaSeconds)
{
	RideAlong(DeltaSeconds);
	const APolice* Police = APolice::Find(Missions->GetWorld());
	if (!IsOnTheWay())
	{
		if (Missions->GetHisCar() == Courtesy.Get())
		{
			Missions->SetGoal(TEXT("Wait for Kevin"));
		}
		else
		{
			Missions->SetGoal(TEXT("Get back into the courtesy car"), Courtesy->GetActorLocation() + FVector(0.0, 0.0, HasanCarShape::GroundHeight));
		}
		return;
	}
	if (Police && Police->GetStars() > 0)
	{
		Missions->SetGoal(TEXT("Shake off the police first. Edi does not like visitors with blue lights"));
		return;
	}
	Missions->SetGoal(TEXT("Bring everything to Edi's car wash in Dietikon"), Wash->GetDropPlace());
	if ((Courtesy->GetActorLocation() - Wash->GetDropPlace()).Size2D() < 620.0 && FMath::Abs(Courtesy->GetSpeedKmh()) < 8.f)
	{
		PlayTheMoney();
	}
}

void FMissionNightShift::PlayTheMoney()
{
	const auto At = [this](double X, double Y, double Z) { return Wash->ToWorld(FVector(X, Y, Z)); };
	const float Yaw = static_cast<float>(Wash->GetActorRotation().Yaw);
	const int32 Missing = bLoud ? NumPieces - CountGone() : 0;

	FMissionScene Scene;
	Scene.Name = TEXT("NightShiftEdi");
	Scene.Begin = [this, At, Yaw]()
	{
		GameClock::SetHour(Missions->GetWorld(), 1.25);
		// The car is brought beside the table, so that nothing stands in the picture
		if (Courtesy->HasDriver())
		{
			Courtesy->DropDriver();
		}
		NeedKevin(At(-40.0, 440.0, 0.0), Yaw + 200.f);
		Courtesy->Park(FTransform(FRotator(0.0, Yaw + 180.0, 0.0), At(360.0, 60.0, 3.0 - HasanCarShape::GroundHeight)));
		Remove(Cousin);
		Cousin = MakeMate(PersonModels::Edi, ESpeaker::Edi, At(-215.0, 300.0, 0.0), Yaw);
		Missions->PutHasan(At(-10.0, 330.0, 0.0), Yaw + 180.f);
		const FVector Table = At(-130.0, 330.0, 150.0);
		if (Cousin.IsValid())
		{
			Cousin->Stay(&Table);
			Cousin->Play(EPersonAct::Fiddle);
		}
		if (Kevin.IsValid())
		{
			Kevin->Stay(&Table);
		}
	};
	Scene.Shots.Add(MakeShot(At(330.0, 620.0, 210.0), At(230.0, 580.0, 190.0), At(-150.0, 330.0, 120.0), 52.f, EdiLines1));
	FSceneShot Greets = MakeShot(At(20.0, 250.0, 165.0), At(5.0, 255.0, 164.0), At(-215.0, 300.0, 148.0), 38.f, EdiLines2);
	Greets.Begin = [this]()
	{
		if (Cousin.IsValid())
		{
			Cousin->Play(EPersonAct::None);
		}
	};
	Scene.Shots.Add(Greets);
	const auto AddCounting = [&Scene, &At](const auto& Lines)
	{
		Scene.Shots.Add(MakeShot(At(-300.0, 500.0, 180.0), At(-290.0, 520.0, 178.0), At(-90.0, 340.0, 125.0), 50.f, Lines));
	};
	if (Missing > 0)
	{
		AddCounting(EdiLinesLess);
	}
	else
	{
		AddCounting(EdiLinesFull);
	}
	FSceneShot Asks = MakeShot(At(-20.0, 520.0, 172.0), At(-30.0, 500.0, 170.0), At(-120.0, 310.0, 140.0), 48.f, EdiLines4);
	Asks.Options[0] = TEXT("Let Kevin talk to him (800, and Edi will not forget it)");
	Asks.Options[1] = TEXT("Take the 400, and Edi owes you one");
	Asks.Chosen = [this, At, Missing](int32 Choice)
	{
		const bool bKnife = Choice == 0;
		Pay = (bKnife ? 800 : 400) - 60 * Missing;
		Missions->Decide(TEXT("EdiFriend"), bKnife ? -1 : 1);
		TArray<FSceneShot> More;
		if (bKnife)
		{
			FSceneShot Knife = MakeShot(At(40.0, 250.0, 150.0), At(20.0, 255.0, 148.0), At(-150.0, 340.0, 120.0), 44.f, EdiKnifeLines1);
			Knife.Begin = [this, At]()
			{
				if (Kevin.IsValid())
				{
					Kevin->PutAt(At(-100.0, 415.0, 0.0), static_cast<float>((At(-130.0, 330.0, 0.0) - At(-100.0, 415.0, 0.0)).Rotation().Yaw));
					Kevin->Body->Acting.Start(EPersonMove::SwingDown, 0.55f);
				}
				UHasanWeaponsComponent::PlayAt(Missions->GetWorld(), EGunSound::HitWood, Wash->GetTablePlace(), 1.f);
				if (Cousin.IsValid())
				{
					Cousin->Play(EPersonAct::HandsUp);
				}
			};
			More.Add(Knife);
			More.Add(MakeShot(At(110.0, 540.0, 175.0), At(150.0, 560.0, 180.0), At(-130.0, 340.0, 130.0), 46.f, EdiKnifeLines2));
		}
		else
		{
			More.Add(MakeShot(At(20.0, 420.0, 165.0), At(0.0, 410.0, 164.0), At(-215.0, 300.0, 146.0), 40.f, EdiFavourLines));
		}
		Missions->AddShots(MoveTemp(More));
	};
	Scene.Shots.Add(Asks);
	Scene.End = [this]()
	{
		// He goes home, and the car stays with him until he leaves it somewhere
		const bool bQuiet = !bLoud;
		AHasanCharacter* Hasan = Missions->GetHasan();
		Missions->SetNews(bQuiet ? TEXT("NightShiftNewsQuiet") : TEXT("NightShiftNewsLoud"), bQuiet ? ToList(NewsQuiet) : ToList(NewsLoud));
		Missions->Decide(TEXT("NightShiftQuiet"), bQuiet ? 1 : 0);
		Missions->Pass(Pay + (bQuiet ? 200 : 0), bQuiet ? TEXT("with 200 for the silence") : nullptr);
		if (Hasan)
		{
			Hasan->Phone->Bring(EContact::Mama, TEXT("Hasan. It's two in the morning. Why your phone says \"online\"? A good boy is sleeping so he goes to the garage fresh. Your cousin Edi called me. He says nothing. When Edi calls to say nothing, something happened. I am not angry. I am only disappointed. And a little angry. Go to sleep. And whatever it is, wear gloves. It's cold."), 41);
		}
	};
	Missions->PlayScene(MoveTemp(Scene));
}

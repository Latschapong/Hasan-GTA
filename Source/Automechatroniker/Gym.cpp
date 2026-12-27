// Grand Theft Automechatroniker

#include "Gym.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBelly.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanSkills.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "UsePlace.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/GymBar.inl"
#include "ModelData/GymHouse.inl"
#include "ModelData/GymPlate.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/gym.py, with Y to the right ----
	const FVector TrainerSpot(242.0, -352.0, 0.0);
	/** Below his hips on the bench, on the ground: his feet stand there */
	const FVector GymBench(-215.0, 200.0, 1.0);
	const FVector GymBarRest(-286.0, 200.0, 111.0);
	const FVector GymBelt(132.0, -75.0, 18.0);
	const FVector BesideBench(-200.0, 115.0, 0.0);
	const FVector BehindBelt(20.0, -75.0, 0.0);
	const FVector GymTill(95.0, -352.0, 0.0);

	constexpr int32 TicketPrice = 12;
	constexpr int32 ShakePrice = 8;
	constexpr int32 NumLoads = 5;
	const int32 BenchLoads[NumLoads] = { 40, 60, 80, 100, 120 };
	const TCHAR* const BenchWords[NumLoads] = {
		TEXT("The empty bar weighs more than this looks."),
		TEXT("What an apprentice should be able to lift. Says Herr Bünzli."),
		TEXT("From here on people look into the mirror while you do it."),
		TEXT("Whoever lifts this says it at every party."),
		TEXT("The trainer has already opened the drawer with the forms.") };
	constexpr int32 NumSpeeds = 4;
	const int32 BeltLoads[NumSpeeds] = { 8, 11, 14, 17 };
	const TCHAR* const BeltWords[NumSpeeds] = {
		TEXT("As if the bus was already gone."),
		TEXT("As if the bus was still there."),
		TEXT("As if somebody had recognised you."),
		TEXT("As if six stars had recognised you.") };
	constexpr int32 BenchReps = 12;
	constexpr int32 BeltSteps = 44;
	/** Seconds around the beat that still count, and that are perfect */
	constexpr float BeatWide = 0.17f;
	constexpr float BeatSharp = 0.07f;

	const TCHAR* const TrainerHelloLines[] = {
		TEXT("Salü! Towel? No? Then sweat inwards, please."),
		TEXT("Salü! First you train, then you take the photo."),
		TEXT("Ah, Hasan! The arms are over there. The legs nobody needs.") };
	const TCHAR* const TrainerHypeLines[] = {
		TEXT("ALLES GEBEN! And then a bit more!"),
		TEXT("PAIN IS ONLY MUSCLE THAT IS CRYING!"),
		TEXT("Think of your boss! AND UP!"),
		TEXT("Breathe! No! Not like that! YES!"),
		TEXT("Come on! My grandma warms up with this!") };
	const TCHAR* const TrainerGoodLines[] = {
		TEXT("Not bad. Tomorrow you won't be able to brush your teeth."),
		TEXT("I have seen worse. Today. Him over there."),
		TEXT("That is how champions begin. And also most of the injuries.") };
	const TCHAR* const TrainerDropLines[] = {
		TEXT("I am coming! ... In a moment. I am on the phone."),
		TEXT("That is why we have the form with the green line."),
		TEXT("Don't move! I have to film this for the safety course."),
		TEXT("It is only a rib. You have twenty-four of them.") };
	const TCHAR* const TrainerFearLines[] = {
		TEXT("Easy! I am strong, but not against THAT!"),
		TEXT("Take a shake! Take all the shakes!") };

	/** What he can lift without his arms giving way (kg) */
	float GetMostKilos(const AHasanCharacter& Hasan, bool bWithShake)
	{
		return (52.f + 95.f * Hasan.Skills->Get(ESkill::Strength)) * (bWithShake ? 1.18f : 1.f);
	}
	/** Nothing hurts him while a scene has him, but this does. Nobody dies in here, that would be a lot of paperwork */
	void HurtHim(AHasanCharacter& Hasan, float Damage)
	{
		Hasan.Health->Restore(100.f * Hasan.Health->GetPart() - Damage, 100.f * Hasan.Health->GetVest());
	}

	/** And how fast he can run for a minute (km/h) */
	float GetMostSpeed(const AHasanCharacter& Hasan, bool bWithShake)
	{
		return (9.5f + 9.f * Hasan.Skills->Get(ESkill::Stamina)) * (bWithShake ? 1.1f : 1.f);
	}
}

AGym::AGym()
{
	Bar = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Bar"));
	Bar->SetupAttachment(RootComponent);
	Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bar->SetRelativeLocation(GymBarRest);
}

AGym* AGym::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGym* Gym = World->SpawnActor<AGym>(AGym::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
	if (!Gym)
	{
		return nullptr;
	}
	AutoModels::Build(Gym->Place, AutoData_GymHouse::Model);
	AutoModels::Build(Gym->Bar, AutoData_GymBar::Model);
	for (int32 Index = 0; Index < 2 * NumLoads; ++Index)
	{
		UProceduralMeshComponent* Plate = NewObject<UProceduralMeshComponent>(Gym);
		Plate->SetupAttachment(Gym->Bar);
		Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plate->SetRelativeLocation(FVector(0.0, (Index % 2 == 0 ? -1.0 : 1.0) * (71.0 + 6.0 * (Index / 2)), 0.0));
		Plate->RegisterComponent();
		AutoModels::Build(Plate, AutoData_GymPlate::Model);
		Gym->Plates.Add(Plate);
	}
	Gym->LoadBar(BenchLoads[1]);
	Gym->SignLamp->SetLightColor(FLinearColor(1.f, 0.85f, 0.4f));
	Gym->AddWall(FVector(165.0, -352.0, 49.0), FVector(37.0, 80.0, 49.0));             // the counter
	Gym->AddWall(FVector(-249.0, 200.0, 25.0), FVector(62.0, 30.0, 25.0));             // the bench
	Gym->AddWall(FVector(-289.0, 200.0, 60.0), FVector(10.0, 104.0, 60.0));            // and its rack
	Gym->AddWall(FVector(170.0, -75.0, 60.0), FVector(74.0, 42.0, 60.0));              // the treadmill
	Gym->AddWall(FVector(Back + 32.0, -130.0, 48.0), FVector(26.0, 134.0, 48.0));      // dumbbells
	Gym->AddWall(FVector(-190.0, -330.0, 130.0), FVector(17.0, 17.0, 60.0));           // the bag
	Gym->AddWall(FVector(235.0, HalfY - 40.0, 24.0), FVector(31.0, 31.0, 24.0));       // lost property

	const TWeakObjectPtr<AGym> Self(Gym);
	FUsePlace Machine;
	Machine.Owner = Gym;
	Machine.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
	Machine.Use = [Self](AHasanCharacter& Hasan)
	{
		if (!Self.IsValid() || Self->FindHint(Hasan).IsEmpty())
		{
			return false;
		}
		Self->OpenList(Hasan, Self->FindCorner(Hasan));
		return true;
	};
	UsePlaces::Add(Machine);
	return Gym;
}

void AGym::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Camera)
	{
		Camera->Destroy();
		Camera = nullptr;
	}
	Super::EndPlay(Reason);
}

void AGym::Greet()
{
	SayOne(TrainerHelloLines);
}

bool AGym::HasTicket() const
{
	return HoursPassed < TicketEnds;
}

void AGym::LoadBar(int32 Kilos)
{
	const int32 PerSide = (Kilos - 20) / 20;
	for (int32 Index = 0; Index < Plates.Num(); ++Index)
	{
		Plates[Index]->SetVisibility(Index / 2 < PerSide);
	}
}

// ---------------------------------------------------------------------------------------------
// Where he stands, and what he chooses there
// ---------------------------------------------------------------------------------------------

AGym::ECorner AGym::FindCorner(const AHasanCharacter& Hasan) const
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	if (!IsInside(Local))
	{
		return ECorner::None;
	}
	const auto IsNear = [&Local](const FVector& Spot, double Reach) { return FVector2D::Distance(FVector2D(Local), FVector2D(Spot)) < Reach; };
	return IsNear(GymTill, 110.0) ? ECorner::Counter : IsNear(BesideBench, 130.0) ? ECorner::Bench : IsNear(BehindBelt, 110.0) ? ECorner::Belt : ECorner::None;
}

FString AGym::FindHint(const AHasanCharacter& Hasan) const
{
	if (Step != EStep::Free || !HasClerk() || (Missions.IsValid() && Missions->IsInScene()) || Hasan.GetDownTime() >= 0.f || Hasan.IsFrozen() || Hasan.Balance->IsBusy())
	{
		return FString();
	}
	switch (FindCorner(Hasan))
	{
	case ECorner::Bench: return TEXT("E / D-pad right: bench press");
	case ECorner::Belt: return TEXT("E / D-pad right: treadmill");
	case ECorner::Counter: return TEXT("E / D-pad right: Kevin's protein shake");
	default: return FString();
	}
}

void AGym::OpenList(AHasanCharacter& Hasan, ECorner NewCorner)
{
	Corner = NewCorner;
	Step = EStep::Chooses;
	StepTime = 0.f;
	Menu = FListMenu();
	Menu.Title = Corner == ECorner::Bench ? TEXT("Bench press") : Corner == ECorner::Belt ? TEXT("Treadmill") : TEXT("Kevin's kitchen");
	Menu.Keys = TEXT("W S / D-pad: choose     E / A: yes     Backspace / B: leave");
	Hasan.Freeze(true);
	FillList(Hasan);
	FListMenu::Show(this, &Menu);
}

void AGym::FillList(const AHasanCharacter& Hasan)
{
	Menu.Purse = UHasanWalletComponent::ToText(Hasan.Wallet->GetCash());
	Menu.Rows.Reset();
	if (Corner == ECorner::Counter)
	{
		Menu.Rows.Add({ TEXT("Protein shake"), UHasanWalletComponent::ToText(ShakePrice), Hasan.Wallet->GetCash() < ShakePrice ? EListLook::Red : EListLook::Normal });
		Menu.Text = bShake ? TEXT("He already has one in him. It has begun to talk.") : TEXT("Oats, eggs, goat milk, and one thing Kevin only whispers. The next exercise counts double, and he is stronger for it.");
		return;
	}
	const bool bBench = Corner == ECorner::Bench;
	for (int32 Index = 0; Index < (bBench ? NumLoads : NumSpeeds); ++Index)
	{
		const int32 Each = bBench ? BenchLoads[Index] : BeltLoads[Index];
		const float Over = bBench ? Each / GetMostKilos(Hasan, bShake) : Each / GetMostSpeed(Hasan, bShake);
		FListRow NewRow;
		NewRow.Name = bBench ? FString::Printf(TEXT("%d kg"), Each) : FString::Printf(TEXT("%d km/h"), Each);
		NewRow.State = Over > 1.5f ? TEXT("not today") : Over > 1.05f ? TEXT("too much") : Over > 0.8f ? TEXT("just right") : TEXT("easy");
		NewRow.Look = Over > 1.05f ? EListLook::Red : EListLook::Normal;
		Menu.Rows.Add(NewRow);
	}
	Menu.Text = bBench ? BenchWords[Menu.Row] : BeltWords[Menu.Row];
	if (!HasTicket())
	{
		Menu.Text += FString::Printf(TEXT(" Day ticket: %s."), *UHasanWalletComponent::ToText(TicketPrice));
	}
	else if (Sore > 0.5f)
	{
		Menu.Text += TEXT(" His muscles are still sore, so it helps less today.");
	}
}

void AGym::Choose(AHasanCharacter& Hasan)
{
	if (Corner == ECorner::Counter)
	{
		if (bShake)
		{
			return;
		}
		if (!Hasan.Wallet->Pay(ShakePrice))
		{
			Menu.Said = TEXT("Kevin says no credit. Kevin says that because of Kevin.");
			return;
		}
		bShake = true;
		Hasan.Belly->AddFood(0.01f, 0.18f);
		Hasan.ActOut(EPersonAct::Eat);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Shake, ToWorld(GymTill + FVector(60.0, 0.0, 110.0)), 0.6f);
		Menu.Said = TEXT("His left eyelid jumps. That is how you know that it works.");
		FillList(Hasan);
		return;
	}
	if (!HasTicket())
	{
		if (!Hasan.Wallet->Pay(TicketPrice))
		{
			Menu.Said = TEXT("Twelve francs. Outside there is a pull-up bar for free. It is a street sign.");
			return;
		}
		TicketEnds = HoursPassed + 24.0;
	}
	Begin(Hasan);
}

// ---------------------------------------------------------------------------------------------
// In rhythm
// ---------------------------------------------------------------------------------------------

void AGym::SetCamera(const AHasanCharacter& Hasan, const FVector& Eye, const FVector& Look, float FieldOfView)
{
	APlayerController* Player = Cast<APlayerController>(Hasan.GetController());
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	}
	if (!Camera || !Player)
	{
		return;
	}
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	Camera->GetCameraComponent()->SetFieldOfView(FieldOfView);
	const FVector From = ToWorld(Eye);
	Camera->SetActorLocationAndRotation(From, (ToWorld(Look) - From).Rotation());
	Player->SetViewTarget(Camera);
}

void AGym::Begin(AHasanCharacter& Hasan)
{
	const bool bBench = Corner == ECorner::Bench;
	Load = bBench ? BenchLoads[Menu.Row] : BeltLoads[Menu.Row];
	Step = EStep::Trains;
	StepTime = 0.f;
	NumHits = NumPerfect = NumMissed = 0;
	Push = 0.f;
	SincePress = 10.f;
	bDropped = false;
	Interval = bBench ? 1.25f - 0.0022f * Load : 0.86f - 0.028f * Load;

	const FVector Spot = bBench ? GymBench : GymBelt;
	const float Yaw = static_cast<float>(GetActorRotation().Yaw);
	Missions->PutHasan(ToWorld(Spot), Yaw);
	Hasan.Freeze(true);
	Hasan.SetActorLocation(ToWorld(Spot) + FVector(0.0, 0.0, 92.0), false, nullptr, ETeleportType::TeleportPhysics);
	Hasan.GetCharacterMovement()->DisableMovement();
	if (bBench)
	{
		LoadBar(Load);
		Hasan.Body->Acting->SetLift(1.f);
		Hasan.ActOut(EPersonAct::BenchPress);
		SetCamera(Hasan, FVector(-120.0, 75.0, 128.0), FVector(-250.0, 212.0, 82.0), 62.f);
	}
	else
	{
		SetCamera(Hasan, FVector(262.0, -212.0, 150.0), FVector(120.0, -66.0, 112.0), 66.f);
	}

	Menu = FListMenu();
	Menu.bList = false;
	Menu.bBeats = true;
	const int32 Num = bBench ? BenchReps : BeltSteps;
	int32 Lane = 1;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		FListBeat Beat;
		// Towards the end it gets faster
		Beat.In = 2.2f + Interval * Index * (1.f - 0.12f * Index / Num);
		if (!bBench)
		{
			// Left, right, left ... but now and then he stumbles
			Lane = FMath::FRand() < 0.1f && Index > 4 ? Lane : -Lane;
			Beat.Lane = Lane;
		}
		Menu.Beats.Add(Beat);
	}
}

void AGym::Hit(AHasanCharacter& Hasan, bool bPerfect)
{
	++NumHits;
	NumPerfect += bPerfect ? 1 : 0;
	Menu.Flash = bPerfect ? 1.f : 0.6f;
	Menu.Power += bPerfect ? 0.05f : 0.02f;
	Push = 1.f;
	SincePress = 0.f;
	const bool bBench = Corner == ECorner::Bench;
	const float Over = bBench ? Load / GetMostKilos(Hasan, bShake) : Load / GetMostSpeed(Hasan, bShake);
	// Whatever he cannot lift he does not lift. The rhythm only helps him to hide it for a while
	Menu.Power -= FMath::Max(0.f, Over - 0.95f) * (bBench ? 0.32f : 0.14f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), bBench ? EGunSound::Pump : EGunSound::Click, Hasan.GetActorLocation(), bBench ? 0.16f : 0.08f);
}

void AGym::Miss(AHasanCharacter& Hasan)
{
	++NumMissed;
	Menu.Flash = -1.f;
	Menu.Power -= Corner == ECorner::Bench ? 0.24f : 0.13f;
	if (Corner == ECorner::Bench)
	{
		Push = 0.f;
		SincePress = 0.f;
	}
	AHasanCharacter::Rumble(GetWorld(), 0.35f, 0.12f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), Corner == ECorner::Bench ? EGunSound::PainMale : EGunSound::Squeak, Hasan.GetActorLocation(), 0.35f);
}

void AGym::MoveBar(const AHasanCharacter& Hasan)
{
	const FVector Left = Hasan.Body->GetLeftPalm();
	const FVector Right = Hasan.Body->GetRightPalm();
	Bar->SetRelativeLocation(ToLocal(0.5 * (Left + Right)) - FVector(0.0, 0.0, 2.5));
}

void AGym::Train(AHasanCharacter& Hasan, float DeltaSeconds)
{
	const bool bBench = Corner == ECorner::Bench;
	const EListKey Key = FListMenu::ReadKeyOrLeave(Hasan);
	if (Key == EListKey::Back)
	{
		Finish(Hasan, false);
		return;
	}
	Hasan.Weapons->PutAwayFor(0.5f);
	Menu.Flash = FMath::FInterpConstantTo(Menu.Flash, 0.f, DeltaSeconds, 3.5f);
	SincePress += DeltaSeconds;
	bool bLeft = false;
	int32 Next = INDEX_NONE;
	for (int32 Index = 0; Index < Menu.Beats.Num(); ++Index)
	{
		FListBeat& Beat = Menu.Beats[Index];
		Beat.In -= DeltaSeconds;
		if (Beat.State != 0)
		{
			continue;
		}
		if (Beat.In < -BeatWide)
		{
			Beat.State = 2;
			Miss(Hasan);
			continue;
		}
		Next = Next == INDEX_NONE ? Index : Next;
		bLeft = true;
	}
	const bool bPressed = bBench ? Key == EListKey::Ok : Key == EListKey::Left || Key == EListKey::Right;
	if (bPressed && Next != INDEX_NONE && StepTime > 0.4f)
	{
		FListBeat& Beat = Menu.Beats[Next];
		const float Off = FMath::Abs(Beat.In);
		const bool bRight = bBench || Beat.Lane == (Key == EListKey::Right ? 1 : -1);
		if (Off < BeatWide && bRight)
		{
			Beat.State = 1;
			Hit(Hasan, Off < BeatSharp);
		}
		else if (Off < 2.f * BeatWide || !bBench)
		{
			// Far too early counts, too: otherwise one only has to press all the time
			Beat.State = Off < 2.f * BeatWide ? 2 : 0;
			Miss(Hasan);
		}
	}
	Menu.Power = FMath::Clamp(Menu.Power, 0.f, 1.f);

	if (LinePause <= 0.f)
	{
		SayOne(TrainerHypeLines);
	}
	if (bBench)
	{
		// Up with the button, and slowly down again until the next beat. When he is at the end it trembles
		const float Part = FMath::Clamp(SincePress / Interval, 0.f, 1.f);
		const float Raised = Push > 0.f ? (Part < 0.4f ? FMath::SmoothStep(0.f, 0.4f, Part) : 1.f - FMath::SmoothStep(0.45f, 1.f, Part)) : 0.3f * FMath::Sin(UE_PI * Part);
		const float Before = StepTime < 1.6f ? 1.f - FMath::SmoothStep(1.f, 1.6f, StepTime) : 0.f;
		const float Trembles = 0.05f * (1.f - Menu.Power) * FMath::Sin(41.f * StepTime);
		Hasan.Body->Acting->SetLift(FMath::Clamp(FMath::Max(Raised, Before) + Trembles, 0.f, 1.f));
		MoveBar(Hasan);
	}
	else
	{
		// He drifts back when he misses, and the belt does not wait
		Hasan.Body->SetScriptedSpeed(FMath::Min(1.f, StepTime / 1.6f) * (150.f + 17.f * Load));
		const double Wanted = GymBelt.X - 62.0 * (1.0 - Menu.Power);
		const FVector Local = ToLocal(Hasan.GetActorLocation());
		const double X = FMath::FInterpTo(Local.X, Wanted, static_cast<double>(DeltaSeconds), 2.5);
		Hasan.SetActorLocation(ToWorld(FVector(X, GymBelt.Y, Local.Z)), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (Menu.Power <= 0.f)
	{
		Finish(Hasan, true);
	}
	else if (!bLeft)
	{
		Finish(Hasan, false);
	}
}

void AGym::Finish(AHasanCharacter& Hasan, bool bFailed)
{
	const bool bBench = Corner == ECorner::Bench;
	Step = EStep::Ends;
	StepTime = 0.f;
	bDropped = bFailed;
	Menu.bBeats = false;
	FListMenu::Show(nullptr, nullptr);

	// ---- What it was good for ----
	const int32 All = bBench ? BenchReps : BeltSteps;
	const float Done = static_cast<float>(NumHits) / All;
	const float Worth = Done * (0.75f + 0.5f * NumPerfect / FMath::Max(1, NumHits)) * (1.f - 0.75f * Sore) * (bShake ? 2.f : 1.f) * (bFailed ? 0.4f : 1.f);
	if (NumHits > 0)
	{
		if (bBench)
		{
			Hasan.Skills->Practise(ESkill::Strength, 0.06f * Worth * Load / 70.f);
		}
		else
		{
			Hasan.Skills->Practise(ESkill::Stamina, 0.06f * Worth * Load / 12.f);
			Hasan.Skills->Practise(ESkill::Lungs, 0.015f * Worth);
		}
		Hasan.Belly->AddFood((bBench ? -0.03f : -0.09f) * Done, 0.f);
		Sore = FMath::Min(1.f, Sore + 0.4f * Done);
		bShake = false;
	}

	if (!bFailed)
	{
		if (HasClerk() && Done > 0.4f)
		{
			SayOne(TrainerGoodLines);
		}
		Hasan.Body->SetScriptedSpeed(-1.f);
		return;
	}
	SayOne(TrainerDropLines);
	if (bBench)
	{
		// The bar is on his chest, and it does not want to go
		HurtHim(Hasan, FMath::Min(38.f, 0.32f * Load));
		Hasan.Body->Acting->SetLift(0.f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::PunchHeavy, Hasan.GetActorLocation(), 0.8f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::PainMale, Hasan.GetActorLocation(), 0.9f);
		AHasanCharacter::Rumble(GetWorld(), 1.f, 0.3f);
		return;
	}
	// The belt throws him through the room
	Leave(Hasan);
	Hasan.SetActorLocation(ToWorld(FVector(18.0, GymBelt.Y, 0.0)) + FVector(0.0, 0.0, 104.0), false, nullptr, ETeleportType::TeleportPhysics);
	Hasan.Balance->Fall(GetActorForwardVector() * (-22.0 * Load) + FVector(0.0, 0.0, 130.0));
	HurtHim(Hasan, 0.8f * Load);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::PainMale, Hasan.GetActorLocation(), 0.8f);
}

void AGym::Leave(AHasanCharacter& Hasan)
{
	const bool bTrained = Step == EStep::Ends;
	Step = EStep::Free;
	FListMenu::Show(nullptr, nullptr);
	if (bTrained)
	{
		Hasan.Body->SetScriptedSpeed(-1.f);
		Hasan.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Bar->SetRelativeLocation(GymBarRest);
		if (Hasan.GetDownTime() < 0.f)
		{
			const bool bBench = Corner == ECorner::Bench;
			Missions->PutHasan(ToWorld(bBench ? BesideBench : BehindBelt), static_cast<float>(GetActorRotation().Yaw) + (bBench ? -90.f : 180.f));
		}
	}
	Hasan.ActOut(EPersonAct::None);
	Hasan.Freeze(false);
	if (APlayerController* Player = Cast<APlayerController>(Hasan.GetController()))
	{
		Player->SetViewTarget(&Hasan);
	}
	if (Camera)
	{
		Camera->Destroy();
		Camera = nullptr;
	}
}

void AGym::Live(AHasanCharacter& Hasan, float DeltaSeconds)
{
	static const int32 Trainers[] = { PersonModels::Gym };
	if (UpdateClerk(Hasan, Trainers, TrainerSpot, 180.f, /*GunSlot*/ 0, true))
	{
		const FVector Room = ToWorld(FVector(-60.0, 40.0, 120.0));
		Clerk->Stay(&Room);
	}
	const double Hour = GameClock::GetHour(GetWorld());
	if (LastHour >= 0.0)
	{
		const double Passed = FMath::Fmod(Hour - LastHour + 24.0, 24.0);
		HoursPassed += Passed;
		Sore = FMath::Max(0.f, Sore - static_cast<float>(Passed / 14.0));
	}
	LastHour = Hour;
	StepTime += DeltaSeconds;

	switch (Step)
	{
	case EStep::Free:
		if (HasClerk() && LinePause <= 0.f && IsAimedAt(Hasan))
		{
			SayOne(TrainerFearLines);
		}
		break;

	case EStep::Chooses:
	{
		// The button that has opened the list is still fresh in the first picture
		const EListKey Key = FListMenu::ReadKeyOrLeave(Hasan);
		if (Key == EListKey::Back || !HasClerk())
		{
			Leave(Hasan);
		}
		else if (Key == EListKey::Up || Key == EListKey::Down)
		{
			Menu.Step(Key == EListKey::Up ? -1 : 1);
			Menu.Said.Reset();
			FillList(Hasan);
		}
		else if (Key == EListKey::Ok && StepTime > 0.15f)
		{
			Choose(Hasan);
		}
		break;
	}

	case EStep::Trains:
		Train(Hasan, DeltaSeconds);
		break;

	case EStep::Ends:
		if (Corner == ECorner::Bench)
		{
			// After a while the trainer lifts it off him
			Hasan.Body->Acting->SetLift(bDropped ? 0.02f * FMath::Sin(23.f * StepTime) : FMath::Min(1.f, 2.f * StepTime));
			MoveBar(Hasan);
		}
		if (StepTime > (bDropped ? 3.2f : Corner == ECorner::Bench ? 1.2f : 0.3f) || Hasan.GetDownTime() >= 0.f)
		{
			Leave(Hasan);
		}
		break;
	}
}

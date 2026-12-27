// Grand Theft Automechatroniker

#include "StuntRamp.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanSkills.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/StuntRamp.inl"

namespace
{
	/** As in Tools/Blender/street.py, see ramp_height there */
	constexpr double StuntRampLong = 900.0;
	constexpr double StuntRampWide = 420.0;
	constexpr double StuntRampFoot = 0.0524;  // 3 degrees
	constexpr double StuntRampLip = 0.2679;   // 15 degrees

	/** Slower than this over the edge is no jump but an accident (cm/s) */
	constexpr double StuntSlowest = 900.0;
	/** Seconds after touching the road */
	constexpr float StuntJudgeTime = 1.1f;

	double FindRampHeight(double Along)
	{
		return 4.0 + StuntRampFoot * Along + (StuntRampLip - StuntRampFoot) * Along * Along / (2.0 * StuntRampLong);
	}

	const FTalkLine StuntGoodLines[] = {
		{ ESpeaker::Hasan, TEXT("I was in the airspace! Of Kloten!") },
		{ ESpeaker::Hasan, TEXT("My stomach is still up there.") },
		{ ESpeaker::Hasan, TEXT("The suspension says goodbye. It was a good suspension.") },
		{ ESpeaker::Hasan, TEXT("Nobody saw that. NOBODY saw that? Seriously?") },
	};
	const FTalkLine StuntBadLines[] = {
		{ ESpeaker::Hasan, TEXT("As planned. Exactly as planned.") },
		{ ESpeaker::Hasan, TEXT("The wheels belong at the bottom. First year of training.") },
		{ ESpeaker::Hasan, TEXT("Kevin said: \"physics is only an opinion\". Kevin is an idiot.") },
	};
}

AStuntRamp::AStuntRamp()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Mesh;
}

AStuntRamp* AStuntRamp::Make(UWorld* World, const FString& Name, const FVector& Place, float Yaw, double Metres)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStuntRamp* Ramp = World->SpawnActor<AStuntRamp>(AStuntRamp::StaticClass(), Place, FRotator(0.0, Yaw, 0.0), Params);
	if (!Ramp)
	{
		return nullptr;
	}
	Ramp->Key = TEXT("Stunt.") + Name;
	Ramp->Needed = Metres;
	AutoSaves::AddPart(Ramp->Key,
		[Self = TWeakObjectPtr<AStuntRamp>(Ramp)](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(Self->Key, Self->bDone ? 1.0 : 0.0);
				Game.Numbers.Add(Self->Key + TEXT(".Best"), Self->Best);
			}
		},
		[Self = TWeakObjectPtr<AStuntRamp>(Ramp)](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Self->bDone = Game.Numbers.FindRef(Self->Key) > 0.5;
				Self->Best = Game.Numbers.FindRef(Self->Key + TEXT(".Best"));
			}
		});
	return Ramp;
}

AStuntRamp* AStuntRamp::Put(UWorld* World, const FString& Name, const FVector& Ground, float Yaw, double Metres)
{
	AStuntRamp* Ramp = Make(World, Name, Ground, Yaw, Metres);
	if (Ramp)
	{
		Ramp->BuildRamp();
	}
	return Ramp;
}

AStuntRamp* AStuntRamp::Mark(UWorld* World, const FString& Name, const FVector& Edge, float Yaw, double Metres)
{
	return Make(World, Name, Edge, Yaw, Metres);
}

void AStuntRamp::BeginPlay()
{
	Super::BeginPlay();
	AMissions::Get(GetWorld()); // it writes the result on the screen
}

void AStuntRamp::BuildRamp()
{
	AutoModels::Build(Mesh, AutoData_StuntRamp::Model);
	EdgePlace = FVector(0.5 * StuntRampLong, 0.0, FindRampHeight(StuntRampLong));

	const auto AddBlock = [this](const FVector& Middle, const FVector& Half, double Pitch)
	{
		UBoxComponent* Block = NewObject<UBoxComponent>(this);
		Block->SetupAttachment(RootComponent);
		Block->SetRelativeLocationAndRotation(Middle, FRotator(Pitch, 0.0, 0.0));
		Block->InitBoxExtent(Half);
		Block->SetCollisionProfileName(TEXT("BlockAll"));
		Block->SetGenerateOverlapEvents(false);
		Block->SetCanEverAffectNavigation(false);
		Block->RegisterComponent();
	};
	// ---- The planks: flat pieces that follow the bend ----
	constexpr int32 NumPieces = 10;
	constexpr double Thick = 6.0;
	for (int32 Piece = 0; Piece < NumPieces; ++Piece)
	{
		const double From = StuntRampLong * Piece / NumPieces;
		const double To = StuntRampLong * (Piece + 1) / NumPieces;
		const double Low = FindRampHeight(From);
		const double High = FindRampHeight(To);
		const double Tilt = FMath::Atan2(High - Low, To - From);
		const FVector Top(0.5 * (From + To - StuntRampLong), 0.0, 0.5 * (Low + High));
		AddBlock(Top - FVector(-FMath::Sin(Tilt), 0.0, FMath::Cos(Tilt)) * Thick, FVector(0.5 * (To - From) / FMath::Cos(Tilt) + 0.5, 0.5 * StuntRampWide, Thick), FMath::RadiansToDegrees(Tilt));
	}
	// ---- And what is below them ----
	for (const double Along : { 480.0, 690.0, 850.0 })
	{
		const double HalfHigh = 0.5 * (FindRampHeight(Along - 45.0) - 14.0);
		AddBlock(FVector(Along - 0.5 * StuntRampLong, 0.0, HalfHigh), FVector(42.0, 205.0, HalfHigh), 0.0);
	}
}

int32 AStuntRamp::CountDone(const UWorld* World, int32& OutAll)
{
	OutAll = 0;
	int32 Done = 0;
	for (TActorIterator<AStuntRamp> It(World); It; ++It)
	{
		++OutAll;
		Done += It->bDone ? 1 : 0;
	}
	return Done;
}

// ---------------------------------------------------------------------------------------------
// The flight
// ---------------------------------------------------------------------------------------------

bool AStuntRamp::HasTakenOff(const AHasanCar& Car) const
{
	if (Car.GetNumWheelsDown() > 0)
	{
		return false;
	}
	const FVector Place = GetActorTransform().InverseTransformPosition(Car.GetActorLocation()) - EdgePlace;
	const double Forward = FVector::DotProduct(Car.GetVelocity(), GetActorForwardVector());
	return Place.X > -250.0 && Place.X < 700.0 && FMath::Abs(Place.Y) < 0.5 * StuntRampWide + 120.0 && Place.Z > 0.0 && Place.Z < 500.0 && Forward > StuntSlowest
		&& Forward > 0.8 * Car.GetVelocity().Size2D();
}

void AStuntRamp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StepTime += DeltaSeconds;
	if (Step == EStep::Waits)
	{
		const AMissions* Missions = AMissions::Find(GetWorld());
		AHasanCharacter* Hasan = Missions ? Missions->GetHasan() : nullptr;
		AHasanCar* Car = Hasan ? Missions->GetHisCar() : nullptr;
		if (Car && !Car->IsRidingAlong() && HasTakenOff(*Car))
		{
			TakeOff(*Hasan, *Car);
		}
		return;
	}

	AHasanCharacter* Hasan = Flyer.Get();
	AHasanCar* Car = Flown.Get();
	if (!Hasan || !Car || Hasan->GetDownTime() >= 0.f || !Car->IsDrivenBy(Hasan))
	{
		// Jumped out, flew through the windscreen, or worse
		EndPicture();
		Step = EStep::Waits;
		return;
	}
	if (Step == EStep::Flies)
	{
		Fly(*Car, DeltaSeconds);
		if ((StepTime > 0.12f && Car->GetNumWheelsDown() > 0) || (StepTime > 0.4f && Car->GetVelocity().Size() < 250.0) || StepTime > 9.f)
		{
			Step = EStep::Lands;
			StepTime = 0.f;
		}
		return;
	}
	Fly(*Car, 0.f);
	if (StepTime > 0.35f)
	{
		EndPicture();
	}
	if (StepTime > StuntJudgeTime)
	{
		EndPicture();
		Step = EStep::Waits;
		Judge(*Hasan, *Car);
	}
}

void AStuntRamp::TakeOff(AHasanCharacter& Hasan, AHasanCar& Car)
{
	Step = EStep::Flies;
	StepTime = 0.f;
	Flyer = &Hasan;
	Flown = &Car;
	Start = Car.GetActorLocation();
	LastTurn = Car.GetActorQuat();
	Spin = FVector::ZeroVector;
	Far = 0.0;
	Highest = 0.0;
	ShowFlight(Hasan, Car);
}

void AStuntRamp::Fly(AHasanCar& Car, float DeltaSeconds)
{
	const FVector Here = Car.GetActorLocation();
	if (Step == EStep::Flies)
	{
		Far = 0.01 * (Here - Start).Size2D();
		Highest = FMath::Max(Highest, 0.01 * (Here.Z + HasanCarShape::GroundHeight - GetActorLocation().Z));
		const FQuat Turned = LastTurn.Inverse() * Car.GetActorQuat();
		Spin += (Turned.W < 0.0 ? FQuat(-Turned.X, -Turned.Y, -Turned.Z, -Turned.W) : Turned).ToRotationVector() * (180.0 / UE_DOUBLE_PI);
		LastTurn = Car.GetActorQuat();
	}
	if (bPicture && Camera)
	{
		const FVector From = Camera->GetActorLocation();
		Camera->SetActorRotation((Here + FVector(0.0, 0.0, 20.0) - From).Rotation());
	}
}

void AStuntRamp::ShowFlight(const AHasanCharacter& Hasan, const AHasanCar& Car)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController(); // Hasan has none while he drives
	const FVector Speed = Car.GetVelocity();
	if (!Player || Speed.Size() < 1300.0)
	{
		return; // a small hop needs no picture
	}
	// About where it comes down again, and a place beside the way there from which one sees everything
	const double Up = FMath::Max(0.0, Speed.Z);
	const double Time = (Up + FMath::Sqrt(Up * Up + 2.0 * 980.0 * FMath::Max(50.0, EdgePlace.Z))) / 980.0;
	const FVector Middle = Car.GetActorLocation() + FVector(Speed.X, Speed.Y, 0.0) * (0.55 * Time);
	const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Speed.GetSafeNormal2D());
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(StuntCamera), /*bTraceComplex*/ false);
	TraceParams.AddIgnoredActor(this);
	TraceParams.AddIgnoredActor(&Car);
	TraceParams.AddIgnoredActor(&Hasan);
	for (const double Away : { 850.0, -850.0, 600.0, -600.0 })
	{
		FVector Eye = Middle + Side * Away;
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye + FVector(0.0, 0.0, 300.0), Eye - FVector(0.0, 0.0, 800.0), ECC_Visibility, TraceParams) || Hit.ImpactNormal.Z < 0.7)
		{
			continue;
		}
		Eye = Hit.ImpactPoint + FVector(0.0, 0.0, 85.0);
		const auto IsFree = [&](const FVector& Seen)
		{
			FHitResult Wall;
			return !GetWorld()->LineTraceSingleByChannel(Wall, Eye, Seen, ECC_Visibility, TraceParams);
		};
		if (!IsFree(Car.GetActorLocation() + FVector(0.0, 0.0, 60.0)) || !IsFree(Middle + FVector(0.0, 0.0, 60.0)))
		{
			continue;
		}
		if (!Camera)
		{
			Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Eye, FRotator::ZeroRotator, FActorSpawnParameters());
		}
		if (Camera)
		{
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			Camera->GetCameraComponent()->SetFieldOfView(62.f);
			Camera->SetActorLocationAndRotation(Eye, (Car.GetActorLocation() - Eye).Rotation());
			Player->SetViewTarget(Camera);
			bPicture = true;
			Flyer->SetFlying(true);
		}
		return;
	}
}

void AStuntRamp::EndPicture()
{
	if (!bPicture)
	{
		return;
	}
	bPicture = false;
	AHasanCharacter* Hasan = Flyer.Get();
	if (!Hasan)
	{
		return;
	}
	Hasan->SetFlying(false);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->GetPawn() && Player->GetViewTarget() == Camera)
	{
		Player->SetViewTarget(Player->GetPawn());
	}
}

FString AStuntRamp::Describe() const
{
	FString Text = FString::Printf(TEXT("%.1f m far, %.1f m high"), Far, Highest);
	const int32 Rolls = FMath::RoundToInt32(FMath::Abs(Spin.X) / 360.0);
	const int32 Flips = FMath::RoundToInt32(FMath::Abs(Spin.Y) / 360.0);
	if (Rolls > 0)
	{
		Text += Rolls > 1 ? FString::Printf(TEXT(", %d rolls"), Rolls) : FString(TEXT(", one roll"));
	}
	if (Flips > 0)
	{
		Text += Flips > 1 ? FString::Printf(TEXT(", %d somersaults"), Flips) : FString(TEXT(", one somersault"));
	}
	if (FMath::Abs(Spin.Z) > 150.0)
	{
		Text += FString::Printf(TEXT(", turned by %d degrees"), 90 * FMath::RoundToInt32(FMath::Abs(Spin.Z) / 90.0));
	}
	return Text;
}

void AStuntRamp::Judge(AHasanCharacter& Hasan, const AHasanCar& Car)
{
	AMissions* Missions = AMissions::Get(GetWorld());
	const bool bOnWheels = Car.GetActorUpVector().Z > 0.6 && !Car.IsWrecked();
	const bool bFar = Far >= Needed;
	if (Far < 5.0)
	{
		return;
	}
	Hasan.Skills->NoteBest(EHasanCount::LongestJump, bOnWheels ? Far : 0.0);
	const bool bMayTalk = Missions && Missions->GetPhase() == EMissionPhase::Free && !Missions->Talk.IsBusy();
	const auto SayOne = [&](const TCHAR* Name, TArrayView<const FTalkLine> Lines)
	{
		if (bMayTalk)
		{
			const int32 Index = FMath::RandRange(0, static_cast<int32>(Lines.Num()) - 1);
			Missions->Talk.Start(*FString::Printf(TEXT("%s%d"), Name, Index + 1), MakeArrayView(&Lines[Index], 1));
		}
	};
	if (!bOnWheels || !bFar)
	{
		Hasan.Weapons->Say(*(!bOnWheels ? FString::Printf(TEXT("%s. On the wheels it would count"), *Describe()) : FString::Printf(TEXT("%s. %d m are needed"), *Describe(), FMath::CeilToInt32(Needed))));
		if (!bOnWheels)
		{
			SayOne(TEXT("StuntBad"), StuntBadLines);
		}
		return;
	}
	const bool bRecord = Far > Best + 0.1;
	Best = FMath::Max(Best, Far);
	if (bDone)
	{
		Hasan.Weapons->Say(*(Describe() + (bRecord ? TEXT(". A new record here!") : TEXT(""))));
		return;
	}
	bDone = true;
	int32 All = 0;
	const int32 Done = CountDone(GetWorld(), All);
	const int32 Francs = 10 * FMath::RoundToInt32(3.0 + 0.4 * Needed) + (Done == All ? 1000 : 0);
	Hasan.Wallet->AddCash(Francs);
	if (Missions)
	{
		Missions->Announce(TEXT("KEVIN AIR"), FString::Printf(TEXT("Stunt jump %d of %d"), Done, All), Describe() + TEXT("   ") + UHasanWalletComponent::ToText(Francs));
	}
	SayOne(TEXT("StuntGood"), StuntGoodLines);
}

// Grand Theft Automechatroniker

#include "PeopleShow.h"
#include "Automechatroniker.h"
#include "AutoSave.h"
#include "CarElectrics.h"
#include "Citizen.h"
#include "Crate.h"
#include "Explosive.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanClimb.h"
#include "HasanCover.h"
#include "HasanHealth.h"
#include "HasanMelee.h"
#include "HasanWallet.h"
#include "ImpoundYard.h"
#include "HasanWeapons.h"
#include "PersonHit.h"
#include "PersonModels.h"
#include "Helicopter.h"
#include "HasanPhone.h"
#include "Police.h"
#include "TsueriLive.h"
#include "StreetFire.h"
#include "StreetPeople.h"
#include "Throwable.h"
#include "SpeedCamera.h"
#include "WaterJet.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	FAutoConsoleCommandWithWorldAndArgs ShowCommand(
		TEXT("auto.Show"),
		TEXT("Plays scenes with people and takes pictures of them (Saved/Show). \"auto.Show quit\" closes the game at the end."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APeopleShow* Show = World && World->IsGameWorld() ? World->SpawnActor<APeopleShow>() : nullptr;
			if (Show)
			{
				Show->bQuitAtTheEnd = Args.Num() > 0 && Args[0] == TEXT("quit");
			}
		}));
}

APeopleShow::APeopleShow()
{
	PrimaryActorTick.bCanEverTick = true;
}

void APeopleShow::BeginPlay()
{
	Super::BeginPlay();
	AutoSaves::Forbid(true); // nobody wants to continue from here
	Camera = GetWorld()->SpawnActor<ACameraActor>();
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(58.f);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	Plan();
}

void APeopleShow::EndPlay(const EEndPlayReason::Type Reason)
{
	AutoSaves::Forbid(false);
	Super::EndPlay(Reason);
}

void APeopleShow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Hasan.IsValid())
	{
		// The game needs a moment to start
		for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
		{
			Hasan = *It;
			Hasan->Weapons->OwnAll();
			Home = FTransform(FRotator(0.0, It->GetActorRotation().Yaw, 0.0), It->GetActorLocation());
		}
		return;
	}
	Clock += DeltaSeconds;
	PicturesTime += DeltaSeconds;
	SlowestPicture = FMath::Max(SlowestPicture, DeltaSeconds);
	++Pictures;
	while (NextStep < Steps.Num() && Clock >= Steps[NextStep].Time)
	{
		Steps[NextStep++].What();
	}
}

void APeopleShow::Then(float Pause, TFunction<void()> What)
{
	PlanTime += Pause;
	Steps.Add({ PlanTime, MoveTemp(What) });
}

void APeopleShow::Picture(float Pause, const TCHAR* Name)
{
	Then(Pause, [this, Name]()
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Show"), FString(Name) + TEXT(".png")), /*bInShowUI*/ false, /*bAddFilenameSuffix*/ false);
		Note(Name);
	});
}

void APeopleShow::Note(const TCHAR* What) const
{
	FString Line;
	for (const TWeakObjectPtr<ACitizen>& Person : Folks)
	{
		if (Person.IsValid())
		{
			Line += FString::Printf(TEXT(" [state %d health %.0f at %.0f %.0f %.0f]"), static_cast<int32>(Person->GetState()), Person->GetHealth(),
				(Person->GetMiddle() - Home.GetLocation()).X, (Person->GetMiddle() - Home.GetLocation()).Y, (Person->GetMiddle() - Home.GetLocation()).Z);
		}
	}
	const FVector Place = Home.InverseTransformPosition(Hasan->GetActorLocation());
	UE_LOG(LogAuto, Log, TEXT("Show %s / %s: Hasan %.2f at %.0f %.0f %.0f, picture %.1f ms (slowest %.1f)%s"), SceneName, What, Hasan->Health->GetPart(), Place.X, Place.Y, Place.Z,
		1000.f * PicturesTime / FMath::Max(1, Pictures), 1000.f * SlowestPicture, *Line);
}

void APeopleShow::Scene(const TCHAR* Name, const FVector& Eye, const FVector& Look)
{
	Then(0.8f, [this, Name, Eye, Look]()
	{
		SceneName = Name;
		SlowestPicture = PicturesTime = 0.f;
		Pictures = 0;
		Folks.Reset();
		for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
		{
			It->Destroy();
		}
		if (Car.IsValid() && Car->IsDrivenBy(Hasan.Get()))
		{
			Car->DropDriver();
		}
		Hasan->Melee->SetGuard(false);
		Hasan->Melee->Interrupt();
		Hasan->Weapons->SetAiming(false);
		Hasan->Weapons->SetTrigger(false);
		Hasan->Weapons->Select(0);
		Hasan->Health->Heal();
		Hasan->Balance->Stop();
		Hasan->Cover->Leave();
		Hasan->GetCharacterMovement()->StopMovementImmediately();
		Hasan->SetActorLocationAndRotation(Home.GetLocation(), Home.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		APlayerController* Player = GetWorld()->GetFirstPlayerController();
		if (Player && Camera)
		{
			Player->SetControlRotation(FRotator(-4.0, Home.Rotator().Yaw, 0.0));
			const FVector Place = Home.TransformPosition(Eye);
			Camera->SetActorLocationAndRotation(Place, (Home.TransformPosition(Look) - Place).Rotation());
			Player->SetViewTarget(Camera);
		}
	});
}

ACitizen* APeopleShow::Somebody(double Ahead, double Side, float Yaw, int32 Kind, int32 Temper, int32 GunSlot)
{
	const FVector Place = Home.TransformPosition(FVector(Ahead, Side, -92.0));
	ACitizen* Person = AStreetPeople::Get(GetWorld())->Make(Place, static_cast<float>(Home.Rotator().Yaw) + Yaw, Kind, (Kind + Folks.Num()) % 3, Temper, GunSlot);
	if (Person)
	{
		Person->WaitHere(60.f);
		Folks.Add(Person);
	}
	return Person;
}

void APeopleShow::ShowFromHere() const
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Camera)
	{
		Player->SetViewTarget(Camera);
	}
}

void APeopleShow::PutCar(double Ahead, double Side, float Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Car = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Home.TransformPosition(FVector(Ahead, Side, -29.0)), FRotator(0.0, Home.Rotator().Yaw + Yaw, 0.0), Params);
}

void APeopleShow::PutBlock(double Ahead, const FVector& HalfSize)
{
	if (Block.IsValid())
	{
		Block->Destroy();
	}
	// The cars only feel boxes
	AActor* Wall = GetWorld()->SpawnActor<AActor>();
	if (!Wall)
	{
		return;
	}
	UBoxComponent* Hard = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Hard);
	Hard->SetBoxExtent(HalfSize);
	Hard->SetCollisionProfileName(TEXT("BlockAll"));
	Hard->RegisterComponent();
	UStaticMeshComponent* Concrete = NewObject<UStaticMeshComponent>(Wall);
	Concrete->SetupAttachment(Hard);
	Concrete->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Concrete->SetRelativeScale3D(HalfSize / 50.0);
	Concrete->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Concrete->RegisterComponent();
	Wall->SetActorLocationAndRotation(Home.TransformPosition(FVector(Ahead, 0.0, HalfSize.Z - 92.0)), Home.Rotator());
	Block = Wall;
}

void APeopleShow::StartClimbing()
{
	Note(Hasan->Climb->TryStart(Hasan->GetActorForwardVector(), 160.f, false) ? TEXT("climbs") : TEXT("does NOT climb"));
}

void APeopleShow::Plan()
{
	using namespace PersonModels;
	const FVector Beside(60.0, -330.0, 45.0);
	const FVector Middle(55.0, 0.0, -5.0);

	// ---- The street as it is, for the speed ----
	Then(6.f, [this]() { SceneName = TEXT("street"); SlowestPicture = PicturesTime = 0.f; Pictures = 0; });
	Picture(5.f, TEXT("street"));
	Then(0.2f, [this]() { AStreetPeople::Get(GetWorld())->MaxPeople = 0; APolice::Get(GetWorld())->SetOnHoliday(true); });

	Scene(TEXT("line-up"), FVector(-120.0, 0.0, 40.0), FVector(400.0, 0.0, -10.0));
	Then(0.1f, [this]()
	{
		for (int32 Kind = 0; Kind < Num; ++Kind)
		{
			Somebody(420.0 + 30.0 * (Kind % 2), (Kind - 3.5) * 82.0, 180.f, Kind, 1);
		}
		Hasan->SetActorLocation(Home.TransformPosition(FVector(-600.0, 0.0, 0.0)));
	});
	Picture(0.8f, TEXT("line-up"));

	Scene(TEXT("fists"), Beside, Middle);
	Then(0.1f, [this]() { Somebody(110.0, 0.0, 180.f, Gym, 3); Hasan->Melee->SetGuard(true); });
	for (int32 Blow = 0; Blow < 4; ++Blow)
	{
		Then(0.45f, [this]() { Hasan->Melee->Press(); });
		Then(0.05f, [this]() { Hasan->Melee->Release(); });
		if (Blow == 1)
		{
			Picture(0.17f, TEXT("fists"));
		}
	}
	Then(0.6f, [this]() { Note(TEXT("after four blows")); });

	Scene(TEXT("belly"), Beside, Middle);
	Then(0.1f, [this]() { Somebody(95.0, 0.0, 180.f, Manager, 3); });
	Then(0.2f, [this]() { Hasan->Melee->Press(); });
	Then(0.35f, [this]() { Hasan->Melee->Release(); });
	Picture(0.25f, TEXT("belly"));
	Then(1.5f, [this]() { Note(TEXT("after")); });

	Scene(TEXT("wrench"), Beside, Middle);
	Then(0.1f, [this]() { Hasan->Weapons->Select(9); });
	Then(0.9f, [this]() { Somebody(110.0, 0.0, 180.f, Office, 2); });
	Then(0.3f, [this]() { Hasan->Melee->Press(); });
	Then(0.35f, [this]() { Hasan->Melee->Release(); });
	Picture(0.3f, TEXT("wrench"));
	Picture(1.8f, TEXT("wrench-after"));

	Scene(TEXT("takedown"), Beside, Middle);
	Then(0.1f, [this]() { Somebody(95.0, 0.0, 0.f, Casual, 1); });
	Then(0.3f, [this]() { Hasan->Melee->Press(); });
	Then(0.05f, [this]() { Hasan->Melee->Release(); });
	Picture(0.4f, TEXT("takedown"));
	Then(1.5f, [this]() { Note(TEXT("after")); });

	Scene(TEXT("shield"), FVector(230.0, -300.0, 45.0), FVector(120.0, 0.0, 0.0));
	Then(0.1f, [this]() { Somebody(95.0, 0.0, 0.f, Worker, 1); });
	Then(0.3f, [this]() { Note(Hasan->Melee->UseHands() ? TEXT("grabbed") : TEXT("NOT grabbed")); });
	Then(0.6f, [this]() { Hasan->Weapons->Select(1); });
	Then(0.8f, [this]()
	{
		if (ACitizen* Gunner = Somebody(900.0, 40.0, 180.f, Heavy, 3, 4))
		{
			Gunner->Hear(EStreetNoise::Shot, Hasan->GetActorLocation(), Hasan.Get());
		}
		Hasan->Weapons->SetAiming(true);
	});
	Picture(1.f, TEXT("shield"));
	Then(3.f, [this]() { Note(TEXT("after three seconds under fire")); });

	Scene(TEXT("body"), FVector(230.0, -300.0, 60.0), FVector(40.0, 0.0, 0.0));
	Then(0.1f, [this]()
	{
		if (ACitizen* Victim = Somebody(110.0, 0.0, 180.f, Office, 1))
		{
			FPersonHit Hit;
			Hit.Kind = EHitKind::Bullet;
			Hit.Point = Victim->GetActorLocation() + FVector(0.0, 0.0, 35.0);
			Hit.Way = Hasan->GetActorForwardVector();
			Hit.Damage = 400.f;
			Hit.By = Hasan.Get();
			Victim->TakeHit(Hit);
		}
	});
	Then(3.f, [this]()
	{
		if (Folks.Num() > 0 && Folks[0].IsValid())
		{
			const FVector Lies = Folks[0]->GetMiddle();
			Hasan->SetActorLocation(FVector(Lies.X, Lies.Y, Hasan->GetActorLocation().Z) - Hasan->GetActorForwardVector() * 75.0);
		}
	});
	Then(0.3f, [this]() { Note(Hasan->Melee->UseHands() ? TEXT("picks it up") : TEXT("does NOT pick it up")); });
	Picture(2.2f, TEXT("body"));
	Then(0.2f, [this]() { Hasan->Melee->UseHands(); });
	Then(1.5f, [this]() { Note(TEXT("put down")); });

	Scene(TEXT("brick"), FVector(-160.0, -120.0, 70.0), FVector(500.0, 20.0, 0.0));
	Then(0.1f, [this]() { AThrowable::Place(GetWorld(), EThrowable::Brick, Home.TransformPosition(FVector(50.0, 20.0, -92.0)), 0.f); Somebody(550.0, 0.0, 180.f, Senior, 1); });
	Then(0.3f, [this]() { Note(Hasan->Melee->UseHands() ? TEXT("picks up") : TEXT("does NOT pick up")); });
	Then(1.f, [this]() { Hasan->Melee->Press(); });
	Picture(0.55f, TEXT("brick"));
	Then(1.5f, [this]() { Note(TEXT("after")); });

	Scene(TEXT("shotgun"), FVector(150.0, -380.0, 60.0), FVector(230.0, 0.0, -15.0));
	Then(0.1f, [this]() { Hasan->Weapons->MoveTo(3, EWeaponPlace::OnHasan); Hasan->Weapons->Select(3); });
	Then(1.f, [this]() { Somebody(330.0, 0.0, 180.f, Casual, 0); Somebody(420.0, 70.0, 180.f, Grandma, 1); });
	Then(0.1f, [this]() { Hasan->Weapons->SetAiming(true); });
	Then(0.7f, [this]() { Hasan->Weapons->SetTrigger(true); });
	Then(0.05f, [this]() { Hasan->Weapons->SetTrigger(false); });
	Picture(0.1f, TEXT("shotgun"));
	Then(1.f, [this]() { Hasan->Weapons->SetTrigger(true); });
	Then(0.05f, [this]() { Hasan->Weapons->SetTrigger(false); });
	Picture(2.5f, TEXT("shotgun-after"));

	Scene(TEXT("blast"), FVector(-250.0, -420.0, 150.0), FVector(500.0, 0.0, -20.0));
	Then(0.1f, [this]()
	{
		for (int32 Index = 0; Index < 6; ++Index)
		{
			Somebody(600.0 + 130.0 * FMath::Cos(Index * 1.05), 130.0 * FMath::Sin(Index * 1.05), 60.f * Index, Index, 1);
		}
	});
	Then(0.6f, [this]() { AExplosive::Explode(GetWorld(), Home.TransformPosition(FVector(600.0, 0.0, -70.0)), 1.f, Hasan.Get()); });
	Picture(0.3f, TEXT("blast"));
	Picture(3.5f, TEXT("blast-after"));

	// ---- Pushed from the side ----
	const FVector InFront(430.0, 130.0, 30.0);
	Scene(TEXT("stagger"), InFront, FVector(0.0, 90.0, -15.0));
	Then(0.6f, [this]() { Hasan->Balance->Push(Hasan->GetActorRightVector() * 235.0); });
	Picture(0.24f, TEXT("stagger-1"));
	Picture(0.35f, TEXT("stagger-2"));
	Then(1.5f, [this]() { Note(Hasan->Balance->IsBusy() ? TEXT("he is still NOT on his feet") : TEXT("on his feet")); });
	Scene(TEXT("fall"), FVector(620.0, 420.0, 60.0), FVector(0.0, 330.0, -50.0));
	Then(0.6f, [this]() { Hasan->Balance->Push(Hasan->GetActorRightVector() * 520.0); });
	Picture(0.5f, TEXT("fall-1"));
	Picture(0.9f, TEXT("fall-2"));
	Then(3.2f, [this]() { Note(Hasan->Balance->IsBusy() ? TEXT("he is still NOT on his feet") : TEXT("on his feet")); });

	// ---- Behind walls: sits there, shoots over it without looking, looks over it; and around the corner of a high one ----
	const FVector BehindHim(-330.0, -230.0, 60.0);
	Scene(TEXT("cover"), BehindHim, FVector(40.0, 0.0, -40.0));
	Then(0.1f, [this]() { PutBlock(140.0, FVector(20.0, 170.0, 49.0)); Hasan->Weapons->Select(1); });
	Then(0.4f, [this]() { Note(Hasan->Cover->Switch(Hasan->GetActorForwardVector()) ? TEXT("behind it") : TEXT("does NOT hide")); });
	Picture(1.3f, TEXT("cover-low"));
	Then(0.2f, [this]() { Hasan->Weapons->SetTrigger(true); });
	Then(0.1f, [this]() { Hasan->Weapons->SetTrigger(false); });
	Picture(0.4f, TEXT("cover-blind"));
	Then(1.2f, [this]() { Hasan->Weapons->SetAiming(true); });
	Picture(0.7f, TEXT("cover-peek"));
	Then(0.2f, [this]() { Hasan->Weapons->SetAiming(false); });
	Then(0.6f, [this]() { Note(Hasan->Cover->IsLow() ? TEXT("down again") : TEXT("NOT down again")); Hasan->Cover->Leave(); });
	Scene(TEXT("corner"), FVector(-280.0, 330.0, 60.0), FVector(40.0, 60.0, -10.0));
	Then(0.1f, [this]() { PutBlock(140.0, FVector(20.0, 30.0, 130.0)); Hasan->Weapons->Select(1); });
	Then(0.4f, [this]() { Note(Hasan->Cover->Switch(Hasan->GetActorForwardVector()) ? TEXT("behind it") : TEXT("does NOT hide")); });
	Picture(1.3f, TEXT("cover-high"));
	Then(0.2f, [this]() { Hasan->Weapons->SetTrigger(true); });
	Then(0.1f, [this]() { Hasan->Weapons->SetTrigger(false); });
	Picture(0.4f, TEXT("cover-corner-blind"));
	Then(1.2f, [this]() { Hasan->Weapons->SetAiming(true); });
	Picture(0.7f, TEXT("cover-corner-peek"));
	Then(0.3f, [this]() { Hasan->Cover->Leave(); });

	// ---- Two crates: a burst through the lower one, and the rest under a car ----
	Scene(TEXT("crates"), FVector(-60.0, -330.0, 90.0), FVector(230.0, 20.0, -20.0));
	Then(0.1f, [this]()
	{
		ACrate::Put(GetWorld(), Home.TransformPosition(FVector(280.0, 0.0, -92.0)), Home.Rotator().Yaw + 14.f);
		ACrate::Put(GetWorld(), Home.TransformPosition(FVector(284.0, 4.0, -92.0 + ACrate::Height)), Home.Rotator().Yaw - 9.f);
		Hasan->Weapons->MoveTo(4, EWeaponPlace::OnHasan);
		Hasan->Weapons->Select(4);
	});
	Picture(0.9f, TEXT("crates-whole"));
	Then(0.2f, [this]() { Hasan->Weapons->SetTrigger(true); });
	Picture(0.55f, TEXT("crates-shot"));
	Then(0.1f, [this]() { Hasan->Weapons->SetTrigger(false); });
	Then(0.3f, [this]()
	{
		for (TActorIterator<ACrate> It(GetWorld()); It; ++It)
		{
			if ((It->GetActorLocation() - Hasan->GetActorLocation()).Size() < 500.0 && It->GetActorLocation().Z < Home.GetLocation().Z)
			{
				It->FallApart(Hasan->GetActorForwardVector() * 150.0);
			}
		}
	});
	Picture(0.35f, TEXT("crates-fall"));
	Picture(1.5f, TEXT("crates-after"));

	// ---- The vest: first without, then with it ----
	Scene(TEXT("vest"), FVector(190.0, 120.0, 20.0), FVector(0.0, 0.0, 20.0));
	Then(0.3f, [this]() { Hasan->Weapons->Select(0); });
	Picture(0.5f, TEXT("vest-without"));
	Then(0.1f, [this]() { Hasan->Health->PutOnVest(); });
	Picture(1.f, TEXT("vest-with"));
	Then(0.1f, [this]() { Hasan->Health->TakeOffVest(); });

	// ---- A broken hydrant under a parked car ----
	Scene(TEXT("hydrant"), FVector(-420.0, -560.0, 130.0), FVector(330.0, 0.0, 90.0));
	Then(0.1f, [this]()
	{
		Hasan->SetActorLocation(Home.TransformPosition(FVector(-250.0, 260.0, 0.0)), false, nullptr, ETeleportType::TeleportPhysics);
		AWaterJet::Start(GetWorld(), Home.TransformPosition(FVector(400.0, 0.0, -92.0)), 9.f);
	});
	Picture(1.6f, TEXT("hydrant-free"));
	Then(0.1f, [this]() { PutCar(340.0, 20.0, 80.f); });
	Picture(0.7f, TEXT("hydrant-car-1"));
	Picture(1.f, TEXT("hydrant-car-2"));

	// ---- His car in the yard of the police: at the window, at the lock, and right through the gate ----
	const auto AtYard = [this](const FVector& Eye, const FVector& Look, const FVector& Him)
	{
		AImpoundYard* Yard = AImpoundYard::Find(GetWorld(), Home.GetLocation());
		if (!Yard || !Camera)
		{
			return Yard;
		}
		const FTransform There = Yard->GetActorTransform();
		const FVector Place = There.TransformPosition(Eye);
		Camera->SetActorLocationAndRotation(Place, (There.TransformPosition(Look) - Place).Rotation());
		Hasan->SetActorLocationAndRotation(There.TransformPosition(Him + FVector(0.0, 0.0, 94.0)), FRotator(0.0, There.Rotator().Yaw + 180.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		return Yard;
	};
	Scene(TEXT("yard"), FVector(0.0, 0.0, 300.0), FVector(1.0, 0.0, 300.0));
	Then(0.1f, [this, AtYard]()
	{
		PutCar(600.0, 500.0, 0.f);
		if (AImpoundYard* Yard = AtYard(FVector(1650.0, 1000.0, 230.0), FVector(850.0, 420.0, 110.0), FVector(1000.0, 640.0, 0.0)))
		{
			Yard->TakeIn(Car.Get());
		}
	});
	Picture(2.5f, TEXT("yard-window"));
	Then(0.1f, [this, AtYard]()
	{
		if (AImpoundYard* Yard = AtYard(FVector(1130.0, 150.0, 170.0), FVector(985.0, -94.0, 105.0), FVector(1040.0, -94.0, 0.0)))
		{
			Yard->Use(*Hasan.Get());
		}
	});
	Picture(1.f, TEXT("yard-lock"));
	Then(0.3f, [this, AtYard]()
	{
		AtYard(FVector(1900.0, -300.0, 160.0), FVector(1000.0, 200.0, 60.0), FVector(1900.0, -700.0, 0.0));
		if (Car.IsValid())
		{
			Car->SetActorLocation(Car->GetActorLocation() + Car->GetActorForwardVector() * 1050.0 + Car->GetActorRightVector() * 170.0, false, nullptr, ETeleportType::TeleportPhysics);
			Car->Chassis->SetSimulatePhysics(true);
			Car->Chassis->SetPhysicsLinearVelocity(Car->GetActorForwardVector() * 1900.0);
		}
	});
	Picture(0.42f, TEXT("yard-gate"));

	// ---- Over walls ----
	const FVector BesideWall(-160.0, -430.0, 80.0);
	Scene(TEXT("climb"), BesideWall, FVector(90.0, 0.0, 40.0));
	Then(0.1f, [this]() { PutBlock(290.0, FVector(200.0, 150.0, 105.0)); });
	Then(0.4f, [this]() { StartClimbing(); });
	Picture(0.45f, TEXT("climb-hang"));
	Picture(0.55f, TEXT("climb-up"));
	Picture(1.4f, TEXT("climb-top"));
	Scene(TEXT("vault"), BesideWall, FVector(90.0, 0.0, 0.0));
	Then(0.1f, [this]() { PutBlock(110.0, FVector(12.0, 150.0, 47.0)); });
	Then(0.4f, [this]() { StartClimbing(); });
	Picture(0.55f, TEXT("vault"));
	Then(1.2f, [this]() { Note(TEXT("after")); });

	// ---- Into other people's cars: loud, and quiet ----
	for (const ECarLock Kind : { ECarLock::Old, ECarLock::Newer })
	{
		Scene(Kind == ECarLock::Old ? TEXT("break-in") : TEXT("slim-tool"), FVector(330.0, -330.0, 70.0), FVector(170.0, -60.0, 20.0));
		Then(0.1f, [this, Kind]()
		{
			if (Block.IsValid())
			{
				Block->Destroy();
			}
			// The next one of the right age
			for (int32 Try = 0; Try < 40 && (!Car.IsValid() || Car->GetFacts().Lock != Kind); ++Try)
			{
				if (Car.IsValid())
				{
					Car->Destroy();
				}
				PutCar(200.0, 0.0, 0.f);
			}
			Hasan->SetActorLocation(Home.TransformPosition(FVector(60.0, -230.0, 0.0)));
		});
		Then(0.4f, [this]()
		{
			if (Car.IsValid())
			{
				Car->EnterCar(Hasan.Get());
			}
		});
		Picture(1.45f, Kind == ECarLock::Old ? TEXT("break-in") : TEXT("slim-tool"));
		Then(9.f, [this]()
		{
			Note(Car.IsValid() && Car->HasDriver() ? TEXT("he drives") : TEXT("he does NOT drive"));
			if (Car.IsValid() && Car->HasDriver())
			{
				Car->ExitCar();
			}
		});
		Then(2.5f, [this]() { Note(TEXT("after")); });
	}

	// ---- Cars ----
	Scene(TEXT("lights"), FVector(620.0, -300.0, 60.0), FVector(250.0, 0.0, -20.0));
	Then(0.1f, [this]() { if (Block.IsValid()) { Block->Destroy(); } PutCar(200.0, 0.0, 0.f); Hasan->SetActorLocation(Home.TransformPosition(FVector(-600.0, 0.0, 0.0))); });
	Then(0.5f, [this]()
	{
		if (Car.IsValid())
		{
			Car->Electrics->SetHeadlights(EHeadlights::Full);
			Car->Electrics->StartAlarm();
		}
	});
	Picture(1.f, TEXT("lights"));

	Then(0.1f, [this]()
	{
		if (Camera)
		{
			const FVector Place = Home.TransformPosition(FVector(-230.0, -260.0, 60.0));
			Camera->SetActorLocationAndRotation(Place, (Home.TransformPosition(FVector(60.0, 0.0, -20.0)) - Place).Rotation());
		}
	});
	Picture(0.5f, TEXT("lights-behind"));

	Scene(TEXT("hotwire"), FVector(260.0, -330.0, 70.0), FVector(200.0, -20.0, 10.0));
	Then(0.1f, [this]()
	{
		if (Car.IsValid())
		{
			Car->Electrics->SetHeadlights(EHeadlights::Off);
			Car->Unlock();
			Hasan->SetActorLocation(Home.TransformPosition(FVector(200.0, -220.0, 0.0)));
			Car->EnterCar(Hasan.Get());
		}
	});
	// Whoever gets into a car gets the camera too
	Then(0.1f, [this]() { ShowFromHere(); });
	Then(3.f, [this]() { ShowFromHere(); });
	Picture(0.8f, TEXT("hotwire"));
	Then(2.5f, [this]() { Note(Car.IsValid() && Car->HasDriver() ? TEXT("he drives") : TEXT("he does NOT drive")); });
	// ---- Out of the window ----
	Then(0.1f, [this]()
	{
		SceneName = TEXT("drive-by");
		Somebody(230.0, -620.0, 90.f, 0, 1);
		if (Car.IsValid() && Camera)
		{
			Car->PointCamera(-90.f);
			const FVector Place = Home.TransformPosition(FVector(430.0, -330.0, 75.0));
			Camera->SetActorLocationAndRotation(Place, (Home.TransformPosition(FVector(190.0, -60.0, 10.0)) - Place).Rotation());
			Hasan->Weapons->SetCarAim(true, false);
		}
	});
	Then(1.2f, [this]() { Hasan->Weapons->SetCarAim(true, true); });
	Picture(0.3f, TEXT("drive-by"));
	Then(1.f, [this]() { Hasan->Weapons->SetCarAim(false, false); Note(TEXT("after")); });
	// ---- Too fast in his own car: the flash, and the letter with the picture ----
	Then(1.f, [this]()
	{
		SceneName = TEXT("radar");
		ASpeedCamera::Put(GetWorld(), Home.TransformPosition(FVector(1500.0, -330.0, -92.0)), static_cast<float>(Home.Rotator().Yaw) + 180.f, 30.f, TEXT("Garagenweg, Schlieren"));
		if (Camera)
		{
			const FVector Place = Home.TransformPosition(FVector(350.0, -700.0, 90.0));
			Camera->SetActorLocationAndRotation(Place, (Home.TransformPosition(FVector(1150.0, -230.0, -20.0)) - Place).Rotation());
		}
		ShowFromHere();
		if (Car.IsValid())
		{
			Car->SetOwnedByHasan(true);
			Car->Chassis->SetPhysicsLinearVelocity(Car->GetActorForwardVector() * 2300.0);
		}
	});
	Picture(0.17f, TEXT("radar"));
	Then(0.25f, [this]()
	{
		if (Car.IsValid())
		{
			Car->Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Car->SetActorLocationAndRotation(Home.TransformPosition(FVector(200.0, 0.0, -29.0)), Home.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
		Hasan->Wallet->HurryPost();
	});
	Picture(1.4f, TEXT("radar-letter"));
	Then(1.2f, [this]()
	{
		for (TActorIterator<ASpeedCamera> It(GetWorld()); It; ++It)
		{
			if ((It->GetActorLocation() - Home.GetLocation()).Size2D() < 3000.0)
			{
				It->Destroy();
			}
		}
		SceneName = TEXT("windscreen");
		PutBlock(1150.0, FVector(40.0, 200.0, 45.0));
		if (Camera)
		{
			const FVector Place = Home.TransformPosition(FVector(1050.0, -700.0, 90.0));
			Camera->SetActorLocationAndRotation(Place, (Home.TransformPosition(FVector(1080.0, 0.0, 20.0)) - Place).Rotation());
		}
		ShowFromHere();
		if (Car.IsValid())
		{
			Car->Chassis->SetPhysicsLinearVelocity(Car->GetActorForwardVector() * 3000.0);
		}
	});
	Then(0.32f, [this]() { ShowFromHere(); });
	Picture(0.1f, TEXT("windscreen"));
	Then(0.4f, [this]() { Note(Car.IsValid() && Car->HasDriver() ? TEXT("he is still INSIDE") : TEXT("he flew out")); });
	Picture(2.5f, TEXT("windscreen-after"));

	// ---- Somebody films him, and then he looks at it on his phone ----
	Scene(TEXT("phone"), FVector(-235.0, 52.0, 78.0), FVector(300.0, 40.0, 40.0));
	Then(0.1f, [this]()
	{
		if (Block.IsValid())
		{
			Block->Destroy();
		}
		if (Car.IsValid())
		{
			Car->Destroy();
		}
		Somebody(260.0, -30.0, 180.f, Office, 1);
		Somebody(620.0, 330.0, 205.f, Casual, 1);
	});
	Then(1.f, [this]()
	{
		if (ACitizen* Victim = Folks.Num() > 0 ? Folks[0].Get() : nullptr)
		{
			Hasan->Live->Note(EDeed::Fight, Victim->GetActorLocation());
			Victim->Knock(Home.TransformVectorNoScale(FVector(330.0, -40.0, 160.0)));
		}
	});
	Picture(0.5f, TEXT("phone-filmed"));
	Then(1.6f, [this]()
	{
		Hasan->Live->HurryPosts();
		Hasan->Phone->Hear(EDeed::Fight);
		Note(Hasan->Phone->Open() ? TEXT("phone in his hand") : TEXT("phone NOT in his hand"));
	});
	Picture(1.f, TEXT("phone-home"));
	Then(0.2f, [this]() { Hasan->Phone->Confirm(); Hasan->Phone->Confirm(); });
	Picture(0.3f, TEXT("phone-mama"));
	Then(0.2f, [this]() { Hasan->Phone->GoBack(); Hasan->Phone->GoBack(); Hasan->Phone->Step(1); Hasan->Phone->Confirm(); });
	Picture(0.4f, TEXT("phone-live"));
	Then(0.2f, [this]() { Hasan->Phone->GoBack(); Hasan->Phone->Step(1); Hasan->Phone->Confirm(); });
	Picture(0.4f, TEXT("phone-map"));
	Then(0.2f, [this]() { Hasan->Phone->Close(); });

	// ---- A trail of petrol, somebody who stands in it, and the car at its end ----
	Scene(TEXT("petrol"), FVector(-150.0, -480.0, 130.0), FVector(330.0, 0.0, -60.0));
	Then(0.1f, [this]()
	{
		if (Block.IsValid())
		{
			Block->Destroy();
		}
		if (Car.IsValid())
		{
			Car->Destroy();
		}
		PutCar(800.0, 0.0, 0.f);
		Somebody(330.0, 0.0, 90.f, Casual, 1);
		AStreetFire* Fire = AStreetFire::Get(GetWorld());
		for (double Ahead = 60.0; Ahead < 680.0; Ahead += 25.0)
		{
			Fire->Pour(Home.TransformPosition(FVector(Ahead, 14.0 * FMath::Sin(Ahead * 0.02), -80.0)), 17.f);
		}
		if (Car.IsValid())
		{
			Fire->AddLeak(Car.Get(), FVector(-130.0, 0.0, -25.0));
		}
	});
	Picture(1.f, TEXT("petrol"));
	Then(0.2f, [this]() { Note(AStreetFire::Get(GetWorld())->Ignite(Home.TransformPosition(FVector(60.0, 0.0, -90.0)), 60.f, Hasan.Get()) ? TEXT("burns") : TEXT("does NOT burn")); });
	Picture(0.9f, TEXT("petrol-trail"));
	Picture(0.8f, TEXT("petrol-person"));
	Picture(1.3f, TEXT("petrol-car"));
	Picture(3.f, TEXT("petrol-after"));

	// ---- Somebody else's car, with somebody in it ----
	Scene(TEXT("carjack"), FVector(-70.0, -420.0, 80.0), FVector(160.0, -60.0, 0.0));
	Then(0.1f, [this]()
	{
		if (Car.IsValid())
		{
			Car->Destroy();
		}
		PutCar(200.0, 40.0, 0.f);
		if (Car.IsValid())
		{
			Car->SetTrafficDriver(true);
			Car->OnTrafficDriverOut = [this](AHasanCar& Taken, AHasanCharacter&)
			{
				Taken.SeatDriver(Somebody(-600.0, 0.0, 0.f, Worker, 1));
			};
			Car->Electrics->SetHeadlights(EHeadlights::Dipped);
			Car->Electrics->SetIndicator(-1);
			Hasan->SetActorLocation(Home.TransformPosition(FVector(120.0, -160.0, 0.0)));
		}
	});
	Then(0.6f, [this]()
	{
		if (Car.IsValid())
		{
			Car->EnterCar(Hasan.Get());
		}
	});
	Then(0.1f, [this]() { ShowFromHere(); });
	Picture(1.35f, TEXT("carjack-grab"));
	Picture(0.35f, TEXT("carjack-out"));
	Then(0.3f, [this]() { ShowFromHere(); });
	Picture(0.5f, TEXT("carjack-road"));
	Then(3.f, [this]()
	{
		Note(Car.IsValid() && Car->IsDriven() ? TEXT("he drives") : TEXT("he does NOT drive"));
		if (Car.IsValid() && Car->HasDriver())
		{
			Car->ExitCar();
		}
	});
	Then(2.5f, [this]() { Note(TEXT("after")); });

	// ---- And somebody who wants to talk about the scratch in his door ----
	Scene(TEXT("angry"), FVector(120.0, -330.0, 60.0), FVector(90.0, 0.0, 0.0));
	Then(0.1f, [this]()
	{
		if (ACitizen* Angry = Somebody(420.0, 0.0, 180.f, Manager, 3))
		{
			Angry->GetAngryAt(Hasan.Get());
		}
	});
	Picture(2.2f, TEXT("angry"));
	Picture(3.6f, TEXT("angry-fight"));

	// ---- A witness phones, a patrol comes, and he gives up ----
	Scene(TEXT("call"), FVector(560.0, 230.0, 60.0), FVector(900.0, 0.0, 10.0));
	Then(0.1f, [this]()
	{
		if (ACitizen* Witness = Somebody(900.0, 0.0, 180.f, Manager, 1))
		{
			Witness->StartCall(Hasan->GetActorLocation());
		}
	});
	Picture(3.4f, TEXT("call"));
	Scene(TEXT("police"), FVector(-420.0, -160.0, 150.0), FVector(300.0, 0.0, -20.0));
	Then(0.1f, []() {});
	Then(0.1f, [this]()
	{
		if (Car.IsValid())
		{
			Car->SetActorLocation(Home.TransformPosition(FVector(-3000.0, 0.0, 0.0)), false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->SetOnHoliday(false);
			Police->SetStars(1);
		}
	});
	for (const TCHAR* Name : { TEXT("police-1"), TEXT("police-2"), TEXT("police-3"), TEXT("police-4"), TEXT("police-5"), TEXT("police-6"), TEXT("police-7"), TEXT("police-8") })
	{
		Then(2.6f, [this]()
		{
			const APolice* Police = APolice::Get(GetWorld());
			TArray<FPoliceEye> Eyes;
			Police->GetEyes(Eyes);
			FString Line;
			for (const FPoliceEye& Eye : Eyes)
			{
				const FVector Place = Home.InverseTransformPosition(Eye.Place);
				Line += FString::Printf(TEXT(" [%s %.0f %.0f]"), Eye.bCar ? TEXT("car") : TEXT("on foot"), Place.X, Place.Y);
			}
			UE_LOG(LogAuto, Log, TEXT("Show police: %d stars, %s, arrest %.2f, %s%s"), Police->GetStars(), Police->IsSeen() ? TEXT("seen") : TEXT("searching"), Police->GetArrestPart(),
				Hasan->WasArrested() ? TEXT("ARRESTED") : TEXT("free"), *Line);
			if (Eyes.Num() > 0)
			{
				// The camera looks at whoever is nearest
				Camera->SetActorRotation((Eyes.Last().Place - Camera->GetActorLocation()).Rotation());
			}
			if (Police->IsSeen() && !Hasan->HasSurrendered() && Hasan->GetDownTime() < 0.f)
			{
				Hasan->SwitchSurrender();
			}
		});
		Picture(0.1f, Name);
	}
	Then(9.f, [this]()
	{
		Note(TEXT("after the arrest"));
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->SetOnHoliday(true);
		}
	});

	// ---- A roadblock on the street, just to look at ----
	Scene(TEXT("roadblock"), FVector(-620.0, -260.0, 130.0), FVector(700.0, 120.0, -40.0));
	Then(0.2f, [this]()
	{
		Hasan->SetActorLocation(Home.TransformPosition(FVector(-1500.0, 300.0, 0.0)), false, nullptr, ETeleportType::TeleportPhysics);
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->PutRoadblock(Home.TransformPosition(FVector(1300.0, 0.0, -92.0)), Home.GetUnitAxis(EAxis::X));
		}
	});
	Picture(1.6f, TEXT("roadblock"));

	// ---- The helicopter: comes, shines on him, and is shot down ----
	Scene(TEXT("helicopter"), FVector(-520.0, 160.0, 20.0), FVector(0.0, 0.0, 40.0));
	Then(0.1f, [this]()
	{
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->SetOnHoliday(false);
			Police->SetStars(4);
		}
	});
	const auto LookUp = [this]()
	{
		const AHelicopter* Heli = nullptr;
		for (TActorIterator<AHelicopter> It(GetWorld()); It; ++It)
		{
			Heli = *It;
		}
		if (!Heli)
		{
			UE_LOG(LogAuto, Log, TEXT("Show helicopter: NOT there"));
			return;
		}
		const FVector Place = Home.InverseTransformPosition(Heli->GetActorLocation());
		const FVector Light = Home.InverseTransformPosition(Heli->GetSpot());
		UE_LOG(LogAuto, Log, TEXT("Show helicopter: at %.0f %.0f %.0f, light at %.0f %.0f %.0f, %s, %s"), Place.X, Place.Y, Place.Z, Light.X, Light.Y, Light.Z,
			Heli->IsFlying() ? TEXT("flies") : TEXT("is hit"), APolice::Get(GetWorld())->IsSeen() ? TEXT("seen") : TEXT("searching"));
		Camera->SetActorRotation((Heli->GetActorLocation() - FVector(0.0, 0.0, 500.0) - Camera->GetActorLocation()).Rotation());
		Hasan->Health->Heal();
	};
	Then(6.f, []() {}); // the way here
	for (const TCHAR* Name : { TEXT("helicopter-1"), TEXT("helicopter-2"), TEXT("helicopter-3"), TEXT("helicopter-4") })
	{
		Then(2.6f, LookUp);
		Picture(0.1f, Name);
	}
	Then(0.1f, [this]()
	{
		for (TActorIterator<AHelicopter> It(GetWorld()); It; ++It)
		{
			It->TakeBlast(It->GetActorLocation(), 1.f, 600.0);
		}
	});
	Then(1.2f, LookUp);
	Picture(0.1f, TEXT("helicopter-falls"));
	Then(2.4f, LookUp);
	Picture(0.1f, TEXT("helicopter-down"));
	Then(1.f, [this]()
	{
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->SetOnHoliday(true);
		}
	});

	Then(1.f, [this]()
	{
		if (Car.IsValid())
		{
			Car->Destroy();
		}
		if (Block.IsValid())
		{
			Block->Destroy();
		}
		Note(TEXT("end"));
		UE_LOG(LogAuto, Log, TEXT("Show finished"));
		if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
		{
			Player->SetViewTarget(Hasan.Get());
			if (bQuitAtTheEnd)
			{
				Player->ConsoleCommand(TEXT("quit"));
			}
		}
		Destroy();
	});
}

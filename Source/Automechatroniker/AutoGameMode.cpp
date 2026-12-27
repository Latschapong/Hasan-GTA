// Grand Theft Automechatroniker

#include "AutoGameMode.h"
#include "AutoHud.h"
#include "AutoMaterials.h"
#include "Automechatroniker.h"
#include "AutoSave.h"
#include "Bank.h"
#include "CarWash.h"
#include "CashMachine.h"
#include "DemoStreet.h"
#include "Flat.h"
#include "Gym.h"
#include "CarNitrous.h"
#include "HasanCar.h"
#include "Rampage.h"
#include "Rides.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWeapons.h"
#include "ImpoundYard.h"
#include "JobBoard.h"
#include "KebabStand.h"
#include "Laedeli.h"
#include "Map/IslandMap.h"
#include "Mission.h"
#include "PetrolStation.h"
#include "StreetEvents.h"
#include "StreetLife.h"
#include "StreetRace.h"
#include "StuntRamp.h"
#include "StyleShop.h"
#include "Velo.h"
#include "Villa.h"

#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AAutoGameMode::AAutoGameMode()
{
	// Spawn Hasan at the PlayerStart. A Blueprint child can replace him later.
	DefaultPawnClass = AHasanCharacter::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	TestCarClass = AHasanCar::StaticClass();
	HUDClass = AAutoHud::StaticClass();
}

void AAutoGameMode::StartPlay()
{
	Super::StartPlay();

	// Built here, or the game would stand still for a moment at the first crash
	AutoMaterials::SoftPuff();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The map may already have a car: then use that one. Checked first, because the street brings parked cars
	const TActorIterator<AHasanCar> FirstCar(World);
	const bool bHasCar = static_cast<bool>(FirstCar);
	if (bHasCar)
	{
		FirstCar->SetOwnedByHasan(true);
	}
	const FTransform StartTransform = GetStartPlace();

	// In the editor the map name has a prefix (UEDPIE_0_...), so look for a part of it.
	// The editor opens template maps as a new unsaved copy called "Untitled", so that counts too
	const FString MapName = World->GetMapName();
	if (bBuildDemoStreet && (MapName.Contains(TEXT("Template_Default")) || MapName.Contains(TEXT("Untitled"))))
	{
		BuildDemoStreet(StartTransform);
	}

	const FRotator YardTurn(0.0, StartTransform.Rotator().Yaw, 0.0);
	AJobBoard::Put(World, FTransform(YardTurn, StartTransform.GetLocation()));
	AMissions::Get(World);
	AStreetLife::Get(World);
	AStreetEvents::Get(World);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4712, /*Time*/ 15.f, FColor::Yellow,
			TEXT("WASD walk   Shift run   Space jump   F get into the car / get out   V camera\nHold Tab: weapon wheel   Right mouse aim   Left mouse shoot   R reload   G sticky bombs   E trunk of your car"), true, FVector2D(1.5f, 1.5f));
	}

	if (!bSpawnTestCar || !TestCarClass || bHasCar)
	{
		return;
	}

	BringCarHome();
}

FTransform AAutoGameMode::GetStartPlace() const
{
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		return It->GetActorTransform();
	}
	return FTransform::Identity;
}

AHasanCar* AAutoGameMode::FindHasansCar() const
{
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (It->IsOwnedByHasan() && !It->IsWrecked())
		{
			return *It;
		}
	}
	return nullptr;
}

void AAutoGameMode::BringCarHome()
{
	const FTransform Start = GetStartPlace();
	const FRotator Yaw(0.f, Start.Rotator().Yaw, 0.f);
	const FVector Location = Start.GetLocation() + Yaw.RotateVector(TestCarOffset);

	AHasanCar* Car = FindHasansCar();
	const AImpoundYard* Yard = Car ? AImpoundYard::Find(GetWorld(), Car->GetActorLocation()) : nullptr;
	if (Yard && Yard->Holds(Car))
	{
		return; // he has to get it back himself
	}
	if (Car && (Car->GetActorLocation() - Location).Size2D() < 3000.0 && Car->GetActorUpVector().Z > 0.7)
	{
		return; // near enough, and on its wheels
	}

	const bool bNitrous = Car && Car->Nitrous->IsFitted();

	// Whatever burnt out there is towed away
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (*It == Car || (It->IsWrecked() && (It->GetActorLocation() - Location).Size2D() < 600.0))
		{
			It->Destroy();
		}
	}

	// Another car may be standing there by now: then a bit further along the road
	const auto IsTaken = [this, Car](const FVector& Place)
	{
		for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
		{
			if (*It != Car && !It->IsActorBeingDestroyed() && FVector::Dist2D(It->GetActorLocation(), Place) < 480.0)
			{
				return true;
			}
		}
		return false;
	};
	FVector Free = Location;
	for (const double Along : { 0.0, 520.0, -520.0, 1040.0, -1040.0, 1560.0 })
	{
		const FVector Place = Location + Yaw.RotateVector(FVector(Along, 0.0, 0.0));
		if (!IsTaken(Place))
		{
			Free = Place;
			break;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	if (AHasanCar* NewCar = GetWorld()->SpawnActor<AHasanCar>(TestCarClass, Free, Yaw, Params))
	{
		NewCar->SetOwnedByHasan(true);
		NewCar->Nitrous->Fit(bNitrous);
		UE_LOG(LogAuto, Log, TEXT("Hasan's car %s is at the garage. Walk to it and press F."), *NewCar->GetName());
	}
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		It->Weapons->ShowTrunk();
	}
}

void AAutoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// ---- Go on where he was, then save every few minutes ----
	SavePause -= DeltaSeconds;
	if (SavePause <= 0.f)
	{
		constexpr float Every = 150.f;
		SavePause = Every;
		if (!bContinued)
		{
			bContinued = true;
			if (!AutoSaves::IsForbidden() && !FParse::Param(FCommandLine::Get(), TEXT("NewGame")))
			{
				AutoSaves::Load(GetWorld());
			}
		}
		else if (!AutoSaves::Save(GetWorld(), /*bAuto*/ true))
		{
			SavePause = 5.f; // a better moment will come
		}
	}

	// Somebody has to drive him to the next mission: a while after his car burnt out there is another one
	WithoutCar = !bSpawnTestCar || FindHasansCar() ? 0.f : WithoutCar + DeltaSeconds;
	if (WithoutCar > 25.f)
	{
		WithoutCar = 0.f;
		BringCarHome();
		for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
		{
			It->Weapons->Say(TEXT("There is another car for you at the garage"));
		}
	}
}

void AAutoGameMode::BringHome(AHasanCharacter* Hasan)
{
	const FVector Before = Hasan->GetActorLocation();
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (It->IsDrivenBy(Hasan))
		{
			It->DropDriver();
		}
	}
	// The police take his car with them, if it is anywhere near
	AHasanCar* Car = Hasan->WasArrested() ? FindHasansCar() : nullptr;
	AImpoundYard* Yard = Car ? AImpoundYard::Find(GetWorld(), Before) : nullptr;
	if (Yard && (Yard->Holds(Car) || (Car->GetActorLocation() - Before).Size2D() < 20000.0))
	{
		Yard->TakeIn(Car);
		Hasan->Phone->Hear(EDeed::Yard);
		Hasan->Weapons->Say(TEXT("Your car stands in the yard of the police now"));
	}
	const FTransform Start = GetStartPlace();
	const FRotator Yaw(0.f, Start.Rotator().Yaw, 0.f);
	Hasan->GetCharacterMovement()->StopMovementImmediately();
	Hasan->SetActorLocationAndRotation(Start.GetLocation() + FVector(0.0, 0.0, 4.0), Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Player = Hasan->GetController())
	{
		Player->SetControlRotation(FRotator(-10.f, Yaw.Yaw, 0.f));
	}
	if (bSpawnTestCar)
	{
		BringCarHome();
	}
}

void AAutoGameMode::BuildDemoStreet(const FTransform& StartTransform)
{
	UWorld* World = GetWorld();
	const FVector Start = StartTransform.GetLocation();
	FVector Ground = Start - FVector(0.f, 0.f, 92.f);

	// Find the template's floor under the start point
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(DemoStreetFloor), /*bTraceComplex*/ false);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.f, 0.f, 2000.f), ECC_Visibility, TraceParams))
	{
		Ground = Hit.ImpactPoint;

		// Our own ground goes to exactly the same height, so the old floor can go
		if (AStaticMeshActor* OldFloor = Cast<AStaticMeshActor>(Hit.GetActor()))
		{
			OldFloor->SetActorHiddenInGame(true);
			OldFloor->SetActorEnableCollision(false);
		}
	}

	const FTransform Place(FRotator(0.f, StartTransform.Rotator().Yaw, 0.f), Ground);
	if (ADemoStreet* Street = World->SpawnActorDeferred<ADemoStreet>(ADemoStreet::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Street->bIslandAround = bBuildIsland;
		Street->FinishSpawning(Place);
	}
	ARides::Get(World);
	const FRotator StreetYaw(0.0, StartTransform.Rotator().Yaw, 0.0);
	if (bBuildIsland)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<AIslandMap>(AIslandMap::StaticClass(), Place, Params);
	}
	else
	{
		// Dietikon is not that near, but this street has no other place for Edi
		ACarWash::Put(World, Ground + StreetYaw.RotateVector(FVector(11790.0, 5900.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0));
		ALaedeli::Put(World, Ground + StreetYaw.RotateVector(FVector(3160.0, 5300.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0));
		AStyleShop::Put(World, Ground + StreetYaw.RotateVector(FVector(1040.0, -3500.0, 0.0)), static_cast<float>(StreetYaw.Yaw), EStyleShop::Clothes);
		AStyleShop::Put(World, Ground + StreetYaw.RotateVector(FVector(3160.0, 100.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0), EStyleShop::Barber);
		ABank::Put(World, Ground + StreetYaw.RotateVector(FVector(3160.0, 2300.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0));
		APetrolStation::Put(World, Ground + StreetYaw.RotateVector(FVector(8780.0, -1800.0, 0.0)), static_cast<float>(StreetYaw.Yaw));
		ACashMachine::Put(World, Ground + StreetYaw.RotateVector(FVector(2830.0, 900.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0));
		AKebabStand::Put(World, Ground + StreetYaw.RotateVector(FVector(8850.0, 400.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0), TEXT("Kebab stand in the Ringstrasse"));
		AFlat::Put(World, TEXT("Flat in the Ringstrasse"), Ground + StreetYaw.RotateVector(FVector(7650.0, -7350.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 90.0),
			Ground + StreetYaw.RotateVector(FVector(7650.0, -6900.0, 0.0)), static_cast<float>(StreetYaw.Yaw), 1, 9000, false);
		{
			const auto At = [&](double X, double Y) { return Ground + StreetYaw.RotateVector(FVector(X, Y, 0.0)); };
			AStreetRace::Put(World, TEXT("Ringstrasse, two laps"), At(1560.0, 1500.0), static_cast<float>(StreetYaw.Yaw), FTransform(FRotator(0.0, StreetYaw.Yaw - 90.0, 0.0), At(2300.0, 1500.0)),
				{ At(2300.0, -4500.0), At(6000.0, -5800.0), At(9700.0, 0.0), At(6000.0, 5800.0), At(2300.0, 1500.0) }, 2);
		}
		AVilla::Put(World, Ground + StreetYaw.RotateVector(FVector(11500.0, -1690.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 180.0));
	}
	// The houses of this street are the same with the island around it
	AGym::Put(World, Ground + StreetYaw.RotateVector(FVector(6700.0, 7050.0, 0.0)), static_cast<float>(StreetYaw.Yaw - 90.0));
	ARampageSpot::Put(World, ERampage::Muscles, Ground + StreetYaw.RotateVector(FVector(4200.0, -200.0, 0.0)), static_cast<float>(StreetYaw.Yaw));
	ARampageSpot::Put(World, ERampage::Agents, Ground + StreetYaw.RotateVector(FVector(10440.0, -4300.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 90.0));
	ARampageSpot::Put(World, ERampage::Club, Ground + StreetYaw.RotateVector(FVector(1580.0, 2900.0, 0.0)), static_cast<float>(StreetYaw.Yaw + 90.0));
	AStuntRamp::Mark(World, TEXT("Ringstrasse"), Ground + StreetYaw.RotateVector(FVector(7120.0, 900.0, 140.0)), static_cast<float>(StreetYaw.Yaw), 12.0);
	{
		// On the pavements: an old one and Kevin's near home, two for hire, and one that somebody has not locked
		const auto PutVelo = [&](EVelo Kind, double X, double Y, double Turn, bool bOwned)
		{
			AVelo::Put(World, Kind, Ground + StreetYaw.RotateVector(FVector(X, Y, 14.0)), static_cast<float>(StreetYaw.Yaw + Turn), bOwned);
		};
		PutVelo(EVelo::Army, 1600.0, 4350.0, 80.0, false);
		PutVelo(EVelo::Tuned, 1600.0, 4050.0, 95.0, false);
		PutVelo(EVelo::Rent, 2590.0, 1250.0, -70.0, false);
		PutVelo(EVelo::Rent, 9400.0, -900.0, 15.0, false);
		PutVelo(EVelo::Trail, 6100.0, 6500.0, 5.0, true);
	}
}

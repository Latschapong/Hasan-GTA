// Grand Theft Automechatroniker

#include "AutoGameMode.h"
#include "AutoHud.h"
#include "Automechatroniker.h"
#include "DemoStreet.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "Map/IslandMap.h"

#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

AAutoGameMode::AAutoGameMode()
{
	// Spawn Hasan at the PlayerStart. A Blueprint child can replace him later.
	DefaultPawnClass = AHasanCharacter::StaticClass();
	TestCarClass = AHasanCar::StaticClass();
	HUDClass = AAutoHud::StaticClass();
}

void AAutoGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The map may already have a car: then use that one. Checked first, because the street brings parked cars
	const bool bHasCar = static_cast<bool>(TActorIterator<AHasanCar>(World));

	FTransform StartTransform = FTransform::Identity;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		StartTransform = It->GetActorTransform();
		break;
	}

	// In the editor the map name has a prefix (UEDPIE_0_...), so look for a part of it.
	// The editor opens template maps as a new unsaved copy called "Untitled", so that counts too
	const FString MapName = World->GetMapName();
	if (bBuildDemoStreet && (MapName.Contains(TEXT("Template_Default")) || MapName.Contains(TEXT("Untitled"))))
	{
		BuildDemoStreet(StartTransform);
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4712, /*Time*/ 15.f, FColor::Yellow,
			TEXT("WASD walk   Shift run   Space jump   F get into the car / get out   V camera\n1-9 or mouse wheel: weapons   Right mouse aim   Left mouse shoot   R reload   G sticky bombs"), true, FVector2D(1.5f, 1.5f));
	}

	if (!bSpawnTestCar || !TestCarClass || bHasCar)
	{
		return;
	}

	const FRotator Yaw(0.f, StartTransform.Rotator().Yaw, 0.f);
	const FVector Location = StartTransform.GetLocation() + Yaw.RotateVector(TestCarOffset);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	if (AHasanCar* Car = World->SpawnActor<AHasanCar>(TestCarClass, Location, Yaw, Params))
	{
		UE_LOG(LogAuto, Log, TEXT("Spawned test car %s. Walk to it and press F."), *Car->GetName());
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
	if (bBuildIsland)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<AIslandMap>(AIslandMap::StaticClass(), Place, Params);
	}
}

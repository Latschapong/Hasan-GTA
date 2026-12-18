// Grand Theft Automechatroniker

#include "AutoGameMode.h"
#include "Automechatroniker.h"
#include "HasanCar.h"
#include "HasanCharacter.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

AAutoGameMode::AAutoGameMode()
{
	// Spawn Hasan at the PlayerStart. Later we swap this for BP_Hasan (a Blueprint child with his real mesh).
	DefaultPawnClass = AHasanCharacter::StaticClass();
	TestCarClass = AHasanCar::StaticClass();
}

void AAutoGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	if (!bSpawnTestCar || !World || !TestCarClass)
	{
		return;
	}

	// The map already has a car: use that one
	if (TActorIterator<AHasanCar>(World))
	{
		return;
	}

	// No car mesh means the Vehicle feature pack is missing: a car without a body would fall through the floor
	const AHasanCar* DefaultCar = TestCarClass->GetDefaultObject<AHasanCar>();
	if (!DefaultCar || !DefaultCar->HasCarMesh())
	{
		UE_LOG(LogAuto, Warning, TEXT("No test car: add the Vehicle feature pack, then restart the editor."));
		return;
	}

	FTransform StartTransform = FTransform::Identity;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		StartTransform = It->GetActorTransform();
		break;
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

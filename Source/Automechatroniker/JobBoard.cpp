// Grand Theft Automechatroniker

#include "JobBoard.h"
#include "AutoModel.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "TowCrane.h"
#include "YardRepairs.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/JobBoard.inl"

namespace
{
	/** In front of the closed door of the garage, seen from the yard. Its front looks away from the building */
	const FVector BoardPlace(-345.0, -1040.0, 0.0);
	const FVector TowCarPlace(-1130.0, -640.0, 0.0);
	/** The same number as in Tools/Blender/towing.py */
	constexpr double CardApart = 55.0;
	/** Nobody sees it when the tow car comes home again (cm) */
	constexpr double TowCarUnseen = 9000.0;
}

AJobBoard::AJobBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	Board = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Board"));
	RootComponent = Board;
	Board->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AJobBoard* AJobBoard::Put(UWorld* World, const FTransform& NewYard)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Turn(0.0, NewYard.Rotator().Yaw + 90.0, 0.0);
	AJobBoard* New = World ? World->SpawnActor<AJobBoard>(AJobBoard::StaticClass(), NewYard.TransformPosition(BoardPlace), Turn, Params) : nullptr;
	if (New)
	{
		New->Yard = NewYard;
		AutoModels::Build(New->Board, AutoData_JobBoard::Model);
		UBoxComponent* Wall = NewObject<UBoxComponent>(New);
		Wall->SetupAttachment(New->Board);
		Wall->SetRelativeLocation(FVector(0.0, 0.0, 105.0));
		Wall->InitBoxExtent(FVector(7.0, 114.0, 105.0));
		Wall->SetCollisionProfileName(TEXT("BlockAll"));
		Wall->SetGenerateOverlapEvents(false);
		Wall->RegisterComponent();
		YardRepairs::Open(New);
	}
	return New;
}

AJobBoard* AJobBoard::Find(const UWorld* World)
{
	for (TActorIterator<AJobBoard> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

FVector AJobBoard::GetCardPlace(int32 Card) const
{
	return GetActorTransform().TransformPosition(FVector(78.0, (1.5 - Card) * CardApart, 0.0));
}

void AJobBoard::Settle()
{
	// The start place is as high as Hasan's middle, the island may even bring its ground later
	const FVector Place = Yard.TransformPosition(BoardPlace);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(JobBoardGround), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.0, 0.0, 200.0), Place - FVector(0.0, 0.0, 800.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		bSettled = true;
		SetActorLocation(Hit.ImpactPoint);
		FVector Middle = Yard.GetLocation();
		Middle.Z = Hit.ImpactPoint.Z;
		Yard.SetLocation(Middle);
	}
}

AHasanCar* AJobBoard::NeedTowCar()
{
	if (TowCar.IsValid() && !TowCar->IsWrecked())
	{
		return TowCar.Get();
	}
	const FVector Ground = Yard.TransformPosition(TowCarPlace);
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if ((It->GetActorLocation() - Ground).Size2D() < 470.0 && !It->IsDriven() && !It->IsOwnedByHasan())
		{
			It->Destroy(); // whatever stands there
		}
	}
	TowCar = UTowCraneComponent::Make(GetWorld(), Ground, static_cast<float>(Yard.Rotator().Yaw));
	return TowCar.Get();
}

void AJobBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LookPause -= DeltaSeconds;
	if (LookPause > 0.f)
	{
		return;
	}
	LookPause = 2.f;
	const FVector Home = Yard.TransformPosition(TowCarPlace);
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		const FVector Him = It->GetActorLocation();
		if (!bSettled)
		{
			Settle();
			if (bSettled)
			{
				NeedTowCar();
			}
			return;
		}
		// Left somewhere, or burnt out: when he does not see it, it is back
		const bool bHomeUnseen = (Him - Home).Size2D() > TowCarUnseen;
		AHasanCar* Car = TowCar.Get();
		if (!bHomeUnseen || (Car && ((Car->GetActorLocation() - Him).Size2D() < 2.0 * TowCarUnseen || Car->IsDriven() || UTowCraneComponent::Of(Car)->GetLoad())))
		{
			return;
		}
		if (Car && !Car->IsWrecked())
		{
			if ((Car->GetActorLocation() - Home).Size2D() > 600.0)
			{
				Car->Park(FTransform(FRotator(0.0, Yard.Rotator().Yaw, 0.0), Home + FVector(0.0, 0.0, 2.0 - HasanCarShape::GroundHeight)));
			}
			return;
		}
		NeedTowCar();
		return;
	}
}

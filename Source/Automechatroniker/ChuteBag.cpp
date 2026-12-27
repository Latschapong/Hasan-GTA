// Grand Theft Automechatroniker

#include "ChuteBag.h"
#include "AutoModel.h"
#include "HasanCharacter.h"
#include "HasanChute.h"
#include "HasanWeapons.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/ChuteHeap.inl"
#include "ModelData/ChutePack.inl"

namespace
{
	constexpr double ChuteReach = 150.0;
	/** Seconds until somebody has left a new one, and until a heap has blown away */
	constexpr float ChuteReturns = 90.f;
	constexpr float ChuteHeapStays = 40.f;
}

AChuteBag::AChuteBag()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	RootComponent = Mesh;
}

void AChuteBag::BuildPack(UProceduralMeshComponent* Target)
{
	AutoModels::Build(Target, AutoData_ChutePack::Model);
}

AChuteBag* AChuteBag::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// It leans back a little, on its lower edge
	AChuteBag* Bag = World->SpawnActor<AChuteBag>(AChuteBag::StaticClass(), Ground + FVector(0.0, 0.0, 23.0), FRotator(-9.0, Yaw, 0.0), Params);
	if (!Bag)
	{
		return nullptr;
	}
	BuildPack(Bag->Mesh);
	const TWeakObjectPtr<AChuteBag> Self(Bag);
	FUsePlace Place;
	Place.Owner = Bag;
	Place.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() && Self->CanTake(Hasan) ? FString(TEXT("E / D-pad right: put the parachute on")) : FString(); };
	Place.Use = [Self](AHasanCharacter& Hasan)
	{
		if (!Self.IsValid() || !Self->CanTake(Hasan))
		{
			return false;
		}
		Self->Show(false);
		Hasan.Chute->PutOn();
		return true;
	};
	UsePlaces::Add(Place);
	return Bag;
}

void AChuteBag::LeaveHeap(UWorld* World, const FVector& Ground, float Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AChuteBag* Heap = World ? World->SpawnActor<AChuteBag>(AChuteBag::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params) : nullptr)
	{
		Heap->bHeap = true;
		AutoModels::Build(Heap->Mesh, AutoData_ChuteHeap::Model);
	}
}

bool AChuteBag::CanTake(const AHasanCharacter& Hasan) const
{
	const FVector Way = Hasan.GetActorLocation() - GetActorLocation();
	return bThere && !bHeap && !Hasan.Chute->IsWorn() && Way.Size2D() < ChuteReach && FMath::Abs(Way.Z) < 160.0;
}

void AChuteBag::Show(bool bNewThere)
{
	bThere = bNewThere;
	Age = 0.f;
	Mesh->SetVisibility(bThere);
}

void AChuteBag::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bThere && !bHeap)
	{
		return;
	}
	Age += DeltaSeconds;
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	const bool bSeen = People && (People->IsInView(GetActorLocation()) || (People->GetHasanPlace() - GetActorLocation()).Size() < 1500.0);
	if (bHeap)
	{
		if (Age > 4.f * ChuteHeapStays || (Age > ChuteHeapStays && !bSeen))
		{
			Destroy();
		}
	}
	else if (Age > ChuteReturns && !bSeen)
	{
		Show(true);
	}
}

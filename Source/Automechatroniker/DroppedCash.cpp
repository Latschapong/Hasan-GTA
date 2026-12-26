// Grand Theft Automechatroniker

#include "DroppedCash.h"
#include "AutoModel.h"
#include "Citizen.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "StreetLife.h"
#include "StreetPeople.h"

#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Notes.inl"

namespace
{
	/** Then the wind has it, or somebody else (s) */
	constexpr float CashLifetime = 150.f;
	constexpr double CashReach = 105.0;
}

ADroppedCash::ADroppedCash()
{
	PrimaryActorTick.bCanEverTick = true;
	Notes = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Notes"));
	RootComponent = Notes;
	Notes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

ADroppedCash* ADroppedCash::Put(UWorld* World, const FVector& Near, int32 Francs, ACitizen* From)
{
	if (!World || Francs <= 0)
	{
		return nullptr;
	}
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CashGround), /*bTraceComplex*/ false);
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByObjectType(Hit, Near + FVector(0.0, 0.0, 40.0), Near - FVector(0.0, 0.0, 500.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
	const FVector Ground = bHit ? Hit.ImpactPoint : Near;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADroppedCash* Cash = World->SpawnActor<ADroppedCash>(ADroppedCash::StaticClass(), Ground + FVector(0.0, 0.0, 0.5), FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0), Params);
	if (Cash)
	{
		Cash->Francs = Francs;
		Cash->From = From;
		AutoModels::Build(Cash->Notes, AutoData_Notes::Model);
	}
	return Cash;
}

void ADroppedCash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > CashLifetime)
	{
		Destroy();
		return;
	}
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	const AHasanCharacter* Hasan = People && !People->IsHasanDriving() ? People->GetHasan() : nullptr;
	if (Age < 0.5f || !Hasan || Hasan->GetDownTime() >= 0.f)
	{
		return;
	}
	const FVector Way = Hasan->GetActorLocation() - GetActorLocation();
	if (Way.Size2D() > CashReach || FMath::Abs(Way.Z - 90.0) > 80.0)
	{
		return;
	}
	Hasan->Wallet->AddCash(Francs);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, GetActorLocation(), 0.4f);
	if (AStreetLife* Life = From.IsValid() ? AStreetLife::Find(GetWorld()) : nullptr)
	{
		Life->NoteFound(From.Get(), Francs);
	}
	Destroy();
}

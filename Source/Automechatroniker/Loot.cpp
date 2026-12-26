// Grand Theft Automechatroniker

#include "Loot.h"
#include "AutoModel.h"
#include "GunSounds.h"
#include "Haul.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LootBag.h"
#include "UsePlace.h"

#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/LootCoffee.inl"
#include "ModelData/LootJewels.inl"
#include "ModelData/LootLaptop.inl"
#include "ModelData/LootPainting.inl"
#include "ModelData/LootTin.inl"
#include "ModelData/LootTv.inl"

namespace
{
	const FLootInfo LootInfos[] = {
		{ TEXT("television"), 320, 460, true, 42.5 },
		{ TEXT("coffee machine"), 380, 540, true, 20.0 },
		{ TEXT("painting"), 550, 900, true, 38.0 },
		{ TEXT("jewellery"), 900, 1600, false, 8.0 },
		{ TEXT("laptop"), 240, 360, false, 1.0 },
		{ TEXT("housekeeping money"), 60, 180, false, 9.0 }
	};
	static_assert(UE_ARRAY_COUNT(LootInfos) == static_cast<int32>(ELoot::Num));

	/** How near he has to be (cm) */
	constexpr double LootReach = 125.0;
}

const FLootInfo& ALoot::GetInfo(ELoot What)
{
	return LootInfos[static_cast<int32>(What)];
}

void ALoot::Build(UProceduralMeshComponent* Target, ELoot What)
{
	AutoModels::Build(Target, What == ELoot::Tv ? AutoData_LootTv::Model
		: What == ELoot::Coffee ? AutoData_LootCoffee::Model
		: What == ELoot::Painting ? AutoData_LootPainting::Model
		: What == ELoot::Jewels ? AutoData_LootJewels::Model
		: What == ELoot::Laptop ? AutoData_LootLaptop::Model
		: AutoData_LootTin::Model);
}

ALoot::ALoot()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Mesh;
}

ALoot* ALoot::Put(UWorld* World, ELoot NewKind, const FVector& Middle, float Yaw, int32 NewFrancs)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALoot* Loot = World->SpawnActor<ALoot>(ALoot::StaticClass(), Middle, FRotator(0.0, Yaw, 0.0), Params);
	if (!Loot)
	{
		return nullptr;
	}
	Loot->Kind = NewKind;
	Loot->Francs = NewFrancs;
	Build(Loot->Mesh, NewKind);

	const TWeakObjectPtr<ALoot> Self(Loot);
	FUsePlace There;
	There.Owner = Loot;
	There.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		return Self.IsValid() && Self->CanTake(Hasan) ? FString::Printf(TEXT("E / D-pad right: take the %s"), GetInfo(Self->Kind).Name) : FString();
	};
	There.Use = [Self](AHasanCharacter& Hasan)
	{
		if (!Self.IsValid() || !Self->CanTake(Hasan))
		{
			return false;
		}
		Self->Take(Hasan);
		return true;
	};
	UsePlaces::Add(There);
	return Loot;
}

ALoot* ALoot::PutDown(UWorld* World, ELoot NewKind, const FVector& Above, float Yaw, int32 NewFrancs)
{
	if (!World)
	{
		return nullptr;
	}
	FHitResult Hit;
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(LootGround), /*bTraceComplex*/ false);
	const bool bGround = World->LineTraceSingleByObjectType(Hit, Above, Above - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
	return Put(World, NewKind, (bGround ? Hit.ImpactPoint : Above) + FVector(0.0, 0.0, GetInfo(NewKind).Low), Yaw, NewFrancs);
}

bool ALoot::CanTake(const AHasanCharacter& Hasan) const
{
	const FVector Way = GetActorLocation() - Hasan.GetActorLocation();
	return !IsActorBeingDestroyed() && Way.Size2D() < LootReach && FMath::Abs(Way.Z) < 130.0 && !Hasan.IsFrozen() && Hasan.GetDownTime() < 0.f
		&& (!GetInfo(Kind).bHeavy || Hasan.Haul->HasFreeHands());
}

void ALoot::Take(AHasanCharacter& Hasan)
{
	const FLootInfo& Info = GetInfo(Kind);
	if (Info.bHeavy)
	{
		Hasan.Haul->Take(Kind, Francs);
	}
	else
	{
		Hasan.Bag->Add(Francs, 0);
		Hasan.Weapons->Say(*FString::Printf(TEXT("In the bag: the %s, %s"), Info.Name, *UHasanWalletComponent::ToText(Francs)));
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.3f);
	Destroy();
}

// Grand Theft Automechatroniker

#include "StreetBin.h"
#include "AutoModel.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanSkills.h"
#include "HasanWeapons.h"
#include "LoosePart.h"
#include "StreetPeople.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/StreetBin.inl"
#include "ModelData/StreetBinLid.inl"
#include "ModelData/TrashBag.inl"

namespace
{
	const FVector BinHalf(27.0, 26.0, 54.0);
	/** This is a tidy country: after so many seconds it stands there again, if nobody looks */
	constexpr float BinReturns = 150.f;
}

AStreetBin::AStreetBin()
{
	PrimaryActorTick.bCanEverTick = true;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->InitBoxExtent(BinHalf);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	// Cars go right through it: see Tick
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	RootComponent = Box;

	const auto MakeMesh = [this](const TCHAR* Name)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetupAttachment(Box);
		Mesh->SetRelativeLocation(FVector(0.0, 0.0, -BinHalf.Z));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		return Mesh;
	};
	Body = MakeMesh(TEXT("Body"));
	Lid = MakeMesh(TEXT("Lid"));
}

AStreetBin* AStreetBin::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStreetBin* Bin = World->SpawnActor<AStreetBin>(AStreetBin::StaticClass(), Ground + FVector(0.0, 0.0, BinHalf.Z), FRotator(0.0, Yaw, 0.0), Params);
	if (Bin)
	{
		AutoModels::Build(Bin->Body, AutoData_StreetBin::Model);
		AutoModels::Build(Bin->Lid, AutoData_StreetBinLid::Model);
	}
	return Bin;
}

void AStreetBin::ThrowBag(const FVector& Push)
{
	// A bag that exists only for a moment: ALoosePart makes a copy of it that flies
	UProceduralMeshComponent* Bag = NewObject<UProceduralMeshComponent>(this);
	Bag->SetupAttachment(Box);
	Bag->SetRelativeLocation(FVector(FMath::FRandRange(-5.0, 5.0), FMath::FRandRange(-5.0, 5.0), FMath::FRandRange(-20.0, 15.0)));
	Bag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bag->RegisterComponent();
	AutoModels::Build(Bag, AutoData_TrashBag::Model);
	ALoosePart::BreakOff(Bag, Push, FMath::VRand() * 5.0);
	Bag->DestroyComponent();
}

void AStreetBin::KnockOver(const FVector& Push)
{
	if (bGone)
	{
		return;
	}
	bGone = true;
	GoneTime = 0.f;
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector Over = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Push.GetSafeNormal2D());
	const double Speed = Push.Size();
	ALoosePart::BreakOff(Body, Push + FVector(0.0, 0.0, 0.22 * Speed), Over * FMath::Min(9.0, 0.006 * Speed) + FMath::VRand());
	ALoosePart::BreakOff(Lid, Push * 1.15 + FVector(0.0, 0.0, 150.0 + 0.35 * Speed), FMath::VRand() * 9.0);
	for (int32 Bag = FMath::RandRange(1, 3); Bag > 0; --Bag)
	{
		ThrowBag(Push * FMath::FRandRange(0.55, 0.95) + FMath::VRand() * (0.18 * Speed) + FVector(0.0, 0.0, 120.0 + 0.2 * Speed));
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::ToolHit, GetActorLocation(), FMath::Clamp(static_cast<float>(Speed) / 900.f, 0.4f, 1.f));
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, GetActorLocation(), 0.8f);
}

void AStreetBin::TakeBlast(const FVector& Location, float Power, double Radius)
{
	const FVector Away = GetActorLocation() - Location;
	const double Part = 1.0 - Away.Size() / Radius;
	if (Part > 0.0)
	{
		KnockOver(Away.GetSafeNormal() * (300.0 + 1100.0 * Part * Power));
	}
}

void AStreetBin::PutUp()
{
	bGone = false;
	for (UProceduralMeshComponent* Mesh : { Body.Get(), Lid.Get() })
	{
		Mesh->SetVisibility(true);
	}
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void AStreetBin::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bGone)
	{
		GoneTime += DeltaSeconds;
		const AStreetPeople* People = GoneTime > BinReturns ? AStreetPeople::Find(GetWorld()) : nullptr;
		if (People && (People->GetHasanPlace() - GetActorLocation()).Size2D() > 4000.0 && !People->IsInView(GetActorLocation()))
		{
			PutUp();
		}
		return;
	}
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector ToBin = GetActorLocation() - It->GetActorLocation();
		if (ToBin.SizeSquared2D() > FMath::Square(420.0) || FMath::Abs(ToBin.Z) > 190.0)
		{
			continue;
		}
		const FVector Speed = It->GetVelocity();
		const FVector Local = It->GetActorTransform().InverseTransformVectorNoScale(ToBin - Speed * (0.5 * DeltaSeconds));
		if (Speed.Size() > 45.0 && FMath::Abs(Local.X) < HasanCarShape::BodyExtent.X + 24.0 && FMath::Abs(Local.Y) < HasanCarShape::BodyExtent.Y + 22.0)
		{
			// Ahead of the car and away to its side, or it would fly through it
			const FVector Aside = It->GetActorRightVector() * ((Local.Y > 0.0 ? 0.34 : -0.34) * Speed.Size());
			It->Chassis->SetPhysicsLinearVelocity(Speed * 0.985);
			KnockOver(Speed * 1.32 + Aside);
			if (It->IsLocallyControlled())
			{
				UHasanSkillsComponent::CountFor(GetWorld(), EHasanCount::Bins);
			}
			return;
		}
	}
}

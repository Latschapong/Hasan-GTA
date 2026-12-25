// Grand Theft Automechatroniker

#include "ShopHouse.h"
#include "AutoModel.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "MissionCast.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/LaedeliDoor.inl"

namespace
{
	const FVector HouseDoorClosed(281.0, 220.0, 2.0);
	/** Behind the big window */
	constexpr double HouseDoorWay = -132.0;
	constexpr double ClerkComes = 6500.0;
	constexpr double ClerkGoes = 8500.0;
}

AShopHouse::AShopHouse()
{
	PrimaryActorTick.bCanEverTick = true;

	Place = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Place"));
	RootComponent = Place;
	Door = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Door"));
	Door->SetupAttachment(RootComponent);
	Door->SetRelativeLocation(HouseDoorClosed);
	Place->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Door->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetRelativeLocation(FVector(60.0, -40.0, 262.0));
	Lamp->SetLightColor(FLinearColor(1.f, 0.96f, 0.88f));
	Lamp->SetAttenuationRadius(1000.f);
	Lamp->SetIntensity(9000.f);
	SignLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("SignLamp"));
	SignLamp->SetRelativeLocation(FVector(430.0, 0.0, 330.0));
	SignLamp->SetLightColor(FLinearColor(0.75f, 1.f, 0.8f));
	SignLamp->SetAttenuationRadius(1200.f);
	SignLamp->SetIntensity(0.f);
	for (UPointLightComponent* Each : { Lamp.Get(), SignLamp.Get() })
	{
		Each->SetupAttachment(RootComponent);
		Each->SetCastShadows(false);
	}
}

void AShopHouse::AddWall(const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(Middle);
	Wall->InitBoxExtent(Half);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

void AShopHouse::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(Door, AutoData_LaedeliDoor::Model);

	// ---- The front has a door and a window, and nobody climbs through the window ----
	constexpr double HalfHigh = 0.5 * (High + 34.0);
	AddWall(FVector(Back - 8.0, 0.0, HalfHigh), FVector(8.0, HalfY + 16.0, HalfHigh));
	for (const double Side : { -1.0, 1.0 })
	{
		AddWall(FVector(0.5 * (Back + Front), Side * (HalfY + 8.0), HalfHigh), FVector(0.5 * (Front - Back) + 16.0, 8.0, HalfHigh));
	}
	AddWall(FVector(Front + 8.0, 0.5 * (290.0 + HalfY), HalfHigh), FVector(8.0, 0.5 * (HalfY - 290.0), HalfHigh));
	AddWall(FVector(Front + 8.0, 0.5 * (150.0 - HalfY), HalfHigh), FVector(8.0, 0.5 * (150.0 + HalfY), HalfHigh));
	AddWall(FVector(Front + 8.0, 220.0, 272.0), FVector(8.0, 70.0, 50.0));
	AddWall(FVector(0.5 * (Back + Front), 0.0, High + 26.0), FVector(390.0, 475.0, 26.0));

	DoorWall = NewObject<UBoxComponent>(this);
	DoorWall->SetupAttachment(RootComponent);
	DoorWall->SetRelativeLocation(FVector(HouseDoorClosed.X, HouseDoorClosed.Y, 111.0));
	DoorWall->InitBoxExtent(FVector(4.0, 75.0, 111.0));
	DoorWall->SetCollisionProfileName(TEXT("BlockAll"));
	DoorWall->SetGenerateOverlapEvents(false);
	DoorWall->RegisterComponent();
}

bool AShopHouse::IsInside(const FVector& Local, double Further) const
{
	return Local.X > Back && Local.X < Front + Further && FMath::Abs(Local.Y) < HalfY && Local.Z > 0.0 && Local.Z < High;
}

void AShopHouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Missions.IsValid())
	{
		Missions = AMissions::Find(GetWorld());
	}
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (!Hasan)
	{
		return;
	}
	SignLamp->SetIntensity(GameClock::IsNight(GetWorld()) ? 9000.f : 0.f);
	LinePause = FMath::Max(0.f, LinePause - DeltaSeconds);
	UpdateDoor(*Hasan, DeltaSeconds);
	Live(*Hasan, DeltaSeconds);
}

void AShopHouse::UpdateDoor(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const bool bNear = FMath::Abs(Local.X - HouseDoorClosed.X) < 210.0 && FMath::Abs(Local.Y - HouseDoorClosed.Y) < 170.0 && Local.Z > 0.0 && Local.Z < 250.0;
	const bool bOpen = bNear && IsDoorFree(Hasan);
	if (bOpen && DoorOpen <= 0.f)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(HouseDoorClosed), 0.35f);
	}
	const float Before = DoorOpen;
	DoorOpen = FMath::FInterpConstantTo(DoorOpen, bOpen ? 1.f : 0.f, DeltaSeconds, bOpen ? 2.6f : 1.5f);
	if (DoorOpen != Before)
	{
		Door->SetRelativeLocation(HouseDoorClosed + FVector(0.0, HouseDoorWay * FMath::SmoothStep(0.f, 1.f, DoorOpen), 0.0));
		DoorWall->SetCollisionEnabled(DoorOpen > 0.25f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	if (!bGreeted && HasClerk() && Local.X < 250.0 && IsInside(Local))
	{
		bGreeted = true;
		Greet();
	}
}

bool AShopHouse::UpdateClerk(const AHasanCharacter& Hasan, TArrayView<const int32> Kinds, const FVector& Spot, float Yaw, int32 GunSlot, bool bMayCome)
{
	const double Far = (Hasan.GetActorLocation() - GetActorLocation()).Size2D();
	if (AMate* Mate = Clerk.Get())
	{
		if (Far > ClerkGoes)
		{
			Mate->Destroy();
			Clerk = nullptr;
			bGreeted = false;
		}
		return false;
	}
	if (!bMayCome || Far > ClerkComes)
	{
		return false;
	}
	// Large maps bring the ground later than the houses, and nobody should fall through it
	const FVector Ground = ToWorld(Spot);
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ClerkGround), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Ground + FVector(0.0, 0.0, 100.0), Ground - FVector(0.0, 0.0, 200.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		return false;
	}
	Clerk = AMate::Make(GetWorld(), Kinds[FMath::RandRange(0, static_cast<int32>(Kinds.Num()) - 1)], Ground, static_cast<float>(GetActorRotation().Yaw) + Yaw, GunSlot);
	return Clerk.IsValid();
}

bool AShopHouse::HasClerk() const
{
	return Clerk.IsValid() && Clerk->IsUpright();
}

void AShopHouse::SayOne(TArrayView<const TCHAR* const> Lines)
{
	if (HasClerk())
	{
		Clerk->Say(Lines[Topic++ % Lines.Num()], 3.4f);
		LinePause = 5.f;
	}
}

bool AShopHouse::IsAimedAt(const AHasanCharacter& Hasan, const AMate* Somebody) const
{
	if (!Somebody || !Somebody->IsUpright() || !Hasan.GetController() || !Hasan.Weapons->HasFirearm() || !(Hasan.Weapons->IsAiming() || Hasan.Weapons->GetRaised() > 0.6f))
	{
		return false;
	}
	if ((Somebody->GetActorLocation() - Hasan.GetActorLocation()).Size() > 1100.0 || ToLocal(Hasan.GetActorLocation()).X > Front + 120.0)
	{
		return false;
	}
	// How far the line through the middle of the picture passes them
	const FVector Way = Hasan.GetControlRotation().Vector();
	const FVector ToClerk = Somebody->GetActorLocation() + FVector(0.0, 0.0, 15.0) - Hasan.FollowCamera->GetComponentLocation();
	const FVector Miss = ToClerk - Way * FVector::DotProduct(ToClerk, Way);
	return FVector::DotProduct(ToClerk, Way) > 0.0 && Miss.Size2D() < 55.0 && FMath::Abs(Miss.Z) < 95.0;
}

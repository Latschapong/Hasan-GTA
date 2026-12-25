// Grand Theft Automechatroniker

#include "CarWash.h"
#include "AutoModel.h"
#include "EdiDeals.h"
#include "GameClock.h"
#include "GunCounter.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/CarWash.inl"

ACarWash::ACarWash()
{
	PrimaryActorTick.bCanEverTick = true;

	Place = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Place"));
	RootComponent = Place;
	Place->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Neon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Neon"));
	Neon->SetupAttachment(RootComponent);
	Neon->SetRelativeLocation(FVector(-250.0, 420.0, 430.0));
	Neon->SetLightColor(FLinearColor(1.f, 0.12f, 0.5f));
	Neon->SetAttenuationRadius(1500.f);
	Neon->SetCastShadows(false);
	Neon->SetIntensity(0.f);

	TableLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("TableLamp"));
	TableLamp->SetupAttachment(RootComponent);
	TableLamp->SetRelativeLocation(FVector(-60.0, 260.0, 330.0));
	TableLamp->SetLightColor(FLinearColor(1.f, 0.8f, 0.55f));
	TableLamp->SetAttenuationRadius(1300.f);
	TableLamp->SetCastShadows(false);
	TableLamp->SetIntensity(0.f);
}

ACarWash* ACarWash::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACarWash* Wash = World->SpawnActor<ACarWash>(ACarWash::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
	AEdiDeals::Put(Wash);
	AGunCounter::Put(Wash);
	return Wash;
}

ACarWash* ACarWash::Find(const UWorld* World)
{
	for (TActorIterator<ACarWash> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ACarWash::AddWall(const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(Middle);
	Wall->InitBoxExtent(Half);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

void ACarWash::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(Place, AutoData_CarWash::Model);

	// The same numbers as in Tools/Blender/carwash.py, with Y to the right
	AddWall(FVector(-1200.0, 0.0, 60.0), FVector(8.0, 1000.0, 60.0));
	for (const double Side : { -1.0, 1.0 })
	{
		AddWall(FVector(-200.0, Side * 1000.0, 60.0), FVector(1000.0, 8.0, 60.0));
		// The wash: two walls and a roof, one can drive through
		AddWall(FVector(-350.0, -480.0 + Side * 260.0, 165.0), FVector(550.0, 11.0, 165.0));
		AddWall(FVector(1090.0, 160.0 + Side * 88.0, 90.0), FVector(5.0, 5.0, 90.0));
	}
	AddWall(FVector(-350.0, -480.0, 344.0), FVector(580.0, 290.0, 15.0));
	AddWall(FVector(-650.0, 420.0, 182.0), FVector(310.0, 430.0, 182.0));
	AddWall(FVector(-130.0, 330.0, 38.0), FVector(42.0, 42.0, 38.0));
	AddWall(FVector(1090.0, 160.0, 262.0), FVector(8.0, 120.0, 125.0));
	for (const double Along : { 150.0, 480.0, 810.0 })
	{
		AddWall(FVector(Along, -900.0, 88.0), FVector(31.0, 28.0, 88.0));
	}
	for (const double Along : { 640.0, -250.0 })
	{
		AddWall(FVector(Along, 880.0, 28.0), FVector(38.0, 38.0, 28.0));
		AddWall(FVector(Along, 880.0, 180.0), FVector(11.0, 11.0, 130.0));
	}
	AddWall(FVector(-1045.0, -85.0, 35.0), FVector(68.0, 62.0, 35.0));
}

void ACarWash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bNight = GameClock::IsNight(GetWorld());
	// One of the tubes is about to go
	Buzz -= DeltaSeconds;
	const bool bGap = Buzz < 0.f;
	if (Buzz < -0.07f)
	{
		Buzz = FMath::RandBool() ? FMath::FRandRange(0.08f, 0.2f) : FMath::FRandRange(1.5f, 6.f);
	}
	Neon->SetIntensity(!bNight ? 0.f : bGap ? 4000.f : 16000.f);
	TableLamp->SetIntensity(bNight ? 7000.f : 0.f);
}

// Grand Theft Automechatroniker

#include "DemoStreet.h"
#include "Automechatroniker.h"
#include "AutoModel.h"
#include "HasanCar.h"
#include "StreetPeople.h"

#include "Components/BoxComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Backdrop.inl"
#include "ModelData/World.inl"

ADemoStreet::ADemoStreet()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	StreetMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("StreetMesh"));
	StreetMesh->SetupAttachment(RootComponent);

	ColorGrading = CreateDefaultSubobject<UPostProcessComponent>(TEXT("ColorGrading"));
	ColorGrading->SetupAttachment(RootComponent);
	ColorGrading->bUnbound = true;
	ColorGrading->Settings.bOverride_ColorSaturation = true;
	ColorGrading->Settings.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.08);
	ColorGrading->Settings.bOverride_ColorGain = true;
	ColorGrading->Settings.ColorGain = FVector4(1.05, 1.0, 0.92, 1.0);
}

void ADemoStreet::BeginPlay()
{
	Super::BeginPlay();

	AutoModels::Build(StreetMesh, AutoData_World::Model);
	Models.Add(StreetMesh);

	// The ground: one big solid slab whose top is at height 0
	AddWall(FVector(5000.0, 0.0, -100.0), FVector(18000.0, 19600.0, 200.0), FRotator::ZeroRotator);

	AddWalls(AutoData_World::Boxes);
	if (!bIslandAround)
	{
		AddMesh(AutoData_Backdrop::Model, FVector::ZeroVector, FRotator::ZeroRotator);
		AddWalls(AutoData_Backdrop::Boxes);
	}

	for (const FAutoParkedCar& Car : AutoData_World::ParkedCars)
	{
		AddParkedCar(FVector(Car.Location[0], Car.Location[1], Car.Location[2]), Car.Yaw, Car.Color);
	}

	// ---- The pavements on both sides of the ring road: here people walk ----
	if (AStreetPeople* People = AStreetPeople::Get(GetWorld()))
	{
		const FTransform Here = GetActorTransform();
		People->AddSource([Here](const FVector& Near, double Radius, TArray<FWalkway>& OutWays)
		{
			// The middle of the road, as in Tools/Blender/world.py; it is 800 wide, the pavements 220
			const FBox2D Ring(FVector2D(2100.0, -6000.0), FVector2D(9900.0, 6000.0));
			if ((Here.TransformPosition(FVector(6000.0, 0.0, 0.0)) - Near).Size2D() > Radius + 8000.0)
			{
				return;
			}
			for (const double Out : { 505.0, -505.0 })
			{
				FWalkway Way;
				Way.bRing = true;
				Way.HalfWidth = 65.f;
				const FVector2D Low = Ring.Min - FVector2D(Out, Out);
				const FVector2D High = Ring.Max + FVector2D(Out, Out);
				const FVector2D Corners[] = { Low, FVector2D(High.X, Low.Y), High, FVector2D(Low.X, High.Y) };
				for (int32 Side = 0; Side < 4; ++Side)
				{
					// A point every few metres, so that everybody can start somewhere
					const FVector2D& From = Corners[Side];
					const FVector2D& To = Corners[(Side + 1) % 4];
					const int32 Steps = FMath::Max(1, FMath::RoundToInt32((To - From).Size() / 900.0));
					for (int32 Step = 0; Step < Steps; ++Step)
					{
						const FVector2D Point = From + (To - From) * (static_cast<double>(Step) / Steps);
						Way.Points.Add(Here.TransformPosition(FVector(Point.X, Point.Y, 0.0)));
					}
				}
				OutWays.Add(Way);
			}
		});
	}

	UE_LOG(LogAuto, Log, TEXT("Demo street is ready"));
}

void ADemoStreet::AddWalls(TConstArrayView<FAutoBox> Boxes)
{
	for (const FAutoBox& Box : Boxes)
	{
		AddWall(FVector(Box.Center[0], Box.Center[1], Box.Center[2]), FVector(Box.Size[0], Box.Size[1], Box.Size[2]), FRotator(Box.Pitch, Box.Yaw, 0.f));
	}
}

void ADemoStreet::AddWall(const FVector& Center, const FVector& Size, const FRotator& Rotation)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocationAndRotation(Center, Rotation);
	Wall->InitBoxExtent(Size * 0.5);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

UProceduralMeshComponent* ADemoStreet::AddMesh(const FAutoModel& Model, const FVector& Location, const FRotator& Rotation)
{
	UProceduralMeshComponent* Part = NewObject<UProceduralMeshComponent>(this);
	Part->SetupAttachment(RootComponent);
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->RegisterComponent();
	AutoModels::Build(Part, Model);
	Models.Add(Part);
	return Part;
}

void ADemoStreet::AddParkedCar(const FVector& Location, float Yaw, uint32 HexColor)
{
	const FRotator Rotation(0.f, Yaw, 0.f);

	// On the road: a real car that Hasan can take, and that flies when you crash into it
	if (Location.Z < 10.0)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Place = GetActorTransform().TransformPosition(Location - FVector(0.0, 0.0, HasanCarShape::GroundHeight - 2.0));
		const FRotator Turn(0.f, GetActorRotation().Yaw + Yaw, 0.f);
		if (AHasanCar* Car = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place, Turn, Params))
		{
			Car->SetBodyColor(AutoModels::ToLinear(HexColor));
		}
		return;
	}

	// On the lift in the garage: only decoration
	const FVector Middle = Location - FVector(0.0, 0.0, HasanCarShape::GroundHeight);

	const FAutoModel& Body = AutoModels::CarBody();
	AutoModels::Paint(AddMesh(Body, Middle, Rotation), Body.PaintSection, AutoModels::ToLinear(HexColor));

	const FAutoModel& Hatch = AutoModels::CarHatch();
	AutoModels::Paint(AddMesh(Hatch, Middle, Rotation), Hatch.PaintSection, AutoModels::ToLinear(HexColor));

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FAutoModel& Door = AutoModels::CarDoor(Side);
		AutoModels::Paint(AddMesh(Door, Middle + Rotation.RotateVector(HasanCarShape::DoorHinges[Side]), Rotation), Door.PaintSection, AutoModels::ToLinear(HexColor));
	}

	for (const FVector& Mount : HasanCarShape::WheelMounts)
	{
		const FVector Wheel(Mount.X, Mount.Y, HasanCarShape::WheelRadius);
		AddMesh(AutoModels::CarWheel(), Location + Rotation.RotateVector(Wheel), Rotation);
	}

	AddWall(Location + FVector(0.0, 0.0, 72.0), FVector(400.0, 168.0, 130.0), Rotation);
}

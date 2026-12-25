// Grand Theft Automechatroniker

#include "DemoStreet.h"
#include "HasanWeapons.h"
#include "Automechatroniker.h"
#include "AutoModel.h"
#include "Crate.h"
#include "ImpoundYard.h"
#include "HasanCar.h"
#include "Police.h"
#include "SpeedCamera.h"
#include "StreetBin.h"
#include "StreetPeople.h"
#include "Tiefgarage.h"

#include "Algo/Reverse.h"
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

	// ---- Wooden crates: in front of the garage, and on the parking lot ----
	for (const FVector4& Crate : { FVector4(-545.0, 1025.0, 0.0, 4.0), FVector4(-430.0, 1035.0, 0.0, -7.0), FVector4(-490.0, 1030.0, ACrate::Height, 12.0),
		FVector4(5200.0, -1650.0, 0.0, 0.0), FVector4(5215.0, -1545.0, 0.0, 9.0), FVector4(5340.0, -1600.0, 0.0, 84.0), FVector4(5205.0, -1598.0, ACrate::Height, -5.0) })
	{
		ACrate::Put(GetWorld(), GetActorTransform().TransformPosition(FVector(Crate.X, Crate.Y, Crate.Z)), static_cast<float>(GetActorRotation().Yaw + Crate.W));
	}

	// ---- Bins at the kerb of the ring road, always a few in a row. Kevin has asked for them ----
	for (const FVector& Bin : { FVector(10375.0, -4300.0, 180.0), FVector(10378.0, -4215.0, 186.0), FVector(10372.0, -2900.0, 176.0), FVector(10375.0, 1500.0, 181.0), FVector(10374.0, 1580.0, 175.0),
		FVector(10376.0, 4250.0, 183.0), FVector(8600.0, 6475.0, -92.0), FVector(8515.0, 6472.0, -86.0), FVector(5400.0, 6474.0, -90.0), FVector(3700.0, 6473.0, -95.0),
		FVector(1625.0, 3900.0, 2.0), FVector(1622.0, 3815.0, -5.0), FVector(1625.0, -3700.0, 0.0), FVector(3900.0, -6475.0, 91.0), FVector(3985.0, -6472.0, 85.0), FVector(6100.0, -6474.0, 88.0) })
	{
		AStreetBin::Put(GetWorld(), GetActorTransform().TransformPosition(FVector(Bin.X, Bin.Y, 0.0)), static_cast<float>(GetActorRotation().Yaw + Bin.Z));
	}

	// ---- Two speed cameras on the long sides of the ring road, for both directions ----
	ASpeedCamera::Put(GetWorld(), GetActorTransform().TransformPosition(FVector(10560.0, 2350.0, 0.0)), static_cast<float>(GetActorRotation().Yaw + 90.0), 50.f, TEXT("Badenerstrasse, Schlieren"));
	ASpeedCamera::Put(GetWorld(), GetActorTransform().TransformPosition(FVector(2765.0, -2600.0, 0.0)), static_cast<float>(GetActorRotation().Yaw + 90.0), 30.f, TEXT("Garagenweg, Schlieren"));

	// ---- The yard of the police, across the ring road ----
	if (!bIslandAround) // on the island it stands somewhere else in Schlieren
	{
		AImpoundYard::Put(GetWorld(), GetActorTransform().TransformPosition(FVector(12050.0, 700.0, 0.0)), static_cast<float>(GetActorRotation().Yaw + 180.0));
	}

	// ---- The garage of number 14, where Hasan lives, between two blocks. Its gate looks at the ring road ----
	if (const ATiefgarage* Garage = ATiefgarage::Put(GetWorld(), GetActorTransform().TransformPosition(FVector(350.0, 4900.0, 0.0)), static_cast<float>(GetActorRotation().Yaw)))
	{
		const TPair<int32, uint32> Neighbours[] = { { 3, 0x3d6b47 }, { 5, 0x8c8f94 }, { 13, 0x2f5c86 } };
		for (const TPair<int32, uint32>& Each : Neighbours)
		{
			const FTransform Bay = Garage->GetBay(Each.Key);
			const FVector Local = GetActorTransform().InverseTransformPosition(Bay.GetLocation());
			AddParkedCar(FVector(Local.X, Local.Y, 0.0), static_cast<float>(Bay.Rotator().Yaw - GetActorRotation().Yaw), Each.Value);
		}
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
	TellRoads();

	UE_LOG(LogAuto, Log, TEXT("Demo street is ready"));
}

void ADemoStreet::AddWalls(TConstArrayView<FAutoBox> Boxes)
{
	for (const FAutoBox& Box : Boxes)
	{
		AddWall(FVector(Box.Center[0], Box.Center[1], Box.Center[2]), FVector(Box.Size[0], Box.Size[1], Box.Size[2]), FRotator(Box.Pitch, Box.Yaw, 0.f));
	}
}

ESurfaceKind ADemoStreet::FindSurface(const USceneComponent* Part, int32 Section) const
{
	if (Part != StreetMesh)
	{
		return ESurfaceKind::Metal; // parked cars
	}
	const FAutoModel& Model = AutoData_World::Model;
	if (Section < 0 || Section >= Model.NumSections)
	{
		return ESurfaceKind::Stone;
	}
	switch (Model.Sections[Section].Color)
	{
	case 0x6f8a4a: // grass and fields
	case 0x8c9a52:
	case 0xa39b55:
	case 0x4d7236: // leaves
	case 0x5f8340:
		return ESurfaceKind::Soil;
	case 0x7b5a3a: // planks and trunks
	case 0x5b4633:
		return ESurfaceKind::Wood;
	case 0x2c3b47:
		return ESurfaceKind::Glass;
	case 0xa9adaf: // garage doors, lamp posts, signs, bins
	case 0x85898c:
	case 0x7d8085:
	case 0xc9ccd0:
	case 0xc4c4c0:
	case 0x1f4f9c:
		return ESurfaceKind::Metal;
	default:
		return ESurfaceKind::Stone;
	}
}

void ADemoStreet::TellRoads()
{
	APolice* Police = APolice::Get(GetWorld());
	if (!Police)
	{
		return;
	}
	// The ring road again, with one lane in each direction (right-hand traffic) and round corners
	const FTransform Here = GetActorTransform();
	const auto MakeLane = [Here](bool bClockwise)
	{
		constexpr double Corner = 700.0;
		const double Out = bClockwise ? -200.0 : 200.0; // the lane to the right of the middle
		const FVector2D Low(2100.0 - Out, -6000.0 - Out);
		const FVector2D High(9900.0 + Out, 6000.0 + Out);
		const FVector2D Corners[] = { Low, FVector2D(High.X, Low.Y), High, FVector2D(Low.X, High.Y) };
		TArray<FVector> Lane;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector2D& From = Corners[Side];
			const FVector2D& To = Corners[(Side + 1) % 4];
			const FVector2D& After = Corners[(Side + 2) % 4];
			const FVector2D Way = (To - From).GetSafeNormal();
			const FVector2D Turn = (After - To).GetSafeNormal();
			for (double Along = Corner; Along < (To - From).Size() - Corner; Along += 150.0)
			{
				const FVector2D Point = From + Way * Along;
				Lane.Add(Here.TransformPosition(FVector(Point.X, Point.Y, 0.0)));
			}
			for (double Angle = 0.0; Angle < 90.0; Angle += 11.25)
			{
				const double Radians = FMath::DegreesToRadians(Angle);
				const FVector2D Point = To - Way * (Corner * (1.0 - FMath::Sin(Radians))) + Turn * (Corner * (1.0 - FMath::Cos(Radians)));
				Lane.Add(Here.TransformPosition(FVector(Point.X, Point.Y, 0.0)));
			}
		}
		if (!bClockwise)
		{
			Algo::Reverse(Lane);
		}
		return Lane;
	};
	const TArray<FVector> Lanes[2] = { MakeLane(true), MakeLane(false) };
	const auto FindNearest = [](const TArray<FVector>& Lane, const FVector& Place)
	{
		int32 Best = 0;
		for (int32 Index = 1; Index < Lane.Num(); ++Index)
		{
			Best = (Lane[Index] - Place).SizeSquared2D() < (Lane[Best] - Place).SizeSquared2D() ? Index : Best;
		}
		return Best;
	};
	Police->SetRoads([Lanes](const FVector& Near, double Nearest, double Furthest, FTransform& Out)
	{
		for (int32 Try = 0; Try < 24; ++Try)
		{
			const TArray<FVector>& Lane = Lanes[FMath::RandRange(0, 1)];
			const int32 Index = FMath::RandRange(0, Lane.Num() - 1);
			const double Far = 0.01 * (Lane[Index] - Near).Size2D();
			if (Far >= Nearest && Far <= Furthest)
			{
				Out = FTransform((Lane[(Index + 1) % Lane.Num()] - Lane[Index]).Rotation(), Lane[Index]);
				return true;
			}
		}
		return false;
	}, [Lanes, FindNearest](const FVector& From, const FVector& Facing, const FVector& To, TArray<FVector>& OutPoints, TArray<float>& OutPaces)
	{
		// The lane that goes the way the car points. The other one only if it is much shorter: then it has to turn round
		const TArray<FVector>* Lane = nullptr;
		int32 Index = 0;
		int32 End = 0;
		double Shortest = 1.0e9;
		for (const TArray<FVector>& Each : Lanes)
		{
			const int32 First = FindNearest(Each, From);
			const int32 Last = FindNearest(Each, To);
			const bool bTurns = FVector::DotProduct(Each[(First + 1) % Each.Num()] - Each[First], Facing) < 0.0;
			const double Length = (Last - First + Each.Num()) % Each.Num() + (bTurns ? 60.0 : 0.0);
			if (Length < Shortest)
			{
				Shortest = Length;
				Lane = &Each;
				Index = First;
				End = Last;
			}
		}
		const int32 Num = Lane->Num();
		OutPoints.Reset();
		OutPaces.Reset();
		for (int32 Count = 0; Count < Num; ++Count)
		{
			const FVector& Point = (*Lane)[Index];
			OutPoints.Add(Point);
			const FVector Before = (Point - (*Lane)[(Index + Num - 1) % Num]).GetSafeNormal2D();
			const FVector After = ((*Lane)[(Index + 1) % Num] - Point).GetSafeNormal2D();
			OutPaces.Add(FVector::DotProduct(Before, After) > 0.995 ? 1700.f : 620.f);
			if (Index == End && Count > 1)
			{
				break;
			}
			Index = (Index + 1) % Num;
		}
		return OutPoints.Num() > 1;
	}, /*bOnlyIfNone*/ true);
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

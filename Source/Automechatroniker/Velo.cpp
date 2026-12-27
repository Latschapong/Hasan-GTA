// Grand Theft Automechatroniker

#include "Velo.h"
#include "AutoModel.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanWeapons.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/ArmyVelo.inl"
#include "ModelData/ArmyVeloFork.inl"
#include "ModelData/RentScooter.inl"
#include "ModelData/RentScooterStem.inl"
#include "ModelData/ScooterWheel.inl"
#include "ModelData/TrailVelo.inl"
#include "ModelData/TrailVeloFork.inl"
#include "ModelData/TrailWheel.inl"
#include "ModelData/VeloCrank.inl"
#include "ModelData/VeloPedal.inl"
#include "ModelData/VeloWheel.inl"

namespace
{
	const FVector VeloHalf(78.0, 17.0, 50.0);
	/** From here he can reach it (cm) */
	constexpr double VeloReach = 170.0;
	/** On its stand it leans a little to the left (degrees) */
	constexpr double VeloStandLean = -6.0;
	constexpr uint32 VeloPink = 0xe0267d;

	/** The same places as in Tools/Blender/velo.py, there with Y the other way round */
	FVeloShape MakeVeloShape(EVelo Kind)
	{
		FVeloShape Shape;
		if (Kind == EVelo::Rent || Kind == EVelo::Tuned)
		{
			Shape.bScooter = true;
			Shape.Head = FVector(42.0, 0.0, 27.0);
			Shape.HeadTilt = 8.f;
			Shape.Grip = FVector(0.0, 19.0, 87.0);
			Shape.BackWheel = -46.0;
			Shape.FrontWheel = 47.0;
			Shape.WheelSize = 12.5;
			Shape.Hips = FVector(-6.0, 0.0, 108.5);
			Shape.Lean = 4.f;
			Shape.Easy = Shape.Hard = Shape.Fittest = Kind == EVelo::Rent ? 555.f : 1950.f;
			Shape.Pull = Kind == EVelo::Rent ? 260.f : 430.f;
			Shape.Weight = 19.f;
			return Shape;
		}
		Shape.Head = FVector(40.0, 0.0, 92.0);
		Shape.HeadTilt = 16.5f;
		Shape.BackWheel = -46.0;
		Shape.FrontWheel = 60.0;
		Shape.Hips = FVector(-20.0, 0.0, 101.5);
		if (Kind == EVelo::Army)
		{
			Shape.Grip = FVector(-11.4, 29.0, 14.4);
			Shape.Lean = 15.f;
			Shape.Hard = 960.f;
			Shape.Fittest = 1330.f;
			Shape.Pull = 300.f;
			Shape.Weight = 22.f;
		}
		else
		{
			Shape.Grip = FVector(0.5, 29.0, 12.4);
			Shape.Lean = 27.f;
			Shape.Easy = 470.f;
			Shape.Hard = 1150.f;
			Shape.Fittest = 1620.f;
			Shape.Pull = 390.f;
			Shape.Weight = 13.f;
		}
		return Shape;
	}

	FQuat RollBy(double Radians)
	{
		return FQuat(FVector(0.0, 1.0, 0.0), Radians);
	}
}

AVelo::AVelo()
{
	PrimaryActorTick.bCanEverTick = true;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->InitBoxExtent(VeloHalf);
	Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	// Cars do not stop because of a bicycle: see LookForCars
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	Box->SetLinearDamping(0.3f);
	Box->SetAngularDamping(0.9f);
	RootComponent = Box;

	const auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		return Mesh;
	};
	Frame = MakeMesh(TEXT("Frame"), Box);
	Fork = MakeMesh(TEXT("Fork"), Frame);
	FrontWheel = MakeMesh(TEXT("FrontWheel"), Fork);
	BackWheel = MakeMesh(TEXT("BackWheel"), Frame);
	CrankSet = MakeMesh(TEXT("CrankSet"), Frame);
	Pedals[0] = MakeMesh(TEXT("LeftPedal"), Frame);
	Pedals[1] = MakeMesh(TEXT("RightPedal"), Frame);
}

const FVeloShape& AVelo::GetShape() const
{
	static const FVeloShape Shapes[] = { MakeVeloShape(EVelo::Army), MakeVeloShape(EVelo::Trail), MakeVeloShape(EVelo::Rent), MakeVeloShape(EVelo::Tuned) };
	static_assert(UE_ARRAY_COUNT(Shapes) == static_cast<int32>(EVelo::Num));
	return Shapes[static_cast<int32>(Kind)];
}

const TCHAR* AVelo::GetName() const
{
	static const TCHAR* const Names[] = { TEXT("the army bicycle"), TEXT("the mountain bike"), TEXT("the FLITZI scooter"), TEXT("Kevin's scooter") };
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EVelo::Num));
	return Names[static_cast<int32>(Kind)];
}

const FVector& AVelo::GetCrank()
{
	static const FVector Crank(0.0, 0.0, 29.0);
	return Crank;
}

AVelo* AVelo::Put(UWorld* World, EVelo Kind, const FVector& Ground, float Yaw, bool bOwned)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVelo* Velo = World->SpawnActor<AVelo>(AVelo::StaticClass(), Ground + FVector(0.0, 0.0, VeloHalf.Z), FRotator(0.0, Yaw, 0.0), Params);
	if (!Velo)
	{
		return nullptr;
	}
	Velo->Kind = Kind;
	Velo->bIsOwned = bOwned;
	const FVeloShape& Shape = Velo->GetShape();
	Velo->Frame->SetRelativeLocation(FVector(0.0, 0.0, -VeloHalf.Z));
	if (Shape.bScooter)
	{
		AutoModels::Build(Velo->Frame, AutoData_RentScooter::Model);
		AutoModels::Build(Velo->Fork, AutoData_RentScooterStem::Model);
		AutoModels::Build(Velo->FrontWheel, AutoData_ScooterWheel::Model);
		AutoModels::Build(Velo->BackWheel, AutoData_ScooterWheel::Model);
		if (Kind == EVelo::Tuned)
		{
			// Matt black, from a can, and not everywhere
			const auto Spray = [](UProceduralMeshComponent* Mesh, const FAutoModel& Model)
			{
				for (int32 Section = 0; Section < Model.NumSections; ++Section)
				{
					if (Model.Sections[Section].Color == VeloPink)
					{
						AutoModels::Paint(Mesh, Section, AutoModels::ToLinear(0x9be015));
					}
					else if (Model.Sections[Section].Color == 0xeceff1)
					{
						AutoModels::Paint(Mesh, Section, AutoModels::ToLinear(0x232427));
					}
				}
			};
			Spray(Velo->Frame, AutoData_RentScooter::Model);
			Spray(Velo->Fork, AutoData_RentScooterStem::Model);
		}
	}
	else
	{
		const bool bArmy = Kind == EVelo::Army;
		AutoModels::Build(Velo->Frame, bArmy ? AutoData_ArmyVelo::Model : AutoData_TrailVelo::Model);
		AutoModels::Build(Velo->Fork, bArmy ? AutoData_ArmyVeloFork::Model : AutoData_TrailVeloFork::Model);
		AutoModels::Build(Velo->FrontWheel, bArmy ? AutoData_VeloWheel::Model : AutoData_TrailWheel::Model);
		AutoModels::Build(Velo->BackWheel, bArmy ? AutoData_VeloWheel::Model : AutoData_TrailWheel::Model);
		AutoModels::Build(Velo->CrankSet, AutoData_VeloCrank::Model);
		for (UProceduralMeshComponent* Pedal : { Velo->Pedals[0].Get(), Velo->Pedals[1].Get() })
		{
			AutoModels::Build(Pedal, AutoData_VeloPedal::Model);
		}
	}
	Velo->Show(-14.f, 1.1f, 0.0);
	Velo->Park();
	return Velo;
}

AVelo* AVelo::FindNear(const UWorld* World, const FVector& Place)
{
	AVelo* Best = nullptr;
	double Nearest = VeloReach;
	for (TActorIterator<AVelo> It(World); It; ++It)
	{
		const FVector Way = It->GetActorLocation() - Place;
		if (!It->bRidden && Way.Size2D() < Nearest && FMath::Abs(Way.Z) < 130.0 && It->GetVelocity().Size() < 200.0)
		{
			Nearest = Way.Size2D();
			Best = *It;
		}
	}
	return Best;
}

FTransform AVelo::GetPlace() const
{
	const FQuat Turned = GetActorQuat();
	return FTransform(Turned, GetActorLocation() - Turned.RotateVector(FVector(0.0, 0.0, VeloHalf.Z)));
}

void AVelo::SetPlace(const FTransform& Place)
{
	const FQuat Turned = Place.GetRotation();
	SetActorLocationAndRotation(Place.GetLocation() + Turned.RotateVector(FVector(0.0, 0.0, VeloHalf.Z)), Turned, false, nullptr, ETeleportType::TeleportPhysics);
}

void AVelo::SetRidden(bool bNewRidden)
{
	bRidden = bNewRidden;
	bLoose = false;
	Box->SetSimulatePhysics(false);
	Box->SetCollisionEnabled(bRidden ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}

void AVelo::Park()
{
	SetRidden(false);
	// Upright, on the ground, and along its slope
	const FTransform Now = GetPlace();
	const FVector Ahead = Now.GetUnitAxis(EAxis::X).GetSafeNormal2D();
	const FVeloShape& Shape = GetShape();
	FCollisionQueryParams Ray(SCENE_QUERY_STAT(VeloPark), false, this);
	double Heights[2] = { Now.GetLocation().Z, Now.GetLocation().Z };
	const double Places[2] = { Shape.BackWheel, Shape.FrontWheel };
	for (int32 End = 0; End < 2; ++End)
	{
		const FVector Wheel = Now.GetLocation() + Ahead * Places[End];
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Wheel + FVector(0.0, 0.0, 70.0), Wheel - FVector(0.0, 0.0, 160.0), ECC_Pawn, Ray) && Hit.ImpactNormal.Z > 0.6)
		{
			Heights[End] = Hit.ImpactPoint.Z;
		}
	}
	const double Long = Places[1] - Places[0];
	const double Rise = FMath::Clamp(Heights[1] - Heights[0], -0.6 * Long, 0.6 * Long);
	FVector Middle = Now.GetLocation();
	Middle.Z = Heights[0] - Rise * Places[0] / Long;
	SetPlace(FTransform(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Rise, Long)), Ahead.Rotation().Yaw, VeloStandLean), Middle));
}

void AVelo::Drop(const FVector& Speed, const FVector& Spin)
{
	SetRidden(false);
	bLoose = true;
	CalmTime = LooseTime = 0.f;
	ClatterPause = 0.4f;
	LastSpeed = Speed;
	Box->SetSimulatePhysics(true);
	Box->SetMassOverrideInKg(NAME_None, GetShape().Weight, true);
	Box->SetPhysicsLinearVelocity(Speed);
	Box->SetPhysicsAngularVelocityInRadians(Spin);
}

void AVelo::Show(float Steer, float Crank, double Way)
{
	const FVeloShape& Shape = GetShape();
	const FQuat Tilt = FRotator(Shape.HeadTilt, 0.0, 0.0).Quaternion();
	Fork->SetRelativeLocationAndRotation(Shape.Head, Tilt * FRotator(0.0, Steer, 0.0).Quaternion());
	const FQuat Rolled = RollBy(FMath::Fmod(Way / Shape.WheelSize, UE_DOUBLE_TWO_PI));
	FrontWheel->SetRelativeLocationAndRotation(Tilt.UnrotateVector(FVector(Shape.FrontWheel, 0.0, Shape.WheelSize) - Shape.Head), Rolled);
	BackWheel->SetRelativeLocationAndRotation(FVector(Shape.BackWheel, 0.0, Shape.WheelSize), Rolled);
	if (!Shape.bScooter)
	{
		CrankSet->SetRelativeLocationAndRotation(GetCrank(), RollBy(Crank));
		const FVector Up(FMath::Sin(Crank) * CrankLong, 0.0, FMath::Cos(Crank) * CrankLong);
		Pedals[0]->SetRelativeLocation(GetCrank() + Up - FVector(0.0, PedalSide, 0.0));
		Pedals[1]->SetRelativeLocation(GetCrank() - Up + FVector(0.0, PedalSide, 0.0));
	}
}

FVector AVelo::FindGrip(bool bRight, float Steer) const
{
	const FVeloShape& Shape = GetShape();
	const FQuat Turned = FRotator(Shape.HeadTilt, 0.0, 0.0).Quaternion() * FRotator(0.0, Steer, 0.0).Quaternion();
	return Shape.Head + Turned.RotateVector(FVector(Shape.Grip.X, bRight ? Shape.Grip.Y : -Shape.Grip.Y, Shape.Grip.Z));
}

void AVelo::LookForCars(float DeltaSeconds)
{
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector ToVelo = GetActorLocation() - It->GetActorLocation();
		if (ToVelo.SizeSquared2D() > FMath::Square(450.0) || FMath::Abs(ToVelo.Z) > 190.0)
		{
			continue;
		}
		const FVector Speed = It->GetVelocity();
		const FVector Local = It->GetActorTransform().InverseTransformVectorNoScale(ToVelo - Speed * (0.5 * DeltaSeconds));
		if (Speed.Size() > 60.0 && FMath::Abs(Local.X) < HasanCarShape::BodyExtent.X + 34.0 && FMath::Abs(Local.Y) < HasanCarShape::BodyExtent.Y + 30.0)
		{
			const FVector Aside = It->GetActorRightVector() * ((Local.Y > 0.0 ? 0.3 : -0.3) * Speed.Size());
			It->Chassis->SetPhysicsLinearVelocity(Speed * 0.98);
			Drop(Speed * 1.2 + Aside + FVector(0.0, 0.0, 60.0 + 0.25 * Speed.Size()), FMath::VRand() * FMath::Min(8.0, 0.006 * Speed.Size()));
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::VeloCrash, GetActorLocation(), FMath::Clamp(static_cast<float>(Speed.Size()) / 900.f, 0.35f, 1.f));
			return;
		}
	}
}

void AVelo::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bRidden)
	{
		return;
	}
	if (!bLoose)
	{
		LookForCars(DeltaSeconds);
		return;
	}
	LooseTime += DeltaSeconds;
	ClatterPause -= DeltaSeconds;
	const FVector Speed = Box->GetPhysicsLinearVelocity();
	if (ClatterPause <= 0.f && (Speed - LastSpeed).Size() > 260.0)
	{
		ClatterPause = 0.7f;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::VeloCrash, GetActorLocation(), FMath::Clamp(static_cast<float>((Speed - LastSpeed).Size()) / 1000.f, 0.2f, 0.8f));
	}
	LastSpeed = Speed;
	CalmTime = Speed.Size() < 12.0 ? CalmTime + DeltaSeconds : 0.f;
	if (CalmTime > 1.f || LooseTime > 12.f)
	{
		// It lies there now, and costs nothing any more
		bLoose = false;
		Box->SetSimulatePhysics(false);
	}
}

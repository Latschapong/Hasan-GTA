// Grand Theft Automechatroniker

#include "TowCrane.h"
#include "AutoModel.h"
#include "CarDamage.h"
#include "CarElectrics.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "Police.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/TowCrane.inl"
#include "ModelData/TowHook.inl"

namespace
{
	// The same numbers as in Tools/Blender/towing.py
	const FVector CraneTip(-296.0, 0.0, 92.0);
	constexpr double ChainLength = 84.0;

	/** Where the bumper of a car on the hook is, and where every car has it: from its middle, at the front end */
	const FVector HookedAt(-296.0, 0.0, 12.0);
	const FVector TowBumper(206.0, 0.0, -30.0);
	/** How far the hook reaches (cm), and how near he has to stand */
	constexpr double HookReach = 165.0;
	constexpr double CraneReach = 235.0;
	constexpr float LiftTime = 2.2f;

	/** The straps are a hard spring between two bumpers, and at the bumper a car feels as heavy as this (kg) */
	constexpr double StrapMass = 100.0;
	constexpr double StrapSpring = 800000.0;
	constexpr double StrapDamping = 17900.0;
	/** Folds up to here (degrees), then the two cars touch */
	constexpr double FoldsTo = 52.0;
	/** Further apart than this after a crash, and they tear (cm) */
	constexpr double StrapTears = 135.0;
	/** The crane has a counterweight: only this much of the load hangs on the springs of the tow car */
	constexpr double FeltWeight = 0.2;
}

UTowCraneComponent::UTowCraneComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

AHasanCar* UTowCraneComponent::Make(UWorld* World, const FVector& Ground, float Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHasanCar* Car = World->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Ground + FVector(0.0, 0.0, 2.0 - HasanCarShape::GroundHeight), FRotator(0.0, Yaw, 0.0), Params);
	if (Car)
	{
		Car->SetBodyColor(FLinearColor(0.72f, 0.72f, 0.7f));
		Car->GiveKey();
		UTowCraneComponent* New = NewObject<UTowCraneComponent>(Car);
		New->RegisterComponent();
		New->Build();
		Car->Crane = New;
	}
	return Car;
}

UTowCraneComponent* UTowCraneComponent::Of(const AHasanCar* Car)
{
	return Car ? Car->Crane.Get() : nullptr;
}

AHasanCar* UTowCraneComponent::GetCar() const
{
	return CastChecked<AHasanCar>(GetOwner());
}

void UTowCraneComponent::Build()
{
	AHasanCar* Car = GetCar();
	const auto MakeMesh = [Car](USceneComponent* Parent, const FAutoModel& Model)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Car);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		AutoModels::Build(Mesh, Model);
		return Mesh;
	};
	Crane = MakeMesh(Car->BodyMesh, AutoData_TowCrane::Model);
	Hook = MakeMesh(Crane, AutoData_TowHook::Model);
	Hook->SetRelativeLocation(CraneTip);

	Beacon = NewObject<UPointLightComponent>(Car);
	Beacon->SetupAttachment(Crane);
	Beacon->SetRelativeLocation(FVector(-20.0, 0.0, 125.0));
	Beacon->SetLightColor(FLinearColor(1.f, 0.42f, 0.05f));
	Beacon->SetAttenuationRadius(1300.f);
	Beacon->SetCastShadows(false);
	Beacon->SetIntensity(0.f);
	Beacon->RegisterComponent();

	const TWeakObjectPtr<UTowCraneComponent> Self(this);
	FUsePlace Lever;
	Lever.Owner = Car;
	Lever.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->GetHint(Hasan) : FString(); };
	Lever.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	Lever.GetPart = [Self]() { return Self.IsValid() && Self->Load.IsValid() && Self->Lift < 1.f ? Self->Lift : -1.f; };
	UsePlaces::Add(Lever);
}

FVector UTowCraneComponent::GetHookPlace() const
{
	return GetCar()->GetActorTransform().TransformPosition(HookedAt);
}

// ---------------------------------------------------------------------------------------------
// On the hook, and off again
// ---------------------------------------------------------------------------------------------

AHasanCar* UTowCraneComponent::FindCar(double& OutEnd) const
{
	const AHasanCar* Mine = GetCar();
	const FVector Place = GetHookPlace();
	AHasanCar* Best = nullptr;
	double Nearest = HookReach;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (*It == Mine || It->IsActorBeingDestroyed() || It->IsDriven() || It->GetActorUpVector().Z < 0.7)
		{
			continue;
		}
		for (const double End : { 1.0, -1.0 })
		{
			const double Far = (It->GetActorTransform().TransformPosition(FVector(End * TowBumper.X, 0.0, TowBumper.Z)) - Place).Size2D();
			// It must stand behind the crane, not beside it
			const double Behind = FVector::DotProduct(It->GetActorLocation() - Mine->GetActorLocation(), Mine->GetActorForwardVector());
			if (Far < Nearest && Behind < -330.0)
			{
				Nearest = Far;
				Best = *It;
				OutEnd = End;
			}
		}
	}
	return Best;
}

bool UTowCraneComponent::IsHere(const AHasanCharacter& Hasan) const
{
	const AHasanCar* Car = GetCar();
	return !Car->IsWrecked() && !Car->IsDriven() && (Hasan.GetActorLocation() - GetHookPlace()).Size2D() < CraneReach;
}

FString UTowCraneComponent::GetHint(const AHasanCharacter& Hasan) const
{
	if (!IsHere(Hasan))
	{
		return FString();
	}
	if (Load.IsValid())
	{
		return Lift < 1.f ? TEXT("Up it goes") : TEXT("E / D-pad right: let the car down");
	}
	double End = 1.0;
	return FindCar(End) ? TEXT("E / D-pad right: hook the car up") : TEXT("Crane: back up until the hook is above a bumper");
}

bool UTowCraneComponent::Use(AHasanCharacter& Hasan)
{
	if (!IsHere(Hasan))
	{
		return false;
	}
	if (Load.IsValid())
	{
		if (Lift >= 1.f)
		{
			LetGo();
		}
		return true;
	}
	double End = 1.0;
	AHasanCar* Car = FindCar(End);
	if (Car)
	{
		Take(Car, End);
	}
	return Car != nullptr;
}

void UTowCraneComponent::Take(AHasanCar* Car, double End)
{
	LetGo();
	if (!Car)
	{
		return;
	}
	Load = Car;
	LoadEnd = End;
	Lift = 0.f;
	ClankPause = 0.f;
	TakenAt = GetCar()->GetActorTransform().InverseTransformPosition(Car->GetActorTransform().TransformPosition(FVector(End * TowBumper.X, 0.0, TowBumper.Z)));
	Car->SetTowed(true);
	if (!Car->HasKey() && !Car->IsWrecked())
	{
		// Parked badly or not: it belongs to somebody
		if (Car->Electrics->HasAlarm())
		{
			Car->Electrics->StartAlarm();
		}
		if (AStreetPeople* People = AStreetPeople::Find(GetWorld()))
		{
			People->ReportCrime(ECrime::Theft, Car->GetActorLocation(), nullptr);
		}
	}
}

void UTowCraneComponent::LetGo()
{
	if (AHasanCar* Car = Load.Get())
	{
		Car->SetTowed(false);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Bounce, GetHookPlace(), 0.7f);
	}
	Load = nullptr;
	Lift = 0.f;
}

// ---------------------------------------------------------------------------------------------
// Every frame
// ---------------------------------------------------------------------------------------------

void UTowCraneComponent::Pull(float DeltaSeconds)
{
	AHasanCar* Mine = GetCar();
	AHasanCar* Car = Load.Get();
	Lift = FMath::Min(1.f, Lift + DeltaSeconds / LiftTime);
	if (Lift < 1.f)
	{
		// The chain comes up, link by link
		ClankPause -= DeltaSeconds;
		if (ClankPause <= 0.f)
		{
			ClankPause = 0.16f;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetHookPlace(), 0.4f);
		}
	}

	const FTransform& Here = Mine->GetActorTransform();
	const FVector Wanted = Here.TransformPosition(FMath::Lerp(TakenAt, HookedAt, static_cast<double>(FMath::SmoothStep(0.f, 1.f, Lift))));
	const FVector Bumper = Car->GetActorTransform().TransformPosition(FVector(LoadEnd * TowBumper.X, 0.0, TowBumper.Z));
	const FVector Gap = Wanted - Bumper;
	if (Gap.Size() > StrapTears || Mine->IsWrecked() || Car->IsDriven() || Car->GetActorUpVector().Z < 0.3 || Mine->GetActorUpVector().Z < 0.3)
	{
		if (!Car->IsDriven())
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Bumper, 1.f);
		}
		LetGo();
		return;
	}
	Car->SetTowed(true, Mine->GetBraking()); // stays awake

	// A hard spring that cannot swing up, no matter how long a frame takes
	const FVector MySpeed = Mine->Chassis->IsSimulatingPhysics() ? Mine->Chassis->GetPhysicsLinearVelocityAtPoint(Wanted) : FVector::ZeroVector;
	const FVector Apart = Car->Chassis->GetPhysicsLinearVelocityAtPoint(Bumper) - MySpeed;
	const double Step = DeltaSeconds;
	const double Soft = 1.0 + (StrapDamping * Step + StrapSpring * Step * Step) / StrapMass;
	const FVector Force = (Gap * StrapSpring - Apart * (StrapDamping + StrapSpring * Step)) / Soft;
	Car->Chassis->AddForceAtLocation(Force, Bumper);

	// The bar between the straps does not let the car swing round beside the crane
	const FVector Way = Mine->GetActorForwardVector();
	const FVector Its = Car->GetActorForwardVector() * LoadEnd;
	const double Angle = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(Way, Its).Z, FVector::DotProduct(Way, Its)));
	if (FMath::Abs(Angle) > FoldsTo)
	{
		const double Turning = Car->Chassis->GetPhysicsAngularVelocityInRadians().Z - Mine->Chassis->GetPhysicsAngularVelocityInRadians().Z;
		const double Back = -FMath::Sign(Angle) * FMath::Min(FMath::Abs(Angle) - FoldsTo, 40.0) * 1.1 - 6.0 * Turning;
		Car->Chassis->AddTorqueInRadians(FVector(0.0, 0.0, Back), NAME_None, /*bAccelChange*/ true);
	}
	if (Mine->Chassis->IsSimulatingPhysics())
	{
		Mine->Chassis->AddForceAtLocation(-FVector(Force.X, Force.Y, Force.Z * FeltWeight), Wanted);
	}
}

void UTowCraneComponent::Swing(float DeltaSeconds)
{
	const FTransform Tip = Crane->GetComponentTransform();
	const FVector Top = Tip.TransformPosition(CraneTip);
	FVector Down = FVector(0.0, 0.0, -1.0);
	double Long = ChainLength;
	if (const AHasanCar* Car = Load.Get())
	{
		const FVector Bumper = Car->GetActorTransform().TransformPosition(FVector(LoadEnd * TowBumper.X, 0.0, TowBumper.Z));
		Long = FMath::Max(20.0, (Bumper - Top).Size());
		Down = (Bumper - Top).GetSafeNormal();
		SwingWay = FVector2D(0.0, 0.0);
		SwingSpeed = FVector2D(0.0, 0.0);
	}
	else if (DeltaSeconds > 0.f)
	{
		// Free, it swings when the car brakes or turns
		const FVector Velocity = GetCar()->GetVelocity();
		const FVector Push = Tip.InverseTransformVectorNoScale((LastVelocity - Velocity) / DeltaSeconds).GetClampedToMaxSize(1400.0);
		const double Short = FMath::Min(static_cast<double>(DeltaSeconds), 0.033);
		SwingSpeed += (FVector2D(Push.X, Push.Y) * 0.35 - SwingWay * 24.0 - SwingSpeed * 1.7) * Short;
		SwingWay += SwingSpeed * Short;
		SwingWay *= FMath::Min(1.0, 48.0 / FMath::Max(1.0, SwingWay.Size()));
		Down = Tip.TransformVectorNoScale(FVector(SwingWay.X, SwingWay.Y, 0.0)) / ChainLength - FVector(0.0, 0.0, 1.0);
		Down = Down.GetSafeNormal();
	}
	LastVelocity = GetCar()->GetVelocity();
	// Its bar stays across the car that hangs on it
	const AActor* Across = Load.IsValid() ? static_cast<const AActor*>(Load.Get()) : GetOwner();
	Hook->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(-Down, Across->GetActorForwardVector()).ToQuat(), Top, FVector(1.0, 1.0, Long / ChainLength)));
}

void UTowCraneComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Crane)
	{
		return;
	}
	if (Load.IsValid() && DeltaTime > 0.f)
	{
		Pull(DeltaTime);
	}
	Swing(DeltaTime);

	// ---- The lamps turn while something hangs on the hook ----
	BlinkTime = Load.IsValid() ? BlinkTime + DeltaTime : 0.f;
	const float Turn = FMath::Max(0.f, FMath::Sin(BlinkTime * 7.5f));
	Beacon->SetIntensity(Load.IsValid() ? 9000.f * Turn * Turn * Turn : 0.f);
}

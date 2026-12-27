// Grand Theft Automechatroniker

#include "HasanCar.h"
#include "HasanBalance.h"
#include "Automechatroniker.h"
#include "BulletMarks.h"
#include "AutoModel.h"
#include "CarDamage.h"
#include "CarElectrics.h"
#include "CarNitrous.h"
#include "CarWater.h"
#include "Citizen.h"
#include "CitizenBodyComponent.h"
#include "CrashEffects.h"
#include "Explosive.h"
#include "GunParts.h"
#include "GunSounds.h"
#include "PaintMarks.h"
#include "TowCrane.h"
#include "TyreSound.h"
#include "EngineSound.h"
#include "HasanBodyComponent.h"
#include "CarRadio.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWeapons.h"
#include "HasanPhone.h"
#include "PersonActing.h"
#include "Police.h"
#include "StreetPeople.h"
#include "AutoPlayerSettings.h"
#include "HasanDrunk.h"
#include "HasanSkills.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "ProceduralMeshComponent.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
	// ---- Chase camera ----
	constexpr float CarCameraPitch = -8.f;
	constexpr float CarFieldOfView = 80.f;
	/** How quickly the camera swings round behind the car */
	constexpr float CarCameraSwing = 4.f;
	/** Seconds the camera takes from Hasan's view to the car's view. Shorter than sitting down plus closing the door */
	constexpr float CameraGlideTime = 1.3f;

	// ---- Hard landings ----
	/** The last bit of spring travel (cm): a rubber stop and a stiff damper catch the car there */
	constexpr float BumpStopLength = 15.f;
	constexpr float BumpStopStrength = 60000.f;
	constexpr float BumpStopDamping = 7000.f;
	/** The visible wheel sits a little deeper in the arch than the spring, and goes up this far at most (cm) */
	constexpr float WheelInset = 2.5f;
	constexpr float WheelTravelUp = 8.5f;

	/** Places on the body that can touch the road although the physics box does not: bumpers, sills and roof */
	const FVector BodyCorners[] = {
		FVector(203.0, -66.0, -36.0), FVector(203.0, 66.0, -36.0), FVector(-203.0, -66.0, -36.0), FVector(-203.0, 66.0, -36.0),
		FVector(75.0, -78.0, -42.0), FVector(75.0, 78.0, -42.0), FVector(-75.0, -78.0, -42.0), FVector(-75.0, 78.0, -42.0),
		FVector(20.0, -60.0, 74.0), FVector(20.0, 60.0, 74.0), FVector(-135.0, -60.0, 72.0), FVector(-135.0, 60.0, 72.0)
	};

	// ---- Gears: top speed of each (km/h), where the next one follows, and how hard it pushes ----
	constexpr int32 NumGears = 5;
	constexpr float GearTop[NumGears] = { 58.f, 100.f, 146.f, 190.f, 260.f };
	constexpr float GearUp[NumGears] = { 47.f, 88.f, 132.f, 172.f, 999.f };
	constexpr float GearPush[NumGears] = { 1.42f, 1.2f, 1.1f, 1.04f, 1.f };
	constexpr float ShiftLength = 0.17f;

	// ---- Tyres ----
	constexpr uint32 TyreColor = 0x17171a;
	/** How much lower the car sits on a flat tyre, and on the bare rim (cm) */
	constexpr float FlatDrop = 8.f;
	constexpr float RimDrop = 11.f;
	/** The rubber comes off after this way (cm) */
	constexpr float RubberLasts = 70000.f;
	/** The engine pushes below the middle of the car, so it squats when it pulls away, and dives when it brakes (cm) */
	constexpr float PushDepth = 36.f;

	/** The bottle: cm/s2 on top of the engine, times the normal top speed, and how long (seconds) the button of the instinct has to be held for it */
	constexpr float NitrousAcceleration = 1150.f;
	constexpr float NitrousTopSpeed = 1.45f;
	constexpr float NitrousHoldTime = 0.22f;

	/** Soft start and stop */
	float Ease(float X)
	{
		const float T = FMath::Clamp(X, 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
}

AHasanCar::AHasanCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics; // forces we add this frame are used by this frame's physics

	// ---- Physics body: a simple box ----
	Chassis = CreateDefaultSubobject<UBoxComponent>(TEXT("Chassis"));
	Chassis->InitBoxExtent(HasanCarShape::BodyExtent);
	Chassis->SetCollisionProfileName(TEXT("Vehicle"));
	Chassis->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // cars never push the camera around
	Chassis->SetSimulatePhysics(true);
	Chassis->SetLinearDamping(0.05f);
	Chassis->SetAngularDamping(0.8f);
	Chassis->SetHiddenInGame(true);
	Chassis->SetNotifyRigidBodyCollision(true); // tells us about crashes
	Chassis->SetCanEverAffectNavigation(false);
	RootComponent = Chassis;

	// ---- Look: our own low-poly model, filled in when the game starts ----
	BodyMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Chassis);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static const TCHAR* DoorNames[] = { TEXT("DoorLeft"), TEXT("DoorRight") };
	for (int32 Door = 0; Door < 2; ++Door)
	{
		UProceduralMeshComponent* DoorMesh = CreateDefaultSubobject<UProceduralMeshComponent>(DoorNames[Door]);
		DoorMesh->SetupAttachment(Chassis);
		DoorMesh->SetRelativeLocation(HasanCarShape::DoorHinges[Door]);
		DoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DoorMeshes.Add(DoorMesh);
	}

	BonnetMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Bonnet"));
	BumperMeshes.Add(CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BumperFront")));
	BumperMeshes.Add(CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BumperRear")));
	HatchMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Hatch"));
	for (UProceduralMeshComponent* Part : { BonnetMesh.Get(), HatchMesh.Get(), BumperMeshes[0].Get(), BumperMeshes[1].Get() })
	{
		Part->SetupAttachment(BodyMesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	Damage = CreateDefaultSubobject<UCarDamageComponent>(TEXT("Damage"));
	TyreSound = CreateDefaultSubobject<UTyreSoundComponent>(TEXT("TyreSound"));
	Electrics = CreateDefaultSubobject<UCarElectricsComponent>(TEXT("Electrics"));
	Lake = CreateDefaultSubobject<UCarWaterComponent>(TEXT("Lake"));
	Nitrous = CreateDefaultSubobject<UCarNitrousComponent>(TEXT("Nitrous"));
	EngineSound = CreateDefaultSubobject<UEngineSoundComponent>(TEXT("EngineSound"));

	// ---- Wheels: FL, FR, RL, RR (+X forward, +Y right) ----
	WheelMounts.Append(HasanCarShape::WheelMounts, 4);

	static const TCHAR* HubNames[] = { TEXT("WheelHubFL"), TEXT("WheelHubFR"), TEXT("WheelHubRL"), TEXT("WheelHubRR") };
	static const TCHAR* WheelNames[] = { TEXT("WheelFL"), TEXT("WheelFR"), TEXT("WheelRL"), TEXT("WheelRR") };
	for (int32 WheelIndex = 0; WheelIndex < 4; ++WheelIndex)
	{
		USceneComponent* Hub = CreateDefaultSubobject<USceneComponent>(HubNames[WheelIndex]);
		Hub->SetupAttachment(Chassis);
		// On the ground, for a car that is only put somewhere and has never moved
		Hub->SetRelativeLocation(FVector(WheelMounts[WheelIndex].X, WheelMounts[WheelIndex].Y, HasanCarShape::GroundHeight + WheelRadius));
		WheelHubs.Add(Hub);

		UProceduralMeshComponent* Wheel = CreateDefaultSubobject<UProceduralMeshComponent>(WheelNames[WheelIndex]);
		Wheel->SetupAttachment(Hub);
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WheelMeshes.Add(Wheel);
	}

	// ---- Chase camera: behind and above, swings round a bit late like in San Andreas ----
	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(Chassis);
	ChaseArm->TargetArmLength = CarArmLength;
	ChaseArm->SocketOffset = FVector(0.f, 0.f, CarCameraRise);
	ChaseArm->SetRelativeRotation(FRotator(CarCameraPitch, 0.f, 0.f));
	ChaseArm->bUsePawnControlRotation = false;
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bDoCollisionTest = true;
	ChaseArm->bEnableCameraLag = true;
	ChaseArm->CameraLagSpeed = 7.f;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = CarCameraSwing;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm, USpringArmComponent::SocketName);
	ChaseCamera->bUsePawnControlRotation = false;
	ChaseCamera->FieldOfView = CarFieldOfView;
	ChaseCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	ChaseCamera->PostProcessSettings.MotionBlurAmount = 0.f;
}

void AHasanCar::SetChauffeur(ACitizen* Somebody, bool bWaits)
{
	Chauffeur = Somebody;
	bChauffeurWaits = bWaits;
}

void AHasanCar::SetPassenger(ACitizen* Somebody)
{
	Passenger = Somebody;
}

void AHasanCar::BeginPlay()
{
	Super::BeginPlay();

	Chassis->OnComponentHit.AddDynamic(this, &AHasanCar::OnChassisHit);
	Chassis->SetMassOverrideInKg(NAME_None, MassKg, true);
	// Metal crumples, it does not bounce like a ball
	UPhysicalMaterial* Metal = NewObject<UPhysicalMaterial>(this);
	Metal->Friction = 0.45f;
	Metal->Restitution = 0.03f;
	Metal->bOverrideRestitutionCombineMode = true;
	Metal->RestitutionCombineMode = EFrictionCombineMode::Min;
	Chassis->SetPhysMaterialOverride(Metal);
	Chassis->SetCenterOfMass(FVector(0.f, 0.f, -20.f)); // low centre of mass: less rolling over

	BuildLook();
}

void AHasanCar::BuildLook()
{
	AutoModels::Build(BodyMesh, AutoModels::CarBody());
	AutoModels::Build(BonnetMesh, AutoModels::CarBonnet());
	AutoModels::Build(HatchMesh, AutoModels::CarHatch());
	for (int32 Side = 0; Side < 2; ++Side)
	{
		AutoModels::Build(DoorMeshes[Side], AutoModels::CarDoor(Side));
		AutoModels::Build(BumperMeshes[Side], AutoModels::CarBumper(Side));
	}
	SetBodyColor(BodyColor);
	Damage->Setup({ BodyMesh.Get(), DoorMeshes[0].Get(), DoorMeshes[1].Get(), BonnetMesh.Get(), BumperMeshes[0].Get(), BumperMeshes[1].Get(), HatchMesh.Get() });
	for (UProceduralMeshComponent* Wheel : WheelMeshes)
	{
		AutoModels::Build(Wheel, AutoModels::CarWheel());
	}
	for (int32 Section = 0; Section < AutoModels::CarWheel().NumSections; ++Section)
	{
		if (AutoModels::CarWheel().Sections[Section].Color == TyreColor)
		{
			TyreSection = Section;
			AutoModels::ReadSection(AutoModels::CarWheel(), Section, TyrePoints, TyreNormals);
		}
	}
}

void AHasanCar::GetVisibleMeshes(TArray<UProceduralMeshComponent*>& OutMeshes) const
{
	OutMeshes.Reset();
	OutMeshes.Add(BodyMesh);
	OutMeshes.Add(BonnetMesh);
	OutMeshes.Add(HatchMesh);
	for (const TArray<TObjectPtr<UProceduralMeshComponent>>* Group : { &DoorMeshes, &BumperMeshes, &WheelMeshes })
	{
		for (UProceduralMeshComponent* Part : *Group)
		{
			OutMeshes.Add(Part);
		}
	}
}

ECarSurface AHasanCar::TakeBullet(UProceduralMeshComponent* Mesh, int32 Section, const FVector& Point, const FVector& Way, float Push, float Power)
{
	WakeUp(0.6f);
	Chassis->AddImpulseAtLocation(Way * Push, Point);
	const int32 Wheel = WheelMeshes.IndexOfByPredicate([Mesh](const TObjectPtr<UProceduralMeshComponent>& Other) { return Other == Mesh; });
	if (Wheel != INDEX_NONE)
	{
		BurstTyre(Wheel);
		return ECarSurface::Soft; // the engine does not mind
	}
	if (!Driver && !bTrafficDriver)
	{
		Electrics->StartAlarm();
	}
	// Some thirty bullets, and it starts to burn. Then better run
	BulletHurt += Power / 14.f;
	if (BulletHurt >= 1.f && !bWrecked && BlowUpIn < 0.f)
	{
		BlowUpIn = 5.f;
		BurnTime = 5.f;
	}
	return Damage->Shoot(Mesh, Section, BodyMesh->GetComponentTransform().InverseTransformPosition(Point), Power);
}

void AHasanCar::Park(const FTransform& Place)
{
	if (Chassis->IsSimulatingPhysics())
	{
		Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
		Chassis->SetSimulatePhysics(false);
	}
	AwakeUntil = 0.f;
	VelocityBefore = FVector::ZeroVector;
	SetActorLocationAndRotation(Place.GetLocation(), Place.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
}

void AHasanCar::WakeUp(float Seconds)
{
	AwakeUntil = FMath::Max(AwakeUntil, GetWorld()->GetTimeSeconds() + Seconds);
	if (!Chassis->IsSimulatingPhysics())
	{
		Chassis->SetSimulatePhysics(true);
	}
}

void AHasanCar::SetTowed(bool bNewTowed, float Braking)
{
	bTowed = bNewTowed;
	TowBraking = bTowed ? Braking : 0.f;
	WakeUp(bTowed ? 0.5f : 2.f);
}

void AHasanCar::PushUp(double Upwards, const FVector& Where)
{
	WakeUp(1.f);
	Chassis->AddForceAtLocation(FVector(0.0, 0.0, MassKg * Upwards), Where);
}

void AHasanCar::TakeBlast(const FVector& Location, float Power, double Radius)
{
	// The nearest place on the car
	const FTransform& Car = Chassis->GetComponentTransform();
	const FVector Local = Car.InverseTransformPosition(Location);
	const FVector Half = HasanCarShape::BodyExtent;
	const FVector Nearest(FMath::Clamp(Local.X, -Half.X, Half.X), FMath::Clamp(Local.Y, -Half.Y, Half.Y), FMath::Clamp(Local.Z, -Half.Z, Half.Z));
	const double Strength = Power * FMath::Clamp(1.0 - (Local - Nearest).Size() / Radius, 0.0, 1.0);
	if (Strength <= 0.02)
	{
		return;
	}

	WakeUp(2.f);
	const FVector Point = Car.TransformPosition(Nearest);
	const FVector Away = (GetActorLocation() - Location).GetSafeNormal2D();
	Chassis->AddImpulseAtLocation((Away * 330.0 + FVector(0.0, 0.0, 330.0)) * (MassKg * Strength * Strength), FMath::Lerp(GetActorLocation(), Point, 0.35));

	// Under or on top of the car there is no side: then it is the nearest one
	FVector Inwards(-Nearest.X / Half.X, -Nearest.Y / Half.Y, 0.0);
	Inwards = FMath::Abs(Inwards.X) > FMath::Abs(Inwards.Y) ? FVector(FMath::Sign(Inwards.X), 0.0, 0.0) : FVector(0.0, Inwards.Y < 0.0 ? -1.0 : 1.0, 0.0);
	const FVector Side(Inwards.X != 0.0 ? -Inwards.X * Half.X : Nearest.X, Inwards.Y != 0.0 ? -Inwards.Y * Half.Y : Nearest.Y, FMath::Clamp(Nearest.Z, -20.0, 20.0));
	Damage->Crash(Side, Inwards, 75.f, static_cast<float>(1900.0 * Strength));

	// The wheels next to it do not survive that
	for (int32 Wheel = 0; Wheel < 4; ++Wheel)
	{
		if (Power * (1.0 - (Local - WheelMounts[Wheel]).Size() / Radius) > 0.42)
		{
			BurstTyre(Wheel);
		}
	}

	BlastHurt += static_cast<float>(Strength);
	if (BlastHurt > 0.72f && !bWrecked && (BlowUpIn < 0.f || BlowUpIn > 0.6f))
	{
		BlowUpIn = FMath::FRandRange(0.12f, 0.5f);
	}
}

void AHasanCar::UpdateFire(float DeltaSeconds)
{
	if (BlowUpIn >= 0.f)
	{
		BlowUpIn -= DeltaSeconds;
		if (BlowUpIn < 0.f)
		{
			if (Driver && !CanDrive())
			{
				BlowUpIn = 0.1f; // he is just climbing in or out: a moment of luck
			}
			else
			{
				BlowUp();
			}
		}
	}
	if (BurnTime <= 0.f)
	{
		return;
	}
	BurnTime -= DeltaSeconds;
	NextFlame -= DeltaSeconds;
	if (NextFlame > 0.f)
	{
		return;
	}
	NextFlame = bWrecked ? 0.05f : 0.08f;
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		// First only the engine, later the seats too
		const bool bInside = bWrecked && FMath::FRandRange(0.f, 1.f) < 0.6f;
		const FVector Place = bInside ? FVector(FMath::FRandRange(-110.0, 20.0), FMath::FRandRange(-45.0, 45.0), 25.0) : FVector(FMath::FRandRange(95.0, 170.0), FMath::FRandRange(-45.0, 45.0), 12.0);
		Effects->AddFlame(Chassis->GetComponentTransform().TransformPosition(Place), GetVelocity(), (bWrecked ? 30.f : 20.f) * FMath::Clamp(BurnTime, 0.4f, 1.f));
	}
}

void AHasanCar::Drown()
{
	bFlooded = true;
	bRollingOn = false;
	BlowUpIn = -1.f;
	BurnTime = 0.f;
	Electrics->Kill();
	UE_LOG(LogAuto, Log, TEXT("%s is full of water"), *GetName());
}

void AHasanCar::BlowUp()
{
	bWrecked = true;
	BlowUpIn = -1.f;
	BurnTime = 11.f;
	AHasanCharacter* Victim = Driver;
	if (Victim)
	{
		// He is out just in time, but not in good shape
		Victim->Health->Hurt(68.f);
		Victim->Health->Protect(0.4f);
		BailOut();
	}
	bHandbrake = true;
	bRollingOn = false;

	WakeUp(3.f);
	AutoModels::Burn(BodyMesh, AutoModels::CarBody());
	AutoModels::Burn(BonnetMesh, AutoModels::CarBonnet());
	AutoModels::Burn(HatchMesh, AutoModels::CarHatch());
	bTrunkOpen = false;
	ShowInTrunk({});
	for (int32 Side = 0; Side < 2; ++Side)
	{
		AutoModels::Burn(DoorMeshes[Side], AutoModels::CarDoor(Side));
		AutoModels::Burn(BumperMeshes[Side], AutoModels::CarBumper(Side));
	}
	for (UProceduralMeshComponent* Wheel : WheelMeshes)
	{
		AutoModels::Burn(Wheel, AutoModels::CarWheel());
	}
	Electrics->Kill();
	Damage->Wreck();
	for (int32 Wheel = 0; Wheel < 4; ++Wheel)
	{
		BurstTyre(Wheel);
	}
	const FVector Here = GetActorLocation();
	Chassis->AddImpulseAtLocation(FVector(0.0, 0.0, 480.0 * MassKg), Here + GetActorForwardVector() * FMath::FRandRange(-45.0, 45.0) + GetActorRightVector() * FMath::FRandRange(-25.0, 25.0));
	AExplosive::Explode(GetWorld(), Here, 0.9f, this);

	UE_LOG(LogAuto, Log, TEXT("%s blew up"), *GetName());
}

void AHasanCar::BurstTyre(int32 Wheel)
{
	if (Wheels[Wheel].bBurst)
	{
		return;
	}
	Wheels[Wheel].bBurst = true;
	WakeUp(1.5f); // a parked car sinks down on that corner
	const FVector Place = WheelHubs[Wheel]->GetComponentLocation();
	const FVector Out = GetActorRightVector() * (WheelMounts[Wheel].Y < 0.0 ? -1.0 : 1.0);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::TyreBang, Place);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddChips(Place + Out * 12.0, Out + FVector(0.0, 0.0, 0.4), GetVelocity(), FLinearColor(0.012f, 0.012f, 0.013f), 9, 2.6f);
		Effects->AddDust(Place + Out * 14.0 - FVector(0.0, 0.0, 12.0), Out, 20.f);
	}
}

void AHasanCar::SetFlatTyre(int32 WheelIndex, bool bFlat)
{
	FCarWheel& Wheel = Wheels[WheelIndex];
	Wheel.bBurst = bFlat;
	Wheel.Flat = bFlat ? 1.f : 0.f;
	Wheel.FlatWay = 0.f;
	Wheel.bRubberGone = false;
	if (TyreSection >= 0)
	{
		WheelMeshes[WheelIndex]->SetMeshSectionVisible(TyreSection, true);
	}
	SquashTyre(WheelIndex);
	WakeUp(1.5f);
}

float AHasanCar::GetTyreRadius(int32 Wheel) const
{
	return WheelRadius - (Wheels[Wheel].bRubberGone ? RimDrop : FlatDrop * Wheels[Wheel].Flat);
}

// ---------------------------------------------------------------------------------------------
// The trunk
// ---------------------------------------------------------------------------------------------

namespace
{
	/** The tailgate turns around the back edge of the roof (car space, cm) */
	const FVector HatchHinge(-140.0, 0.0, 133.0 + HasanCarShape::GroundHeight);
	constexpr float HatchAngle = 56.f;

	/** Where each weapon lies in the trunk: place on its floor, and which way the barrel points (degrees). Order: slots 1 to 8 */
	struct FTrunkPlace
	{
		double X;
		double Y;
		double Height;
		float Yaw;
	};
	constexpr double TrunkFloor = 80.5 + HasanCarShape::GroundHeight;
	const FTrunkPlace TrunkPlaces[] = {
		{ -181.0, -50.0, 1.7, 90.f }, { -181.0, -18.0, 2.2, 90.f }, { -152.0, -16.0, 2.6, 90.f }, { -167.0, -14.0, 2.6, 90.f },
		{ -183.0, 30.0, 3.5, 40.f }, { -183.0, 41.0, 3.2, 90.f }, { -183.0, 54.0, 3.0, 20.f }, { -139.0, 2.0, 5.5, 90.f },
		{ -196.0, -34.0, 2.0, 90.f }, { -196.0, 18.0, 1.6, 90.f }, { -196.0, 40.0, 3.0, 25.f }
	};
	static_assert(UE_ARRAY_COUNT(TrunkPlaces) == UHasanWeaponsComponent::NumSlots - 1);
}

FVector AHasanCar::GetTrunkPlace() const
{
	return GetActorTransform().TransformPosition(FVector(-262.0, 0.0, HasanCarShape::GroundHeight));
}

void AHasanCar::UpdateHatch(float DeltaSeconds)
{
	const float Wanted = bTrunkOpen ? 1.f : 0.f;
	if (HatchOpen == Wanted && HatchSpeed == 0.f)
	{
		return;
	}
	// The gas struts push it up; it swings a little at the top, and falls shut with a bang
	const float Step = FMath::Min(DeltaSeconds, 0.05f);
	HatchSpeed += ((Wanted - HatchOpen) * (bTrunkOpen ? 42.f : 55.f) - HatchSpeed * (bTrunkOpen ? 9.f : 8.f)) * Step;
	HatchOpen += HatchSpeed * Step;
	if (!bTrunkOpen && HatchOpen <= 0.f)
	{
		HatchOpen = 0.f;
		HatchSpeed = 0.f;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Bounce, GetTrunkPlace(), 0.8f);
	}
	else if (bTrunkOpen && FMath::Abs(HatchOpen - 1.f) < 0.002f && FMath::Abs(HatchSpeed) < 0.01f)
	{
		HatchOpen = 1.f;
		HatchSpeed = 0.f;
	}
	const FQuat Turn(FVector(0.0, 1.0, 0.0), FMath::DegreesToRadians(HatchAngle * HatchOpen));
	HatchMesh->SetRelativeLocationAndRotation(HatchHinge - Turn.RotateVector(HatchHinge), Turn);
}

void AHasanCar::ShowInTrunk(const TArray<int32>& Slots, const int32* PartMasks)
{
	TrunkMeshes.SetNum(UE_ARRAY_COUNT(TrunkPlaces));
	for (int32 Index = 0; Index < TrunkMeshes.Num(); ++Index)
	{
		const bool bInside = Slots.Contains(Index + 1);
		if (bInside && !TrunkMeshes[Index])
		{
			const FTrunkPlace& Place = TrunkPlaces[Index];
			UProceduralMeshComponent* Thing = NewObject<UProceduralMeshComponent>(this);
			Thing->SetupAttachment(BodyMesh);
			Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// Guns lie on their side
			const FQuat Flat = FQuat(FVector(0.0, 0.0, 1.0), FMath::DegreesToRadians(Place.Yaw)) * FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(-90.f));
			Thing->SetRelativeLocationAndRotation(FVector(Place.X, Place.Y, TrunkFloor + Place.Height), Flat);
			Thing->RegisterComponent();
			AutoModels::Build(Thing, AutoModels::Weapon(Index));
			TrunkMeshes[Index] = Thing;
		}
		if (TrunkMeshes[Index])
		{
			UGunPartsComponent::Show(TrunkMeshes[Index], Index + 1, PartMasks ? PartMasks[Index + 1] : 0);
			TrunkMeshes[Index]->SetVisibility(bInside, /*bPropagateToChildren*/ true);
		}
	}
}

float AHasanCar::GetSpeedKmh() const
{
	// Unreal measures in cm per second. 1 cm/s = 0.036 km/h
	const FVector Velocity = Chassis && Chassis->IsSimulatingPhysics() ? Chassis->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	return FVector::DotProduct(Velocity, GetActorForwardVector()) * 0.036f;
}

void AHasanCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bPlatesDone)
	{
		bPlatesDone = true;
		if (bHasansCar)
		{
			// Both broken since 2019
			Damage->RollWindowDown(0);
			Damage->RollWindowDown(1);
		}
		else
		{
			WritePlates();
		}
	}
	if (HoldTime > 0.f)
	{
		HoldTime -= DeltaSeconds;
		ThrottleInput = 0.f;
		BrakeInput = 0.f;
		SteerInput = 0.f;
		bHandbrake = HoldTime > 0.f || !CanDrive();
	}
	HandleCrashes(DeltaSeconds);
	Damage->Swing(DeltaSeconds, GetVelocity());
	UpdateFire(DeltaSeconds);
	UpdateParking(DeltaSeconds);
	WakeCarsAhead();
	Lake->Update(DeltaSeconds);
	UpdateNitrous(DeltaSeconds);
	UpdatePhysics(DeltaSeconds);
	UpdateDoorAction(DeltaSeconds);
	if (!ThrownOut.IsZero())
	{
		if (Driver && CanDrive() && Driver->GetDownTime() < 0.f && GetController())
		{
			FlyOut(ThrownOut);
		}
		ThrownOut = FVector::ZeroVector;
	}
	Electrics->SetBraking(IsDriven() && (BrakeInput > 0.05f || bHandbrake));
	if (Driver)
	{
		Driver->Radio->SetPower(CanDrive() && !IsWrecked());
	}
	UpdateHatch(DeltaSeconds);
	UpdateCamera(DeltaSeconds);

	// After a jump the door falls shut by itself, and in the end the car stops
	for (int32 Door = 0; Door < 2; ++Door)
	{
		DoorHold[Door] -= DeltaSeconds;
		if (DoorHold[Door] <= 0.f && DoorAngles[Door] > 0.f && (!Driver || Door != GetDoor()))
		{
			SetDoorAngle(Door, DoorAngles[Door] < 1.f ? 0.f : FMath::FInterpTo(DoorAngles[Door], 0.f, DeltaSeconds, 2.5f));
		}
	}
	if (!Driver && bRollingOn && FMath::Abs(GetSpeedKmh()) < 3.f)
	{
		bRollingOn = false;
		bHandbrake = true;
	}

	if (Driver && Driver->Body)
	{
		Driver->Body->SetSteer(SteerInput);
	}

	if (bShowDebugSpeed && GEngine && Driver && IsLocallyControlled())
	{
		const FString SpeedText = FString::Printf(TEXT("%d km/h"), FMath::Abs(FMath::RoundToInt(GetSpeedKmh())));
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4711, /*Time*/ 0.f, FColor::White, SpeedText, true, FVector2D(2.f, 2.f));
	}
}

// ---------------------------------------------------------------------------------------------
// Arcade physics: four raycast wheels pushing on one box
// ---------------------------------------------------------------------------------------------

float AHasanCar::UpdateGears(float DeltaSeconds, float ForwardSpeed, float Pedal)
{
	const float Kmh = ForwardSpeed * 0.036f;
	ShiftTime = FMath::Max(0.f, ShiftTime - DeltaSeconds);
	if (Pedal > 0.f && ShiftTime <= 0.f && Kmh > GearUp[Gear])
	{
		++Gear;
		ShiftTime = ShiftLength;
	}
	else if (Gear > 0 && Kmh < GearUp[Gear - 1] * 0.72f)
	{
		--Gear; // on the way down nobody notices
	}
	return GearPush[Gear] * (ShiftTime > 0.f ? 0.12f : 1.f);
}

void AHasanCar::ShowSlip(int32 WheelIndex, const FHitResult* Road, const FVector& Across, const FVector& Slide, float DeltaSeconds)
{
	FCarWheel& Wheel = Wheels[WheelIndex];
	Wheel.NextPuff -= DeltaSeconds;
	ATyreMarks* Marks = Wheel.Slip > 0.2f || Wheel.Track.bDrawing ? ATyreMarks::Get(GetWorld()) : nullptr;
	if (Marks)
	{
		const float Strength = Road ? 1.25f * (Wheel.Slip - 0.2f) : 0.f;
		Marks->Extend(Wheel.Track, Road ? FVector(Road->ImpactPoint) : FVector::ZeroVector, Road ? FVector(Road->ImpactNormal) : FVector(0.0, 0.0, 1.0), Across, Wheel.bRubberGone ? 3.5f : 9.f, Strength);
	}
	if (Road && GetVelocity().SizeSquared() > 1600.0)
	{
		// Through a pool of blood: then the tyre leaves red marks for a while
		if (AGore* Gore = AGore::Find(GetWorld()))
		{
			Gore->Roll(Wheel.Blood, FVector(Road->ImpactPoint), FVector(Road->ImpactNormal), Across, 9.f);
		}
	}
	ACrashEffects* Effects = Road && Wheel.NextPuff <= 0.f && (Wheel.Slip > 0.4f || Wheel.bRubberGone) ? ACrashEffects::Get(GetWorld()) : nullptr;
	if (!Effects)
	{
		return;
	}
	if (Wheel.bRubberGone)
	{
		// The rim grinds over the road
		if (GetVelocity().Size() > 250.0)
		{
			Wheel.NextPuff = 0.05f;
			Effects->AddSparks(Road->ImpactPoint, FVector(0.0, 0.0, 0.5) - GetVelocity().GetSafeNormal() * 0.4, GetVelocity() * 0.5, 3);
		}
		return;
	}
	Wheel.NextPuff = FMath::Lerp(0.13f, 0.06f, Wheel.Slip);
	Effects->AddTyreSmoke(Road->ImpactPoint + FVector(0.0, 0.0, 8.0), Slide * -0.12 + GetVelocity() * 0.1, Wheel.Slip);
}

void AHasanCar::SquashTyre(int32 WheelIndex)
{
	const FCarWheel& Wheel = Wheels[WheelIndex];
	if (TyreSection < 0 || Wheel.bRubberGone)
	{
		return;
	}
	// Seen from the hub: turn every point to where the wheel stands now, press it onto the road, turn it back
	const FQuat Turn(FVector(0.0, 1.0, 0.0), Wheel.Turned);
	const double Floor = -GetTyreRadius(WheelIndex);
	TArray<FVector> Points;
	Points.Reserve(TyrePoints.Num());
	for (const FVector& Rest : TyrePoints)
	{
		FVector Point = Turn.RotateVector(Rest);
		// Without air the walls bulge all around, most at the bottom
		const double Below = Floor - Point.Z;
		const double Wall = FMath::Clamp((31.0 - FMath::Sqrt(Point.X * Point.X + Point.Z * Point.Z)) / 6.0, 0.0, 1.0);
		if (Below > 0.0)
		{
			Point.Z = Floor;
			Point.Y *= 1.0 + 0.05 * Below;
		}
		else
		{
			Point.Y *= 1.0 + 0.45 * Wheel.Flat * Wall * FMath::Clamp(1.0 + Below / 9.0, 0.0, 1.0);
		}
		Points.Add(Turn.UnrotateVector(Point));
	}
	WheelMeshes[WheelIndex]->UpdateMeshSection(TyreSection, Points, TyreNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

void AHasanCar::UpdatePhysics(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const bool bEngineOn = (IsDriven() || bRollingOn) && !IsWrecked() && !bBrokenDown;
	if (!World || DeltaSeconds <= 0.f || !Chassis->IsSimulatingPhysics())
	{
		TyreSound->SetSlip(0.f, 0.f, 0.f, 0.f);
		EngineSound->SetEngine(bEngineOn, 0.f, 0.f);
		return;
	}

	const FTransform& BodyTransform = Chassis->GetComponentTransform();
	const FVector Up = BodyTransform.GetUnitAxis(EAxis::Z);
	const FVector Forward = BodyTransform.GetUnitAxis(EAxis::X);
	const FVector RightDir = BodyTransform.GetUnitAxis(EAxis::Y);

	const float MassPerWheel = MassKg / 4.f;
	const float ForwardSpeed = FVector::DotProduct(Chassis->GetPhysicsLinearVelocity(), Forward);
	const float MaxSpeed = FMath::Max(MaxSpeedKmh / 0.036f, 1.f);
	const float MaxReverse = FMath::Max(MaxReverseKmh / 0.036f, 1.f);

	// Parked: nobody inside means the handbrake is on and the pedals are off
	const bool bAlone = !IsDriven() && !bRollingOn;
	const float ThrottleNow = bAlone || bFlooded || bBrokenDown ? 0.f : ThrottleInput;
	const float BrakeNow = bAlone || bFlooded ? 0.f : BrakeInput;
	const bool bParked = bAlone && !bTowed;

	// ---- What the pedals ask for (acceleration in cm/s^2) ----
	const float GearFactor = UpdateGears(DeltaSeconds, ForwardSpeed, ThrottleNow);
	const bool bHisHands = Driver && !bRidesAlong;
	const float Braking = BrakeDeceleration * (bHisHands ? Driver->Skills->GetBraking() : 1.f);
	float DriveAccel = 0.f;  // pushes the rear wheels (rear-wheel drive)
	float BrakeAccel = 0.f;  // slows all four wheels
	if (ThrottleNow > 0.01f)
	{
		if (ForwardSpeed < -50.f)
		{
			BrakeAccel = Braking * ThrottleNow; // rolling backwards: gas brakes first
		}
		else
		{
			DriveAccel = Acceleration * GearFactor * ThrottleNow * (1.f - FMath::Clamp(ForwardSpeed / MaxSpeed, 0.f, 1.f));
		}
	}
	if (BrakeNow > 0.01f)
	{
		if (ForwardSpeed > 50.f)
		{
			BrakeAccel = FMath::Max(BrakeAccel, Braking * BrakeNow);
		}
		else
		{
			// Stopped: S reverses
			DriveAccel -= Acceleration * 0.6f * BrakeNow * (1.f - FMath::Clamp(-ForwardSpeed / MaxReverse, 0.f, 1.f));
		}
	}

	// Coasting slows the car quickly; with a foot on the pedal only a little air drag is left,
	// otherwise the car would never get past 50 km/h
	const float Resistance = (ThrottleNow > 0.01f || BrakeNow > 0.01f || bTowed) ? 0.02f : RollingResistance;

	const float SteerRatio = FMath::Clamp(FMath::Abs(ForwardSpeed) * 0.036f / FMath::Max(CalmSteerKmh, 1.f), 0.f, 1.f);
	// Both pedals at once: the front brakes hold the car and the rear wheels spin on the spot
	const bool bBurnout = ThrottleNow > 0.5f && BrakeNow > 0.5f && FMath::Abs(ForwardSpeed) < 450.f;
	if (bBurnout)
	{
		DriveAccel = 0.f;
		BrakeAccel = BrakeDeceleration;
	}

	// A flat front tyre pulls to its side, and the wheel shakes in his hands
	const float FlatPull = (Wheels[1].Flat - Wheels[0].Flat) * 1.1f + (Wheels[3].Flat - Wheels[2].Flat) * 0.35f;
	const float FlatShake = FMath::Max(Wheels[0].Flat, Wheels[1].Flat) * 0.7f * FMath::Sin(Wheels[0].Turned);
	const float Rolling = FMath::Clamp(ForwardSpeed / 800.f, -1.f, 1.f);
	const float SteerNow = bHisHands ? FMath::Clamp(SteerInput + Driver->Drunk->GetSteerError() * FMath::Clamp(FMath::Abs(Rolling), 0.f, 1.f), -1.f, 1.f) : SteerInput;
	const float SteerDeg = SteerNow * MaxSteerAngle * FMath::Lerp(1.f, SteerAtTopSpeed, SteerRatio) + (FlatPull + FlatShake) * FMath::Abs(Rolling);

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanCarWheel), /*bTraceComplex*/ false, this);
	if (Driver)
	{
		TraceParams.AddIgnoredActor(Driver);
	}

	// How far the car points away from where it goes: 0 = less than 3 degrees, 1 = a real drift
	const float SideSpeed = FVector::DotProduct(Chassis->GetPhysicsLinearVelocity(), RightDir);
	const float TailAngle = FMath::RadiansToDegrees(FMath::Atan2(SideSpeed, FMath::Max(FMath::Abs(ForwardSpeed), 100.f)));
	const float TailOut = Ease((FMath::Abs(TailAngle) - 3.f) / FMath::Lerp(DriftAngle, DriftAngleInDrift, Drifting));

	// The handbrake starts a drift, and it is over when the car points where it goes again
	if (bHandbrake && !bAlone && FMath::Abs(ForwardSpeed) > 400.f)
	{
		Drifting = 1.f;
	}
	else if (FMath::Abs(TailAngle) < 8.f)
	{
		Drifting = FMath::Max(0.f, Drifting - DeltaSeconds / 0.6f);
	}

	float NeededLift = 0.f;
	float WheelLength[4] = {};
	int32 NumRearOnRoad = 0;
	NumWheelsDown = 0;
	for (int32 WheelIndex = 0; WheelIndex < WheelMounts.Num(); ++WheelIndex)
	{
		const bool bFront = WheelIndex < 2;
		FCarWheel& Wheel = Wheels[WheelIndex];
		if (Wheel.bBurst && Wheel.Flat < 1.f)
		{
			Wheel.Flat = FMath::Min(1.f, Wheel.Flat + DeltaSeconds / 0.45f);
			SquashTyre(WheelIndex);
		}
		const float TyreRadius = GetTyreRadius(WheelIndex);
		const float RayLength = SuspensionRestLength + TyreRadius;
		const FVector Mount = BodyTransform.TransformPosition(WheelMounts[WheelIndex]);

		FHitResult Hit;
		// Looks a bit further than the wheel reaches: where the road will be in the picture we are about to draw
		const FVector PointVelocity = Chassis->GetPhysicsLinearVelocityAtPoint(Mount);
		const float UpVelocity = FVector::DotProduct(PointVelocity, Up);
		const float Coming = FMath::Max(0.f, -UpVelocity * DeltaSeconds);
		const bool bRoadBelow = World->LineTraceSingleByChannel(Hit, Mount, Mount - Up * (RayLength + Coming), ECC_Visibility, TraceParams);
		const bool bGrounded = bRoadBelow && Hit.Distance <= RayLength;
		const float SpringLength = bGrounded ? FMath::Clamp(Hit.Distance - TyreRadius, 0.f, SuspensionRestLength) : SuspensionRestLength;

		// The visible wheel follows the road, but never further up than the wheel arch has room.
		// If the road comes even closer, the whole car is shown that much higher
		const float VisibleLength = bRoadBelow ? FMath::Min(Hit.Distance - TyreRadius - Coming, SuspensionRestLength) : SuspensionRestLength;
		const float ShortestLength = -HasanCarShape::GroundHeight - WheelRadius + static_cast<float>(WheelMounts[WheelIndex].Z) - WheelTravelUp;
		WheelLength[WheelIndex] = FMath::Max(VisibleLength, ShortestLength);
		NeededLift = FMath::Max(NeededLift, ShortestLength - VisibleLength);

		// ... and rolls. With the handbrake on, the rear wheels are locked
		// Braked hard, a wheel turns slower than the road runs by
		const bool bSkids = BrakeAccel > BrakeDeceleration * 0.85f && FMath::Abs(ForwardSpeed) > 500.f && !(bBurnout && !bFront);
		const float RimSpeed = ForwardSpeed * (bSkids ? 0.35f : 1.f) + Wheel.Spin;
		if (WheelMeshes.IsValidIndex(WheelIndex) && WheelMeshes[WheelIndex] && (bFront || !bHandbrake || bTowed) && RimSpeed != 0.f)
		{
			Wheel.Turned = FMath::Fmod(Wheel.Turned + RimSpeed / FMath::Max(TyreRadius, 1.f) * DeltaSeconds, UE_TWO_PI);
			WheelMeshes[WheelIndex]->SetRelativeRotation(FQuat(FVector(0.0, 1.0, 0.0), Wheel.Turned));
			if (Wheel.Flat > 0.f && !Wheel.bRubberGone)
			{
				SquashTyre(WheelIndex);
				Wheel.FlatWay += FMath::Abs(RimSpeed) * DeltaSeconds;
				if (Wheel.FlatWay > RubberLasts && TyreSection >= 0)
				{
					Wheel.bRubberGone = true;
					WheelMeshes[WheelIndex]->SetMeshSectionVisible(TyreSection, false);
					if (ACrashEffects* Effects = ACrashEffects::Get(World))
					{
						Effects->AddChips(WheelHubs[WheelIndex]->GetComponentLocation(), FVector(0.0, 0.0, 0.8), GetVelocity(), FLinearColor(0.012f, 0.012f, 0.013f), 16, 5.f);
					}
				}
			}
		}

		if (!bGrounded)
		{
			// In the air the wheel turns as fast as the gas pedal wants
			Wheel.Spin = bFront ? 0.f : FMath::FInterpTo(Wheel.Spin, 700.f * ThrottleNow, DeltaSeconds, 5.f);
			Wheel.Slip = 0.f;
			ShowSlip(WheelIndex, nullptr, RightDir, FVector::ZeroVector, DeltaSeconds);
			continue;
		}
		NumRearOnRoad += bFront ? 0 : 1;
		++NumWheelsDown;

		// 1) Spring: push the body up, more the more it is squashed; damping stops the bouncing
		const float Compression = SuspensionRestLength - SpringLength;
		const float SpringForce = FMath::Max(0.f, SpringStrength * Compression - SpringDamping * UpVelocity);
		Chassis->AddForceAtLocation(Up * SpringForce, Mount);

		// Nearly at the end of its travel after a jump: the bump stop catches the car before the body hits the road
		float TyreLoad = SpringForce;
		const float IntoStop = BumpStopLength - SpringLength;
		if (IntoStop > 0.f)
		{
			const float StopDamping = FMath::Min(BumpStopDamping * IntoStop / BumpStopLength, 0.5f * MassPerWheel / DeltaSeconds);
			const float StopForce = FMath::Max(0.f, BumpStopStrength * IntoStop - StopDamping * FMath::Min(UpVelocity, 0.f));
			Chassis->AddForceAtLocation(Up * StopForce, Mount);
			TyreLoad = FMath::Min(SpringForce + StopForce, FMath::Max(SpringForce, SpringStrength * SuspensionRestLength));
		}

		// A tyre can only grip as hard as it is pressed onto the road
		// An empty car has normal tyres: they scrub over the road when something crashes into it
		const float FlatGrip = 1.f - 0.42f * Wheel.Flat;
		const float MaxGripForce = TyreLoad * (Driver || bTrafficDriver ? TyreGrip : EmptyCarGrip) * FlatGrip;

		const FVector WheelForward = bFront ? Forward.RotateAngleAxis(SteerDeg, Up) : Forward;
		const FVector WheelRight = bFront ? RightDir.RotateAngleAxis(SteerDeg, Up) : RightDir;

		// 2) Side grip: cancel sideways sliding (less at the back with the handbrake = drift)
		const bool bRearLocked = !bFront && !bTowed && (bHandbrake || bParked);
		const float Grip = bRearLocked ? HandbrakeRearGrip : SideGrip;
		const float SideVelocity = FVector::DotProduct(PointVelocity, WheelRight);
		// The rear tyres let go a little earlier than the front ones, more so when they spin. The further the tail
		// hangs out, the better they hold again: it slides, but it does not spin round by itself
		const float Spinning = FMath::Clamp(Wheel.Spin / 500.f, 0.f, 1.f);
		const float Loose = FMath::Lerp(RearGrip * (1.f - 0.14f * Spinning), RearGripInDrift * (1.f - 0.25f * Spinning), Drifting);
		const float SideLimit = MaxGripForce * (!Driver || bRidesAlong || bFront || bRearLocked ? 1.f : FMath::Lerp(Loose, 1.f, TailOut)) * (bSkids ? 0.88f : 1.f);
		const float SideForce = FMath::Clamp(-SideVelocity * Grip * MassPerWheel, -SideLimit, SideLimit);

		// 3) Along the wheel: engine, brakes, rolling resistance
		const float RollVelocity = FVector::DotProduct(PointVelocity, WheelForward);
		float LongForce = -RollVelocity * Resistance * MassPerWheel;

		float WheelBrake = BrakeAccel;
		if (bRearLocked || bParked)
		{
			WheelBrake = FMath::Max(WheelBrake, BrakeDeceleration);
		}
		else if (bTowed)
		{
			WheelBrake = FMath::Max(WheelBrake, 0.8f * BrakeDeceleration * TowBraking);
		}
		if (WheelBrake > 0.f)
		{
			// Never brake harder than needed to stop, or the car would jitter back and forth
			LongForce -= FMath::Clamp(RollVelocity / DeltaSeconds, -WheelBrake, WheelBrake) * MassPerWheel;
		}
		if (Wheel.Flat > 0.f)
		{
			// It costs a lot of force to roll on a flat tyre
			const float Drag = Wheel.Flat * (110.f + 0.06f * FMath::Abs(RollVelocity));
			LongForce -= FMath::Clamp(RollVelocity / DeltaSeconds, -Drag, Drag) * MassPerWheel;
		}
		LongForce = FMath::Clamp(LongForce, -MaxGripForce, MaxGripForce);

		if (!bFront)
		{
			// Two driven wheels share the push. If the engine wants more than the tyre can hold, it spins, and a spinning tyre pushes less
			const float RestLoad = MassPerWheel * 980.f;
			const float Hold = 2.f * MassPerWheel * FMath::Min(TyreLoad / RestLoad, 1.6f) * FlatGrip;
			const float Wanted = bBurnout ? Acceleration * 1.5f * MassPerWheel * 2.f : DriveAccel * MassPerWheel * 2.f;
			const float Room = FMath::Max(0.f, GearTop[Gear] / 0.036f - FMath::Abs(ForwardSpeed)); // the engine does not turn faster
			const bool bBreaksLoose = Wanted > Hold * (Wheel.Spin > 40.f ? SpinningTraction : Traction);
			const float More = bBreaksLoose ? (Wanted / (MassPerWheel * 2.f) - SpinningTraction * 0.6f) * 5.f : -2600.f;
			Wheel.Spin = FMath::Clamp(Wheel.Spin + More * DeltaSeconds, 0.f, FMath::Min(Room, 950.f));
			const float Limit = Hold * (Wheel.Spin > 40.f ? SpinningTraction : Traction);
			LongForce += bBurnout ? 0.f : FMath::Clamp(Wanted, -TyreLoad * 2.4f, Limit);
		}

		// Straight on the car squats and dives. In a curve not, that would take the grip away from the steered wheels
		Chassis->AddForceAtLocation(WheelForward * LongForce, Mount - Up * (PushDepth * FMath::Square(1.f - FMath::Abs(SteerInput))));
		Chassis->AddForceAtLocation(WheelRight * SideForce, Mount);

		// ---- What you see and hear of it ----
		const float Sideways = (FMath::Abs(SideVelocity) - 160.f) / 520.f;
		const float Locked = bSkids ? 0.55f : bRearLocked && !bParked ? FMath::Abs(RollVelocity) / 900.f : 0.f;
		const float Wanted01 = FMath::Clamp(FMath::Max3(Sideways, Locked, Wheel.Spin / 700.f), 0.f, 1.f) * FMath::Clamp(TyreLoad / (MassPerWheel * 400.f), 0.f, 1.f);
		Wheel.Slip = Driver || bTrafficDriver || bRollingOn ? FMath::FInterpTo(Wheel.Slip, Wanted01, DeltaSeconds, 14.f) : 0.f;
		ShowSlip(WheelIndex, &Hit, WheelRight, WheelForward * Wheel.Spin + WheelRight * SideVelocity, DeltaSeconds);
	}

	// The bottle pushes the whole car and not only its tyres, or they would just spin
	const float Blown = Nitrous->GetPush() * ThrottleNow * (1.f - FMath::Clamp(ForwardSpeed / (MaxSpeed * NitrousTopSpeed), 0.f, 1.f));
	if (Blown > 0.f && NumRearOnRoad > 0 && !bBurnout)
	{
		Chassis->AddForce(Forward * (NitrousAcceleration * Blown * MassKg));
	}

	// In a normal corner the car does not spin round: when the tail hangs out too far, it is turned back softly
	if (Driver && NumRearOnRoad > 0 && ForwardSpeed > 500.f)
	{
		const float TooFar = FMath::Sign(TailAngle) * FMath::Clamp((FMath::Abs(TailAngle) - CatchAngle) / 12.f, 0.f, 1.5f);
		const float YawRate = FVector::DotProduct(Chassis->GetPhysicsAngularVelocityInRadians(), Up);
		// Only while it still turns further out, and not against him when it already comes back
		const float Swing = TooFar != 0.f && YawRate * TailAngle < 0.f ? YawRate : 0.f;
		const float TurnBack = (7.f * TooFar - 4.f * Swing * FMath::Abs(TooFar)) * CatchStrength * (1.f - Drifting) * NumRearOnRoad / 2.f;
		Chassis->AddTorqueInRadians(Up * TurnBack, NAME_None, /*bAccelChange*/ true);
	}

	// ---- What the tyres sound like ----
	float Sliding = 0.f;
	float Roaring = 0.f;
	float Flattest = 0.f;
	for (const FCarWheel& Wheel : Wheels)
	{
		const float Spinning = FMath::Clamp(Wheel.Spin / 700.f, 0.f, 1.f);
		Flattest = FMath::Max(Flattest, Wheel.Flat);
		if (!Wheel.bRubberGone && Wheel.Slip > 0.05f)
		{
			Sliding = FMath::Max(Sliding, Wheel.Slip * (1.f - 0.6f * Spinning));
			Roaring = FMath::Max(Roaring, Spinning);
		}
	}
	TyreSound->SetSlip(Sliding, Roaring, Flattest, ForwardSpeed);

	// ---- What the engine sounds like: it turns as fast as the rear wheels want in this gear ----
	const bool bReversing = BrakeNow > 0.01f && ForwardSpeed <= 50.f && !bBurnout;
	const float Pedal = bReversing ? BrakeNow : ThrottleNow;
	const float WheelKmh = (FMath::Abs(ForwardSpeed) + 0.6f * FMath::Max(Wheels[2].Spin, Wheels[3].Spin)) * 0.036f; // not all of it, or it would hang at the red line
	float Revs = WheelKmh / (ForwardSpeed < -50.f ? GearTop[0] : GearTop[Gear]);
	// Standing nearly still the clutch slips, and with both pedals down it roars
	Revs = FMath::Max(Revs, (bBurnout ? 0.78f + 0.04f * FMath::Sin(7.f * static_cast<float>(World->GetTimeSeconds())) : 0.26f) * Pedal);
	EngineSound->SetEngine(bEngineOn, Revs, ShiftTime > 0.f ? 0.1f : Pedal);

	NeededLift = FMath::Max(NeededLift, KeepBodyOffRoad(DeltaSeconds));

	// At once up, softly down again
	BodyLift = FMath::Max(FMath::Min(NeededLift, 24.f), FMath::FInterpTo(BodyLift, 0.f, DeltaSeconds, 7.f));
	const FVector Lift = BodyTransform.InverseTransformVectorNoScale(FVector(0.f, 0.f, BodyLift));
	BodyMesh->SetRelativeLocation(Lift);
	for (int32 Door = 0; Door < DoorMeshes.Num(); ++Door)
	{
		DoorMeshes[Door]->SetRelativeLocation(HasanCarShape::DoorHinges[Door] + Lift);
	}
	for (int32 WheelIndex = 0; WheelIndex < WheelHubs.Num(); ++WheelIndex)
	{
		const bool bFront = WheelIndex < 2;
		const float ParkedLength = -HasanCarShape::GroundHeight - WheelRadius + static_cast<float>(WheelMounts[WheelIndex].Z);
		// A steered wheel would touch the fender on its way up, so it also moves inwards
		const float Raised = FMath::Clamp((ParkedLength - WheelLength[WheelIndex] - 4.f) / 3.f, 0.f, 1.f);
		const float Tuck = bFront ? 3.f * Raised * FMath::Min(1.f, FMath::Abs(SteerDeg) / 15.f) : 0.f;
		const float Side = WheelMounts[WheelIndex].Y < 0.0 ? -1.f : 1.f;
		WheelHubs[WheelIndex]->SetRelativeLocationAndRotation(
			WheelMounts[WheelIndex] + Lift - FVector(0.f, Side * (WheelInset + Tuck), WheelLength[WheelIndex]),
			FRotator(0.f, bFront ? SteerDeg : 0.f, 0.f));
	}
	if (CanDrive())
	{
		Driver->SetActorRelativeLocation(FVector(SeatOffset.X, bRidesAlong ? -SeatOffset.Y : SeatOffset.Y, SeatOffset.Z) + Lift);
	}
}

float AHasanCar::KeepBodyOffRoad(float DeltaSeconds)
{
	// The physics box is higher and shorter than the car you see. So the bumpers, sills and roof corners
	// push back by themselves when they reach the road
	const FTransform& BodyTransform = Chassis->GetComponentTransform();
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanCarBody), /*bTraceComplex*/ false, this);
	if (Driver)
	{
		TraceParams.AddIgnoredActor(Driver);
	}

	ScrapeSpeed = 0.f;
	double Deepest = 0.0;
	for (const FVector& Corner : BodyCorners)
	{
		const FVector Point = BodyTransform.TransformPosition(Corner);
		if (Corner.Z > 0.0 && BodyTransform.GetUnitAxis(EAxis::Z).Z > 0.5)
		{
			continue; // the roof only matters when the car lies on its side or on its head
		}
		const FVector Inside = BodyTransform.TransformPosition(FVector(Corner.X * 0.85, Corner.Y * 0.8, 0.0));
		const FVector Velocity = Chassis->GetPhysicsLinearVelocityAtPoint(Point);
		const FVector Next = Velocity * DeltaSeconds; // where it will be in the picture we are about to draw
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Inside, Point + FVector(0.0, 0.0, FMath::Min(Next.Z, 0.0)), ECC_Visibility, TraceParams)
			|| Hit.Distance <= 0.f || Hit.ImpactNormal.Z < 0.5 || Cast<AHasanCar>(Hit.GetActor()))
		{
			continue; // only ground and ramps. Walls and other cars are the box's business
		}

		const FVector Normal = Hit.ImpactNormal;
		const double Depth = FVector::DotProduct(Hit.ImpactPoint - Point, Normal);
		const double Closing = -FVector::DotProduct(Velocity, Normal);
		Deepest = FMath::Max(Deepest, Depth + FMath::Max(0.0, Closing) * DeltaSeconds);
		if (Depth <= 0.0)
		{
			continue;
		}
		// As stiff as the frame rate allows without shaking
		const double Share = MassKg / 5.0;
		const double Stiffness = FMath::Min(450000.0, 0.35 * Share / (DeltaSeconds * DeltaSeconds));
		const double Damping = 0.45 * Share / FMath::Max(DeltaSeconds, 1.f / 90.f);
		const double Push = FMath::Max(0.0, Stiffness * Depth + Damping * Closing);

		if (Corner.Z > 0.0 && Closing > 200.0)
		{
			Damage->Crash(Corner, BodyTransform.InverseTransformVectorNoScale(Normal), 25.f, static_cast<float>(Closing));
		}

		// Scraping over the road slows the car a little
		const FVector Slide = Velocity + Normal * Closing;
		const FVector Drag = Slide.GetSafeNormal() * -FMath::Min(Push * 0.25, Share * Slide.Size() / DeltaSeconds * 0.3);
		Chassis->AddForceAtLocation(Normal * Push + Drag, Point);

		const float Rub = static_cast<float>(Slide.Size() + FMath::Max(0.0, Closing));
		if (Rub > ScrapeSpeed)
		{
			ScrapeSpeed = Rub;
			ScrapePoint = Hit.ImpactPoint;
		}
	}
	return static_cast<float>(Deepest);
}

// ---------------------------------------------------------------------------------------------
// Crashes
// ---------------------------------------------------------------------------------------------

namespace
{
	/** The part of a flat shape that sticks out furthest in one direction, as a range along the other. */
	struct FOutline
	{
		double Most = -UE_BIG_NUMBER;
		double Low = UE_BIG_NUMBER;
		double High = -UE_BIG_NUMBER;
	};

	FOutline FindOutline(const UBoxComponent* Box, const FTransform& ToSpace, const FVector& Direction, const FVector& Across)
	{
		const FVector Extent = Box->GetScaledBoxExtent();
		const FTransform& BoxTransform = Box->GetComponentTransform();
		FVector Corners[8];
		FOutline Outline;
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const FVector Corner((Index & 1) ? Extent.X : -Extent.X, (Index & 2) ? Extent.Y : -Extent.Y, (Index & 4) ? Extent.Z : -Extent.Z);
			Corners[Index] = ToSpace.InverseTransformPosition(BoxTransform.TransformPosition(Corner));
			Outline.Most = FMath::Max(Outline.Most, FVector::DotProduct(Corners[Index], Direction));
		}
		for (const FVector& Corner : Corners)
		{
			if (FVector::DotProduct(Corner, Direction) > Outline.Most - 14.0)
			{
				Outline.Low = FMath::Min(Outline.Low, FVector::DotProduct(Corner, Across));
				Outline.High = FMath::Max(Outline.High, FVector::DotProduct(Corner, Across));
			}
		}
		return Outline;
	}
}

void AHasanCar::OnChassisHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// Physics calls this while it is still busy, so only remember it. HandleCrashes does the rest
	const UBoxComponent* Box = Cast<UBoxComponent>(OtherComp);
	if (!Box || NewHits.Num() >= 6)
	{
		return; // everything hard in our world is a box
	}
	for (const FCarHit& Known : NewHits)
	{
		if (Known.Other == Box)
		{
			return;
		}
	}
	FCarHit& New = NewHits.AddDefaulted_GetRef();
	New.Other = Box;
	New.Point = Hit.ImpactPoint;
	New.Normal = Hit.ImpactNormal;
}

void AHasanCar::HandleCrashes(float DeltaSeconds)
{
	const FTransform& Car = Chassis->GetComponentTransform();
	const FVector Velocity = Chassis->IsSimulatingPhysics() ? Chassis->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	const float Now = GetWorld()->GetTimeSeconds();

	float HardestKnock = 0.f;
	for (const FCarHit& NewHit : NewHits)
	{
		const UBoxComponent* Other = NewHit.Other.Get();
		if (!Other)
		{
			continue;
		}
		// The way our metal is pushed: away from the other thing, into our car
		FVector Normal = NewHit.Normal;
		if (FVector::DotProduct(Normal, Car.GetLocation() - NewHit.Point) < 0.0)
		{
			Normal = -Normal;
		}
		const FVector Local = Car.InverseTransformVectorNoScale(Normal);
		const float SpeedLost = static_cast<float>(FMath::Abs(FVector::DotProduct(Velocity - VelocityBefore, Normal)));
		const double Sliding = (Velocity - Normal * FVector::DotProduct(Velocity, Normal)).Size();

		if (FMath::Abs(Normal.Z) > 0.6 || FMath::Abs(Local.Z) > 0.75)
		{
			// The road. Dents in the roof come from KeepBodyOffRoad
			if (Sliding > 350.0 && Now > NextSparkTime)
			{
				NextSparkTime = Now + 0.05f;
				if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
				{
					Effects->AddSparks(NewHit.Point, Normal, Velocity, 5);
				}
			}
			continue;
		}

		// The belt helps, up to a point
		HardestKnock = FMath::Max(HardestKnock, SpeedLost);

		// ---- Where exactly? Physics only tells one point, so compare the outlines of both boxes ----
		const FVector Inwards = FVector(Local.X, Local.Y, 0.0).GetSafeNormal();
		const FVector Across(-Inwards.Y, Inwards.X, 0.0);
		const FOutline Mine = FindOutline(Chassis, Car, -Inwards, Across);
		const FOutline Theirs = FindOutline(Other, Car, Inwards, Across);
		const double Low = FMath::Max(Mine.Low, Theirs.Low);
		const double High = FMath::Min(Mine.High, Theirs.High);
		const double Middle = (Low + High) * 0.5;
		const float HalfWidth = static_cast<float>(FMath::Max(0.0, (High - Low) * 0.5));
		// The body you see is a bit longer and wider than the physics box
		const double Skin = FMath::Lerp(2.0, 10.0, FMath::Abs(Inwards.X));
		const FVector Point = Inwards * (-Mine.Most - Skin) + Across * Middle + FVector(0.0, 0.0, -14.0);

		Drifting = 1.f; // after a crash it may turn as it likes, nothing catches it
		const float Dent = Damage->Crash(Point, Inwards, HalfWidth, SpeedLost);
		ACrashEffects* Effects = Dent > 0.f || Sliding > 350.0 ? ACrashEffects::Get(GetWorld()) : nullptr;
		if (!Effects)
		{
			continue;
		}
		if (Dent > 0.f)
		{
			// Something flies from every part of the crumpled edge
			const FVector Away = (Normal * 0.45 + FVector(0.0, 0.0, 0.5));
			const int32 Spots = HalfWidth > 35.f ? 3 : 1;
			for (int32 Spot = 0; Spot < Spots; ++Spot)
			{
				const double Offset = Spots == 1 ? 0.0 : (Spot - 1) * HalfWidth * 0.75;
				const FVector Place = Car.TransformPosition(Point + Across * Offset);
				Effects->AddSparks(Place, Away, VelocityBefore * 0.4, FMath::RoundToInt32((16.f + Dent * 2.2f) / Spots));
				if (Dent > 4.f)
				{
					const bool bPlastic = Spot != 1 && FMath::Abs(Inwards.X) > 0.7;
					Effects->AddChips(Place, Away, VelocityBefore * 0.4, bPlastic ? FLinearColor(0.02f, 0.02f, 0.023f) : BodyColor, FMath::RoundToInt32(4.f + Dent * 0.35f), 2.2f + Dent * 0.05f);
				}
			}
		}
		else if (Now > NextSparkTime)
		{
			// Scraping along a wall
			NextSparkTime = Now + 0.05f;
			Effects->AddSparks(Car.TransformPosition(Point), Normal, Velocity, 5);
			if (Now > NextScrapeTime)
			{
				NextScrapeTime = Now + 0.2f;
				Damage->Scrape(Point, Inwards, HalfWidth);
			}
		}
	}
	NewHits.Reset();
	KnockToTell = FMath::Max(KnockToTell, HardestKnock);
	if (HardestKnock > 120.f && Driver && CanDrive())
	{
		AHasanCharacter::Rumble(GetWorld(), 0.15f + HardestKnock / 1600.f, 0.15f + FMath::Min(0.35f, HardestKnock / 4000.f));
	}
	if (HardestKnock > 260.f && !Driver && !bTrafficDriver && !bRollingOn)
	{
		Electrics->StartAlarm();
	}
	if (Driver && CanDrive())
	{
		// Straight into something, and nothing holds him
		const double Ahead = FVector::DotProduct(VelocityBefore, Car.GetUnitAxis(EAxis::X));
		const double AheadLost = Ahead - FVector::DotProduct(Velocity, Car.GetUnitAxis(EAxis::X));
		if (!bRidesAlong && !(bBelt && bHasansCar) && Ahead > 0.0 && AheadLost > WindscreenKmh / 0.036f && HardestKnock > 1200.f && Car.GetUnitAxis(EAxis::Z).Z > 0.5)
		{
			ThrownOut = VelocityBefore;
		}
		Driver->Health->Hurt((HardestKnock - (bBelt ? 1500.f : 1000.f)) / 55.f);
	}

	// ---- Bumper or sill on the road after a jump ----
	if (ScrapeSpeed > 450.f && Now > NextSparkTime)
	{
		NextSparkTime = Now + 0.04f;
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddSparks(ScrapePoint, FVector(0.0, 0.0, 1.0), Velocity, 7);
		}
	}

	// ---- A badly hurt engine smokes ----
	const float Smoke = Damage->GetEngineSmoke();
	SmokeTime -= DeltaSeconds;
	if (Smoke > 0.f && SmokeTime <= 0.f)
	{
		SmokeTime = FMath::Lerp(0.22f, 0.1f, Smoke);
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddSmoke(Car.TransformPosition(FVector(150.0, FMath::FRandRange(-35.0, 35.0), 20.0)), Velocity, Smoke);
		}
	}
	VelocityBefore = Velocity;
}

// ---------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------

void AHasanCar::EnsureDefaultInput()
{
	if (bBuiltDefaultInput || CarMappingContext)
	{
		return;
	}
	bBuiltDefaultInput = true;

	auto MakeAction = [this](TObjectPtr<UInputAction>& Slot, const TCHAR* ActionName, EInputActionValueType Type)
	{
		if (!Slot)
		{
			UInputAction* Action = NewObject<UInputAction>(this, ActionName);
			Action->ValueType = Type;
			Slot = Action;
		}
	};

	MakeAction(ThrottleAction, TEXT("IA_Throttle_Code"), EInputActionValueType::Axis1D);
	MakeAction(BrakeAction, TEXT("IA_Brake_Code"), EInputActionValueType::Axis1D);
	MakeAction(SteeringAction, TEXT("IA_Steering_Code"), EInputActionValueType::Axis1D);
	MakeAction(HandbrakeAction, TEXT("IA_Handbrake_Code"), EInputActionValueType::Boolean);
	MakeAction(LookAction, TEXT("IA_CarLook_Code"), EInputActionValueType::Axis2D);
	MakeAction(LookStickAction, TEXT("IA_CarLookStick_Code"), EInputActionValueType::Axis2D);
	MakeAction(ExitAction, TEXT("IA_ExitCar_Code"), EInputActionValueType::Boolean);
	MakeAction(CameraAction, TEXT("IA_CarCamera_Code"), EInputActionValueType::Boolean);
	MakeAction(SetOffAction, TEXT("IA_CarSetOff_Code"), EInputActionValueType::Boolean);
	MakeAction(CarAimAction, TEXT("IA_CarAim_Code"), EInputActionValueType::Boolean);
	MakeAction(CarFireAction, TEXT("IA_CarFire_Code"), EInputActionValueType::Boolean);
	MakeAction(CarShootAction, TEXT("IA_CarShoot_Code"), EInputActionValueType::Boolean);
	MakeAction(HornAction, TEXT("IA_CarHorn_Code"), EInputActionValueType::Boolean);
	MakeAction(LightsAction, TEXT("IA_CarLights_Code"), EInputActionValueType::Boolean);
	MakeAction(BeltAction, TEXT("IA_CarBelt_Code"), EInputActionValueType::Boolean);
	MakeAction(InstinctAction, TEXT("IA_CarInstinct_Code"), EInputActionValueType::Boolean);
	MakeAction(NitrousAction, TEXT("IA_CarNitrous_Code"), EInputActionValueType::Boolean);
	MakeAction(NextStationAction, TEXT("IA_CarNextStation_Code"), EInputActionValueType::Boolean);
	MakeAction(LastStationAction, TEXT("IA_CarLastStation_Code"), EInputActionValueType::Boolean);
	MakeAction(NextSongAction, TEXT("IA_CarNextSong_Code"), EInputActionValueType::Boolean);

	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_Car_Code"));

	// Gas: W / Up arrow / right trigger
	Context->MapKey(ThrottleAction, EKeys::W);
	Context->MapKey(ThrottleAction, EKeys::Up);
	Context->MapKey(ThrottleAction, EKeys::Gamepad_RightTriggerAxis);

	// Brake and reverse: S / Down arrow / left trigger
	Context->MapKey(BrakeAction, EKeys::S);
	Context->MapKey(BrakeAction, EKeys::Down);
	Context->MapKey(BrakeAction, EKeys::Gamepad_LeftTriggerAxis);

	// Steering: A and D / arrows / left stick
	Context->MapKey(SteeringAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(Context));
	Context->MapKey(SteeringAction, EKeys::Left).Modifiers.Add(NewObject<UInputModifierNegate>(Context));
	Context->MapKey(SteeringAction, EKeys::D);
	Context->MapKey(SteeringAction, EKeys::Right);
	Context->MapKey(SteeringAction, EKeys::Gamepad_LeftX).Modifiers.Add(NewObject<UInputModifierDeadZone>(Context));

	// Handbrake: Space / RB (Xbox) / R1 (PlayStation), like in GTA
	Context->MapKey(HandbrakeAction, EKeys::SpaceBar);
	Context->MapKey(HandbrakeAction, EKeys::Gamepad_RightShoulder);

	// Look around: mouse / right stick
	Context->MapKey(LookAction, EKeys::Mouse2D);
	Context->MapKey(LookStickAction, EKeys::Gamepad_Right2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(Context));

	// Get out: F / Y (Xbox) / Triangle (PlayStation), same key as getting in
	Context->MapKey(ExitAction, EKeys::F);
	Context->MapKey(ExitAction, EKeys::Gamepad_FaceButton_Top);

	// Camera distance: V / View button (Xbox) / Share (PlayStation), like in GTA
	Context->MapKey(CameraAction, EKeys::V);
	Context->MapKey(CameraAction, EKeys::Gamepad_Special_Left);
	Context->MapKey(SetOffAction, EKeys::G);
	Context->MapKey(SetOffAction, EKeys::Gamepad_DPad_Down);

	// Out of the window: right mouse button aims, left one shoots, LB / L1 does both, like in GTA
	Context->MapKey(CarAimAction, EKeys::RightMouseButton);
	Context->MapKey(CarFireAction, EKeys::LeftMouseButton);
	Context->MapKey(CarShootAction, EKeys::Gamepad_LeftShoulder);

	// Horn: H / left stick pressed, lights: L / right stick pressed, seatbelt: B / B (Xbox) / Circle
	Context->MapKey(HornAction, EKeys::H);
	Context->MapKey(HornAction, EKeys::Gamepad_LeftThumbstick);
	Context->MapKey(LightsAction, EKeys::L);
	Context->MapKey(LightsAction, EKeys::Gamepad_RightThumbstick);
	Context->MapKey(InstinctAction, EKeys::X);
	Context->MapKey(InstinctAction, EKeys::Gamepad_FaceButton_Bottom);
	Context->MapKey(NitrousAction, EKeys::LeftShift);
	Context->MapKey(BeltAction, EKeys::B);
	Context->MapKey(BeltAction, EKeys::Gamepad_FaceButton_Right);

	// Radio: E and Q / D-pad right and left for the station, R / D-pad up for another song
	Context->MapKey(NextStationAction, EKeys::E);
	Context->MapKey(NextStationAction, EKeys::Gamepad_DPad_Right);
	Context->MapKey(LastStationAction, EKeys::Q);
	Context->MapKey(LastStationAction, EKeys::Gamepad_DPad_Left);
	Context->MapKey(NextSongAction, EKeys::R);
	Context->MapKey(NextSongAction, EKeys::Gamepad_DPad_Up);

	CarMappingContext = Context;
}

void AHasanCar::ApplyMappingContext()
{
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC || !PC->GetLocalPlayer())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		// Only the driving layout is active while in the car
		Subsystem->ClearAllMappings();
		if (CarMappingContext)
		{
			Subsystem->AddMappingContext(CarMappingContext, 0);
		}
	}
}

void AHasanCar::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// Remember when we got control, so the F press that got us in doesn't also get us out
	if (GetWorld())
	{
		ControlChangedTime = GetWorld()->GetTimeSeconds();
	}

	EnsureDefaultInput();
	ApplyMappingContext();
}

void AHasanCar::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	EnsureDefaultInput();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}

	// Triggered = while held, Completed = released (sends 0 so the car stops accelerating or steering)
	if (ThrottleAction)
	{
		Input->BindAction(ThrottleAction, ETriggerEvent::Triggered, this, &AHasanCar::Throttle);
		Input->BindAction(ThrottleAction, ETriggerEvent::Completed, this, &AHasanCar::Throttle);
	}
	if (BrakeAction)
	{
		Input->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &AHasanCar::Brake);
		Input->BindAction(BrakeAction, ETriggerEvent::Completed, this, &AHasanCar::Brake);
	}
	if (SteeringAction)
	{
		Input->BindAction(SteeringAction, ETriggerEvent::Triggered, this, &AHasanCar::Steer);
		Input->BindAction(SteeringAction, ETriggerEvent::Completed, this, &AHasanCar::Steer);
	}
	if (HandbrakeAction)
	{
		Input->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &AHasanCar::HandbrakeOn);
		Input->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &AHasanCar::HandbrakeOff);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHasanCar::LookMouse);
	}
	if (LookStickAction)
	{
		Input->BindAction(LookStickAction, ETriggerEvent::Triggered, this, &AHasanCar::LookStick);
	}
	if (ExitAction)
	{
		Input->BindAction(ExitAction, ETriggerEvent::Started, this, &AHasanCar::ExitCar);
	}
	if (SetOffAction)
	{
		Input->BindAction(SetOffAction, ETriggerEvent::Started, this, &AHasanCar::SetOffBombs);
	}
	if (CameraAction)
	{
		Input->BindAction(CameraAction, ETriggerEvent::Started, this, &AHasanCar::ChangeCamera);
	}
	if (CarAimAction)
	{
		Input->BindAction(CarAimAction, ETriggerEvent::Started, this, &AHasanCar::AimOn);
		Input->BindAction(CarAimAction, ETriggerEvent::Completed, this, &AHasanCar::AimOff);
	}
	if (CarFireAction)
	{
		Input->BindAction(CarFireAction, ETriggerEvent::Started, this, &AHasanCar::FireOn);
		Input->BindAction(CarFireAction, ETriggerEvent::Completed, this, &AHasanCar::FireOff);
	}
	if (CarShootAction)
	{
		Input->BindAction(CarShootAction, ETriggerEvent::Started, this, &AHasanCar::ShootOn);
		Input->BindAction(CarShootAction, ETriggerEvent::Completed, this, &AHasanCar::ShootOff);
	}
	if (HornAction)
	{
		Input->BindAction(HornAction, ETriggerEvent::Started, this, &AHasanCar::HornOn);
		Input->BindAction(HornAction, ETriggerEvent::Completed, this, &AHasanCar::HornOff);
	}
	if (LightsAction)
	{
		Input->BindAction(LightsAction, ETriggerEvent::Started, this, &AHasanCar::NextLights);
	}
	if (InstinctAction)
	{
		Input->BindAction(InstinctAction, ETriggerEvent::Started, this, &AHasanCar::UseInstinct);
		Input->BindAction(InstinctAction, ETriggerEvent::Completed, this, &AHasanCar::ReleaseInstinct);
	}
	if (NitrousAction)
	{
		Input->BindAction(NitrousAction, ETriggerEvent::Started, this, &AHasanCar::NitrousOn);
		Input->BindAction(NitrousAction, ETriggerEvent::Completed, this, &AHasanCar::NitrousOff);
	}
	if (BeltAction)
	{
		Input->BindAction(BeltAction, ETriggerEvent::Started, this, &AHasanCar::SwitchBelt);
	}
	if (NextStationAction)
	{
		Input->BindAction(NextStationAction, ETriggerEvent::Started, this, &AHasanCar::NextStation);
	}
	if (LastStationAction)
	{
		Input->BindAction(LastStationAction, ETriggerEvent::Started, this, &AHasanCar::LastStation);
	}
	if (NextSongAction)
	{
		Input->BindAction(NextSongAction, ETriggerEvent::Started, this, &AHasanCar::NextSong);
	}
}

void AHasanCar::NextStation()
{
	if (Driver && !IsHeld())
	{
		Driver->Radio->ChangeStation(1);
	}
}

void AHasanCar::LastStation()
{
	if (Driver && !IsHeld())
	{
		Driver->Radio->ChangeStation(-1);
	}
}

void AHasanCar::NextSong()
{
	if (Driver && !IsHeld())
	{
		Driver->Radio->SkipSong();
	}
}

void AHasanCar::SetGun(bool bAim, bool bFire)
{
	bCarAim = bAim && CanDrive() && !IsHeld();
	bCarFire = bFire && CanDrive() && !IsHeld();
	if (Driver)
	{
		Driver->Weapons->SetCarAim(bCarAim, bCarFire);
	}
}

void AHasanCar::HornOn()
{
	Electrics->SetHorn(CanDrive() && !bRidesAlong);
}

void AHasanCar::HornOff()
{
	Electrics->SetHorn(false);
}

void AHasanCar::NextLights()
{
	if (CanDrive() && !IsHeld() && !bRidesAlong)
	{
		Electrics->NextHeadlights();
	}
}

void AHasanCar::UseInstinct()
{
	if (!CanDrive() || IsHeld())
	{
		return;
	}
	if (Nitrous->IsFitted() && !bRidesAlong)
	{
		// Short: the instinct. Held down: the bottle. It turns out in a moment
		InstinctHeld = 0.f;
		return;
	}
	Driver->UseInstinct();
}

void AHasanCar::ReleaseInstinct()
{
	const bool bShort = InstinctHeld >= 0.f && InstinctHeld < NitrousHoldTime;
	InstinctHeld = -1.f;
	if (bShort && CanDrive() && !IsHeld())
	{
		Driver->UseInstinct();
	}
}

void AHasanCar::NitrousOn()
{
	bNitrousKey = true;
}

void AHasanCar::NitrousOff()
{
	bNitrousKey = false;
}

void AHasanCar::UpdateNitrous(float DeltaSeconds)
{
	if (bTrafficDriver)
	{
		// Whoever drives has the button
		Nitrous->Update(DeltaSeconds, !IsWrecked() && ThrottleInput > 0.05f && GetSpeedKmh() > -3.f);
		return;
	}
	const bool bHis = Driver && CanDrive() && !IsHeld();
	if (!bHis || !GetController())
	{
		InstinctHeld = -1.f;
		bNitrousKey = false;
	}
	if (InstinctHeld >= 0.f)
	{
		// His own seconds: the slow motion does not make him slower
		InstinctHeld += DeltaSeconds / FMath::Max(0.01f, GetActorTimeDilation());
	}
	Nitrous->Press(bHis && (bNitrousKey || InstinctHeld >= NitrousHoldTime));
	Nitrous->Update(DeltaSeconds, bHis && !IsWrecked() && ThrottleInput > 0.05f && GetSpeedKmh() > -3.f);
}

void AHasanCar::SwitchBelt()
{
	if (!CanDrive() || IsHeld() || bRidesAlong)
	{
		return;
	}
	if (!bHasansCar)
	{
		Driver->Weapons->Say(TEXT("The belt in this one is cut off"));
		return;
	}
	bBelt = !bBelt;
	Driver->Weapons->Say(bBelt ? TEXT("Seatbelt on") : TEXT("Seatbelt off"));
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.35f);
}

void AHasanCar::Throttle(const FInputActionValue& Value)
{
	const float Pedal = FMath::Clamp(Value.Get<float>(), 0.f, 1.f);
	if (bRidesAlong)
	{
		// He presses his own foot down, and says something
		RideAsk = Pedal > 0.6f && CanDrive() && !IsHeld() && RideAsk == ERideAsk::None ? ERideAsk::Faster : RideAsk;
		return;
	}
	ThrottleInput = Pedal;
}

void AHasanCar::Brake(const FInputActionValue& Value)
{
	BrakeInput = bRidesAlong ? BrakeInput : FMath::Clamp(Value.Get<float>(), 0.f, 1.f);
}

void AHasanCar::Steer(const FInputActionValue& Value)
{
	SteerInput = bRidesAlong ? SteerInput : FMath::Clamp(Value.Get<float>(), -1.f, 1.f);
}

void AHasanCar::LookMouse(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (Driver)
	{
		Driver->AimHelp.NoteMouse();
	}
	TurnCamera(static_cast<float>(Axis.X) * 2.5f, static_cast<float>(Axis.Y) * 2.5f);
}

void AHasanCar::LookStick(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const float DegreesNow = CameraStickSpeed * (Driver ? Driver->AimHelp.GetStickSpeed() : 1.f) * GetWorld()->GetDeltaSeconds();
	if (Driver)
	{
		Driver->AimHelp.NoteStick(Axis);
	}
	TurnCamera(static_cast<float>(Axis.X) * DegreesNow, static_cast<float>(Axis.Y) * DegreesNow);
}

void AHasanCar::TurnCamera(float YawDegrees, float PitchDegrees)
{
	// The look into the curve becomes part of the player's own view, so nothing jumps
	CameraYaw = FMath::Fmod(CameraYaw + CurveLook + YawDegrees, 360.f);
	CurveLook = 0.f;
	CurveLookSpeed = 0.f;
	CameraPitch = FMath::Clamp(CameraPitch + PitchDegrees, -35.f, 12.f);
	LastLookTime = GetWorld()->GetTimeSeconds();
}

void AHasanCar::SetOffBombs()
{
	if (Driver && Driver->Weapons)
	{
		Driver->Weapons->SetOffBombs();
	}
}

void AHasanCar::ChangeCamera()
{
	UAutoPlayerSettings::Get()->NextCameraInCar();
}

void AHasanCar::UpdateCamera(float DeltaSeconds)
{
	const FCameraDistance& Distance = UAutoPlayerSettings::Get()->GetCameraInCar();
	CarArmLength = FMath::FInterpTo(CarArmLength, Distance.ArmLength, DeltaSeconds, 8.f);
	CarCameraRise = FMath::FInterpTo(CarCameraRise, Distance.Rise, DeltaSeconds, 8.f);

	// Nobody touches the camera and the car is moving: swing back behind it
	const bool bLookingAround = GetWorld()->GetTimeSeconds() - LastLookTime < 1.5f || (Driver && Driver->Weapons->IsShootingFromCar());
	if (!bLookingAround && FMath::Abs(GetSpeedKmh()) > 8.f)
	{
		// The short way round
		if (CameraYaw > 180.f)
		{
			CameraYaw -= 360.f;
		}
		else if (CameraYaw < -180.f)
		{
			CameraYaw += 360.f;
		}
		CameraYaw = FMath::FInterpTo(CameraYaw, 0.f, DeltaSeconds, 3.f);
		CameraPitch = FMath::FInterpTo(CameraPitch, 0.f, DeltaSeconds, 3.f);
	}

	if (Driver && Driver->Weapons->IsShootingFromCar())
	{
		const FRotator View = (GetActorQuat() * FRotator(CarCameraPitch + CameraPitch, CameraYaw + CurveLook, 0.f).Quaternion()).Rotator();
		const FRotator Turn = Driver->AimHelp.Update(GetWorld(), ChaseCamera->GetComponentLocation(), View, this, DeltaSeconds);
		CameraYaw += static_cast<float>(Turn.Yaw);
		CameraPitch = FMath::Clamp(CameraPitch + static_cast<float>(Turn.Pitch), -35.f, 12.f);
	}
	else if (Driver)
	{
		Driver->AimHelp.Stop();
	}

	// ---- Look into the curve: steering left swings the camera out to the right, so you see where the road goes ----
	// It follows a mix of the wheel and how fast the car really turns, so it also fits a drift. Two soft steps
	// (a spring without overshoot) keep quick steering from shaking the picture
	const float ForwardKmh = GetSpeedKmh();
	float WantedLook = 0.f;
	if (CanDrive() && !bLookingAround && ForwardKmh > 0.f)
	{
		const float TurnRate = static_cast<float>(FMath::RadiansToDegrees(Chassis->GetPhysicsAngularVelocityInRadians().Z));
		const float Curve = FMath::Clamp(0.6f * SteerInput + 0.4f * TurnRate / 45.f, -1.f, 1.f);
		// The camera swings round late, which shows the outside of the curve: make up for that too
		const float Late = 0.8f * TurnRate / CarCameraSwing;
		// Drifting: the nose already points into the curve and he slides past it, so no extra look is needed
		const FVector Velocity = Chassis->GetPhysicsLinearVelocity();
		const float Slip = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(FVector::DotProduct(Velocity, GetActorRightVector())), FVector::DotProduct(Velocity, GetActorForwardVector()))));
		const float Gripping = 1.f - Ease((Slip - 10.f) / 20.f);
		WantedLook = FMath::Clamp(CurveLookAngle * Curve + Late, -1.7f * CurveLookAngle, 1.7f * CurveLookAngle) * Ease((ForwardKmh - 8.f) / 35.f) * Gripping;
	}
	constexpr float LookStiffness = 5.f;
	const float LookStep = FMath::Min(DeltaSeconds, 1.f / 30.f);
	CurveLookSpeed += ((WantedLook - CurveLook) * LookStiffness * LookStiffness - CurveLookSpeed * 2.f * LookStiffness) * LookStep;
	CurveLook += CurveLookSpeed * LookStep;

	// ---- Getting in and out: one camera glides from Hasan's view to the car's view and back ----
	// 0 = exactly what Hasan's own camera shows, 1 = the chase camera
	CameraBlend = FMath::Clamp(CameraBlend + (bCameraToCar ? DeltaSeconds : -DeltaSeconds) / CameraGlideTime, 0.f, 1.f);
	const float ToCar = Driver ? Ease(CameraBlend) : 1.f;

	FVector Pivot = FVector::ZeroVector;
	float Length = CarArmLength;
	FVector Offset(0.0, 0.0, CarCameraRise);
	float Pitch = CarCameraPitch + CameraPitch;
	// Fast driving opens the view a little and blurs the road rushing by: that is what speed feels like
	const float SpeedKmh = FMath::Abs(GetSpeedKmh());
	float Fov = CarFieldOfView + 12.f * FMath::Clamp(SpeedKmh / 150.f, 0.f, 1.f);
	ChaseCamera->PostProcessSettings.MotionBlurAmount = SpeedBlur * FMath::Clamp((SpeedKmh - 25.f) / 95.f, 0.f, 1.f);
	// The bottle: the road opens up, and the edges of the picture smear and tear into colours
	const float Blown = Nitrous->GetPush();
	if (Blown > 0.f || ChaseCamera->PostProcessSettings.bOverride_SceneFringeIntensity)
	{
		Fov += 13.f * Ease(Blown);
		ChaseCamera->PostProcessSettings.MotionBlurAmount += 0.4f * Blown;
		ChaseCamera->PostProcessSettings.bOverride_SceneFringeIntensity = Blown > 0.f;
		ChaseCamera->PostProcessSettings.SceneFringeIntensity = 4.f * Blown;
	}
	if (ToCar < 1.f)
	{
		// Hasan's own camera always trails a little behind him. Carry on exactly there, or the picture jumps
		const FVector Hasan = Driver->GetActorLocation();
		HasanCameraPivot = bHasHasanPivot ? FMath::VInterpTo(HasanCameraPivot, Hasan, DeltaSeconds, Driver->CameraBoom->CameraLagSpeed) : Hasan;
		bHasHasanPivot = true;
		const FVector HasanPivot = GetActorTransform().InverseTransformPosition(HasanCameraPivot);
		Pivot = FMath::Lerp(HasanPivot, Pivot, ToCar);
		Length = FMath::Lerp(Driver->CameraBoom->TargetArmLength, Length, ToCar);
		Offset = FMath::Lerp(Driver->CameraBoom->SocketOffset, Offset, ToCar);
		Pitch = FMath::Lerp(HasanViewPitch, Pitch, ToCar);
		Fov = FMath::Lerp(Driver->FollowCamera->FieldOfView, Fov, ToCar);
	}
	else
	{
		bHasHasanPivot = false;
	}
	if (Driver && (Driver->Drunk->GetLevel() > 0.01f || ChaseCamera->GetRelativeRotation().Roll != 0.0))
	{
		const bool bSways = Driver->Drunk->GetLevel() > 0.01f;
		ChaseCamera->SetRelativeRotation(bSways ? Driver->Drunk->GetSway(0.75f) : FRotator::ZeroRotator);
		ChaseCamera->PostProcessSettings.bOverride_SceneFringeIntensity = bSways || Blown > 0.f;
		ChaseCamera->PostProcessSettings.SceneFringeIntensity = FMath::Max(4.f * Blown, Driver->Drunk->GetFringe());
	}
	ChaseArm->SetRelativeLocation(Pivot);
	ChaseArm->SetRelativeRotation(FRotator(Pitch, CameraYaw + CurveLook, 0.f));
	ChaseArm->TargetArmLength = Length;
	ChaseArm->SocketOffset = Offset;
	ChaseCamera->SetFieldOfView(Fov);

	// The chase camera trails behind the car a bit, but not while it takes over from Hasan. Dividing makes it
	// start stiff at every frame rate: with a fixed speed the first pictures showed the direction the arm had before
	const float Trailing = FMath::Pow(ToCar, 1.5f);
	ChaseArm->bEnableCameraLag = Trailing > 0.001f;
	ChaseArm->bEnableCameraRotationLag = Trailing > 0.001f;
	ChaseArm->CameraLagSpeed = 7.f / FMath::Max(Trailing, 0.001f);
	ChaseArm->CameraRotationLagSpeed = CarCameraSwing / FMath::Max(Trailing, 0.001f);
}

void AHasanCar::SetBodyColor(const FLinearColor& NewColor)
{
	BodyColor = NewColor;
	AutoModels::PaintBodywork(BodyMesh, AutoModels::CarBody(), BodyColor);
	AutoModels::PaintBodywork(BonnetMesh, AutoModels::CarBonnet(), BodyColor);
	AutoModels::PaintBodywork(HatchMesh, AutoModels::CarHatch(), BodyColor);
	for (int32 Door = 0; Door < DoorMeshes.Num(); ++Door)
	{
		AutoModels::PaintBodywork(DoorMeshes[Door], AutoModels::CarDoor(Door), BodyColor);
	}
}

void AHasanCar::MakeOrdinary(const FLinearColor& NewColor)
{
	SetBodyColor(NewColor);
	constexpr uint32 GreyWing = 0x77797c, Stripes = 0xecebe6, SpoilerLegs = 0x24252a;   // see Tools/Blender/car.py
	const auto Repaint = [&NewColor](UProceduralMeshComponent* Part, const FAutoModel& Model, uint32 Which)
	{
		for (int32 Section = 0; Part && Section < Model.NumSections; ++Section)
		{
			if (Model.Sections[Section].Color == Which)
			{
				Part->SetMaterial(Section, AutoMaterials::CarPaint(Part, NewColor));
			}
		}
	};
	Repaint(BodyMesh, AutoModels::CarBody(), GreyWing);
	Repaint(BonnetMesh, AutoModels::CarBonnet(), Stripes);
	const FAutoModel& Hatch = AutoModels::CarHatch();
	for (int32 Section = 0; Section < Hatch.NumSections; ++Section)
	{
		if (Section == Hatch.PaintSection || Hatch.Sections[Section].Color == SpoilerLegs)
		{
			HatchMesh->SetMeshSectionVisible(Section, false);
		}
	}
}

const TCHAR* AHasanCar::GetPaintName() const
{
	const float High = FMath::Max3(BodyColor.R, BodyColor.G, BodyColor.B);
	const float Low = FMath::Min3(BodyColor.R, BodyColor.G, BodyColor.B);
	if (High < 0.05f)
	{
		return TEXT("black");
	}
	const float Range = High - Low;
	if (Range < 0.35f * High)
	{
		return High > 0.6f ? TEXT("white") : High > 0.13f ? TEXT("silver") : TEXT("grey");
	}
	if (High == BodyColor.R)
	{
		// From red over orange to yellow the green grows
		const float Warm = (BodyColor.G - BodyColor.B) / Range;
		return Warm < 0.22f ? TEXT("red") : High < 0.3f ? TEXT("brown") : Warm < 0.5f ? TEXT("orange") : TEXT("yellow");
	}
	return High == BodyColor.G ? TEXT("green") : TEXT("blue");
}

void AHasanCar::Repair()
{
	if (bWrecked)
	{
		return;
	}
	TArray<UProceduralMeshComponent*> Meshes;
	GetVisibleMeshes(Meshes);
	for (UProceduralMeshComponent* Part : Meshes)
	{
		if (UBulletMarksComponent* Marks = UBulletMarksComponent::Find(Part))
		{
			Marks->DestroyComponent();
		}
		if (UPaintMarksComponent* Sprayed = UPaintMarksComponent::Find(Part))
		{
			Sprayed->DestroyComponent();
		}
	}
	for (UProceduralMeshComponent* Part : { BonnetMesh.Get(), BumperMeshes[0].Get(), BumperMeshes[1].Get() })
	{
		Part->SetVisibility(true, /*bPropagateToChildren*/ true);
		Part->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	BuildLook();
	for (int32 Wheel = 0; Wheel < 4; ++Wheel)
	{
		SetFlatTyre(Wheel, false);
	}
	bPlatesDone = false; // the bumpers are new, and he screws the plates on again
	BulletHurt = 0.f;
	BlastHurt = 0.f;
	BlowUpIn = -1.f;
	BurnTime = 0.f;
}

void AHasanCar::WritePlates()
{
	/** Letters and digits as lines on a field of 2 x 4: "x z x z" for each line */
	struct FSign
	{
		TCHAR Letter;
		const TCHAR* Lines;
	};
	static const FSign Signs[] = {
		{ TEXT('0'), TEXT("0004042424202000") }, { TEXT('1'), TEXT("03141410") }, { TEXT('2'), TEXT("0424242222020200") TEXT("0020") },
		{ TEXT('3'), TEXT("0424242020000222") }, { TEXT('4'), TEXT("040202222420") }, { TEXT('5'), TEXT("2404040202222220") TEXT("2000") },
		{ TEXT('6'), TEXT("2404040000202022") TEXT("2202") }, { TEXT('7'), TEXT("04242410") }, { TEXT('8'), TEXT("0004042424202000") TEXT("0222") },
		{ TEXT('9'), TEXT("2202020404242420") TEXT("2000") }, { TEXT('Z'), TEXT("042424000020") }, { TEXT('H'), TEXT("000420240222") },
		{ TEXT('G'), TEXT("2404040000202022") TEXT("2212") }, { TEXT('L'), TEXT("04000020") }, { TEXT('U'), TEXT("040000202024") },
		{ TEXT('A'), TEXT("0004042424200222") }, { TEXT('S'), TEXT("2404040202222220") TEXT("2000") }
	};
	const TCHAR* const Cantons[] = { TEXT("ZH"), TEXT("ZH"), TEXT("ZH"), TEXT("AG"), TEXT("ZG"), TEXT("LU"), TEXT("SG"), TEXT("SH") };
	if (Plate.IsEmpty())
	{
		Plate = FString::Printf(TEXT("%s %d"), PoliceKit ? TEXT("ZH") : Cantons[FMath::RandRange(0, UE_ARRAY_COUNT(Cantons) - 1)], PoliceKit ? 117000 + FMath::RandRange(1, 99) : FMath::RandRange(10200, 989900));
	}
	const FString& Text = Plate;

	for (int32 End = 0; End < 2; ++End)
	{
		// The name on it is a section of its own: the number goes to the same place
		const FAutoModel& Model = AutoModels::CarBumper(End);
		const int32 Section = Model.NumSections - 1;
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		AutoModels::ReadSection(Model, Section, Positions, Normals);
		const FBox Name(Positions);
		const FVector Middle = Name.GetCenter();
		const double Unit = Name.GetSize().Z / 4.0;
		const double Advance = 3.0 * Unit;
		const FVector Out(End == 0 ? 1.0 : -1.0, 0.0, 0.0);
		const FVector Right(0.0, End == 0 ? -1.0 : 1.0, 0.0);
		const FVector Up(0.0, 0.0, 1.0);
		Positions.Reset();
		Normals.Reset();
		TArray<int32> Triangles;
		double Along = -0.5 * (Text.Len() * Advance - Unit);
		for (int32 Index = 0; Index < Text.Len(); ++Index, Along += Advance)
		{
			for (const FSign& Sign : Signs)
			{
				const int32 Num = Sign.Letter == Text[Index] ? FCString::Strlen(Sign.Lines) : 0;
				for (int32 Line = 0; Line + 3 < Num; Line += 4)
				{
					const auto Read = [&Sign](int32 Where) { return static_cast<double>(Sign.Lines[Where] - TEXT('0')); };
					const FVector From = Middle + Right * (Along + Read(Line) * Unit) + Up * ((Read(Line + 1) - 2.0) * Unit);
					const FVector To = Middle + Right * (Along + Read(Line + 2) * Unit) + Up * ((Read(Line + 3) - 2.0) * Unit);
					const FVector Way = (To - From).GetSafeNormal() * (0.24 * Unit);
					const FVector Across = FVector::CrossProduct(Out, Way);
					const int32 First = Positions.Num();
					Positions.Append({ From - Way - Across, To + Way - Across, To + Way + Across, From - Way + Across });
					Normals.Append({ Out, Out, Out, Out });
					Triangles.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
				}
			}
		}
		Damage->SetBumperSection(End, Section, Positions, Normals, Triangles);
	}
}

void AHasanCar::HandbrakeOn()
{
	if (bRidesAlong)
	{
		RideAsk = CanDrive() && !IsHeld() ? ERideAsk::Skip : RideAsk;
		return;
	}
	bHandbrake = true;
}

void AHasanCar::HandbrakeOff()
{
	bHandbrake = bRidesAlong ? bHandbrake : !CanDrive();
}

ERideAsk AHasanCar::TakeRideAsk()
{
	const ERideAsk Ask = RideAsk;
	RideAsk = ERideAsk::None;
	return Ask;
}

void AHasanCar::ClearInputs()
{
	ThrottleInput = 0.f;
	BrakeInput = 0.f;
	SteerInput = 0.f;
	Electrics->SetHorn(false);
	SetGun(false, false);
}

// ---------------------------------------------------------------------------------------------
// Getting in and out
// ---------------------------------------------------------------------------------------------

namespace
{
	/** Seconds per step */
	constexpr float OpenOutsideTime = 0.95f;
	constexpr float SitDownTime = 1.05f;
	constexpr float CloseInsideTime = 0.65f;
	constexpr float SlideTime = 0.95f;
	constexpr float OpenInsideTime = 0.5f;
	constexpr float StandUpTime = 1.05f;
	constexpr float CloseOutsideTime = 0.8f;
	constexpr float JumpOutTime = 0.28f;
	constexpr float WalkToDoorSpeed = 330.f;
	/** The first time; later he knows how */
	constexpr float HotwireTime = 2.6f;
	constexpr float PullOutTime = 1.25f;
	/** An elbow through the window, a slim tool (the first time), Edi's box, and nothing of it */
	constexpr float ElbowTime = 2.f;
	constexpr float SlimTime = 4.4f;
	constexpr float ClonerTime = 1.9f;
	constexpr float RattleTime = 1.35f;
	constexpr float PushOutTime = 0.85f;
	/** Part of it after which he lets go */
	constexpr float PullLetGo = 0.62f;
	/** Height of somebody else's middle in the seat: their bodies are measured from the bottom when they sit */
	constexpr double VictimSeatHeight = 57.0;

	/** Places for his hand on the left door, measured from its hinges on the road: handle, top of the back edge, arm rest inside */
	const FVector DoorHandle(-92.0, -5.5, 77.0);
	const FVector DoorEdge(-101.0, -2.0, 86.0);
	const FVector DoorArmRest(-37.0, 12.0, 66.0);
	/** Between glass and door, above the lock; and the button of the lock inside, through the broken window */
	const FVector DoorSlit(-72.0, 4.0, 95.0);
	const FVector DoorButton(-88.0, 13.0, 90.0);
	/** Two wires below the steering wheel */
	const FVector UnderTheWheel(-13.0, 42.0, 58.0);

	/** Height of Hasan's middle when he stands next to the car, measured from the middle of the car */
	constexpr float StandHeight = HasanCarShape::GroundHeight + 92.f;
}

FVector AHasanCar::GetSeatPlace(float Side) const
{
	return FVector(SeatOffset.X, Side * FMath::Abs(SeatOffset.Y), VictimSeatHeight);
}

void AHasanCar::SeatDriver(ACitizen* Somebody)
{
	Seated = Somebody;
	if (Somebody)
	{
		Somebody->SitIn(this, FVector(SeatOffset.X, SeatOffset.Y, VictimSeatHeight));
	}
}

void AHasanCar::DragVictim(float Out, bool bOnFeet)
{
	ACitizen* Somebody = Seated.Get();
	if (!Somebody || !Driver)
	{
		return;
	}
	// Always through the driver's door: over the sill, and upright just outside
	const FVector Seat(SeatOffset.X, SeatOffset.Y, VictimSeatHeight);
	const FVector Sill(-34.0, -112.0, VictimSeatHeight - 4.0); // still bent, so that the head stays below the roof
	const FVector Outside(-42.0, -156.0, StandHeight + 2.0);
	const float First = Ease(Out / 0.6f);
	const float Second = Ease((Out - 0.5f) / 0.5f);
	Somebody->DragOut(FMath::Lerp(FMath::Lerp(Seat, Sill, First), Outside, Second), -75.f * First, bOnFeet && Out > 0.46f);
	// His hand at the collar
	const FVector Collar = Somebody->Body->GetBonePlace(EHasanBone::Chest) + FVector(0.0, 0.0, 12.0);
	Driver->Body->SetHandTarget(Chassis, Chassis->GetComponentTransform().InverseTransformPosition(Collar));
}

void AHasanCar::ThrowVictim()
{
	if (ACitizen* Somebody = Seated.Get())
	{
		if (AStreetPeople* People = AStreetPeople::Find(GetWorld()))
		{
			People->ReportCrime(ECrime::Theft, GetActorLocation(), Somebody);
		}
		Somebody->ThrowOut(GetActorRotation().RotateVector(FVector(-25.0, -310.0, 90.0)) + GetVelocity(), Driver);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Somebody->GetActorLocation(), 0.8f);
	}
	Seated = nullptr;
}

void AHasanCar::EnterCar(AHasanCharacter* NewDriver)
{
	if (!NewDriver || Driver || IsWrecked() || !NewDriver->GetController())
	{
		return;
	}

	const FVector Local = GetActorTransform().InverseTransformPosition(NewDriver->GetActorLocation());
	bRidesAlong = Chauffeur.IsValid() && bTrafficDriver && !Passenger.IsValid() && (bChauffeurWaits || Local.Y > 0.0);
	RideAsk = ERideAsk::None;
	Opening = bRidesAlong || Seated.IsValid() || Passenger.IsValid() ? ECarLock::Open : GetFacts().Lock;
	bQuietly = false;
	Driver = NewDriver;
	bRollingOn = false;
	if (bTrafficDriver && !bRidesAlong)
	{
		// The engine is running: no need to look for the wires
		SetTrafficDriver(false);
		bHotwired = true;
		UHasanSkillsComponent::CountFor(GetWorld(), EHasanCount::CarsStolen);
		bStolen = true;
		if (OnTrafficDriverOut)
		{
			OnTrafficDriverOut(*this, *NewDriver);
		}
	}
	Driver->GetCharacterMovement()->StopMovementImmediately();
	Driver->GetCharacterMovement()->DisableMovement();
	Driver->SetActorEnableCollision(false);
	Driver->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	ClearInputs();
	bHandbrake = true;

	// ---- The nearer door, unless there is a wall ----
	DoorSide = bRidesAlong || (Local.Y > 0.0 && !Passenger.IsValid()) ? 1.f : -1.f;
	if (!bRidesAlong && !IsDoorFree(DoorSide, Driver) && IsDoorFree(-DoorSide, Driver))
	{
		DoorSide = -DoorSide;
	}
	if (Driver->Body)
	{
		Driver->Body->SetCar(Chassis);
		Driver->Body->SetDoorSide(DoorSide);
		Driver->Body->SetHandsOnWheel(DoorSide < 0.f ? 1.f : 0.f);
	}

	// ---- Find the way there. In car space: +X forward, +Y right. Planned for the left door and mirrored for the right one ----
	const double Mirror = -DoorSide;
	WalkPosition = FVector2D(Local.X, Local.Y * Mirror);
	WalkYaw = static_cast<float>(FRotator::NormalizeAxis(Driver->GetActorRotation().Yaw - GetActorRotation().Yaw) * Mirror);

	WalkPath.Reset();
	const double Beside = DoorStandOffset.Y;  // left side of the car
	if (WalkPosition.Y > Beside + 25.0)
	{
		// Not on the door's side yet: go round the nearer end
		const double EndX = WalkPosition.X > 0.0 ? 262.0 : -268.0;
		if (WalkPosition.Y > 0.0 && FMath::Abs(WalkPosition.X) < 215.0)
		{
			WalkPath.Add(FVector2D(EndX, 140.0));
		}
		if (FMath::Abs(WalkPosition.X) > 150.0 || WalkPosition.Y > 0.0)
		{
			WalkPath.Add(FVector2D(EndX, Beside));
		}
	}
	WalkPath.Add(DoorStandOffset);
	WalkIndex = 0;

	StartDoorAction(EDoorAction::WalkToDoor);
}

bool AHasanCar::IsDoorFree(float Side, const AActor* Hasan) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanCarDoor), /*bTraceComplex*/ false, this);
	TraceParams.AddIgnoredActor(Hasan);
	FHitResult Hit;
	const FTransform Car = GetActorTransform();
	const FVector Beside(DoorStandOffset.X, Side * (FMath::Abs(DoorStandOffset.Y) + 30.0), 20.0);
	return !GetWorld()->LineTraceSingleByChannel(Hit, Car.TransformPosition(FVector(DoorStandOffset.X, 0.0, 20.0)), Car.TransformPosition(Beside), ECC_Visibility, TraceParams);
}

void AHasanCar::ExitCar()
{
	if (!CanDrive() || IsHeld() || GetWorld()->GetTimeSeconds() - ControlChangedTime < 0.4f)
	{
		return;
	}
	if (Lake->IsInDeepWater())
	{
		SwimOut();
		return;
	}
	if (bRidesAlong && FMath::Abs(GetSpeedKmh()) > MaxExitSpeedKmh)
	{
		// Asks first. If that takes too long for him, he jumps
		const double Now = GetWorld()->GetTimeSeconds();
		const bool bJumps = Now - StopAskedTime < 2.5;
		StopAskedTime = Now;
		if (!bJumps)
		{
			RideAsk = ERideAsk::Stop;
			return;
		}
	}
	DoorSide = bRidesAlong ? 1.f : -1.f; // he always gets out where he sits
	if (Driver->Body)
	{
		Driver->Body->SetDoorSide(DoorSide);
	}
	if (FMath::Abs(GetSpeedKmh()) > MaxExitSpeedKmh)
	{
		// No time to stop
		ClearInputs();
		bHandbrake = false;
		bRollingOn = !bRidesAlong;
		StartDoorAction(EDoorAction::JumpOut);
		return;
	}

	// Park the car
	ClearInputs();
	bHandbrake = true;
	bCameraToCar = false;
	HasanViewPitch = -10.f;
	StartDoorAction(EDoorAction::OpenFromInside);
}

void AHasanCar::StartDoorAction(EDoorAction NewAction)
{
	DoorAction = NewAction;
	DoorTime = 0.f;
	OpenStep = 0;
	if (!Driver)
	{
		return;
	}

	AController* Player = nullptr;
	switch (NewAction)
	{
	case EDoorAction::SitDown:
		// From here on the player steers the car. Our camera starts with exactly the view Hasan's camera had
		Player = Driver->GetController();
		if (Player)
		{
			const FRotator View = Player->GetControlRotation();
			CameraYaw = static_cast<float>(FRotator::NormalizeAxis(View.Yaw - GetActorRotation().Yaw));
			CameraPitch = 0.f;
			CurveLook = 0.f;
			CurveLookSpeed = 0.f;
			HasanViewPitch = static_cast<float>(FRotator::NormalizeAxis(View.Pitch));
			CameraBlend = 0.f;
			bCameraToCar = true;
			LastLookTime = GetWorld()->GetTimeSeconds();
			// Where Hasan's camera is right now, without its distance: the point it looks past
			const USpringArmComponent* Boom = Driver->CameraBoom;
			HasanCameraPivot = Boom->GetUnfixedCameraPosition() + View.RotateVector(FVector(Boom->TargetArmLength, 0.0, 0.0) - Boom->SocketOffset);
			bHasHasanPivot = true;
			Player->Possess(this);
		}
		break;

	case EDoorAction::CloseFromOutside:
		// Our camera has arrived at Hasan's view by now, so his own camera takes over unnoticed
		CameraBlend = 0.f;
		Player = GetController();
		if (Player)
		{
			Player->Possess(Driver);
			// After Possess, because that turns the view to where Hasan faces
			Player->SetControlRotation(FRotator(HasanViewPitch, GetActorRotation().Yaw + CameraYaw + CurveLook, 0.f));
			Driver->GetCharacterMovement()->DisableMovement();
		}
		break;

	case EDoorAction::None:
		SetDoorAngle(GetDoor(), 0.f);
		if (Driver->Body)
		{
			Driver->Body->SetReach(0.f);
			Driver->Body->SetDuck(0.f);
			Driver->Body->SetSlide(0.f);
			Driver->Body->SetHandsOnWheel(bRidesAlong ? 0.f : 1.f);
		}
		break;

	default:
		break;
	}
}

void AHasanCar::UpdateDoorAction(float DeltaSeconds)
{
	if (DoorAction == EDoorAction::None || !Driver || !Driver->Body)
	{
		return;
	}

	DoorTime += DeltaSeconds;
	UHasanBodyComponent* Body = Driver->Body;
	const FVector2D Seat(SeatOffset.X, SeatOffset.Y);
	// On the way in he passes the open door just beside the seat
	const FVector2D Sill(-30.0, -100.0);
	const int32 Door = GetDoor();

	// Pulls the door open. Returns how far he moves back with it (0..1)
	const FVector2D StepBack(4.0, 5.0);
	constexpr float DoorLetGo = 0.74f;
	auto SwingDoorOpen = [this, Door](float Progress)
	{
		const float Pull = Ease((Progress - 0.32f) / 0.68f);
		HoldDoor(DoorHandle, Ease(Progress / 0.3f) * (1.f - Ease((Progress - 0.68f) / 0.24f)));
		SetDoorAngle(Door, DoorOpenAngle * Pull);
		return FMath::Sin(Pull * UE_PI);
	};

	// Halfway = 0.5: beside the seat with one leg in. 0 = standing, 1 = sitting.
	// The hips go in first and low, then the head follows under the edge of the roof
	auto PlaceBetween = [this, Body, &Seat, &Sill](float Progress, const FVector2D& Stand, float StandYaw)
	{
		const float First = Ease(Progress / 0.42f);
		const float Inside = Progress / 0.58f - 0.42f / 0.58f;
		const float Down = Ease(Inside / 0.62f);
		const float Over = Ease((Inside - 0.06f) / 0.8f);
		const FVector2D Position = FMath::Lerp(FMath::Lerp(Stand, Sill, First), Seat, Over);
		PlaceDriver(Position, FMath::Lerp(StandHeight, static_cast<float>(SeatOffset.Z), Down), FMath::Lerp(StandYaw, 14.f, First) * (1.f - Ease(Inside)));
		Body->SetSeated(0.5f * First + 0.5f * Down);
		Body->SetDuck(Ease((Progress - 0.18f) / 0.3f) * (1.f - Ease((Inside - 0.62f) / 0.38f)));
	};

	switch (DoorAction)
	{
	case EDoorAction::WalkToDoor:
	{
		double StepLeft = WalkToDoorSpeed * DeltaSeconds;
		while (WalkIndex < WalkPath.Num() && StepLeft > 0.0)
		{
			const FVector2D ToTarget = WalkPath[WalkIndex] - WalkPosition;
			const double Distance = ToTarget.Size();
			if (Distance <= StepLeft)
			{
				WalkPosition = WalkPath[WalkIndex];
				StepLeft -= Distance;
				++WalkIndex;
			}
			else
			{
				WalkPosition += ToTarget * (StepLeft / Distance);
				StepLeft = 0.0;
				const float WantedYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X)));
				WalkYaw += static_cast<float>(FRotator::NormalizeAxis(WantedYaw - WalkYaw)) * FMath::Min(1.f, DeltaSeconds * 12.f);
			}
		}
		PlaceDriver(WalkPosition, StandHeight, WalkYaw);
		Body->SetScriptedSpeed(WalkToDoorSpeed);
		if (WalkIndex >= WalkPath.Num())
		{
			Body->SetScriptedSpeed(0.f);
			if (Damage->IsDoorWindowOpen(Door))
			{
				Opening = ECarLock::Open; // his arm fits through
			}
			StartDoorAction(Opening == ECarLock::Open ? EDoorAction::OpenFromOutside
				: Opening == ECarLock::Clever && !Driver->Phone->HasCloner() ? EDoorAction::Rattle : EDoorAction::BreakIn);
		}
		break;
	}

	case EDoorAction::BreakIn:
		BreakOpen(DeltaSeconds);
		break;

	case EDoorAction::Rattle:
	{
		// Pulls, pulls harder, and gives up
		const float Progress = DoorTime / RattleTime;
		const float Holding = Ease(Progress / 0.22f) * (1.f - Ease((Progress - 0.8f) / 0.2f));
		const float Tug = Progress > 0.3f && Progress < 0.78f ? FMath::Abs(FMath::Sin((Progress - 0.3f) / 0.48f * 3.f * UE_PI)) : 0.f;
		WalkYaw += static_cast<float>(FRotator::NormalizeAxis(84.f - WalkYaw)) * FMath::Min(1.f, DeltaSeconds * 14.f);
		HoldDoor(DoorHandle, Holding);
		PlaceDriver(DoorStandOffset - StepBack * (1.6f * Tug), StandHeight, WalkYaw - 10.f * Tug);
		if (OpenStep < 3 && Progress > 0.38f + 0.16f * OpenStep)
		{
			++OpenStep;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorTransform().TransformPosition(FVector(-40.0, 85.0 * DoorSide, 16.0)), 0.7f);
		}
		if (Progress >= 1.f)
		{
			AHasanCharacter* Hasan = Driver;
			ReleaseDriver();
			Hasan->Weapons->Say(TEXT("Locked. This one only listens to its own key"));
			Hasan->Phone->OfferCloner();
		}
		break;
	}

	case EDoorAction::OpenFromOutside:
	{
		const float Progress = DoorTime / OpenOutsideTime;
		// Turns to the door, grabs the handle, pulls. Once it swings, it opens the rest of the way by itself
		WalkYaw += static_cast<float>(FRotator::NormalizeAxis(84.f - WalkYaw)) * FMath::Min(1.f, DeltaSeconds * 14.f);
		const float Back = SwingDoorOpen(Progress);
		PlaceDriver(DoorStandOffset - StepBack * Back, StandHeight, WalkYaw - 16.f * Back);
		if (Progress >= DoorLetGo)
		{
			StartDoorAction(Seated.IsValid() && DoorSide < 0.f ? EDoorAction::PullOut : EDoorAction::SitDown);
		}
		break;
	}

	case EDoorAction::PullOut:
	{
		const float Progress = DoorTime / PullOutTime;
		SetDoorAngle(Door, FMath::Max(DoorAngles[Door], DoorOpenAngle * Ease((DoorLetGo + DoorTime / OpenOutsideTime - 0.32f) / 0.68f)));
		// Grabs the collar, steps back and swings them round past himself onto the road
		const float Back = Ease((Progress - 0.18f) / 0.4f) * (1.f - Ease((Progress - 0.72f) / 0.28f));
		PlaceDriver(DoorStandOffset - FVector2D(42.0, 4.0) * Back, StandHeight, 84.f - 88.f * Back);
		Body->SetScriptedSpeed(Progress > 0.2f && Progress < 0.95f ? 90.f : 0.f);
		if (Seated.IsValid())
		{
			DragVictim(FMath::Clamp((Progress - 0.2f) / (PullLetGo - 0.2f), 0.f, 1.f), true);
			if (Progress >= PullLetGo)
			{
				ThrowVictim();
			}
		}
		Body->SetReach(Ease(Progress / 0.18f) * (1.f - Ease((Progress - PullLetGo) / 0.14f)));
		if (Progress >= 1.f)
		{
			Body->SetScriptedSpeed(0.f);
			StartDoorAction(EDoorAction::SitDown);
		}
		break;
	}

	case EDoorAction::PushOut:
	{
		// From the passenger seat: opens the other door over their lap, and out they go
		const float Progress = DoorTime / PushOutTime;
		SetDoorAngle(0, DoorOpenAngle * Ease((Progress - 0.1f) / 0.35f));
		Body->SetSlide(-0.5f * FMath::Sin(FMath::Clamp(Progress, 0.f, 1.f) * UE_PI));
		Body->SetReach(FMath::Sin(FMath::Clamp(Progress / 0.95f, 0.f, 1.f) * UE_PI));
		DragVictim(FMath::Clamp((Progress - 0.25f) / 0.65f, 0.f, 1.f), false);
		if (Progress >= 0.9f || !Seated.IsValid())
		{
			ThrowVictim();
			Body->SetReach(0.f);
			StartDoorAction(EDoorAction::SlideAcross);
		}
		break;
	}

	case EDoorAction::SitDown:
	{
		const float Progress = DoorTime / SitDownTime;
		// He is already on his way while the door swings the last bit
		const float Back = SwingDoorOpen(DoorAngles[Door] >= DoorOpenAngle ? 1.f : DoorLetGo + DoorTime / OpenOutsideTime);
		PlaceBetween(FMath::Clamp(Progress, 0.f, 1.f), DoorStandOffset - StepBack * Back, 84.f - 16.f * Back);
		if (Progress >= 1.f)
		{
			StartDoorAction(EDoorAction::CloseFromInside);
		}
		break;
	}

	case EDoorAction::CloseFromInside:
	{
		const float Progress = DoorTime / CloseInsideTime;
		// Leans out, pulls the door shut by its arm rest
		HoldDoor(DoorArmRest, Ease(Progress / 0.32f) * (1.f - Ease((Progress - 0.86f) / 0.14f)));
		SetDoorAngle(Door, DoorOpenAngle * (1.f - Ease((Progress - 0.28f) / 0.6f)));
		if (Progress >= 1.f)
		{
			if (bRidesAlong)
			{
				StartDoorAction(EDoorAction::None);
				break;
			}
			if (DoorSide > 0.f)
			{
				StartDoorAction(Seated.IsValid() ? EDoorAction::PushOut : EDoorAction::SlideAcross);
				break;
			}
			SitReady();
		}
		break;
	}

	case EDoorAction::SlideAcross:
	{
		// From the passenger seat over the gear stick to the wheel
		const float Progress = FMath::Clamp(DoorTime / SlideTime, 0.f, 1.f);
		const float Over = Ease(Progress);
		const float Busy = FMath::Sin(Progress * UE_PI);
		SetDoorAngle(0, DoorAngles[0] * (1.f - Ease((Progress - 0.5f) / 0.45f)));
		PlaceDriver(FVector2D(Seat.X - 5.0 * Busy, FMath::Lerp(Seat.Y, -Seat.Y, Over)), static_cast<float>(SeatOffset.Z) + 6.f * Busy, 0.f);
		Body->SetReach(0.f);
		Body->SetSlide(-FMath::Min(1.f, 1.3f * Busy));
		Body->SetHandsOnWheel(Ease((Progress - 0.55f) / 0.45f));
		if (Progress >= 1.f)
		{
			SitReady();
		}
		break;
	}

	case EDoorAction::Hotwire:
	{
		// Down under the wheel. With every car he is faster
		const float Length = FMath::Max(0.9f, HotwireTime - 0.25f * Driver->GetCarsStarted());
		const float Progress = DoorTime / Length;
		const float Down = Ease(Progress / 0.22f) * (1.f - Ease((Progress - 0.82f) / 0.18f));
		Body->SetDuck(Down);
		Body->SetHandsOnWheel(1.f - Down);
		HoldDoor(UnderTheWheel, Down);
		const float Moments[] = { 0.3f, 0.46f, 0.58f, 0.72f };
		if (HotwireStep < UE_ARRAY_COUNT(Moments) && Progress >= Moments[HotwireStep])
		{
			++HotwireStep;
			if (AStreetPeople* People = HotwireStep == 1 ? AStreetPeople::Find(GetWorld()) : nullptr)
			{
				People->ReportCrime(ECrime::Theft, GetActorLocation(), nullptr);
			}
			const FVector Wires = DoorMeshes[0]->GetComponentTransform().TransformPosition(UnderTheWheel);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Zap, Wires, 0.8f);
			if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
			{
				Effects->AddSparks(Wires, FVector(0.0, 0.0, 0.4) - GetActorForwardVector() * 0.3, GetVelocity(), 5, 0.3f);
			}
			if (HotwireStep == 2)
			{
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::EngineCough, GetActorLocation(), 0.9f);
			}
		}
		if (Progress >= 1.f)
		{
			bHotwired = true;
			UHasanSkillsComponent::CountFor(GetWorld(), EHasanCount::CarsStolen);
			bStolen = true;
			Driver->NoteCarStarted();
			Electrics->StopAlarm();
			bHandbrake = false;
			StartDoorAction(EDoorAction::None);
		}
		break;
	}

	case EDoorAction::OpenFromInside:
	{
		const float Progress = DoorTime / OpenInsideTime;
		HoldDoor(DoorArmRest, Ease(Progress / 0.3f) * (1.f - Ease((Progress - 0.75f) / 0.25f)));
		SetDoorAngle(Door, DoorOpenAngle * Ease((Progress - 0.2f) / 0.8f));
		// Wait until the car stands still
		if (Progress >= 1.f && FMath::Abs(GetSpeedKmh()) < 2.f)
		{
			StartDoorAction(EDoorAction::StandUp);
		}
		break;
	}

	case EDoorAction::StandUp:
	{
		const float Progress = DoorTime / StandUpTime;
		PlaceBetween(1.f - FMath::Clamp(Progress, 0.f, 1.f), DoorCloseOffset, 0.f);
		if (Progress >= 1.f)
		{
			StartDoorAction(EDoorAction::CloseFromOutside);
		}
		break;
	}

	case EDoorAction::CloseFromOutside:
	{
		const float Progress = DoorTime / CloseOutsideTime;
		// Hand on the edge, a good push, and he turns with the door
		const float Push = Ease((Progress - 0.25f) / 0.6f);
		PlaceDriver(DoorCloseOffset, StandHeight, 75.f * Push);
		HoldDoor(DoorEdge, Ease(Progress / 0.28f) * (1.f - Ease((Progress - 0.62f) / 0.3f)));
		SetDoorAngle(Door, DoorOpenAngle * (1.f - Push));
		if (Progress >= 1.f)
		{
			ReleaseDriver();
		}
		break;
	}

	case EDoorAction::JumpOut:
	{
		const float Progress = DoorTime / JumpOutTime;
		const float Out = Ease(Progress);
		SetDoorAngle(Door, DoorOpenAngle * Ease(Progress * 1.6f));
		PlaceDriver(FMath::Lerp(Seat, Sill, Out), FMath::Lerp(static_cast<float>(SeatOffset.Z), StandHeight - 15.f, Out), -35.f * Out);
		Body->SetSeated(1.f - 0.5f * Out);
		Body->SetDuck(FMath::Sin(Out * UE_PI));
		if (Progress >= 1.f)
		{
			BailOut();
		}
		break;
	}

	default:
		break;
	}
}

void AHasanCar::SetTrafficDriver(bool bThere)
{
	bTrafficDriver = bThere;
	if (!Driver)
	{
		ClearInputs();
		bHandbrake = !bThere;
	}
}

void AHasanCar::DriveTraffic(float Gas, float Braking, float SteerDegrees, bool bHold)
{
	if (!bTrafficDriver || (Driver && !(bRidesAlong && CanDrive())))
	{
		return;
	}
	ThrottleInput = Gas;
	BrakeInput = Braking;
	bHandbrake = bHold;
	// The faster, the less the front wheels turn: see UpdatePhysics
	const float SteerRatio = FMath::Clamp(FMath::Abs(GetSpeedKmh()) / FMath::Max(CalmSteerKmh, 1.f), 0.f, 1.f);
	SteerInput = FMath::Clamp(SteerDegrees / (MaxSteerAngle * FMath::Lerp(1.f, SteerAtTopSpeed, SteerRatio)), -1.f, 1.f);
}

float AHasanCar::TakeKnock()
{
	const float Knock = KnockToTell;
	KnockToTell = 0.f;
	return Knock;
}

FCarFacts AHasanCar::GetFacts() const
{
	FCarFacts Facts;
	// Any number will do, as long as it stays the same
	FRandomStream Dice(static_cast<int32>(GetUniqueID() * 7919u % 100003u));
	Facts.Year = bHasansCar ? 1999 : Dice.RandRange(1998, 2016);
	Facts.Kilometres = bHasansCar ? 312400 : (2026 - Facts.Year) * Dice.RandRange(7200, 15800) + Dice.RandRange(0, 999);
	Facts.Damage = bWrecked ? 1.f : Damage->GetAmount();
	for (const FCarWheel& Wheel : Wheels)
	{
		Facts.FlatTyres += Wheel.Flat > 0.5f ? 1 : 0;
	}
	const float Whole = 2600.f + 820.f * (Facts.Year - 1996) - 0.012f * Facts.Kilometres;
	Facts.Worth = PoliceKit ? 0 : 50 * FMath::RoundToInt32(FMath::Max(400.f, Whole) / 50.f);
	Facts.Value = PoliceKit ? 0 : bWrecked ? 120 : 50 * FMath::RoundToInt32(FMath::Max(400.f, Whole * (1.f - 0.8f * Facts.Damage) - 180.f * Facts.FlatTyres) / 50.f);
	Facts.bAlarm = Electrics->HasAlarm();
	Facts.bTracker = !bHasansCar && !bWrecked && (PoliceKit || (Facts.Year > 2006 && Dice.FRand() < 0.6f));
	// Some people trust their neighbours
	const bool bTrusting = Dice.FRand() < 0.12f;
	if (!bHasansCar && !bHotwired && !bUnlocked && !bWrecked && !PoliceKit && !Driver && !bTrafficDriver && !bTrusting)
	{
		Facts.Lock = Facts.Year < 2006 ? ECarLock::Old : Facts.Year < 2013 ? ECarLock::Newer : ECarLock::Clever;
	}
	return Facts;
}

void AHasanCar::OpenForGun()
{
	const int32 Window = bRidesAlong ? 1 : 0;
	if (!Damage->IsDoorWindowOpen(Window))
	{
		Damage->SmashDoorWindow(Window);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitGlass, GetActorTransform().TransformPosition(GetSeatPlace(bRidesAlong ? 1.f : -1.f)), 0.8f);
	}
}

void AHasanCar::BreakOpen(float DeltaSeconds)
{
	UHasanBodyComponent* Body = Driver->Body;
	const int32 Door = GetDoor();
	const float Length = Opening == ECarLock::Old ? ElbowTime : Opening == ECarLock::Clever ? ClonerTime : FMath::Max(2.4f, SlimTime - 0.3f * Driver->GetCarsStarted());
	const float Progress = DoorTime / Length;
	const FVector Outside = GetActorTransform().TransformPosition(FVector(0.0, 85.0 * DoorSide, 30.0));
	const auto Sound = [this, &Outside](EGunSound Kind, float Volume) { UHasanWeaponsComponent::PlayAt(GetWorld(), Kind, Outside, Volume); };
	const auto Reached = [this, Progress](int32 Step, float At)
	{
		if (OpenStep != Step || Progress < At)
		{
			return false;
		}
		++OpenStep;
		return true;
	};
	WalkYaw += static_cast<float>(FRotator::NormalizeAxis(84.f - WalkYaw)) * FMath::Min(1.f, DeltaSeconds * 14.f);

	if (Opening == ECarLock::Old)
	{
		constexpr float BlowStart = 0.16f;
		constexpr float BlowLength = 0.5f;
		const float Lands = BlowStart + BlowLength * FPersonActing::GetHitPart(EPersonMove::Elbow);
		if (Reached(0, BlowStart))
		{
			// The elbow on the side where he keeps an eye on the street
			Body->Acting->Start(EPersonMove::Elbow, BlowLength * Length, DoorSide > 0.f);
		}
		if (Reached(1, Lands))
		{
			Damage->SmashDoorWindow(Door);
			Sound(EGunSound::HitGlass, 1.f);
			Sound(EGunSound::ToolHit, 0.5f);
			Driver->ShakeCamera(0.12f);
			Electrics->StartAlarm();
			if (AStreetPeople* People = AStreetPeople::Find(GetWorld()))
			{
				People->ReportCrime(ECrime::Theft, GetActorLocation(), nullptr);
			}
		}
		// Steps into it, and then through the hole to the button
		const float Into = Ease((Progress - 0.06f) / (Lands - 0.06f)) * (1.f - Ease((Progress - Lands - 0.04f) / 0.24f));
		const float Leans = Ease((Progress - 0.6f) / 0.12f) * (1.f - Ease((Progress - 0.86f) / 0.14f));
		PlaceDriver(DoorStandOffset + FVector2D(40.0, 21.0) * Into + FVector2D(0.0, 13.0) * Leans, StandHeight, WalkYaw);
		Body->SetScriptedSpeed(Progress < Lands ? 0.f : Into > 0.02f && Progress < Lands + 0.28f ? 60.f : 0.f);
		HoldDoor(DoorButton, Ease((Progress - 0.66f) / 0.14f) * (1.f - Ease((Progress - 0.9f) / 0.1f)));
	}
	else if (Opening == ECarLock::Newer)
	{
		// Up and down beside the glass until something clicks. Looks as if he has lost his key
		const float Holding = Ease(Progress / 0.14f) * (1.f - Ease((Progress - 0.9f) / 0.1f));
		const float Search = 2.6f * FMath::Sin(DoorTime * 7.f) + 1.6f * FMath::Sin(DoorTime * 11.3f);
		HoldDoor(DoorSlit + FVector(3.0 * FMath::Sin(DoorTime * 2.3f), 0.0, Search), Holding);
		PlaceDriver(DoorStandOffset + FVector2D(0.0, 14.0) * Holding, StandHeight, WalkYaw + 5.f * FMath::Sin(DoorTime * 1.9f) * Holding);
		if (Reached(0, 0.3f) || Reached(1, 0.62f))
		{
			Sound(EGunSound::Click, 0.25f);
		}
		if (Reached(2, 0.88f))
		{
			Sound(EGunSound::Click, 0.6f);
			bQuietly = true;
		}
	}
	else
	{
		// Holds the box against the door. It thinks, and then the car greets its owner
		HoldDoor(DoorHandle + FVector(6.0, -7.0, 9.0), Ease(Progress / 0.2f) * (1.f - Ease((Progress - 0.88f) / 0.12f)));
		PlaceDriver(DoorStandOffset, StandHeight, WalkYaw);
		if (Reached(0, 0.4f))
		{
			Sound(EGunSound::Beep, 0.3f);
		}
		if (Reached(1, 0.82f))
		{
			Sound(EGunSound::Beep, 0.6f);
			Sound(EGunSound::Click, 0.6f);
			Electrics->Greet();
			// It believes him, all of it
			bQuietly = true;
			bHotwired = true;
			UHasanSkillsComponent::CountFor(GetWorld(), EHasanCount::CarsStolen);
			bStolen = true;
			Driver->NoteCarStarted();
		}
	}
	if (Progress >= 1.f)
	{
		bUnlocked = true;
		StartDoorAction(EDoorAction::OpenFromOutside);
	}
}

void AHasanCar::SitReady()
{
	UE_LOG(LogAuto, Log, TEXT("Hasan got into %s"), *GetName());
	if (!bHasansCar && !bHotwired)
	{
		HotwireStep = 0;
		if (!bQuietly)
		{
			Electrics->StartAlarm();
		}
		StartDoorAction(EDoorAction::Hotwire);
		return;
	}
	bHandbrake = false;
	StartDoorAction(EDoorAction::None);
}

void AHasanCar::PlaceDriver(const FVector2D& Position, float Height, float Yaw)
{
	Driver->SetActorRelativeLocation(FVector(Position.X, Position.Y * -DoorSide, Height));
	Driver->SetActorRelativeRotation(FRotator(0.f, Yaw * -DoorSide, 0.f));
}

void AHasanCar::HoldDoor(const FVector& Place, float Reach)
{
	Driver->Body->SetHandTarget(DoorMeshes[GetDoor()], FVector(Place.X, Place.Y * -DoorSide, Place.Z));
	Driver->Body->SetReach(Reach);
}

void AHasanCar::SetDoorAngle(int32 Door, float Degrees)
{
	// The doors hang on their front edge: turning to the right (+yaw) swings the back edge of the left one out
	DoorAngles[Door] = Degrees;
	DoorMeshes[Door]->SetRelativeRotation(FRotator(0.f, Door == 0 ? Degrees : -Degrees, 0.f));
}

void AHasanCar::ReleaseDriver()
{
	AHasanCharacter* OldDriver = Driver;
	StartDoorAction(EDoorAction::None);
	OldDriver->Radio->SetPower(false);
	ThrowVictim();
	Driver = nullptr;
	bRidesAlong = false;

	OldDriver->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FVector Location = OldDriver->GetActorLocation();

	// A wall right next to the door? Then he climbs out on the other side
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanCarExit), /*bTraceComplex*/ false, this);
	TraceParams.AddIgnoredActor(OldDriver);
	FHitResult Hit;
	const FVector Inside = GetActorLocation() + FVector(0.f, 0.f, 40.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Inside, Location + (Location - Inside).GetSafeNormal2D() * 45.f, ECC_Visibility, TraceParams))
	{
		Location = GetActorLocation() + GetActorRightVector() * (-140.f * DoorSide) + FVector(0.f, 0.f, StandHeight + 5.f);
	}

	OldDriver->SetActorLocationAndRotation(Location + FVector(0.f, 0.f, 3.f), FRotator(0.f, OldDriver->GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (OldDriver->Body)
	{
		OldDriver->Body->ResetCarPose();
	}
	OldDriver->SetActorEnableCollision(true);
	OldDriver->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UE_LOG(LogAuto, Log, TEXT("Hasan got out of %s"), *GetName());
}

void AHasanCar::DropDriver()
{
	AHasanCharacter* OldDriver = Driver;
	if (!OldDriver)
	{
		return;
	}
	ClearInputs();
	bHandbrake = true;
	bRollingOn = false;
	SetDoorAngle(GetDoor(), 0.f);
	AController* Player = GetController();
	PlaceDriver(DoorCloseOffset, StandHeight, 0.f);
	ReleaseDriver();
	if (Player)
	{
		Player->Possess(OldDriver);
	}
}

void AHasanCar::SwimOut()
{
	AHasanCharacter* Swimmer = Driver;
	AController* Player = GetController();
	const FVector CarVelocity = Chassis->GetPhysicsLinearVelocity();
	const FVector ViewPlace = ChaseCamera->GetComponentLocation();
	const FRotator View = ChaseCamera->GetComponentRotation();

	ClearInputs();
	DoorSide = bRidesAlong ? 1.f : -1.f;
	Damage->RollWindowDown(GetDoor());
	PlaceDriver(DoorStandOffset, StandHeight, 0.f);
	ReleaseDriver();
	if (Player)
	{
		Player->Possess(Swimmer);
		Player->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0.0));
	}
	Swimmer->GetCharacterMovement()->Velocity = CarVelocity * 0.5;
	Swimmer->StartCameraFrom(ViewPlace, CarVelocity * 0.5, CarArmLength, CarCameraRise, ChaseCamera->FieldOfView, 0.f);
	UE_LOG(LogAuto, Log, TEXT("Hasan swam out of %s"), *GetName());
}

void AHasanCar::BailOut()
{
	AHasanCharacter* Jumper = Driver;
	AController* Player = GetController();
	const FVector CarVelocity = Chassis->GetPhysicsLinearVelocity();
	const FVector ViewPlace = ChaseCamera->GetComponentLocation();
	const FRotator View = ChaseCamera->GetComponentRotation();

	PlaceDriver(DoorStandOffset, StandHeight, 0.f);
	ReleaseDriver();
	SetDoorAngle(GetDoor(), DoorOpenAngle);

	// Away from the car, on whichever side he came out
	const double Side = FVector::DotProduct(Jumper->GetActorLocation() - GetActorLocation(), GetActorRightVector()) > 0.0 ? 1.0 : -1.0;
	const FVector Speed = CarVelocity * FMath::Min(0.75, 1600.0 / FMath::Max(CarVelocity.Size(), 1.0));
	const FVector Jump = Speed + GetActorRightVector() * (Side * 230.0) + FVector(0.0, 0.0, 170.0);

	if (Player)
	{
		Player->Possess(Jumper);
		Player->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0.0));
	}
	Jumper->StartCameraFrom(ViewPlace, Jump, CarArmLength, CarCameraRise, ChaseCamera->FieldOfView, ChaseCamera->PostProcessSettings.MotionBlurAmount);
	Jumper->Balance->IgnoreCars(1.2f);
	Jumper->Tumble(Jump);
	// The road is harder than the seat
	Jumper->Health->Hurt(static_cast<float>(CarVelocity.Size() * 0.036 - 25.0) * 0.32f);

	UE_LOG(LogAuto, Log, TEXT("Hasan jumped out of %s at %d km/h"), *GetName(), FMath::RoundToInt32(CarVelocity.Size() * 0.036));
}

void AHasanCar::FlyOut(const FVector& Speed)
{
	AHasanCharacter* Flyer = Driver;
	AController* Player = GetController();
	const FVector ViewPlace = ChaseCamera->GetComponentLocation();
	const FRotator View = ChaseCamera->GetComponentRotation();
	const FTransform Car = Chassis->GetComponentTransform();

	Damage->SmashWindow(FVector(60.0, 0.0, 50.0));
	ClearInputs();
	bRollingOn = true;
	PlaceDriver(DoorStandOffset, StandHeight, 0.f);
	ReleaseDriver();
	// Over the bonnet, not beside the door
	const FVector Out = Car.TransformPosition(FVector(95.0, -30.0, 118.0));
	Flyer->SetActorLocationAndRotation(Out, FRotator(0.f, Speed.Rotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	const FVector Flight = Speed * FMath::Min(0.55, 1500.0 / FMath::Max(Speed.Size(), 1.0)) + FVector(0.0, 0.0, 300.0);

	if (Player)
	{
		Player->Possess(Flyer);
		Player->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0.0));
	}
	Flyer->StartCameraFrom(ViewPlace, Flight, CarArmLength, CarCameraRise, ChaseCamera->FieldOfView, ChaseCamera->PostProcessSettings.MotionBlurAmount);
	Flyer->Balance->IgnoreCars(1.2f);
	Flyer->Balance->Fall(Flight);
	// Glass in the face, and that is only the beginning
	Flyer->Body->AddWound(Out + Speed.GetSafeNormal() * 14.0 + FVector(0.0, 0.0, 55.0), 4.f);
	Flyer->Body->AddWound(Out + Speed.GetSafeNormal() * 14.0 + FVector(0.0, 0.0, 25.0), 3.f);
	if (AGore* Gore = AGore::Get(GetWorld()))
	{
		Gore->Drip(Out, Speed * 0.3 + FVector(0.0, 0.0, 120.0), 8, 1.f);
	}
	Flyer->Health->Hurt(static_cast<float>(Speed.Size() * 0.036 - 45.0) * 0.55f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitGlass, Out, 1.f);
	UE_LOG(LogAuto, Log, TEXT("Hasan flew through the windscreen of %s at %d km/h"), *GetName(), FMath::RoundToInt32(Speed.Size() * 0.036));
}

void AHasanCar::UpdateParking(float DeltaSeconds)
{
	if (IsDriven())
	{
		StillTime = 0.f;
		if (!Chassis->IsSimulatingPhysics())
		{
			Chassis->SetSimulatePhysics(true);
		}
		return;
	}

	if (Chassis->IsSimulatingPhysics())
	{
		// Let it settle on its springs first, and roll out after a crash
		const bool bStill = Chassis->GetPhysicsLinearVelocity().Size() < 4.0;
		StillTime = bStill ? StillTime + DeltaSeconds : 0.f;
		if (StillTime > 0.4f && GetWorld()->GetTimeSeconds() > AwakeUntil)
		{
			Chassis->SetSimulatePhysics(false);
		}
	}
}

void AHasanCar::WakeCarsAhead()
{
	// Parked cars are frozen so nobody can shove them on foot. A car that comes close
	// unfreezes them just before it hits, and then the crash is real physics
	if (!Chassis->IsSimulatingPhysics())
	{
		return;
	}
	const double Speed = Chassis->GetPhysicsLinearVelocity().Size();
	if (!IsDriven() && Speed < 60.0)
	{
		return;
	}

	const double Reach = 480.0 + Speed * 0.15;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		AHasanCar* Other = *It;
		if (Other != this && !Other->IsDriven() && FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) < Reach * Reach)
		{
			Other->AwakeUntil = GetWorld()->GetTimeSeconds() + 0.5f;
			if (!Other->Chassis->IsSimulatingPhysics())
			{
				Other->Chassis->SetSimulatePhysics(true);
			}
		}
	}
}

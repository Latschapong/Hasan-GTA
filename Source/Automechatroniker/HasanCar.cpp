// Grand Theft Automechatroniker

#include "HasanCar.h"
#include "Automechatroniker.h"
#include "HasanCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace HasanCarShape
{
	// Body box half size (cm): 4.4 m long, 1.8 m wide, 0.6 m thick
	static const FVector BodyExtent(220.f, 90.f, 30.f);
}

AHasanCar::AHasanCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics; // forces we add this frame are used by this frame's physics

	// ---- Physics body: a simple box ----
	Chassis = CreateDefaultSubobject<UBoxComponent>(TEXT("Chassis"));
	Chassis->InitBoxExtent(HasanCarShape::BodyExtent);
	Chassis->SetCollisionProfileName(TEXT("Vehicle"));
	Chassis->SetSimulatePhysics(true);
	Chassis->SetLinearDamping(0.05f);
	Chassis->SetAngularDamping(0.8f);
	Chassis->SetHiddenInGame(true);
	Chassis->SetCanEverAffectNavigation(false);
	RootComponent = Chassis;

	// ---- Placeholder look from the engine's basic shapes (100 cm, pivot in the middle) ----
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto MakeShape = [](UStaticMeshComponent* Part, UStaticMesh* PartMesh, const FVector& Location, const FVector& Scale)
	{
		if (PartMesh)
		{
			Part->SetStaticMesh(PartMesh);
		}
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	};

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(Chassis);
	MakeShape(PlaceholderBody, CubeMesh.Object, FVector::ZeroVector, HasanCarShape::BodyExtent / 50.f);

	PlaceholderCabin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderCabin"));
	PlaceholderCabin->SetupAttachment(Chassis);
	MakeShape(PlaceholderCabin, CubeMesh.Object, FVector(-35.f, 0.f, 55.f), FVector(2.3f, 1.6f, 0.5f));

	// ---- Wheels: FL, FR, RL, RR (+X forward, +Y right) ----
	WheelMounts = {
		FVector(140.f, -78.f, -10.f),
		FVector(140.f, 78.f, -10.f),
		FVector(-140.f, -78.f, -10.f),
		FVector(-140.f, 78.f, -10.f)
	};

	static const TCHAR* HubNames[] = { TEXT("WheelHubFL"), TEXT("WheelHubFR"), TEXT("WheelHubRL"), TEXT("WheelHubRR") };
	static const TCHAR* TyreNames[] = { TEXT("WheelFL"), TEXT("WheelFR"), TEXT("WheelRL"), TEXT("WheelRR") };
	for (int32 WheelIndex = 0; WheelIndex < 4; ++WheelIndex)
	{
		USceneComponent* Hub = CreateDefaultSubobject<USceneComponent>(HubNames[WheelIndex]);
		Hub->SetupAttachment(Chassis);
		Hub->SetRelativeLocation(WheelMounts[WheelIndex] - FVector(0.f, 0.f, SuspensionRestLength));
		WheelHubs.Add(Hub);

		// A cylinder stands upright; roll it 90 degrees so its axle points sideways
		UStaticMeshComponent* Tyre = CreateDefaultSubobject<UStaticMeshComponent>(TyreNames[WheelIndex]);
		Tyre->SetupAttachment(Hub);
		MakeShape(Tyre, CylinderMesh.Object, FVector::ZeroVector, FVector(WheelRadius / 50.f, WheelRadius / 50.f, 0.3f));
		Tyre->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
		WheelMeshes.Add(Tyre);
	}

	// ---- Chase camera: behind and above, swings round a bit late like in San Andreas ----
	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(Chassis);
	ChaseArm->TargetArmLength = 650.f;
	ChaseArm->SocketOffset = FVector(0.f, 0.f, 150.f);
	ChaseArm->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
	ChaseArm->bUsePawnControlRotation = false;
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bDoCollisionTest = true;
	ChaseArm->bEnableCameraLag = true;
	ChaseArm->CameraLagSpeed = 7.f;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = 4.f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm, USpringArmComponent::SocketName);
	ChaseCamera->bUsePawnControlRotation = false;
	ChaseCamera->FieldOfView = 80.f;
}

void AHasanCar::BeginPlay()
{
	Super::BeginPlay();

	Chassis->SetMassOverrideInKg(NAME_None, MassKg, true);
	Chassis->SetCenterOfMass(FVector(0.f, 0.f, -20.f)); // low centre of mass: less rolling over

	// Paint
	if (UMaterialInstanceDynamic* Paint = PlaceholderBody->CreateDynamicMaterialInstance(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), BodyColor);
		PlaceholderCabin->SetMaterial(0, Paint);
	}
	for (UStaticMeshComponent* Tyre : WheelMeshes)
	{
		if (UMaterialInstanceDynamic* Rubber = Tyre->CreateDynamicMaterialInstance(0))
		{
			Rubber->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
		}
	}
}

float AHasanCar::GetSpeedKmh() const
{
	// Unreal measures in cm per second. 1 cm/s = 0.036 km/h
	const FVector Velocity = Chassis ? Chassis->GetPhysicsLinearVelocity() : FVector::ZeroVector;
	return FVector::DotProduct(Velocity, GetActorForwardVector()) * 0.036f;
}

void AHasanCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdatePhysics(DeltaSeconds);

	if (bShowDebugSpeed && GEngine && Driver && IsLocallyControlled())
	{
		const FString SpeedText = FString::Printf(TEXT("%d km/h"), FMath::Abs(FMath::RoundToInt(GetSpeedKmh())));
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4711, /*Time*/ 0.f, FColor::White, SpeedText, true, FVector2D(2.f, 2.f));
	}
}

// ---------------------------------------------------------------------------------------------
// Arcade physics: four raycast wheels pushing on one box
// ---------------------------------------------------------------------------------------------

void AHasanCar::UpdatePhysics(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || DeltaSeconds <= 0.f || !Chassis->IsSimulatingPhysics())
	{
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
	const float SpeedRatio = FMath::Clamp(FMath::Abs(ForwardSpeed) / MaxSpeed, 0.f, 1.f);

	// Parked: nobody inside means the handbrake is on and the pedals are off
	const bool bParked = (Driver == nullptr);
	const float ThrottleNow = bParked ? 0.f : ThrottleInput;
	const float BrakeNow = bParked ? 0.f : BrakeInput;

	// ---- What the pedals ask for (acceleration in cm/s^2) ----
	float DriveAccel = 0.f;  // pushes the rear wheels (rear-wheel drive)
	float BrakeAccel = 0.f;  // slows all four wheels
	if (ThrottleNow > 0.01f)
	{
		if (ForwardSpeed < -50.f)
		{
			BrakeAccel = BrakeDeceleration * ThrottleNow; // rolling backwards: gas brakes first
		}
		else
		{
			DriveAccel = Acceleration * ThrottleNow * (1.f - FMath::Clamp(ForwardSpeed / MaxSpeed, 0.f, 1.f));
		}
	}
	if (BrakeNow > 0.01f)
	{
		if (ForwardSpeed > 50.f)
		{
			BrakeAccel = FMath::Max(BrakeAccel, BrakeDeceleration * BrakeNow);
		}
		else
		{
			// Stopped: S reverses
			DriveAccel -= Acceleration * 0.6f * BrakeNow * (1.f - FMath::Clamp(-ForwardSpeed / MaxReverse, 0.f, 1.f));
		}
	}

	const float SteerDeg = SteerInput * MaxSteerAngle * FMath::Lerp(1.f, SteerAtTopSpeed, SpeedRatio);
	const float RayLength = SuspensionRestLength + WheelRadius;

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanCarWheel), /*bTraceComplex*/ false, this);
	if (Driver)
	{
		TraceParams.AddIgnoredActor(Driver);
	}

	for (int32 WheelIndex = 0; WheelIndex < WheelMounts.Num(); ++WheelIndex)
	{
		const bool bFront = WheelIndex < 2;
		const FVector Mount = BodyTransform.TransformPosition(WheelMounts[WheelIndex]);

		FHitResult Hit;
		const bool bGrounded = World->LineTraceSingleByChannel(Hit, Mount, Mount - Up * RayLength, ECC_Visibility, TraceParams);
		const float SpringLength = bGrounded ? FMath::Clamp(Hit.Distance - WheelRadius, 0.f, SuspensionRestLength) : SuspensionRestLength;

		// Visual wheel follows the suspension and the steering
		if (WheelHubs.IsValidIndex(WheelIndex) && WheelHubs[WheelIndex])
		{
			WheelHubs[WheelIndex]->SetRelativeLocationAndRotation(
				WheelMounts[WheelIndex] - FVector(0.f, 0.f, SpringLength),
				FRotator(0.f, bFront ? SteerDeg : 0.f, 0.f));
		}

		if (!bGrounded)
		{
			continue;
		}

		const FVector PointVelocity = Chassis->GetPhysicsLinearVelocityAtPoint(Mount);

		// 1) Spring: push the body up, more the more it is squashed; damping stops the bouncing
		const float Compression = SuspensionRestLength - SpringLength;
		const float UpVelocity = FVector::DotProduct(PointVelocity, Up);
		const float SpringForce = FMath::Max(0.f, SpringStrength * Compression - SpringDamping * UpVelocity);
		Chassis->AddForceAtLocation(Up * SpringForce, Mount);

		// A tyre can only grip as hard as it is pressed onto the road
		const float MaxGripForce = SpringForce * 1.4f;

		const FVector WheelForward = bFront ? Forward.RotateAngleAxis(SteerDeg, Up) : Forward;
		const FVector WheelRight = bFront ? RightDir.RotateAngleAxis(SteerDeg, Up) : RightDir;

		// 2) Side grip: cancel sideways sliding (less at the back with the handbrake = drift)
		const bool bRearLocked = !bFront && (bHandbrake || bParked);
		const float Grip = bRearLocked ? HandbrakeRearGrip : SideGrip;
		const float SideVelocity = FVector::DotProduct(PointVelocity, WheelRight);
		const float SideForce = FMath::Clamp(-SideVelocity * Grip * MassPerWheel, -MaxGripForce, MaxGripForce);

		// 3) Along the wheel: engine, brakes, rolling resistance
		const float RollVelocity = FVector::DotProduct(PointVelocity, WheelForward);
		float LongForce = -RollVelocity * RollingResistance * MassPerWheel;

		if (!bFront)
		{
			LongForce += DriveAccel * MassKg * 0.5f; // two driven wheels share the push
		}

		float WheelBrake = BrakeAccel;
		if (bRearLocked || bParked)
		{
			WheelBrake = FMath::Max(WheelBrake, BrakeDeceleration);
		}
		if (WheelBrake > 0.f)
		{
			// Never brake harder than needed to stop, or the car would jitter back and forth
			LongForce -= FMath::Clamp(RollVelocity / DeltaSeconds, -WheelBrake, WheelBrake) * MassPerWheel;
		}
		LongForce = FMath::Clamp(LongForce, -MaxGripForce, MaxGripForce);

		Chassis->AddForceAtLocation(WheelRight * SideForce + WheelForward * LongForce, Mount);
	}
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
	MakeAction(ExitAction, TEXT("IA_ExitCar_Code"), EInputActionValueType::Boolean);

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

	// Handbrake: Space / B (Xbox) / Circle (PlayStation)
	Context->MapKey(HandbrakeAction, EKeys::SpaceBar);
	Context->MapKey(HandbrakeAction, EKeys::Gamepad_FaceButton_Right);

	// Get out: F / Y (Xbox) / Triangle (PlayStation), same key as getting in
	Context->MapKey(ExitAction, EKeys::F);
	Context->MapKey(ExitAction, EKeys::Gamepad_FaceButton_Top);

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
	if (ExitAction)
	{
		Input->BindAction(ExitAction, ETriggerEvent::Started, this, &AHasanCar::ExitCar);
	}
}

void AHasanCar::Throttle(const FInputActionValue& Value)
{
	ThrottleInput = FMath::Clamp(Value.Get<float>(), 0.f, 1.f);
}

void AHasanCar::Brake(const FInputActionValue& Value)
{
	BrakeInput = FMath::Clamp(Value.Get<float>(), 0.f, 1.f);
}

void AHasanCar::Steer(const FInputActionValue& Value)
{
	SteerInput = FMath::Clamp(Value.Get<float>(), -1.f, 1.f);
}

void AHasanCar::HandbrakeOn()
{
	bHandbrake = true;
}

void AHasanCar::HandbrakeOff()
{
	bHandbrake = false;
}

void AHasanCar::ClearInputs()
{
	ThrottleInput = 0.f;
	BrakeInput = 0.f;
	SteerInput = 0.f;
}

// ---------------------------------------------------------------------------------------------
// Getting in and out
// ---------------------------------------------------------------------------------------------

void AHasanCar::EnterCar(AHasanCharacter* NewDriver)
{
	if (!NewDriver || Driver)
	{
		return;
	}

	AController* PlayerController = NewDriver->GetController();
	if (!PlayerController)
	{
		return;
	}

	Driver = NewDriver;

	// Hide Hasan and carry him along inside the car
	Driver->GetCharacterMovement()->StopMovementImmediately();
	Driver->GetCharacterMovement()->DisableMovement();
	Driver->SetActorEnableCollision(false);
	Driver->SetActorHiddenInGame(true);
	Driver->AttachToActor(this, FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	ClearInputs();
	bHandbrake = false;
	PlayerController->Possess(this);

	UE_LOG(LogAuto, Log, TEXT("Hasan got into %s"), *GetName());
}

void AHasanCar::ExitCar()
{
	if (!Driver || GetWorld()->GetTimeSeconds() - ControlChangedTime < 0.4f)
	{
		return;
	}
	if (FMath::Abs(GetSpeedKmh()) > MaxExitSpeedKmh)
	{
		return; // too fast, no stunts yet
	}

	AController* PlayerController = GetController();
	if (!PlayerController)
	{
		return;
	}

	// Park the car
	ClearInputs();
	bHandbrake = true;

	// Put Hasan next to the driver's door (left side, Swiss traffic)
	AHasanCharacter* OldDriver = Driver;
	Driver = nullptr;

	OldDriver->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	const FVector ExitLocation = GetActorLocation() - GetActorRightVector() * ExitSideOffset + FVector(0.f, 0.f, 80.f);
	const FRotator ExitRotation(0.f, GetActorRotation().Yaw, 0.f);
	OldDriver->SetActorLocationAndRotation(ExitLocation, ExitRotation, false, nullptr, ETeleportType::TeleportPhysics);
	OldDriver->SetActorHiddenInGame(false);
	OldDriver->SetActorEnableCollision(true);
	OldDriver->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	// Camera looks the same way the car faces
	PlayerController->SetControlRotation(FRotator(-10.f, ExitRotation.Yaw, 0.f));
	PlayerController->Possess(OldDriver);

	UE_LOG(LogAuto, Log, TEXT("Hasan got out of %s"), *GetName());
}

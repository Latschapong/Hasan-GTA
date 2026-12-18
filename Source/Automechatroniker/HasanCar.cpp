// Grand Theft Automechatroniker

#include "HasanCar.h"
#include "Automechatroniker.h"
#include "HasanCarWheels.h"
#include "HasanCharacter.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace HasanCarAssets
{
	// From Epic's Vehicle feature pack (Content Drawer > Add > Add Feature or Content Pack > Vehicle)
	static const TCHAR* CarMesh = TEXT("/Game/Vehicles/SportsCar/SKM_SportsCar.SKM_SportsCar");
	static const TCHAR* CarAnim = TEXT("/Game/Vehicles/SportsCar/ABP_SportsCar.ABP_SportsCar_C");
}

AHasanCar::AHasanCar()
{
	PrimaryActorTick.bCanEverTick = true;

	// ---- Body: the sports car from the Vehicle pack, if it is in the project ----
	// Loaded quietly, so a project without the pack still opens without errors.
	if (USkeletalMesh* FoundMesh = LoadObject<USkeletalMesh>(nullptr, HasanCarAssets::CarMesh, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		GetMesh()->SetSkeletalMeshAsset(FoundMesh);
	}
	if (UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, HasanCarAssets::CarAnim, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		// This animation Blueprint turns and spins the wheel bones
		GetMesh()->SetAnimInstanceClass(AnimClass);
	}

	// The pack mesh stays for physics and wheel bones, but is hidden (see bShowPackMesh).
	// Keep its bones animating while hidden, so the placeholder wheels attached to them spin and steer.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// ---- Placeholder body from the engine's basic shapes (100 cm, pivot in the middle) ----
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto MakePart = [this](const TCHAR* PartName, UStaticMesh* PartMesh, const FName AttachSocket,
							const FVector& Location, const FRotator& Rotation, const FVector& Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
		Part->SetupAttachment(GetMesh(), AttachSocket);
		if (PartMesh)
		{
			Part->SetStaticMesh(PartMesh);
		}
		Part->SetRelativeLocation(Location);
		Part->SetRelativeRotation(Rotation);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};

	// Body about 4.4 m long, 1.8 m wide: a boxy 2004-style hatchback
	PlaceholderBody = MakePart(TEXT("PlaceholderBody"), CubeMesh.Object, NAME_None,
		FVector(0.f, 0.f, 62.f), FRotator::ZeroRotator, FVector(4.4f, 1.8f, 0.55f));
	PlaceholderCabin = MakePart(TEXT("PlaceholderCabin"), CubeMesh.Object, NAME_None,
		FVector(-35.f, 0.f, 115.f), FRotator::ZeroRotator, FVector(2.3f, 1.6f, 0.5f));

	// Wheels sit on the wheel bones; a cylinder stands upright, so roll it 90 degrees
	static const TCHAR* WheelBones[] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
	static const TCHAR* WheelNames[] = { TEXT("PlaceholderWheelFL"), TEXT("PlaceholderWheelFR"), TEXT("PlaceholderWheelBL"), TEXT("PlaceholderWheelBR") };
	for (int32 i = 0; i < 4; ++i)
	{
		PlaceholderWheels.Add(MakePart(WheelNames[i], CylinderMesh.Object, FName(WheelBones[i]),
			FVector::ZeroVector, FRotator(0.f, 0.f, 90.f), FVector(0.78f, 0.78f, 0.3f)));
	}

	// ---- Chase camera: behind and above, swings round a bit late like in San Andreas ----
	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(GetMesh());
	ChaseArm->TargetArmLength = 650.f;
	ChaseArm->SocketOffset = FVector(0.f, 0.f, 150.f);
	ChaseArm->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
	ChaseArm->bUsePawnControlRotation = false;
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bEnableCameraLag = true;
	ChaseArm->CameraLagSpeed = 7.f;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = 4.f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm, USpringArmComponent::SocketName);
	ChaseCamera->bUsePawnControlRotation = false;
	ChaseCamera->FieldOfView = 80.f;

	// ---- Physics setup (numbers start from Epic's sports car template) ----
	UChaosWheeledVehicleMovementComponent* Move = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());

	Move->Mass = 1400.f;
	Move->ChassisHeight = 144.f;
	Move->DragCoefficient = 0.31f;
	Move->DownforceCoefficient = 0.3f;
	Move->bEnableCenterOfMassOverride = true;
	Move->CenterOfMassOverride = FVector(0.f, 0.f, 75.f);

	// Wheels: bone names of the sports car skeleton
	Move->WheelSetups.SetNum(4);
	Move->WheelSetups[0].WheelClass = UHasanCarWheelFront::StaticClass();
	Move->WheelSetups[0].BoneName = FName(TEXT("Phys_Wheel_FL"));
	Move->WheelSetups[1].WheelClass = UHasanCarWheelFront::StaticClass();
	Move->WheelSetups[1].BoneName = FName(TEXT("Phys_Wheel_FR"));
	Move->WheelSetups[2].WheelClass = UHasanCarWheelRear::StaticClass();
	Move->WheelSetups[2].BoneName = FName(TEXT("Phys_Wheel_BL"));
	Move->WheelSetups[3].WheelClass = UHasanCarWheelRear::StaticClass();
	Move->WheelSetups[3].BoneName = FName(TEXT("Phys_Wheel_BR"));

	// Engine
	Move->EngineSetup.MaxTorque = 600.f;
	Move->EngineSetup.MaxRPM = 7000.f;
	Move->EngineSetup.EngineIdleRPM = 900.f;
	Move->EngineSetup.EngineBrakeEffect = 0.2f;
	Move->EngineSetup.EngineRevUpMOI = 5.f;
	Move->EngineSetup.EngineRevDownRate = 600.f;
	Move->EngineSetup.TorqueCurve.GetRichCurve()->Reset();
	Move->EngineSetup.TorqueCurve.GetRichCurve()->AddKey(0.f, 400.f);
	Move->EngineSetup.TorqueCurve.GetRichCurve()->AddKey(1890.f, 500.f);
	Move->EngineSetup.TorqueCurve.GetRichCurve()->AddKey(5730.f, 400.f);

	// Automatic gearbox; S brakes, then reverses once stopped
	Move->TransmissionSetup.bUseAutomaticGears = true;
	Move->TransmissionSetup.bUseAutoReverse = true;
	Move->TransmissionSetup.FinalRatio = 2.81f;
	Move->TransmissionSetup.ChangeUpRPM = 6000.f;
	Move->TransmissionSetup.ChangeDownRPM = 2000.f;
	Move->TransmissionSetup.GearChangeTime = 0.2f;
	Move->TransmissionSetup.TransmissionEfficiency = 0.9f;
	Move->TransmissionSetup.ForwardGearRatios = { 4.25f, 2.52f, 1.66f, 1.22f, 1.f };
	Move->TransmissionSetup.ReverseGearRatios = { -4.04f };

	// Less steering at high speed
	Move->SteeringSetup.SteeringType = ESteeringType::Ackermann;
	Move->SteeringSetup.SteeringCurve.GetRichCurve()->Reset();
	Move->SteeringSetup.SteeringCurve.GetRichCurve()->AddKey(0.f, 1.f);
	Move->SteeringSetup.SteeringCurve.GetRichCurve()->AddKey(40.f, 0.7f);
	Move->SteeringSetup.SteeringCurve.GetRichCurve()->AddKey(120.f, 0.6f);

	// Rear-wheel drive: makes handbrake turns and drifts possible
	Move->DifferentialSetup.DifferentialType = EVehicleDifferential::RearWheelDrive;
}

bool AHasanCar::HasCarMesh() const
{
	return GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr;
}

void AHasanCar::BeginPlay()
{
	Super::BeginPlay();

	if (!HasCarMesh())
	{
		UE_LOG(LogAuto, Warning, TEXT("HasanCar: no car mesh. Add the Vehicle feature pack (Content Drawer > Add > Add Feature or Content Pack > Vehicle)."));
	}

	// Placeholder look
	GetMesh()->SetVisibility(bShowPackMesh, /*bPropagateToChildren*/ false);
	if (UMaterialInstanceDynamic* Paint = PlaceholderBody->CreateDynamicMaterialInstance(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), BodyColor);
		PlaceholderCabin->SetMaterial(0, Paint);
	}
	for (UStaticMeshComponent* Wheel : PlaceholderWheels)
	{
		if (UMaterialInstanceDynamic* Rubber = Wheel->CreateDynamicMaterialInstance(0))
		{
			Rubber->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
		}
	}

	// Parked until someone gets in
	GetVehicleMovementComponent()->SetHandbrakeInput(true);
}

float AHasanCar::GetSpeedKmh() const
{
	// Unreal measures in cm per second. 1 cm/s = 0.036 km/h
	return GetVehicleMovementComponent()->GetForwardSpeed() * 0.036f;
}

void AHasanCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bShowDebugSpeed && GEngine && IsLocallyControlled() && Driver)
	{
		const FString Text = FString::Printf(TEXT("%d km/h"), FMath::Abs(FMath::RoundToInt(GetSpeedKmh())));
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4711, /*Time*/ 0.f, FColor::White, Text, true, FVector2D(2.f, 2.f));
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
	GetVehicleMovementComponent()->SetThrottleInput(Value.Get<float>());
}

void AHasanCar::Brake(const FInputActionValue& Value)
{
	GetVehicleMovementComponent()->SetBrakeInput(Value.Get<float>());
}

void AHasanCar::Steer(const FInputActionValue& Value)
{
	GetVehicleMovementComponent()->SetSteeringInput(Value.Get<float>());
}

void AHasanCar::HandbrakeOn()
{
	GetVehicleMovementComponent()->SetHandbrakeInput(true);
}

void AHasanCar::HandbrakeOff()
{
	GetVehicleMovementComponent()->SetHandbrakeInput(false);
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

	GetVehicleMovementComponent()->SetHandbrakeInput(false);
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
	GetVehicleMovementComponent()->SetThrottleInput(0.f);
	GetVehicleMovementComponent()->SetBrakeInput(0.f);
	GetVehicleMovementComponent()->SetSteeringInput(0.f);
	GetVehicleMovementComponent()->SetHandbrakeInput(true);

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

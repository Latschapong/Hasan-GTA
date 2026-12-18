// Grand Theft Automechatroniker

#include "HasanCharacter.h"
#include "Automechatroniker.h"
#include "HasanCar.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

AHasanCharacter::AHasanCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	// A bit wider than the default mannequin: Hasan is a solid guy
	GetCapsuleComponent()->InitCapsuleSize(46.f, 92.f);

	// GTA style: the mouse turns the camera, Hasan turns to face where he walks
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = true;
	MoveComp->RotationRate = FRotator(0.f, 540.f, 0.f);
	MoveComp->MaxWalkSpeed = WalkSpeed;
	MoveComp->JumpZVelocity = JumpHeightVelocity;
	MoveComp->AirControl = 0.25f;
	MoveComp->BrakingDecelerationWalking = 1800.f;

	// Camera a bit far back and high, like San Andreas
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 380.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 70.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = 75.f;

	// ---- Placeholder body from the engine's basic shapes (no assets needed) ----
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	auto MakePart = [this](const TCHAR* Name, UStaticMesh* PartMesh, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		if (PartMesh)
		{
			Part->SetStaticMesh(PartMesh);
		}
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};

	// Basic shapes are 100 cm big with the pivot in the middle
	PlaceholderBody = MakePart(TEXT("PlaceholderBody"), CylinderMesh.Object, FVector(0.f, 0.f, -20.f), FVector(0.9f, 0.9f, 1.45f));
	PlaceholderHead = MakePart(TEXT("PlaceholderHead"), SphereMesh.Object, FVector(0.f, 0.f, 68.f), FVector(0.45f, 0.45f, 0.45f));
	// A "nose" so you can see which way Hasan faces
	PlaceholderNose = MakePart(TEXT("PlaceholderNose"), CubeMesh.Object, FVector(24.f, 0.f, 68.f), FVector(0.12f, 0.08f, 0.08f));
}

void AHasanCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->JumpZVelocity = JumpHeightVelocity;

	// Once BP_Hasan has a real skeletal mesh, hide the shapes
	const bool bHasRealMesh = GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr;
	PlaceholderBody->SetVisibility(!bHasRealMesh);
	PlaceholderHead->SetVisibility(!bHasRealMesh);
	PlaceholderNose->SetVisibility(!bHasRealMesh);

	UE_LOG(LogAuto, Log, TEXT("Hasan is ready for work (placeholder body: %s)"), bHasRealMesh ? TEXT("no") : TEXT("yes"));
}

void AHasanCharacter::EnsureDefaultInput()
{
	if (bBuiltDefaultInput || DefaultMappingContext)
	{
		return; // already built, or the editor gave us a real mapping context
	}
	bBuiltDefaultInput = true;

	auto MakeAction = [this](TObjectPtr<UInputAction>& Slot, const TCHAR* Name, EInputActionValueType Type)
	{
		if (!Slot)
		{
			UInputAction* Action = NewObject<UInputAction>(this, Name);
			Action->ValueType = Type;
			Slot = Action;
		}
	};

	MakeAction(MoveAction, TEXT("IA_Move_Code"), EInputActionValueType::Axis2D);
	MakeAction(LookAction, TEXT("IA_Look_Code"), EInputActionValueType::Axis2D);
	MakeAction(JumpAction, TEXT("IA_Jump_Code"), EInputActionValueType::Boolean);
	MakeAction(SprintAction, TEXT("IA_Sprint_Code"), EInputActionValueType::Boolean);
	MakeAction(InteractAction, TEXT("IA_Interact_Code"), EInputActionValueType::Boolean);

	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_Hasan_Code"));

	// Keyboard keys only give 1 on the X axis, so we rotate (swizzle) and flip (negate) them into a 2D direction
	auto Swizzle = [Context]() { return NewObject<UInputModifierSwizzleAxis>(Context); }; // X -> Y
	auto Negate = [Context]() { return NewObject<UInputModifierNegate>(Context); };       // flips all axes
	auto NegateY = [Context]()
	{
		UInputModifierNegate* Mod = NewObject<UInputModifierNegate>(Context);
		Mod->bX = false;
		Mod->bY = true;
		Mod->bZ = false;
		return Mod;
	};
	auto DeadZone = [Context]() { return NewObject<UInputModifierDeadZone>(Context); };

	// Move: W forward, S back, A left, D right, left stick
	Context->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
	{
		FEnhancedActionKeyMapping& S = Context->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(Swizzle());
		S.Modifiers.Add(Negate());
	}
	Context->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate());
	Context->MapKey(MoveAction, EKeys::D);
	Context->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(DeadZone());

	// Look: mouse and right stick
	Context->MapKey(LookAction, EKeys::Mouse2D).Modifiers.Add(NegateY());
	{
		FEnhancedActionKeyMapping& Stick = Context->MapKey(LookAction, EKeys::Gamepad_Right2D);
		Stick.Modifiers.Add(DeadZone());
		Stick.Modifiers.Add(NegateY());
	}

	// Jump: Space / A (Xbox) / Cross (PlayStation)
	Context->MapKey(JumpAction, EKeys::SpaceBar);
	Context->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);

	// Sprint: hold Left Shift / hold left stick click
	Context->MapKey(SprintAction, EKeys::LeftShift);
	Context->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);

	// Interact (get into a car): F / Y (Xbox) / Triangle (PlayStation)
	Context->MapKey(InteractAction, EKeys::F);
	Context->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Top);

	DefaultMappingContext = Context;
	UE_LOG(LogAuto, Log, TEXT("Hasan: no input assets set, using the built-in key layout"));
}

void AHasanCharacter::ApplyMappingContext()
{
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC || !PC->GetLocalPlayer())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		// Only the on-foot layout is active while Hasan walks (the car will bring its own later)
		Subsystem->ClearAllMappings();
		if (DefaultMappingContext)
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
}

void AHasanCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// Remember when we got control, so the F press that got us out doesn't put us straight back in
	if (GetWorld())
	{
		ControlChangedTime = GetWorld()->GetTimeSeconds();
	}

	// Coming back from the car: never stay stuck in sprint
	StopSprint();

	EnsureDefaultInput();
	ApplyMappingContext();
}

void AHasanCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	EnsureDefaultInput();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogAuto, Error, TEXT("Hasan: Enhanced Input is not the default input component. Check Config/DefaultInput.ini"));
		return;
	}

	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHasanCharacter::Move);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHasanCharacter::Look);
	}
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	if (SprintAction)
	{
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AHasanCharacter::StartSprint);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHasanCharacter::StopSprint);
	}
	if (InteractAction)
	{
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AHasanCharacter::Interact);
	}
}

void AHasanCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller)
	{
		return;
	}

	const FVector2D Axis = Value.Get<FVector2D>();

	// Walk relative to where the camera looks, ignoring up/down
	const FRotator YawOnly(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);

	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void AHasanCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(bInvertLookY ? -Axis.Y : Axis.Y);
}

void AHasanCharacter::StartSprint()
{
	bSprinting = true;
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void AHasanCharacter::StopSprint()
{
	bSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AHasanCharacter::Interact()
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() - ControlChangedTime < 0.4f)
	{
		return;
	}

	// Find the closest free car within EnterCarDistance
	AHasanCar* Closest = nullptr;
	float BestDistSq = FMath::Square(EnterCarDistance);

	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		AHasanCar* Car = *It;
		if (!Car || Car->HasDriver())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Car->GetActorLocation(), GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Closest = Car;
		}
	}

	if (Closest)
	{
		Closest->EnterCar(this);
	}
}

// Grand Theft Automechatroniker

#include "HasanCharacter.h"
#include "Automechatroniker.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "AutoPlayerSettings.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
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

namespace
{
	// ---- Camera behind Hasan ----
	constexpr float FieldOfViewOnFoot = 75.f;

	// ---- How he stops: normally at once, after a jump from a car he slides and rolls ----
	constexpr float NormalBraking = 1100.f;
	constexpr float NormalFriction = 8.f;
	constexpr float RollingBraking = 650.f;
	constexpr float RollingFriction = 0.2f;
}

AHasanCharacter::AHasanCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// A bit wider than the default mannequin: Hasan is a solid guy
	GetCapsuleComponent()->InitCapsuleSize(46.f, 92.f);

	// GTA style: the mouse turns the camera, Hasan turns to face where he walks
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = true;
	MoveComp->RotationRate = FRotator(0.f, 460.f, 0.f);
	MoveComp->MaxWalkSpeed = WalkSpeed;
	MoveComp->JumpZVelocity = JumpHeightVelocity;
	MoveComp->GravityScale = 1.1f;
	MoveComp->AirControl = 0.25f;
	MoveComp->BrakingDecelerationWalking = NormalBraking;
	MoveComp->GroundFriction = NormalFriction;
	// A man of his weight needs a moment to get going, and two steps to stop
	MoveComp->MaxAcceleration = 1150.f;
	MoveComp->bUseSeparateBrakingFriction = true;
	MoveComp->BrakingFriction = 0.f;
	// He is strong, but not strong enough to push cars around
	MoveComp->bEnablePhysicsInteraction = false;

	// Camera a bit far back and high, like San Andreas
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 380.f; // the player's own choice follows in BeginPlay
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 70.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = FieldOfViewOnFoot;
	FollowCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	FollowCamera->PostProcessSettings.MotionBlurAmount = 0.f; // sharp on foot, only fast driving blurs

	// ---- Look: the model has its feet at height 0, so hang it at the bottom of the capsule ----
	Body = CreateDefaultSubobject<UHasanBodyComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocation(FVector(0.f, 0.f, -92.f));
}

void AHasanCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->JumpZVelocity = JumpHeightVelocity;

	const FCameraDistance& Distance = UAutoPlayerSettings::Get()->GetCameraOnFoot();
	CameraBoom->TargetArmLength = Distance.ArmLength;
	CameraBoom->SocketOffset.Z = Distance.Rise;

	// If a Blueprint child ever gets a skeletal mesh, that one is shown instead
	const bool bHasSkeletalMesh = GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr;
	Body->SetVisibility(!bHasSkeletalMesh);

	UE_LOG(LogAuto, Log, TEXT("Hasan is ready for work"));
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
	MakeAction(LookStickAction, TEXT("IA_LookStick_Code"), EInputActionValueType::Axis2D);
	MakeAction(JumpAction, TEXT("IA_Jump_Code"), EInputActionValueType::Boolean);
	MakeAction(SprintAction, TEXT("IA_Sprint_Code"), EInputActionValueType::Boolean);
	MakeAction(InteractAction, TEXT("IA_Interact_Code"), EInputActionValueType::Boolean);
	MakeAction(CameraAction, TEXT("IA_Camera_Code"), EInputActionValueType::Boolean);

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
		FEnhancedActionKeyMapping& Stick = Context->MapKey(LookStickAction, EKeys::Gamepad_Right2D);
		Stick.Modifiers.Add(DeadZone());
		Stick.Modifiers.Add(NegateY());
	}

	// Controller buttons sit where GTA players expect them
	// Jump: Space / X (Xbox) / Square (PlayStation)
	Context->MapKey(JumpAction, EKeys::SpaceBar);
	Context->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Left);

	// Sprint: hold Left Shift / hold A (Xbox) / Cross (PlayStation)
	Context->MapKey(SprintAction, EKeys::LeftShift);
	Context->MapKey(SprintAction, EKeys::Gamepad_FaceButton_Bottom);

	// Interact (get into a car): F / Y (Xbox) / Triangle (PlayStation)
	Context->MapKey(InteractAction, EKeys::F);
	Context->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Top);

	// Camera distance: V / View button (Xbox) / Share (PlayStation), like in GTA
	Context->MapKey(CameraAction, EKeys::V);
	Context->MapKey(CameraAction, EKeys::Gamepad_Special_Left);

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
	if (LookStickAction)
	{
		Input->BindAction(LookStickAction, ETriggerEvent::Triggered, this, &AHasanCharacter::LookStick);
	}
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AHasanCharacter::StartJump);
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
	if (CameraAction)
	{
		Input->BindAction(CameraAction, ETriggerEvent::Started, this, &AHasanCharacter::ChangeCamera);
	}
}

void AHasanCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller || bTumbling)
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

void AHasanCharacter::LookStick(const FInputActionValue& Value)
{
	// A stick stays pushed, so its speed must not depend on the frame rate (a mouse only reports movement)
	const FVector2D Axis = Value.Get<FVector2D>();
	const float Amount = CameraStickSpeed * GetWorld()->GetDeltaSeconds();
	AddControllerYawInput(static_cast<float>(Axis.X) * Amount);
	AddControllerPitchInput((bInvertLookY ? -1.f : 1.f) * static_cast<float>(Axis.Y) * Amount);
}

void AHasanCharacter::StartJump()
{
	if (!bTumbling && JumpCountdown < 0.f && GetCharacterMovement()->IsMovingOnGround())
	{
		// Bend the knees first. Short, so the button still feels direct, and shorter in a run
		JumpCountdown = GetVelocity().Size2D() > 260.0 ? 0.05f : 0.12f;
		Body->SetAboutToJump(true);
	}
}

void AHasanCharacter::Tumble(const FVector& LaunchVelocity)
{
	bTumbling = true;
	TumbleTime = 0.f;
	Body->SetTumbling(true);
	SetActorRotation(FRotator(0.f, LaunchVelocity.Rotation().Yaw, 0.f));

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->BrakingDecelerationWalking = RollingBraking;
	MoveComp->GroundFriction = RollingFriction;
	MoveComp->SetMovementMode(MOVE_Falling);
	MoveComp->Velocity = LaunchVelocity;
}

void AHasanCharacter::StartCameraFrom(float ArmLength, float Rise, float FieldOfView, float Blur)
{
	CameraBoom->TargetArmLength = ArmLength;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, Rise);
	FollowCamera->SetFieldOfView(FieldOfView);
	FollowCamera->PostProcessSettings.MotionBlurAmount = Blur;
	bCameraReturning = true;
	CameraReturnSpeed = 2.6f;
}

void AHasanCharacter::ChangeCamera()
{
	UAutoPlayerSettings::Get()->NextCameraOnFoot();
	bCameraReturning = true;
	CameraReturnSpeed = 8.f;
}

void AHasanCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (JumpCountdown >= 0.f)
	{
		JumpCountdown -= DeltaSeconds;
		if (JumpCountdown < 0.f)
		{
			Body->SetAboutToJump(false);
			if (!bTumbling && GetCharacterMovement()->IsMovingOnGround())
			{
				Jump();
			}
		}
	}

	if (bTumbling)
	{
		TumbleTime += DeltaSeconds;
		UCharacterMovementComponent* MoveComp = GetCharacterMovement();
		const bool bSlow = !MoveComp->IsFalling() && GetVelocity().Size2D() < 190.0;
		if ((bSlow && TumbleTime > 0.5f) || TumbleTime > 5.f)
		{
			Body->SetTumbling(false); // rolls onto his feet and gets up
			if (!Body->IsTumbling())
			{
				bTumbling = false;
				MoveComp->bOrientRotationToMovement = true;
				MoveComp->BrakingDecelerationWalking = NormalBraking;
				MoveComp->GroundFriction = NormalFriction;
			}
		}
	}

	if (bCameraReturning)
	{
		const FCameraDistance& Distance = UAutoPlayerSettings::Get()->GetCameraOnFoot();
		const float Speed = CameraReturnSpeed;
		float& Blur = FollowCamera->PostProcessSettings.MotionBlurAmount;
		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, Distance.ArmLength, DeltaSeconds, Speed);
		CameraBoom->SocketOffset.Z = FMath::FInterpTo(static_cast<float>(CameraBoom->SocketOffset.Z), Distance.Rise, DeltaSeconds, Speed);
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, FieldOfViewOnFoot, DeltaSeconds, Speed));
		Blur = FMath::FInterpTo(Blur, 0.f, DeltaSeconds, 5.f);
		if (FMath::Abs(CameraBoom->TargetArmLength - Distance.ArmLength) < 0.5f && Blur < 0.01f)
		{
			Blur = 0.f;
			bCameraReturning = false;
		}
	}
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
	if (!World || bTumbling || World->GetTimeSeconds() - ControlChangedTime < 0.4f)
	{
		return;
	}

	// Find the closest free car within EnterCarDistance
	AHasanCar* Closest = nullptr;
	float BestDistSq = FMath::Square(EnterCarDistance);

	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		AHasanCar* Car = *It;
		if (!Car || Car->HasDriver() || FMath::Abs(Car->GetSpeedKmh()) > 8.f)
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

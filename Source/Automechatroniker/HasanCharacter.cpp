// Grand Theft Automechatroniker

#include "HasanCharacter.h"
#include "Haul.h"
#include "AutoGameMode.h"
#include "Automechatroniker.h"
#include "HasanBalance.h"
#include "HasanBelly.h"
#include "HasanDrunk.h"
#include "HasanSkills.h"
#include "HasanBodyComponent.h"
#include "Explosive.h"
#include "HasanCar.h"
#include "HasanClimb.h"
#include "HasanCover.h"
#include "CarRadio.h"
#include "HasanEars.h"
#include "HasanHealth.h"
#include "HasanInstinct.h"
#include "HasanStyle.h"
#include "HasanSwim.h"
#include "HasanVelo.h"
#include "HasanChute.h"
#include "HasanPhone.h"
#include "HasanWallet.h"
#include "LootBag.h"
#include "TsueriLive.h"
#include "UsePlace.h"
#include "HasanMelee.h"
#include "HasanWeapons.h"
#include "Water.h"
#include "PersonActing.h"
#include "Police.h"
#include "PersonHit.h"
#include "GunSounds.h"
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
#include "Kismet/GameplayStatics.h"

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
	/** Aiming: close behind his right shoulder (cm) */
	constexpr float AimArm = 175.f;
	constexpr float AimRise = 88.f;
	constexpr float AimSide = 64.f;
	/** With the phone in his hand: how near, and how far beside him */
	constexpr float ReadArm = 235.f;
	constexpr float ReadSide = 52.f;
	/** When he rolls or lies on the road the camera goes down with him */
	constexpr float LowArm = 330.f;
	constexpr float LowRise = 18.f;

	// ---- How he stops: normally at once, after a jump from a car he slides and rolls ----
	constexpr float NormalBraking = 1100.f;
	constexpr float NormalFriction = 8.f;
	constexpr float RollingBraking = 650.f;
	constexpr float RollingFriction = 0.2f;

	/** The quick roll while he aims: seconds, and the speed of its first half (cm/s). Close to four metres */
	constexpr float RollLength = 0.74f;
	constexpr float RollSpeed = 640.f;
	constexpr float RollEndSpeed = 220.f;

	/** Speed of the world while the weapon wheel is open, and while he falls down */
	constexpr float WheelSlowness = 0.12f;
	constexpr float DownSlowness = 0.4f;
	/** Knocked out: seconds until he wakes up at the garage, in real time */
	constexpr float DownLength = 4.2f;
	/** How near he must be to the back of his car to open the trunk (cm) */
	constexpr double TrunkReach = 125.0;
	/** Falling: speeds up to this one do not hurt (cm/s), about four metres deep */
	constexpr float HarmlessFall = 900.f;
	/** From this one on he stumbles, about two metres and a half */
	constexpr float StumblingFall = 720.f;
	/** Part of his health (0..1): below it he limps */
	constexpr float BadlyHurt = 0.25f;
	/** With a body over his shoulder (cm/s) */
	constexpr float CarrySpeed = 120.f;
	constexpr float CarryRunSpeed = 220.f;
	/** The same with a television */
	constexpr float HaulSpeed = 145.f;
	constexpr float HaulRunSpeed = 250.f;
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

	Weapons = CreateDefaultSubobject<UHasanWeaponsComponent>(TEXT("Weapons"));
	Melee = CreateDefaultSubobject<UHasanMeleeComponent>(TEXT("Melee"));
	Health = CreateDefaultSubobject<UHasanHealthComponent>(TEXT("Health"));
	Instinct = CreateDefaultSubobject<UHasanInstinctComponent>(TEXT("Instinct"));
	Style = CreateDefaultSubobject<UHasanStyleComponent>(TEXT("Style"));
	Wallet = CreateDefaultSubobject<UHasanWalletComponent>(TEXT("Wallet"));
	Bag = CreateDefaultSubobject<ULootBagComponent>(TEXT("Bag"));
	Bag->SetupAttachment(Body);
	Belly = CreateDefaultSubobject<UHasanBellyComponent>(TEXT("Belly"));
	Skills = CreateDefaultSubobject<UHasanSkillsComponent>(TEXT("Skills"));
	Drunk = CreateDefaultSubobject<UHasanDrunkComponent>(TEXT("Drunk"));
	Haul = CreateDefaultSubobject<UHaulComponent>(TEXT("Haul"));
	Haul->SetupAttachment(Body);
	Phone = CreateDefaultSubobject<UHasanPhoneComponent>(TEXT("Phone"));
	Live = CreateDefaultSubobject<UTsueriLiveComponent>(TEXT("Live"));
	Climb = CreateDefaultSubobject<UHasanClimbComponent>(TEXT("Climb"));
	Swim = CreateDefaultSubobject<UHasanSwimComponent>(TEXT("Swim"));
	Velo = CreateDefaultSubobject<UHasanVeloComponent>(TEXT("Velo"));
	Chute = CreateDefaultSubobject<UHasanChuteComponent>(TEXT("Chute"));
	Cover = CreateDefaultSubobject<UHasanCoverComponent>(TEXT("Cover"));
	Balance = CreateDefaultSubobject<UHasanBalanceComponent>(TEXT("Balance"));
	Ears = CreateDefaultSubobject<UHasanEarsComponent>(TEXT("Ears"));
	Radio = CreateDefaultSubobject<UCarRadioComponent>(TEXT("Radio"));
}

void AHasanCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->JumpZVelocity = JumpHeightVelocity;

	const FCameraDistance& Distance = UAutoPlayerSettings::Get()->GetCameraOnFoot();
	CameraArm = Distance.ArmLength;
	CameraRise = Distance.Rise;
	UpdateCamera(0.f);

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
	MakeAction(AimAction, TEXT("IA_Aim_Code"), EInputActionValueType::Boolean);
	MakeAction(FireAction, TEXT("IA_Fire_Code"), EInputActionValueType::Boolean);
	MakeAction(ReloadAction, TEXT("IA_Reload_Code"), EInputActionValueType::Boolean);
	MakeAction(PhoneAction, TEXT("IA_Phone_Code"), EInputActionValueType::Boolean);
	MakeAction(PhoneDownAction, TEXT("IA_PhoneDown_Code"), EInputActionValueType::Boolean);
	MakeAction(PhoneOkAction, TEXT("IA_PhoneOk_Code"), EInputActionValueType::Boolean);
	MakeAction(PhoneBackAction, TEXT("IA_PhoneBack_Code"), EInputActionValueType::Boolean);
	MakeAction(SetOffAction, TEXT("IA_SetOff_Code"), EInputActionValueType::Boolean);
	MakeAction(SneakAction, TEXT("IA_Sneak_Code"), EInputActionValueType::Boolean);
	MakeAction(SurrenderAction, TEXT("IA_Surrender_Code"), EInputActionValueType::Boolean);
	MakeAction(CoverAction, TEXT("IA_Cover_Code"), EInputActionValueType::Boolean);
	MakeAction(InstinctAction, TEXT("IA_Instinct_Code"), EInputActionValueType::Boolean);
	MakeAction(NextWeaponAction, TEXT("IA_NextWeapon_Code"), EInputActionValueType::Boolean);
	MakeAction(LastWeaponAction, TEXT("IA_LastWeapon_Code"), EInputActionValueType::Boolean);
	MakeAction(WheelAction, TEXT("IA_WeaponWheel_Code"), EInputActionValueType::Boolean);
	MakeAction(TrunkAction, TEXT("IA_Trunk_Code"), EInputActionValueType::Boolean);
	MakeAction(SelectWeaponAction, TEXT("IA_SelectWeapon_Code"), EInputActionValueType::Axis1D);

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

	// Guns: right mouse button / LT aims, left mouse button / RT shoots, R / B reloads
	Context->MapKey(AimAction, EKeys::RightMouseButton);
	Context->MapKey(AimAction, EKeys::Gamepad_LeftTrigger);
	Context->MapKey(FireAction, EKeys::LeftMouseButton);
	Context->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
	Context->MapKey(ReloadAction, EKeys::R);
	Context->MapKey(ReloadAction, EKeys::Gamepad_FaceButton_Right);

	// Crouch: C / left stick pressed, like in GTA
	Context->MapKey(SneakAction, EKeys::C);
	Context->MapKey(SneakAction, EKeys::Gamepad_LeftThumbstick);

	// Hands up: H. On the controller it is D-pad down, as long as there are no bombs to set off
	Context->MapKey(SurrenderAction, EKeys::H);
	Context->MapKey(CoverAction, EKeys::Q);
	Context->MapKey(CoverAction, EKeys::Gamepad_RightShoulder);
	Context->MapKey(InstinctAction, EKeys::X);
	Context->MapKey(InstinctAction, EKeys::Gamepad_RightThumbstick);

	// His phone, like in GTA: arrow up / D-pad up
	Context->MapKey(PhoneAction, EKeys::Up);
	Context->MapKey(PhoneAction, EKeys::Gamepad_DPad_Up);
	Context->MapKey(PhoneDownAction, EKeys::Down);
	Context->MapKey(PhoneOkAction, EKeys::Enter);
	Context->MapKey(PhoneBackAction, EKeys::BackSpace);

	Context->MapKey(SetOffAction, EKeys::G);
	Context->MapKey(SetOffAction, EKeys::Gamepad_DPad_Down);

	// Choose a gun: hold Tab / LB (Xbox) / L1 (PlayStation) for the wheel, like in GTA 5. Or mouse wheel, or 1 to 9
	Context->MapKey(WheelAction, EKeys::Tab);
	Context->MapKey(WheelAction, EKeys::Gamepad_LeftShoulder);
	Context->MapKey(NextWeaponAction, EKeys::MouseScrollUp);
	Context->MapKey(LastWeaponAction, EKeys::MouseScrollDown);

	// The trunk of his car: E / D-pad right
	Context->MapKey(TrunkAction, EKeys::E);
	Context->MapKey(TrunkAction, EKeys::Gamepad_DPad_Right);
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero, EKeys::Hyphen, EKeys::Equals };
	static_assert(UE_ARRAY_COUNT(Numbers) == UHasanWeaponsComponent::NumSlots);
	for (int32 Index = 0; Index < UHasanWeaponsComponent::NumSlots; ++Index)
	{
		UInputModifierScalar* Number = NewObject<UInputModifierScalar>(Context);
		Number->Scalar = FVector(Index + 1.0, 1.0, 1.0);
		Context->MapKey(SelectWeaponAction, Numbers[Index]).Modifiers.Add(Number);
	}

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

	// Coming back from the car: never stay stuck in sprint or with a finger on the trigger
	StopSprint();
	StopAiming();
	StopFiring();
	EnterCarCountdown = -1.f;
	EndRoll();
	Weapons->CloseWheel(false);
	SetSlowMotion(false);
	CloseTrunk();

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
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AHasanCharacter::EndJump);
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
	if (AimAction)
	{
		Input->BindAction(AimAction, ETriggerEvent::Started, this, &AHasanCharacter::StartAiming);
		Input->BindAction(AimAction, ETriggerEvent::Completed, this, &AHasanCharacter::StopAiming);
	}
	if (FireAction)
	{
		Input->BindAction(FireAction, ETriggerEvent::Started, this, &AHasanCharacter::StartFiring);
		Input->BindAction(FireAction, ETriggerEvent::Completed, this, &AHasanCharacter::StopFiring);
	}
	if (ReloadAction)
	{
		Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &AHasanCharacter::ReloadWeapon);
	}
	if (SneakAction)
	{
		Input->BindAction(SneakAction, ETriggerEvent::Started, this, &AHasanCharacter::SwitchSneaking);
	}
	if (CoverAction)
	{
		Input->BindAction(CoverAction, ETriggerEvent::Started, this, &AHasanCharacter::UseCover);
	}
	if (InstinctAction)
	{
		Input->BindAction(InstinctAction, ETriggerEvent::Started, this, &AHasanCharacter::UseInstinct);
	}
	if (SurrenderAction)
	{
		Input->BindAction(SurrenderAction, ETriggerEvent::Started, this, &AHasanCharacter::SwitchSurrender);
	}
	if (PhoneAction && PhoneDownAction && PhoneOkAction && PhoneBackAction)
	{
		Input->BindAction(PhoneAction, ETriggerEvent::Started, this, &AHasanCharacter::UsePhone);
		Input->BindAction(PhoneDownAction, ETriggerEvent::Started, this, &AHasanCharacter::PhoneDown);
		Input->BindAction(PhoneOkAction, ETriggerEvent::Started, this, &AHasanCharacter::PhoneOk);
		Input->BindAction(PhoneBackAction, ETriggerEvent::Started, this, &AHasanCharacter::PhoneBack);
	}
	if (SetOffAction)
	{
		Input->BindAction(SetOffAction, ETriggerEvent::Started, this, &AHasanCharacter::SetOffBombs);
	}
	if (NextWeaponAction)
	{
		Input->BindAction(NextWeaponAction, ETriggerEvent::Started, this, &AHasanCharacter::NextWeapon);
	}
	if (LastWeaponAction)
	{
		Input->BindAction(LastWeaponAction, ETriggerEvent::Started, this, &AHasanCharacter::LastWeapon);
	}
	if (WheelAction)
	{
		Input->BindAction(WheelAction, ETriggerEvent::Started, this, &AHasanCharacter::OpenWheel);
		Input->BindAction(WheelAction, ETriggerEvent::Completed, this, &AHasanCharacter::CloseWheel);
	}
	if (TrunkAction)
	{
		Input->BindAction(TrunkAction, ETriggerEvent::Started, this, &AHasanCharacter::UseTrunk);
	}
	if (SelectWeaponAction)
	{
		Input->BindAction(SelectWeaponAction, ETriggerEvent::Started, this, &AHasanCharacter::SelectWeapon);
	}
}

void AHasanCharacter::EndJump()
{
	Chute->Release();
}

void AHasanCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller || (IsHelpless() && !Balance->IsReeling()) || DownTime >= 0.f || IsRolling() || IsClimbing())
	{
		return;
	}

	const FVector2D Axis = Value.Get<FVector2D>();
	if (Trunk.IsValid())
	{
		// Up and down in the menu
		if (FMath::Abs(Axis.Y) > 0.5 && TrunkStepPause <= 0.f)
		{
			StepInTrunk(Axis.Y > 0.0 ? -1 : 1);
			TrunkStepPause = 0.22f;
		}
		return;
	}

	if (Chute->IsFlying())
	{
		Chute->SetStick(Axis);
		return;
	}
	if (Velo->IsRiding())
	{
		Velo->SetStick(Axis);
		return;
	}
	if (Swim->IsSwimming())
	{
		Swim->SetStick(Axis);
		return;
	}

	// Walk relative to where the camera looks, ignoring up/down
	const FRotator YawOnly(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);

	const FVector Stick = (Forward * Axis.Y + Right * Axis.X).GetClampedToMaxSize(1.0);
	if (Balance->IsReeling())
	{
		Balance->SetStick(Stick);
		return;
	}
	if (Cover->IsOn())
	{
		Cover->SetStick(Stick);
		return;
	}
	if (Drunk->GetLevel() > 0.f)
	{
		AddMovementInput(Drunk->BendWay(Stick), 1.f);
		return;
	}
	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void AHasanCharacter::Look(const FInputActionValue& Value)
{
	if (Weapons->IsWheelOpen())
	{
		const FVector2D Way = Value.Get<FVector2D>();
		Weapons->PointWheel(FVector2D(Way.X, -Way.Y), /*bMouse*/ true);
		return;
	}
	AimHelp.NoteMouse();
	Velo->NoteLook();
	const FVector2D Axis = Value.Get<FVector2D>() * Weapons->GetLookSpeed();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(bInvertLookY ? -Axis.Y : Axis.Y);
}

void AHasanCharacter::LookStick(const FInputActionValue& Value)
{
	// A stick stays pushed, so its speed must not depend on the frame rate (a mouse only reports movement)
	const FVector2D Axis = Value.Get<FVector2D>();
	if (Weapons->IsWheelOpen())
	{
		Weapons->PointWheel(FVector2D(Axis.X, -Axis.Y), /*bMouse*/ false);
		return;
	}
	AimHelp.NoteStick(Axis);
	Velo->NoteLook();
	const float Amount = CameraStickSpeed * Weapons->GetLookSpeed() * AimHelp.GetStickSpeed() * GetWorld()->GetDeltaSeconds();
	AddControllerYawInput(static_cast<float>(Axis.X) * Amount);
	AddControllerPitchInput((bInvertLookY ? -1.f : 1.f) * static_cast<float>(Axis.Y) * Amount);
}

void AHasanCharacter::UpdateAimHelp(float DeltaSeconds)
{
	AController* Player = GetController();
	if (!Player)
	{
		return; // sits in a car, which asks for help itself
	}
	if (!Weapons->IsAiming() || Weapons->IsWheelOpen())
	{
		AimHelp.Stop();
		return;
	}
	FRotator View = Player->GetControlRotation();
	View += AimHelp.Update(GetWorld(), FollowCamera->GetComponentLocation(), View, this, DeltaSeconds);
	View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch), -85.0, 85.0);
	Player->SetControlRotation(View);
}

void AHasanCharacter::Rumble(const UWorld* World, float Strength, float Seconds)
{
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (Player && Strength > 0.02f && UAutoPlayerSettings::Get()->HasRumble())
	{
		// The big motor for blows, the small one for everything
		Player->PlayDynamicForceFeedback(FMath::Clamp(Strength, 0.f, 1.f), Seconds, Strength > 0.25f, true, Strength > 0.25f, true);
	}
}

void AHasanCharacter::ShakeCamera(float Strength)
{
	CameraShake = FMath::Min(1.2f, CameraShake + Strength * UAutoPlayerSettings::Get()->GetShake());
	Rumble(GetWorld(), 0.2f + Strength, 0.12f + 0.3f * FMath::Min(1.f, Strength));
}

void AHasanCharacter::SwitchSneaking()
{
	if (Velo->IsRiding())
	{
		return;
	}
	if (Swim->IsSwimming())
	{
		Swim->Dive();
		return;
	}
	if (bSneaking)
	{
		bSneaking = false;
	}
	else if (!Trunk.IsValid() && !IsHelpless() && !IsRolling() && DownTime < 0.f && !Body->IsBusyWithCar() && !Melee->IsHolding() && GetCharacterMovement()->IsMovingOnGround())
	{
		bSneaking = true;
		bSprinting = false;
	}
}

float AHasanCharacter::FindWalkSpeed() const
{
	if (Melee->IsFacing())
	{
		return Melee->GetSpeedLimit();
	}
	if (Phone->IsOpen())
	{
		return UHasanPhoneComponent::WalkSpeed;
	}
	const bool bLimping = Health->GetPart() < BadlyHurt;
	if (Weapons->IsFacingAim())
	{
		return bLimping || bSneaking ? 0.7f * AimWalkSpeed : AimWalkSpeed;
	}
	if (bSneaking)
	{
		return SneakSpeed;
	}
	if (bLimping)
	{
		return bSprinting ? LimpRunSpeed : LimpSpeed;
	}
	if (Melee->IsCarrying())
	{
		return bSprinting ? CarryRunSpeed : CarrySpeed;
	}
	if (Haul->IsCarrying())
	{
		return bSprinting ? HaulRunSpeed : HaulSpeed;
	}
	return !bSprinting ? WalkSpeed : Health->IsExhausted() ? JogSpeed : SprintSpeed * Belly->GetPace();
}

void AHasanCharacter::StartJump()
{
	Phone->Close();
	if (Trunk.IsValid())
	{
		SwapInTrunk();
		return;
	}
	if (Chute->Press())
	{
		return;
	}
	if (Velo->IsRiding())
	{
		Velo->Hop();
		return;
	}
	if (Swim->IsSwimming())
	{
		Swim->Rise();
		return;
	}
	if (Melee->IsCarrying() || Haul->IsCarrying())
	{
		return; // too heavy
	}
	if (Cover->IsOn())
	{
		// Over it, if it is not too high
		const FVector Over = Cover->GetWay();
		Cover->Leave();
		Climb->TryStart(Over, 105.f, false);
		return;
	}
	if (bSneaking && !Weapons->IsAiming())
	{
		bSneaking = false; // first up, then jump
		return;
	}
	if (!IsHelpless() && !IsRolling() && !IsClimbing() && DownTime < 0.f && JumpCountdown < 0.f && GetCharacterMovement()->IsMovingOnGround())
	{
		if (Weapons->IsAiming())
		{
			StartRoll();
			return;
		}
		if (Melee->IsGuarding() || Melee->IsHolding())
		{
			Melee->Dodge();
			return;
		}
		// Something in front of him? Then over it or up on it. The faster he runs the earlier he sees it
		const float Fast = static_cast<float>(GetVelocity().Size2D());
		if (!Body->IsBusyWithCar() && EnterCarCountdown < 0.f && Climb->TryStart(FindWay(), 105.f + 0.22f * Fast, Fast > 260.f))
		{
			bSneaking = false;
			return;
		}
		// Bend the knees first. Short, so the button still feels direct, and shorter in a run
		JumpCountdown = GetVelocity().Size2D() > 260.0 ? 0.05f : 0.12f;
		Body->SetAboutToJump(true);
	}
}

FVector AHasanCharacter::FindWay() const
{
	const FVector Stick = GetLastMovementInputVector().GetSafeNormal2D();
	return Stick.IsNearlyZero() ? GetActorForwardVector() : Stick;
}

bool AHasanCharacter::IsClimbing() const
{
	return Climb->IsClimbing();
}

void AHasanCharacter::StartRoll()
{
	if (Weapons->IsThrowing() || Health->GetStamina() < 0.05f)
	{
		return;
	}
	Health->UseStamina(14.f);
	const FVector Ahead = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector();
	const FVector Stick = GetLastMovementInputVector().GetSafeNormal2D();
	RollWay = Stick.IsNearlyZero() ? Ahead : Stick;
	// To the back he rolls backwards and keeps his eyes on the target
	bRollBackwards = FVector::DotProduct(RollWay, GetActorForwardVector()) < -0.5;
	RollTime = 0.f;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->BrakingDecelerationWalking = 0.f;
	MoveComp->GroundFriction = 0.f;
}

void AHasanCharacter::UpdateRoll(float DeltaSeconds)
{
	if (!IsRolling())
	{
		return;
	}
	RollTime += DeltaSeconds;
	if (RollTime >= RollLength || !Controller)
	{
		EndRoll();
		return;
	}

	const float Part = RollTime / RollLength;
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp->IsFalling())
	{
		const float Slower = FMath::SmoothStep(0.45f, 1.f, Part);
		MoveComp->Velocity = RollWay * FMath::Lerp(RollSpeed, RollEndSpeed, Slower);
	}
	const double Now = GetActorRotation().Yaw;
	const double Turn = FRotator::NormalizeAxis((bRollBackwards ? -RollWay : RollWay).Rotation().Yaw - Now);
	SetActorRotation(FRotator(0.0, Now + Turn * (1.0 - FMath::Exp(-22.0 * DeltaSeconds)), 0.0));

	const float Angle = 360.f * FMath::SmoothStep(0.02f, 0.88f, Part);
	const float Ball = FMath::SmoothStep(0.f, 0.2f, Part) * (1.f - FMath::SmoothStep(0.76f, 1.f, Part));
	Body->SetRoll(bRollBackwards ? -Angle : Angle, Ball);
}

void AHasanCharacter::EndRoll()
{
	if (IsRolling())
	{
		RollTime = -1.f;
		Body->SetRoll(0.f, 0.f);
		UCharacterMovementComponent* MoveComp = GetCharacterMovement();
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->BrakingDecelerationWalking = NormalBraking;
		MoveComp->GroundFriction = NormalFriction;
	}
}

void AHasanCharacter::Tumble(const FVector& LaunchVelocity)
{
	Climb->Cancel();
	EndRoll();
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

void AHasanCharacter::FallIntoWater()
{
	JumpCountdown = -1.f;
	Body->SetAboutToJump(false);
	EnterCarCountdown = -1.f;
	bTumbling = false;
	Body->SetTumbling(false);
	EndRoll();
	Balance->Stop();
	Cover->Leave();
	bSneaking = false;
	bSurrendered = false;
	Melee->Interrupt();
	if (Haul->IsCarrying())
	{
		Haul->PutDown();
	}
	StopAiming();
	StopFiring();
	CloseTrunk();
	Phone->Close();
}

bool AHasanCharacter::IsHelpless() const
{
	return bTumbling || Balance->IsBusy();
}

void AHasanCharacter::LoseControl()
{
	if (Weapons->IsWheelOpen())
	{
		Weapons->CloseWheel(/*bTake*/ false);
		SetSlowMotion(false);
	}
	CloseTrunk();
	EndRoll();
	StopAiming();
	StopFiring();
	JumpCountdown = -1.f;
	Body->SetAboutToJump(false);
	EnterCarCountdown = -1.f;
	bSneaking = false;
	bTumbling = false;
	Body->SetTumbling(false);
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->BrakingDecelerationWalking = 0.f;
	MoveComp->GroundFriction = 0.f;
}

void AHasanCharacter::FindFeet()
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = true;
	MoveComp->BrakingDecelerationWalking = NormalBraking;
	MoveComp->GroundFriction = NormalFriction;
}

void AHasanCharacter::TakeBlast(const FVector& Away, float Push)
{
	if (!Body->IsSitting())
	{
		Health->Hurt(130.f * FMath::Square(FMath::Clamp(Push, 0.f, 1.f)), 0.45f);
	}
	// Sitting in a car: the car takes care of him
	if (Push < 0.06f || !Controller || Body->IsBusyWithCar())
	{
		return;
	}
	FVector Flat = Away.GetSafeNormal2D();
	if (Flat.IsNearlyZero())
	{
		Flat = -GetActorForwardVector();
	}
	if (Push < 0.22f)
	{
		Balance->Push(Flat * (90.0 + 900.0 * Push));
		return;
	}
	Balance->Fall(Flat * (420.0 + 620.0 * Push) + FVector(0.0, 0.0, 230.0 + 330.0 * Push));
}

bool AHasanCharacter::TakeHit(const FPersonHit& Hit)
{
	if (DownTime >= 0.f || Body->IsSitting())
	{
		return false;
	}
	const bool bShot = Hit.Kind == EHitKind::Bullet || Hit.Kind == EHitKind::Pellet;
	if (!bShot && IsRolling())
	{
		return false;
	}
	const float Through = Melee->Defend(Hit);
	if (Through <= 0.f)
	{
		return false;
	}
	// The vest: only where it is, and only with what it is made for
	const double Shorter = 45.0 * Body->GetSneak() + Cover->GetDucked();
	const double HitHeight = Hit.Point.Z - GetActorLocation().Z;
	const bool bOnVest = Health->HasVest() && HitHeight > -6.0 - 0.8 * Shorter && HitHeight < 56.0 - Shorter;
	const bool bStopped = bShot && bOnVest;
	Health->Hurt(Hit.Damage * Through, bOnVest ? (bShot ? 0.85f : 0.5f) : 0.f);
	if (bStopped && !Health->HasVest())
	{
		Weapons->Say(TEXT("The vest is shot to pieces"));
	}
	ShakeCamera(bShot ? 0.3f : 0.15f + 0.02f * Hit.Damage * Through);
	if (AGore* Gore = AGore::Get(GetWorld()))
	{
		if (bShot && !bStopped)
		{
			Gore->Hit(Hit.Point, Hit.Way, 0.9f, this);
		}
		else if (!bShot && Hit.Damage * Through > 5.f)
		{
			Gore->Drip(Hit.Point, Hit.Way * 120.0 + FVector(0.0, 0.0, 60.0), 3, 0.7f);
		}
	}
	if (!bStopped && (bShot || Hit.Damage * Through > 9.f))
	{
		Body->AddWound(Hit.Point, bShot ? 3.4f : 1.8f);
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), bStopped ? EGunSound::PunchHeavy : bShot ? EGunSound::Flesh : Hit.bHeavy ? EGunSound::PunchHeavy : EGunSound::Punch, Hit.Point, Through < 1.f ? 0.5f : 0.9f);
	if (FMath::FRand() < 0.4f)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::PainMale, Hit.Point, 0.6f);
	}
	if (Body->IsBusyWithCar())
	{
		return true;
	}
	if (!bShot || Hit.Push * Through > 100.f)
	{
		// A light blow he takes standing, after a heavy one he has to find his feet again
		Balance->Push(Hit.Way.GetSafeNormal2D() * (Hit.Push * 0.7f * Through));
	}
	if (IsHelpless())
	{
		return true;
	}
	if (!Melee->IsStriking() && !Weapons->IsFacingAim())
	{
		Body->Acting->Start(Through < 1.f ? EPersonMove::FlinchBack : bShot || Hit.bHeavy ? EPersonMove::FlinchLow : EPersonMove::FlinchHigh, 0.36f, FMath::RandBool());
	}
	return true;
}

void AHasanCharacter::UpdateSteps()
{
	if (Swim->IsSwimming() || Velo->IsRiding() || Chute->IsFlying())
	{
		LastStep = Body->GetStepCount();
		return;
	}
	if (LastStep == Body->GetStepCount())
	{
		return;
	}
	LastStep = Body->GetStepCount();
	if (AGore* Gore = AGore::Find(GetWorld()))
	{
		const bool bLeft = LastStep % 2 == 0;
		Gore->Step(Feet[bLeft ? 0 : 1], Body->GetFootPlace(bLeft), GetActorForwardVector(), bLeft);
	}
}

void AHasanCharacter::StartCameraFrom(const FVector& Place, const FVector& Velocity, float ArmLength, float Rise, float FieldOfView, float Blur)
{
	CameraArm = ArmLength;
	CameraRise = Rise;
	CameraView = FieldOfView;
	CameraZoom = 0.f;
	CameraLow = 0.f;
	CameraZoomSpeed = 0.f;
	CameraHop = FVector::ZeroVector;
	UpdateCamera(0.f);

	// The arm trails behind him as if he had been flying for a while, and the rest of the way to the old picture is a glide
	CameraBoom->bEnableCameraLag = false;
	CameraBoom->TargetOffset = Velocity / -CameraBoom->CameraLagSpeed;
	CameraBoom->TickComponent(0.f, LEVELTICK_All, nullptr);
	CameraBoom->TargetOffset = FVector::ZeroVector;
	CameraBoom->bEnableCameraLag = true;
	CameraHop = Place - FollowCamera->GetComponentLocation();
	CameraHopAge = 0.f;
	UpdateCamera(0.f);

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
			if (!IsHelpless() && GetCharacterMovement()->IsMovingOnGround())
			{
				Jump();
				Health->UseStamina(6.f);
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

	UpdateRoll(DeltaSeconds);
	Climb->Update(DeltaSeconds);
	Swim->Update(DeltaSeconds);
	Velo->Update(DeltaSeconds);
	Chute->Update(DeltaSeconds);
	Balance->Update(DeltaSeconds);
	Cover->Update(DeltaSeconds);
	if (Controller && !Velo->IsRiding() && !Chute->IsFlying() && !IsClimbing() && !IsHelpless() && DownTime < 0.f && GetCharacterMovement()->IsFalling() && GetVelocity().Z < 180.0 && GetVelocity().Z > -650.0)
	{
		// In the air he grabs an edge by himself, if the stick points there
		const FVector Stick = GetLastMovementInputVector();
		if (Stick.Size2D() > 0.4)
		{
			Climb->TryStart(Stick, 78.f, false);
		}
	}

	if (EnterCarCountdown >= 0.f)
	{
		EnterCarCountdown -= DeltaSeconds;
		if (CameraZoom < 0.01f || EnterCarCountdown < 0.f)
		{
			EnterCarCountdown = -1.f;
			GetIntoCar();
		}
	}

	bSneaking = bSneaking && !IsHelpless() && DownTime < 0.f && !Body->IsBusyWithCar() && !Melee->IsHolding();
	Body->SetPadding(Health->HasVest() ? 1.6f + 0.8f * Health->GetVest() : 0.f);
	Body->SetSneaking((bSneaking || Cover->IsLow()) && !IsRolling());
	Body->SetLimping(DownTime < 0.f && Health->GetPart() < BadlyHurt ? 1.f : 0.f);

	UpdatePace();
	UpdateSteps();
	UpdateTrunk(DeltaSeconds);
	UpdateHealth(DeltaSeconds);
	UpdateSurrender();
	UpdateFacing(DeltaSeconds);
	UpdateAimHelp(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
}

// ---------------------------------------------------------------------------------------------
// Health
// ---------------------------------------------------------------------------------------------

void AHasanCharacter::Landed(const FHitResult& Hit)
{
	// Knee-deep water already takes a part of it
	const double InWater = Water::GetDepth(GetWorld(), GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	const float Fall = static_cast<float>(-GetCharacterMovement()->Velocity.Z * FMath::Clamp(1.0 - InWater / 130.0, 0.2, 1.0));
	Super::Landed(Hit);
	Health->Hurt((Fall - HarmlessFall) * 0.12f);
	if (Fall > 2600.f)
	{
		// Out of the sky, without a parachute
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Burst(Hit.ImpactPoint + FVector(0.0, 0.0, 20.0), FVector::UpVector, 2.f);
			Gore->AddPool(Hit.ImpactPoint, 130.f, 3.f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Splat, GetActorLocation(), 1.f);
		ShakeCamera(0.9f);
	}
	if (Fall > 0.5f * (HarmlessFall + StumblingFall) && !bTumbling)
	{
		Balance->Fall(GetVelocity().GetSafeNormal2D() * FMath::Max(120.0, 0.7 * GetVelocity().Size2D()) - FVector(0.0, 0.0, 0.25 * Fall));
	}
	else if (Fall > StumblingFall && !bTumbling)
	{
		// Too deep to stand it: he runs on after his own weight
		Balance->Push(GetActorForwardVector() * FMath::Max(80.0, 0.16 * Fall - 0.35 * GetVelocity().Size2D()));
	}
}

void AHasanCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Instinct->Stop();
	SetSlowMotion(false);
	Super::EndPlay(EndPlayReason);
}

void AHasanCharacter::SetSlowMotion(bool bSlow)
{
	bSlowMotion = bSlow;
	UpdatePace();
}

void AHasanCharacter::SetFlying(bool bNewFlying)
{
	bFlying = bNewFlying;
	UpdatePace();
}

void AHasanCharacter::UpdatePace()
{
	const float Wanted = bSlowMotion ? (DownTime >= 0.f ? DownSlowness : WheelSlowness) : Instinct->IsOn() || bFlying ? UHasanInstinctComponent::Slowness : 1.f;
	if (Wanted != WorldPace && GetWorld())
	{
		WorldPace = Wanted;
		UGameplayStatics::SetGlobalTimeDilation(this, Wanted);
	}
}

void AHasanCharacter::UseCover()
{
	Phone->Close();
	if (Cover->IsOn())
	{
		Cover->Leave();
		return;
	}
	if (Trunk.IsValid() || IsHelpless() || IsRolling() || IsClimbing() || DownTime >= 0.f || Body->IsBusyWithCar() || EnterCarCountdown >= 0.f || Melee->IsCarrying() || Haul->IsCarrying() || Weapons->IsWheelOpen() || Velo->IsRiding() || Chute->IsFlying())
	{
		return;
	}
	Cover->Switch(FindWay());
}

void AHasanCharacter::UseInstinct()
{
	Instinct->Switch();
	UpdatePace();
}

AHasanCar* AHasanCharacter::GetCar() const
{
	return Cast<AHasanCar>(GetAttachParentActor());
}

void AHasanCharacter::UpdateHealth(float DeltaSeconds)
{
	const float RealSeconds = DeltaSeconds / FMath::Max(0.01f, GetActorTimeDilation());
	WakingUp = FMath::Max(0.f, WakingUp - RealSeconds / 1.4f);
	Health->SetRunning(bSprinting && Controller && !Velo->IsRiding() && !Health->IsExhausted() && !Weapons->IsFacingAim() && !IsRolling()
		&& (Swim->IsSwimming() ? GetVelocity().Size() > WalkSpeed : GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Size2D() > WalkSpeed + 80.f), Belly->GetEffort() * Skills->GetEffort());
	if (!Health->IsDown() && !bArrested)
	{
		return;
	}
	if (DownTime < 0.f)
	{
		Weapons->CloseWheel(false);
		SetSlowMotion(false);
		CloseTrunk();
		EndRoll();
		Climb->Cancel();
		DownTime = 0.f;
		SetSlowMotion(true);
		StopAiming();
		StopFiring();
		StopSprint();
		EnterCarCountdown = -1.f;
		UE_LOG(LogAuto, Log, TEXT("Hasan is %s"), bArrested ? TEXT("arrested") : TEXT("knocked out"));
		if (!bArrested)
		{
			UHasanPhoneComponent::Report(GetWorld(), EDeed::Knockout, GetActorLocation());
		}
	}
	DownTime += RealSeconds;
	Weapons->PutAwayFor(0.5f);
	if (!bArrested && !Body->IsBusyWithCar() && !Balance->IsFallen())
	{
		Balance->Fall(GetVelocity());
	}
	if (DownTime > 2.f)
	{
		SetSlowMotion(false);
	}
	if (DownTime < DownLength)
	{
		return;
	}

	// ---- Next morning at the garage ----
	Swim->Stop();
	Velo->Stop();
	Chute->TakeOff();
	Balance->Stop();
	// The notes in his pocket are gone. Whoever gives up by himself keeps most of them
	Wallet->LoseCash(bArrested && bSurrendered ? 0.3f : 1.f);
	Bag->Clear(); // whoever found him also found that
	if (AAutoGameMode* Game = GetWorld()->GetAuthGameMode<AAutoGameMode>())
	{
		Game->BringHome(this);
	}
	if (bArrested)
	{
		// They keep what everybody can see. As long as there is no shop to buy new ones, he finds it in his trunk again
		for (int32 Slot = 0; Slot < UHasanWeaponsComponent::NumSlots; ++Slot)
		{
			if (UHasanWeaponsComponent::IsLong(Slot) && Weapons->GetPlace(Slot) == EWeaponPlace::OnHasan)
			{
				Weapons->MoveTo(Slot, EWeaponPlace::InTrunk);
			}
		}
	}
	bArrested = false;
	bSurrendered = false;
	bTumbling = false;
	Body->SetTumbling(false);
	Health->Heal();
	Health->TakeOffVest();
	Health->Protect(2.f);
	Body->Wash();
	DownTime = -1.f;
	WakingUp = 1.f;
}

// ---------------------------------------------------------------------------------------------
// The trunk of his car
// ---------------------------------------------------------------------------------------------

AHasanCar* AHasanCharacter::FindTrunk() const
{
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (It->IsOwnedByHasan() && !It->IsWrecked() && !It->HasDriver() && FMath::Abs(It->GetSpeedKmh()) < 2.f
			&& (It->GetTrunkPlace() - GetActorLocation()).Size2D() < TrunkReach)
		{
			return *It;
		}
	}
	return nullptr;
}

void AHasanCharacter::UsePhone()
{
	if (Trunk.IsValid())
	{
		StepInTrunk(-1);
	}
	else if (Phone->IsOpen())
	{
		Phone->Step(-1);
	}
	else if (Phone->Open())
	{
		bSneaking = false;
		StopAiming();
		StopFiring();
		StopSprint();
	}
}

void AHasanCharacter::PhoneDown()
{
	if (Trunk.IsValid())
	{
		StepInTrunk(1);
		return;
	}
	Phone->Step(1);
}

void AHasanCharacter::PhoneOk()
{
	Phone->Confirm();
}

void AHasanCharacter::PhoneBack()
{
	if (Phone->IsOpen())
	{
		Phone->GoBack();
	}
}

void AHasanCharacter::UseTrunk()
{
	if (Trunk.IsValid())
	{
		CloseTrunk();
		return;
	}
	if (Phone->IsOpen())
	{
		Phone->Confirm();
		return;
	}
	if (Melee->IsCarrying())
	{
		Melee->PutDown();
		return;
	}
	if (Haul->IsCarrying())
	{
		// Somebody wants it, or something small lies beside it. Otherwise it goes down
		if (IsFrozen() || !UsePlaces::Use(*this))
		{
			Haul->PutDown();
		}
		return;
	}
	AHasanCar* Car = Velo->IsRiding() ? nullptr : FindTrunk();
	if (!Car && DownTime < 0.f && !IsHelpless() && !IsRolling() && EnterCarCountdown < 0.f && !Weapons->IsWheelOpen())
	{
		UsePlaces::Use(*this);
		return;
	}
	if (!Car || IsHelpless() || IsRolling() || DownTime >= 0.f || EnterCarCountdown >= 0.f || Weapons->IsWheelOpen() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}
	Cover->Leave();
	Trunk = Car;
	TrunkTime = 0.f;
	TrunkStepPause = 0.3f;
	GetCharacterMovement()->StopMovementImmediately();
	StopAiming();
	StopFiring();
	StopSprint();
}

void AHasanCharacter::CloseTrunk()
{
	if (AHasanCar* Car = Trunk.Get())
	{
		Car->OpenTrunk(false);
		Body->SetReach(0.f);
	}
	Trunk = nullptr;
}

void AHasanCharacter::StepInTrunk(int32 Step)
{
	constexpr int32 Rows = VestRow;
	static_assert(VestRow == UHasanWeaponsComponent::NumSlots, "The vest comes below the last weapon");
	do
	{
		TrunkSlot = (TrunkSlot - 1 + Step + Rows) % Rows + 1;
	}
	while (TrunkSlot != VestRow && Weapons->GetPlace(TrunkSlot) == EWeaponPlace::None && Step != 0);
}

void AHasanCharacter::SwapInTrunk()
{
	if (TrunkTime > 0.5f && TrunkSlot == VestRow)
	{
		// As long as there is no shop there is always a new one in the trunk
		if (Health->GetVest() >= 1.f)
		{
			Health->TakeOffVest();
		}
		else
		{
			Health->PutOnVest();
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, GetActorLocation() + GetActorForwardVector() * 30.0, 0.6f);
	}
	else if (TrunkTime > 0.5f)
	{
		Weapons->MoveTo(TrunkSlot, Weapons->GetPlace(TrunkSlot) == EWeaponPlace::InTrunk ? EWeaponPlace::OnHasan : EWeaponPlace::InTrunk);
	}
}

void AHasanCharacter::UpdateTrunk(float DeltaSeconds)
{
	Body->SetAttentive(Trunk.IsValid() || bFrozen);
	bAtTrunk = Controller && !Velo->IsRiding() && !Trunk.IsValid() && !IsHelpless() && DownTime < 0.f && FindTrunk() != nullptr;
	AHasanCar* Car = Trunk.Get();
	if (!Car)
	{
		return;
	}
	if (Car->IsWrecked() || IsHelpless() || (Car->GetTrunkPlace() - GetActorLocation()).Size2D() > TrunkReach + 60.0)
	{
		CloseTrunk();
		return;
	}
	const float Before = TrunkTime;
	TrunkTime += DeltaSeconds;
	TrunkStepPause -= DeltaSeconds;
	Weapons->PutAwayFor(0.25f);
	if (Before < 0.32f && TrunkTime >= 0.32f)
	{
		Car->OpenTrunk(true);
	}

	// He turns to the car, and his hand goes up with the tailgate
	const double Now = GetActorRotation().Yaw;
	const double Turn = FRotator::NormalizeAxis((Car->GetActorLocation() - GetActorLocation()).Rotation().Yaw - Now);
	SetActorRotation(FRotator(0.0, Now + Turn * (1.0 - FMath::Exp(-10.0 * DeltaSeconds)), 0.0));
	// The right hand: there may be a gun in the left one
	Body->SetDoorSide(1.f);
	Body->SetHandTarget(Car->HatchMesh, FVector(-189.0, 12.0, 27.0));
	Body->SetReach(FMath::Clamp(TrunkTime / 0.28f, 0.f, 1.f) * FMath::Clamp((0.85f - TrunkTime) / 0.3f, 0.f, 1.f));
}

void AHasanCharacter::OpenWheel()
{
	Phone->Close();
	if (Controller && !Velo->IsRiding() && !Trunk.IsValid() && DownTime < 0.f && !IsHelpless())
	{
		Weapons->OpenWheel();
		SetSlowMotion(true);
	}
}

void AHasanCharacter::CloseWheel()
{
	if (Weapons->IsWheelOpen())
	{
		Weapons->CloseWheel(/*bTake*/ true);
		SetSlowMotion(false);
	}
}

void AHasanCharacter::UpdateFacing(float DeltaSeconds)
{
	if (!Controller || IsHelpless() || IsRolling() || IsClimbing() || Swim->IsSwimming() || Velo->IsRiding() || Chute->IsFlying() || Trunk.IsValid() || (Cover->IsOn() && !Cover->IsPeeking()))
	{
		return;
	}
	const bool bFacing = Weapons->IsFacingAim() || Melee->IsFacing();
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = !bFacing;
	MoveComp->MaxWalkSpeed = FindWalkSpeed() * Bag->GetSpeedPart() * Swim->GetWadePace();
	if (bFacing)
	{
		const double Now = GetActorRotation().Yaw;
		const double Turn = FRotator::NormalizeAxis((Weapons->IsFacingAim() ? Controller->GetControlRotation().Yaw : static_cast<double>(Melee->GetFacingYaw())) - Now);
		SetActorRotation(FRotator(0.0, Now + Turn * (1.0 - FMath::Exp(-15.0 * DeltaSeconds)), 0.0));
	}
}

void AHasanCharacter::UpdateCamera(float DeltaSeconds)
{
	if (bCameraReturning)
	{
		const FCameraDistance& Distance = UAutoPlayerSettings::Get()->GetCameraOnFoot();
		const float Speed = CameraReturnSpeed;
		float& Blur = FollowCamera->PostProcessSettings.MotionBlurAmount;
		CameraArm = FMath::FInterpTo(CameraArm, Distance.ArmLength, DeltaSeconds, Speed);
		CameraRise = FMath::FInterpTo(CameraRise, Distance.Rise, DeltaSeconds, Speed);
		CameraView = FMath::FInterpTo(CameraView, FieldOfViewOnFoot, DeltaSeconds, Speed);
		Blur = FMath::FInterpTo(Blur, 0.f, DeltaSeconds, 5.f);
		if (FMath::Abs(CameraArm - Distance.ArmLength) < 0.5f && Blur < 0.01f)
		{
			Blur = 0.f;
			bCameraReturning = false;
		}
	}

	// Aiming: closer, to the right, and a narrower view. The same glide at every frame rate
	const float WantedZoom = Weapons->GetCameraZoom();
	constexpr float ZoomStiffness = 17.f; // a spring without overshoot: starts and ends softly
	const float ZoomLeft = CameraZoom - WantedZoom;
	const float ZoomStep = (CameraZoomSpeed + ZoomStiffness * ZoomLeft) * DeltaSeconds;
	const float ZoomFade = FMath::Exp(-ZoomStiffness * DeltaSeconds);
	CameraZoom = FMath::Clamp(WantedZoom + (ZoomLeft + ZoomStep) * ZoomFade, 0.f, 1.f);
	CameraZoomSpeed = (CameraZoomSpeed - ZoomStiffness * ZoomStep) * ZoomFade;
	if (WantedZoom <= 0.f && CameraZoom < 0.002f)
	{
		CameraZoom = 0.f;
		CameraZoomSpeed = 0.f;
	}
	if (WantedZoom > 0.f)
	{
		ZoomView = Weapons->GetAimFieldOfView();
	}
	// Rolling or knocked out: back and down, so that he stays in the picture, and then up again with him
	const bool bLow = DownTime >= 0.f || Balance->IsFallen() || (IsRolling() && RollTime < 0.72f * RollLength);
	CameraLow = FMath::FInterpConstantTo(CameraLow, bLow ? 1.f : 0.f, DeltaSeconds, bLow ? 4.5f : 3.f);
	const float Low = FMath::SmoothStep(0.f, 1.f, CameraLow);
	CameraRead = FMath::FInterpTo(CameraRead, Phone->IsOpen() ? 1.f : 0.f, DeltaSeconds, 5.f);
	CameraBoom->TargetArmLength = FMath::Lerp(FMath::Lerp(FMath::Lerp(CameraArm, ReadArm, CameraRead), AimArm, CameraZoom), FMath::Max(CameraArm, LowArm), Low);
	CameraBoom->SocketOffset = FVector(0.0, FMath::Max(AimSide * FMath::Min(1.f, CameraZoom * 1.6f), ReadSide * CameraRead) * (1.f - Low), FMath::Lerp(FMath::Lerp(CameraRise, AimRise, CameraZoom) - 24.f * Body->GetSneak(), LowRise, Low));
	if (Chute->GetView() > 0.001f)
	{
		// Far enough back that the whole parachute fits
		CameraBoom->TargetArmLength = FMath::Lerp(CameraBoom->TargetArmLength, 1150.f, Chute->GetView());
		CameraBoom->SocketOffset.Z = FMath::Lerp(CameraBoom->SocketOffset.Z, 210.0, static_cast<double>(Chute->GetView()));
	}
	FollowCamera->SetFieldOfView(FMath::Lerp(FMath::Lerp(CameraView, ZoomView, CameraZoom), CameraView, Low));

	if (!CameraHop.IsNearlyZero())
	{
		constexpr float HopTime = 0.9f;
		CameraHopAge += DeltaSeconds;
		const float Part = FMath::Clamp(CameraHopAge / HopTime, 0.f, 1.f);
		const FVector Hop = CameraHop * (1.0 - Part * Part * (3.0 - 2.0 * Part));
		FollowCamera->SetRelativeLocation(GetControlRotation().Quaternion().Inverse().RotateVector(Hop));
		if (Part >= 1.f)
		{
			CameraHop = FVector::ZeroVector;
		}
	}

	// After some beers the whole picture sways, and the colours do not stay together
	const float Swaying = Drunk->GetLevel();
	FPostProcessSettings& Picture = FollowCamera->PostProcessSettings;
	if (Swaying > 0.01f || Picture.bOverride_SceneFringeIntensity)
	{
		Picture.bOverride_SceneFringeIntensity = Swaying > 0.01f;
		Picture.SceneFringeIntensity = Drunk->GetFringe();
		FollowCamera->SetRelativeRotation(Swaying > 0.01f ? Drunk->GetSway(1.f - 0.6f * CameraZoom) : FRotator::ZeroRotator);
	}

	// An explosion shakes the picture for a moment
	if (CameraShake > 0.f)
	{
		ShakeTime += DeltaSeconds;
		CameraShake = CameraShake < 0.01f ? 0.f : CameraShake * FMath::Exp(-4.5f * DeltaSeconds);
		const float Much = 2.2f * CameraShake;
		FollowCamera->SetRelativeRotation(FRotator(Much * FMath::Sin(ShakeTime * 47.f), 0.7f * Much * FMath::Sin(ShakeTime * 39.f + 1.f), 0.8f * Much * FMath::Sin(ShakeTime * 31.f + 2.f)));
	}
}

void AHasanCharacter::StartAiming()
{
	if (Trunk.IsValid())
	{
		CloseTrunk();
		return;
	}
	if (Phone->IsOpen())
	{
		Phone->GoBack();
		return;
	}
	if (Chute->IsFlying())
	{
		return;
	}
	if (Velo->IsRiding())
	{
		Velo->SetFrontBrake(true);
		return;
	}
	Belly->Drop();
	Weapons->SetAiming(true);
	Melee->SetGuard(true);
}

void AHasanCharacter::StopAiming()
{
	Velo->SetFrontBrake(false);
	Weapons->SetAiming(false);
	Melee->SetGuard(false);
}

void AHasanCharacter::StartFiring()
{
	if (Trunk.IsValid())
	{
		SwapInTrunk();
		return;
	}
	if (Phone->IsOpen())
	{
		Phone->Confirm();
		return;
	}
	if (Weapons->IsWheelOpen() || DownTime >= 0.f || Chute->IsFlying())
	{
		return;
	}
	if (Velo->IsRiding())
	{
		Velo->RingBell();
		return;
	}
	Belly->Drop();
	if (Melee->IsInCharge())
	{
		Melee->Press();
		return;
	}
	Weapons->SetTrigger(true);
}

void AHasanCharacter::StopFiring()
{
	Melee->Release();
	Weapons->SetTrigger(false);
}

void AHasanCharacter::ReloadWeapon()
{
	if (Trunk.IsValid())
	{
		CloseTrunk();
		return;
	}
	if (Phone->IsOpen())
	{
		Phone->GoBack();
		return;
	}
	Weapons->Reload();
}

void AHasanCharacter::SetOffBombs()
{
	if (Phone->IsOpen() || Trunk.IsValid())
	{
		PhoneDown(); // D-pad down
		return;
	}
	const APolice* Police = APolice::Find(GetWorld());
	if (AExplosive::CountStickies(GetWorld()) == 0 && ((Police && Police->GetStars() > 0) || bSurrendered))
	{
		SwitchSurrender();
		return;
	}
	Weapons->SetOffBombs();
}

void AHasanCharacter::SwitchSurrender()
{
	if (bSurrendered)
	{
		bSurrendered = false;
	}
	else if (!Trunk.IsValid() && !IsHelpless() && !IsRolling() && !IsClimbing() && DownTime < 0.f && !Body->IsBusyWithCar() && !Velo->IsRiding() && EnterCarCountdown < 0.f && GetCharacterMovement()->IsMovingOnGround())
	{
		Melee->Interrupt();
		StopAiming();
		StopFiring();
		StopSprint();
		bSneaking = false;
		Cover->Leave();
		bSurrendered = true;
	}
}

void AHasanCharacter::WorkOn(const FVector& Thing)
{
	WorkTime = 0.12f;
	WorkHigh = Thing.Z - GetActorLocation().Z;
	const float Wanted = static_cast<float>((Thing - GetActorLocation()).Rotation().Yaw);
	const FRotator Now = GetActorRotation();
	SetActorRotation(FRotator(0.0, FMath::FixedTurn(static_cast<float>(Now.Yaw), Wanted, 300.f * GetWorld()->GetDeltaSeconds()), 0.0));
}

bool AHasanCharacter::AreHandsBusy() const
{
	return WorkTime > 0.f || Velo->IsRiding() || Chute->IsFlying() || Phone->IsOpen() || bFrozen || Haul->IsCarrying() || Belly->IsEating();
}

void AHasanCharacter::UpdateSurrender()
{
	if (WorkTime > 0.f)
	{
		WorkTime -= GetWorld()->GetDeltaSeconds();
		Weapons->PutAwayFor(0.4f);
		Body->Acting->SetAct(WorkHigh < -45.0 ? EPersonAct::Wrench : WorkHigh < -4.0 ? EPersonAct::BendOver : EPersonAct::Fiddle);
	}
	if (Haul->IsCarrying())
	{
		Weapons->PutAwayFor(0.4f);
		Body->Acting->SetAct(EPersonAct::Haul);
	}
	if (Belly->IsChewing())
	{
		if (!Body->IsSitting())
		{
			Weapons->PutAwayFor(0.4f);
		}
		Body->Acting->SetAct(EPersonAct::Eat);
	}
	else if (Body->IsSitting() && Body->Acting->GetAct() == EPersonAct::Eat)
	{
		Body->Acting->SetAct(EPersonAct::None);
	}
	if (Phone->IsOpen())
	{
		Body->Acting->SetAct(EPersonAct::Read);
	}
	if (bFrozen)
	{
		Weapons->PutAwayFor(0.4f);
		Health->Protect(0.3f);
		if (!IsHelpless() && !Body->IsBusyWithCar())
		{
			Body->Acting->SetAct(SceneAct);
		}
	}
	const bool bRaised = bSurrendered || (bArrested && DownTime >= 0.f);
	if (bSurrendered && (Weapons->IsAiming() || Body->IsBusyWithCar() || IsHelpless() || GetVelocity().Size2D() > 260.0 || GetCharacterMovement()->IsFalling()))
	{
		bSurrendered = false; // changed his mind
	}
	if (bRaised && !Body->IsBusyWithCar())
	{
		Weapons->PutAwayFor(0.4f);
		Body->Acting->SetAct(EPersonAct::HandsUp);
	}
}

void AHasanCharacter::Freeze(bool bNewFrozen)
{
	bFrozen = bNewFrozen;
	SceneAct = EPersonAct::None;
	if (!bFrozen)
	{
		EnableInput(nullptr);
		return;
	}
	DisableInput(nullptr);
	StopSprint();
	StopAiming();
	StopFiring();
	EnterCarCountdown = -1.f;
	EndRoll();
	Weapons->CloseWheel(false);
	SetSlowMotion(false);
	CloseTrunk();
	Phone->Close();
	Cover->Leave();
	Climb->Cancel();
	Melee->Interrupt();
	bSneaking = false;
	bSurrendered = false;
	GetCharacterMovement()->StopMovementImmediately();
}

void AHasanCharacter::GetArrested()
{
	if (DownTime < 0.f)
	{
		bArrested = true;
		Melee->Interrupt();
		UHasanPhoneComponent::Report(GetWorld(), EDeed::Arrest, GetActorLocation());
	}
}

void AHasanCharacter::NextWeapon()
{
	if (Trunk.IsValid())
	{
		StepInTrunk(-1);
		return;
	}
	if (Phone->IsOpen())
	{
		Phone->Step(-1);
		return;
	}
	Weapons->SelectNext(1);
}

void AHasanCharacter::LastWeapon()
{
	if (Trunk.IsValid())
	{
		StepInTrunk(1);
		return;
	}
	if (Phone->IsOpen())
	{
		Phone->Step(1);
		return;
	}
	Weapons->SelectNext(-1);
}

void AHasanCharacter::SelectWeapon(const FInputActionValue& Value)
{
	Phone->Close();
	Weapons->Select(FMath::RoundToInt32(Value.Get<float>()) - 1);
}

void AHasanCharacter::StartSprint()
{
	if (Trunk.IsValid())
	{
		SwapInTrunk();
		return;
	}
	if (Phone->IsOpen())
	{
		// A means "this one". On the keyboard the same action is Shift: he wants to get away
		const APlayerController* Player = Cast<APlayerController>(Controller);
		if (!Player || !Player->IsInputKeyDown(EKeys::LeftShift))
		{
			Phone->Confirm();
			return;
		}
		Phone->Close();
	}
	if (Velo->IsRiding())
	{
		Velo->Tap();
	}
	Cover->Leave();
	bSneaking = false;
	bSprinting = true; // UpdateFacing sets the speed
}

void AHasanCharacter::StopSprint()
{
	bSprinting = false;
}

void AHasanCharacter::Interact()
{
	if (Trunk.IsValid())
	{
		CloseTrunk();
		return;
	}
	if (!GetWorld() || IsHelpless() || IsRolling() || IsClimbing() || Swim->IsSwimming() || DownTime >= 0.f || Weapons->IsWheelOpen() || EnterCarCountdown >= 0.f || GetWorld()->GetTimeSeconds() - ControlChangedTime < 0.4f)
	{
		return;
	}
	if (Chute->IsFlying())
	{
		Chute->CutLoose();
		return;
	}
	if (Velo->IsRiding())
	{
		Velo->GetOff();
		return;
	}
	if (Melee->UseHands() || Velo->TryMount())
	{
		return;
	}
	// The gun goes away and the camera leaves his shoulder first: the car's camera takes over from its normal place
	if (CameraZoom > 0.f)
	{
		Weapons->PutAwayFor(0.8f);
		EnterCarCountdown = 0.45f;
	}
	else
	{
		GetIntoCar();
	}
}

void AHasanCharacter::GetIntoCar()
{
	UWorld* World = GetWorld();

	// Find the closest free car within EnterCarDistance
	AHasanCar* Closest = nullptr;
	float BestDistSq = FMath::Square(EnterCarDistance);

	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		AHasanCar* Car = *It;
		if (!Car || Car->HasDriver() || Car->IsWrecked() || FMath::Abs(Car->GetSpeedKmh()) > 8.f)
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

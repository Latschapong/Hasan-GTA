// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "HasanCar.generated.h"

class UBoxComponent;
class USceneComponent;
class UProceduralMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class AHasanCharacter;
struct FInputActionValue;

/** Sizes that the 3D model and the physics must agree on (cm). Also in Tools/Blender/car.py. */
namespace HasanCarShape
{
	/** Physics box, half size: 4 m long, 1.68 m wide */
	inline const FVector BodyExtent(200.0, 84.0, 30.0);

	/** The road, seen from the middle of the physics box when the car stands still */
	inline constexpr float GroundHeight = -61.4f;

	inline constexpr float WheelRadius = 31.f;

	/** Front edge of the driver's door */
	inline const FVector DoorHinge(52.0, -80.0, GroundHeight);

	/** Where the springs are fixed: FL, FR, RL, RR (+X forward, +Y right) */
	inline const FVector WheelMounts[4] = {
		FVector(125.0, -74.0, -10.0),
		FVector(125.0, 74.0, -10.0),
		FVector(-125.0, -74.0, -10.0),
		FVector(-125.0, 74.0, -10.0)
	};
}

/** What is happening at the driver's door. */
enum class EDoorAction : uint8
{
	None,
	WalkToDoor,
	OpenFromOutside,
	SitDown,
	CloseFromInside,
	OpenFromInside,
	StandUp,
	CloseFromOutside
};

/**
 * A car Hasan can drive: arcade raycast physics, San Andreas style.
 *
 * No assets needed. The body is a physics box, each wheel is a ray that pushes the box up
 * like a spring, and the wheels add grip sideways and drive force forwards.
 * The look is our own low-poly hatchback, the "Goeppel GTI" (see Tools/Blender/car.py).
 */
UCLASS()
class AUTOMECHATRONIKER_API AHasanCar : public APawn
{
	GENERATED_BODY()

public:
	AHasanCar();

	virtual void Tick(float DeltaSeconds) override;

	/** Hasan walks to the driver's door and gets in. Called by AHasanCharacter when you press F near the car. */
	void EnterCar(AHasanCharacter* NewDriver);

	/** Hasan opens the door and gets out on the driver's side (only when slow). */
	void ExitCar();

	/** Forward speed, negative when reversing. */
	UFUNCTION(BlueprintPure, Category = "Car")
	float GetSpeedKmh() const;

	UFUNCTION(BlueprintPure, Category = "Car")
	bool HasDriver() const { return Driver != nullptr; }

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

public:
	// ---- Physics body ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UBoxComponent> Chassis;

	// ---- Look ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> BodyMesh;

	/** The driver's door; turns around its hinges. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> DoorMesh;

	/** Moves up/down with the suspension and turns with the steering (one per wheel). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<USceneComponent>> WheelHubs;

	/** The visible wheel inside each hub; spins with speed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<UProceduralMeshComponent>> WheelMeshes;

	/** The paint. Later the tuning menu in the garage changes this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	FLinearColor BodyColor = FLinearColor(0.37f, 0.018f, 0.012f);

	/** Where Hasan sits, measured from the middle of the car (his actor's middle, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	FVector SeatOffset = FVector(-22.f, -36.f, -19.f);

	// ---- Camera ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> ChaseArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	// ---- Input (optional: leave empty to use the built-in key layout) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> CarMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ThrottleAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> BrakeAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SteeringAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> HandbrakeAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ExitAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookStickAction;

	/** How fast the right stick turns the camera (degrees per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float CameraStickSpeed = 150.f;

	// ---- Tuning: body ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Body")
	float MassKg = 1200.f;

	// ---- Tuning: suspension (cm) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Suspension")
	float WheelRadius = HasanCarShape::WheelRadius;

	/** How far the wheel hangs below its mount when the spring is fully relaxed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Suspension")
	float SuspensionRestLength = 40.f;

	/** Spring stiffness per wheel (force per cm of compression). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Suspension")
	float SpringStrength = 15000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Suspension")
	float SpringDamping = 2200.f;

	// ---- Tuning: driving ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float MaxSpeedKmh = 165.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float MaxReverseKmh = 35.f;

	/** Acceleration at standstill (cm/s^2). 600 = 0 to 100 km/h in a lazy ~6 s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float Acceleration = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float BrakeDeceleration = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float MaxSteerAngle = 35.f;

	/** Steering left at top speed, as a fraction of MaxSteerAngle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float SteerAtTopSpeed = 0.35f;

	/** How fast sideways sliding is cancelled (per second). Higher = more grip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float SideGrip = 9.f;

	/** Rear grip while the handbrake is on. Low = handbrake turns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float HandbrakeRearGrip = 1.2f;

	/** Slows the car when coasting (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float RollingResistance = 0.25f;

	// ---- Getting in and out ----
	/** Where Hasan stands to open the door, measured from the middle of the car (cm: forward, right). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	FVector2D DoorStandOffset = FVector2D(-74.f, -134.f);

	/** How wide the door opens (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float DoorOpenAngle = 66.f;

	/** Hasan only gets out below this speed (no stunt exits yet). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float MaxExitSpeedKmh = 20.f;

	/** Show the speed in the top left while driving (until we have a real HUD). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	bool bShowDebugSpeed = true;

private:
	void EnsureDefaultInput();
	void ApplyMappingContext();

	void Throttle(const FInputActionValue& Value);
	void Brake(const FInputActionValue& Value);
	void Steer(const FInputActionValue& Value);
	void LookMouse(const FInputActionValue& Value);
	void LookStick(const FInputActionValue& Value);
	void TurnCamera(float YawDegrees, float PitchDegrees);
	void UpdateCamera(float DeltaSeconds);
	void HandbrakeOn();
	void HandbrakeOff();
	void ClearInputs();

	void UpdatePhysics(float DeltaSeconds);

	// ---- Getting in and out, step by step ----
	void StartDoorAction(EDoorAction NewAction);
	void UpdateDoorAction(float DeltaSeconds);
	void PlaceDriver(const FVector2D& Position, float Height, float Yaw);
	void SetDoorAngle(float Degrees);
	/** Lets the player control another pawn, with a smooth camera move. */
	static void SwitchPlayer(AController* Player, APawn* NewPawn);
	/** Gives Hasan back to the player, standing next to the car. */
	void ReleaseDriver();
	bool CanDrive() const { return Driver != nullptr && DoorAction == EDoorAction::None; }

	/** A parked car stands like a rock until somebody drives it, so nobody can shove it around. */
	void UpdateParking(float DeltaSeconds);

	EDoorAction DoorAction = EDoorAction::None;
	float DoorTime = 0.f;
	/** The way round the car to the door (car space) and how far along he is. */
	TArray<FVector2D> WalkPath;
	int32 WalkIndex = 0;
	FVector2D WalkPosition = FVector2D(0.f, 0.f);
	float WalkYaw = 0.f;
	float StillTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Driver;

	/** Wheel mount points in the car's local space: FL, FR, RL, RR. */
	TArray<FVector> WheelMounts;

	/** How far each wheel has rolled (radians). */
	float WheelSpin[4] = { 0.f, 0.f, 0.f, 0.f };

	float ThrottleInput = 0.f;
	float BrakeInput = 0.f;
	float SteerInput = 0.f;
	bool bHandbrake = true;

	float CameraYaw = 0.f;
	float CameraPitch = 0.f;
	float LastLookTime = -100.f;

	bool bBuiltDefaultInput = false;
	float ControlChangedTime = -100.f;
};

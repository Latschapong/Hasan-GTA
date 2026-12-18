// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "HasanCar.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class AHasanCharacter;
struct FInputActionValue;

/**
 * A car Hasan can drive: arcade raycast physics, San Andreas style.
 *
 * No assets needed. The body is a physics box, each wheel is a ray that pushes the box up
 * like a spring, and the wheels add grip sideways and drive force forwards.
 * The look is built from the engine's basic shapes until we have our own low-poly car.
 */
UCLASS()
class AUTOMECHATRONIKER_API AHasanCar : public APawn
{
	GENERATED_BODY()

public:
	AHasanCar();

	virtual void Tick(float DeltaSeconds) override;

	/** Hasan gets in. Called by AHasanCharacter when you press F next to the car. */
	void EnterCar(AHasanCharacter* NewDriver);

	/** Hasan gets out on the driver's side (only when slow). */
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

	// ---- Placeholder look ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderCabin;

	/** Moves up/down with the suspension and turns with the steering (one per wheel). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TArray<TObjectPtr<USceneComponent>> WheelHubs;

	/** The visible tyre inside each hub; spins with speed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TArray<TObjectPtr<UStaticMeshComponent>> WheelMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placeholder")
	FLinearColor BodyColor = FLinearColor(0.55f, 0.05f, 0.04f);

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

	// ---- Tuning: body ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Body")
	float MassKg = 1200.f;

	// ---- Tuning: suspension (cm) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Suspension")
	float WheelRadius = 35.f;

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
	float MaxSpeedKmh = 150.f;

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
	/** How far to the left of the car Hasan appears when he gets out (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float ExitSideOffset = 170.f;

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
	void HandbrakeOn();
	void HandbrakeOff();
	void ClearInputs();

	void UpdatePhysics(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Driver;

	/** Wheel mount points in the car's local space: FL, FR, RL, RR. */
	TArray<FVector> WheelMounts;

	float ThrottleInput = 0.f;
	float BrakeInput = 0.f;
	float SteerInput = 0.f;
	bool bHandbrake = true;

	bool bBuiltDefaultInput = false;
	float ControlChangedTime = -100.f;
};

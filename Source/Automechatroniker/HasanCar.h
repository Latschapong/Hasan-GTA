// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "HasanCar.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class AHasanCharacter;
class UStaticMeshComponent;
struct FInputActionValue;

/**
 * A car Hasan can drive (Chaos Vehicles).
 *
 * The body, wheels and physics come from Epic's Vehicle feature pack (the sports car),
 * found automatically at /Game/Vehicles/SportsCar/. Engine, gears and wheels are set up in code.
 * Like Hasan, the driving keys are built in code if no input assets are set.
 */
UCLASS()
class AUTOMECHATRONIKER_API AHasanCar : public AWheeledVehiclePawn
{
	GENERATED_BODY()

public:
	AHasanCar();

	virtual void Tick(float DeltaSeconds) override;

	/** Hasan gets in. Called by AHasanCharacter when you press F next to the car. */
	void EnterCar(AHasanCharacter* NewDriver);

	/** Hasan gets out on the driver's side (only when slow). */
	void ExitCar();

	UFUNCTION(BlueprintPure, Category = "Car")
	float GetSpeedKmh() const;

	UFUNCTION(BlueprintPure, Category = "Car")
	bool HasDriver() const { return Driver != nullptr; }

	/** True if the car found its body mesh (the Vehicle feature pack is in the project). */
	bool HasCarMesh() const;

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

public:
	// ---- Camera ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> ChaseArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	// ---- Placeholder body (simple shapes; the pack's car mesh is Nanite-only and only drives physics) ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TObjectPtr<UStaticMeshComponent> PlaceholderCabin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TArray<TObjectPtr<UStaticMeshComponent>> PlaceholderWheels;

	/** Paint colour of the placeholder body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placeholder")
	FLinearColor BodyColor = FLinearColor(0.55f, 0.05f, 0.04f);

	/** Show the Vehicle pack's own car mesh. Off: it uses Nanite, which our no-Nanite look (and the laptop) can't draw. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placeholder")
	bool bShowPackMesh = false;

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

	// ---- Tuning ----
	/** How far to the left of the car Hasan appears when he gets out (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float ExitSideOffset = 180.f;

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

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Driver;

	bool bBuiltDefaultInput = false;
	float ControlChangedTime = -100.f;
};

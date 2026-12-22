// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HasanCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UHasanBodyComponent;
class UHasanWeaponsComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * Hasan on foot: walk, sprint, jump, GTA San Andreas style camera.
 *
 * Input works out of the box: if no input assets are set in the editor, the character builds
 * its own key layout in code (WASD, mouse, Shift, Space, and a gamepad).
 * Later a Blueprint child (BP_Hasan) can set real IA_/IMC_ assets and they win.
 */
UCLASS()
class AUTOMECHATRONIKER_API AHasanCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHasanCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** Thrown out at this speed (cm/s): he rolls over the ground, gets up, and only then listens to the player again. */
	void Tumble(const FVector& LaunchVelocity);

	/** An explosion. Away: from it to him. Push: 0 = far away, 1 = right next to it. */
	void TakeBlast(const FVector& Away, float Push);
	void ShakeCamera(float Strength) { CameraShake = FMath::Min(1.2f, CameraShake + Strength); }

	/** The camera starts with these values and glides back to its normal place behind him. */
	void StartCameraFrom(const FVector& Place, const FVector& Velocity, float ArmLength, float Rise, float FieldOfView, float Blur);

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

public:
	// ---- Camera ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	// ---- Look: Hasan's low-poly body, animated in code ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanBodyComponent> Body;

	/** Pistol, SMG, shotgun and assault rifle */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanWeaponsComponent> Weapons;

	// ---- Input (optional: leave empty to use the built-in key layout) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookStickAction;

	/** How fast the right stick turns the camera. 60 is about 150 degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Input")
	float CameraStickSpeed = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	/** F: get into the nearest car */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	/** V: camera nearer or further away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraAction;

	/** Right mouse button: aim */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	/** Left mouse button: shoot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	/** R: reload */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	/** Mouse wheel: next gun, gun before */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> NextWeaponAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LastWeaponAction;

	/** 1 to 9: empty hands, pistol, SMG, shotgun, assault rifle, grenade, flashbang, sticky bomb, rocket launcher */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SelectWeaponAction;

	/** G: sets off the sticky bombs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SetOffAction;

	// ---- Tuning ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float WalkSpeed = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float SprintSpeed = 610.f;

	/** While he aims, in every direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float AimWalkSpeed = 150.f;

	// Hasan is not an athlete: about half a metre high
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float JumpHeightVelocity = 335.f;

	/** How close (cm) Hasan must be to a car to get in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float EnterCarDistance = 450.f;

	// Flip this if moving the mouse up makes the camera look down
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	bool bInvertLookY = false;

	UFUNCTION(BlueprintPure, Category = "Hasan")
	bool IsSprinting() const { return bSprinting; }

private:
	/** Makes the input actions and key layout in code for anything not set in the editor. */
	void EnsureDefaultInput();
	void ApplyMappingContext();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void LookStick(const FInputActionValue& Value);
	void StartJump();
	void StartSprint();
	void StopSprint();
	void Interact();
	void ChangeCamera();
	void StartAiming();
	void StopAiming();
	void StartFiring();
	void StopFiring();
	void ReloadWeapon();
	void SetOffBombs();
	void NextWeapon();
	void LastWeapon();
	void SelectWeapon(const FInputActionValue& Value);

	void GetIntoCar();
	/** Turns him to where he aims, and sets how fast he may walk. */
	void UpdateFacing(float DeltaSeconds);
	/** Puts together the camera from its normal place and the place over his shoulder. */
	void UpdateCamera(float DeltaSeconds);

	bool bSprinting = false;
	bool bTumbling = false;
	float TumbleTime = 0.f;
	/** Seconds until his feet leave the ground, negative = no jump. */
	float JumpCountdown = -1.f;
	/** Seconds until he runs to the car: first the gun goes away and the camera back. Negative = not asked. */
	float EnterCarCountdown = -1.f;
	/** The camera without aiming */
	float CameraArm = 380.f;
	float CameraRise = 70.f;
	float CameraView = 75.f;
	/** 0 = there, 1 = close over his shoulder */
	float CameraZoom = 0.f;
	float CameraZoomSpeed = 0.f;
	/** Where the picture was before he jumped out of a car, seen from where his own camera is; glides to zero */
	FVector CameraHop = FVector::ZeroVector;
	float CameraHopAge = 0.f;
	float ZoomView = 58.f;
	float CameraShake = 0.f;
	float ShakeTime = 0.f;
	bool bCameraReturning = false;
	/** How fast the camera glides to its place. */
	float CameraReturnSpeed = 2.6f;
	bool bBuiltDefaultInput = false;
	float ControlChangedTime = -100.f;
};

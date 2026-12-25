// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "AimHelp.h"
#include "GameFramework/Character.h"
#include "Gore.h"
#include "HasanCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class AHasanCar;
class UHasanBalanceComponent;
class UHasanBodyComponent;
class UHasanClimbComponent;
class UHasanCoverComponent;
class UHasanEarsComponent;
class UHasanHealthComponent;
class UHasanInstinctComponent;
class UHasanStyleComponent;
class UHasanSwimComponent;
class UHasanVeloComponent;
class UHasanChuteComponent;
class UHasanPhoneComponent;
class UHasanWalletComponent;
class ULootBagComponent;
class UHasanBellyComponent;
class UHasanDrunkComponent;
class UHasanSkillsComponent;
class UHaulComponent;
class UTsueriLiveComponent;
class UHasanMeleeComponent;
class UCarRadioComponent;
class UHasanWeaponsComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;
enum class EPersonAct : uint8;
struct FPersonHit;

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
	virtual void Landed(const FHitResult& Hit) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Thrown out at this speed (cm/s): he rolls over the ground, gets up, and only then listens to the player again. */
	void Tumble(const FVector& LaunchVelocity);

	/** An explosion. Away: from it to him. Push: 0 = far away, 1 = right next to it. */
	void TakeBlast(const FVector& Away, float Push);
	/** Somebody hits him or shoots at him. False if it went past him. */
	bool TakeHit(const FPersonHit& Hit);
	/** How many cars he has started without a key */
	int32 GetCarsStarted() const { return CarsStarted; }
	void NoteCarStarted() { ++CarsStarted; }
	/** His legs do what they want: everything he was doing ends, and nothing brakes him. See UHasanBalanceComponent. */
	void LoseControl();
	/** The water has him: whatever he was doing on land is over */
	void FallIntoWater();
	/** And under control again */
	void FindFeet();
	/** Shakes the picture and the controller */
	void ShakeCamera(float Strength);
	/** Bent knees, quiet steps, small target */
	bool IsSneaking() const { return bSneaking; }
	/** The controller trembles. Strength 0..1 */
	static void Rumble(const UWorld* World, float Strength, float Seconds);

	/** The car whose trunk he is looking into, or null. */
	/** The car he sits in, or null */
	AHasanCar* GetCar() const;
	const AHasanCar* GetOpenTrunk() const { return Trunk.Get(); }
	/** The weapon that is marked in the menu of the trunk (slot), or the row of the vest */
	int32 GetTrunkSlot() const { return TrunkSlot; }
	static constexpr int32 VestRow = 12;
	/** His own car, if he stands behind it */
	AHasanCar* FindTrunk() const;
	/** He stands behind his own car and could open its trunk. */
	bool IsAtTrunk() const { return bAtTrunk; }

	/** Over a wall or up on something */
	bool IsClimbing() const;

	/** The quick roll while he aims */
	bool IsRolling() const { return RollTime >= 0.f; }
	/** Rolling, falling or fighting for his balance */
	bool IsHelpless() const;

	/** Hands up: he gives up, and nobody shoots at him any more */
	bool HasSurrendered() const { return bSurrendered; }
	/** Both hands at this thing, for as long as somebody calls it every frame */
	void WorkOn(const FVector& Thing);
	/** With a screw, his phone, or whatever a scene wants */
	bool AreHandsBusy() const;
	/** While a story scene goes on: he stops whatever he does, and the player only watches. */
	void Freeze(bool bNewFrozen);
	bool IsFrozen() const { return bFrozen; }
	/** What he does with his body while he is frozen */
	void ActOut(EPersonAct Act) { SceneAct = Act; }
	/** Hands up, or down again */
	void SwitchSurrender();
	/** The police have him. Goes on like a knockout, but he stays on his feet. */
	void GetArrested();
	/** The black picture right now is because of the police */
	bool WasArrested() const { return bArrested; }

	/** Knocked out: seconds since then in real time, or negative. */
	float GetDownTime() const { return DownTime; }
	/** Back on his feet at the garage: how much of the black picture is left, 1 to 0. */
	float GetWakingUp() const { return WakingUp; }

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

	/** Fists, tools, and everything else he does with his hands */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanMeleeComponent> Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanHealthComponent> Health;

	/** Slow motion that shows weak points */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanInstinctComponent> Instinct;

	/** His clothes, his hair, and the mirror */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanStyleComponent> Style;

	/** His money and his post */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hasan")
	TObjectPtr<UHasanWalletComponent> Wallet;

	/** What he has stolen and not washed yet */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Life")
	TObjectPtr<ULootBagComponent> Bag;

	/** What he eats, and what stays of it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UHasanBellyComponent> Belly;

	/** What he has learned, and what the phone counts */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UHasanSkillsComponent> Skills;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UHasanDrunkComponent> Drunk;

	/** What he carries in front of himself, and what is in his cars */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UHaulComponent> Haul;

	/** Mama, Kevin, his bank and the map */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UHasanPhoneComponent> Phone;

	/** Whoever films him, and what everybody writes about it */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UTsueriLiveComponent> Live;

	/** Pushed, hit, thrown over: steps, falls and gets up again */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UHasanBalanceComponent> Balance;

	/** Behind walls and cars: leans there, looks out, shoots without looking */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UHasanCoverComponent> Cover;

	/** Walls, fences, cars: up and over */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UHasanClimbComponent> Climb;

	/** Lakes and rivers: on the surface and below it, and wet clothes after that */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UHasanSwimComponent> Swim;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Velo")
	TObjectPtr<UHasanVeloComponent> Velo;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Parachute")
	TObjectPtr<UHasanChuteComponent> Chute;

	/** Ringing after explosions */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UHasanEarsComponent> Ears;

	/** For whoever aims with a stick */
	FAimHelp AimHelp;

	/** The car radio. It stays with him from car to car. */
	UPROPERTY(VisibleAnywhere, Category = "Hasan")
	TObjectPtr<UCarRadioComponent> Radio;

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

	/** 1 to 0 and the key beside it: empty hands, pistol, SMG, shotgun, assault rifle, grenade, flashbang, sticky bomb, rocket launcher, pipe wrench, wheel brace */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SelectWeaponAction;

	/** Tab or LB, held: the weapon wheel */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> WheelAction;

	/** E or D-pad right: opens the trunk of his car */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> TrunkAction;

	/** C or left stick pressed: crouches and hides, and up again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SneakAction;

	/** Q or RB: behind the next wall or car, and out again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CoverAction;

	/** H: hands up, and down again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SurrenderAction;

	/** Slow motion on and off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InstinctAction;

	/** Arrow up or D-pad up: takes out his phone, and up in its menus */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PhoneAction;

	/** Arrow down (D-pad down is the same as G) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PhoneDownAction;

	/** Enter and Backspace. A, B and the mouse work as well */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PhoneOkAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PhoneBackAction;

	/** G: sets off the sticky bombs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SetOffAction;

	// ---- Tuning ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float WalkSpeed = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float SprintSpeed = 610.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float SneakSpeed = 120.f;

	/** Less than a quarter of his health left: he limps, and running is hardly more than walking (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float LimpSpeed = 125.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hasan")
	float LimpRunSpeed = 215.f;

	/** Sprint button held, but out of breath (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hasan")
	float JogSpeed = 340.f;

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

	/** The car calls it too, while he sits in it */
	void UseInstinct();
	/** His car is in the air over a ramp: everything goes slower */
	void SetFlying(bool bNewFlying);

private:
	/** Makes the input actions and key layout in code for anything not set in the editor. */
	void EnsureDefaultInput();
	void ApplyMappingContext();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void LookStick(const FInputActionValue& Value);
	void StartJump();
	void EndJump();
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
	void OpenWheel();
	void CloseWheel();
	void SetSlowMotion(bool bSlow);
	/** How fast the world goes: the wheel, a knockout or his instinct slow it down */
	void UpdatePace();
	void UseCover();
	void SwitchSneaking();
	void UpdateSurrender();
	float FindWalkSpeed() const;

	void UsePhone();
	void PhoneDown();
	void PhoneOk();
	void PhoneBack();
	void UseTrunk();
	void CloseTrunk();
	void StepInTrunk(int32 Step);
	/** From the trunk to Hasan, or back */
	void SwapInTrunk();
	void UpdateTrunk(float DeltaSeconds);

	void UpdateHealth(float DeltaSeconds);

	/** Aiming and the jump button: he rolls where the stick points, like in San Andreas. */
	void StartRoll();
	/** Where he wants to go: the stick, or straight ahead */
	FVector FindWay() const;
	void UpdateRoll(float DeltaSeconds);
	void EndRoll();

	void GetIntoCar();
	/** Turns him to where he aims, and sets how fast he may walk. */
	void UpdateFacing(float DeltaSeconds);
	/** Puts together the camera from its normal place and the place over his shoulder. */
	void UpdateCamera(float DeltaSeconds);
	void UpdateAimHelp(float DeltaSeconds);

	/** Red footprints */
	void UpdateSteps();
	int32 CarsStarted = 0;
	FBloodyFoot Feet[2];
	int32 LastStep = 0;

	TWeakObjectPtr<AHasanCar> Trunk;
	int32 TrunkSlot = 1;
	bool bAtTrunk = false;
	/** Seconds since he put his hand on the tailgate */
	float TrunkTime = 0.f;
	/** The stick was pushed up or down: seconds until it counts again */
	float TrunkStepPause = 0.f;
	bool bSlowMotion = false;
	bool bFlying = false;
	float WorldPace = 1.f;
	float DownTime = -1.f;
	float WakingUp = 0.f;

	bool bSneaking = false;
	bool bFrozen = false;
	EPersonAct SceneAct = {};
	bool bSurrendered = false;
	float WorkTime = 0.f;
	/** How high it is, from the middle of his body: kneels, bends over it or stands (cm) */
	double WorkHigh = 0.0;
	bool bArrested = false;
	bool bSprinting = false;
	bool bTumbling = false;
	float TumbleTime = 0.f;
	/** Seconds since the roll began, negative = he does not roll */
	float RollTime = -1.f;
	FVector RollWay = FVector::ForwardVector;
	bool bRollBackwards = false;
	/** Seconds until his feet leave the ground, negative = no jump. */
	float JumpCountdown = -1.f;
	/** Seconds until he runs to the car: first the gun goes away and the camera back. Negative = not asked. */
	float EnterCarCountdown = -1.f;
	/** The camera without aiming */
	float CameraArm = 380.f;
	float CameraRise = 70.f;
	float CameraView = 75.f;
	/** 0 = there, 1 = close over his shoulder */
	/** 0 = as always, 1 = lower and further back, because he rolls or lies on the road. */
	float CameraLow = 0.f;
	float CameraZoom = 0.f;
	float CameraZoomSpeed = 0.f;
	/** 1 = nearer, and he stands on the left so that there is place for the phone */
	float CameraRead = 0.f;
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

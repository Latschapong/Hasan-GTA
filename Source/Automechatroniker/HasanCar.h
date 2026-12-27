// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Gore.h"
#include "TyreMarks.h"
#include "HasanCar.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class UCarDamageComponent;
class UCarElectricsComponent;
class UCarNitrousComponent;
class UCarWaterComponent;
class UTyreSoundComponent;
class UEngineSoundComponent;
enum class ECarSurface : uint8;
class USceneComponent;
class UProceduralMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class AHasanCharacter;
class ACitizen;
class UPoliceCarComponent;
class UTowCraneComponent;
struct FInputActionValue;
struct FHitResult;

/** Sizes that the 3D model and the physics must agree on (cm). Also in Tools/Blender/car.py. */
namespace HasanCarShape
{
	/** Physics box, half size: 4 m long, 1.68 m wide */
	inline const FVector BodyExtent(200.0, 84.0, 30.0);

	/** The road, seen from the middle of the physics box when the car stands still */
	inline constexpr float GroundHeight = -61.4f;

	inline constexpr float WheelRadius = 31.f;

	/** Height of the floor inside above the road, and how far out the sill under the doors is */
	inline constexpr float FloorHeight = 25.f;
	inline constexpr float SillSide = 80.f;

	/** Front edge of the doors: driver (left), passenger (right) */
	inline const FVector DoorHinges[2] = { FVector(52.0, -80.0, GroundHeight), FVector(52.0, 80.0, GroundHeight) };

	/** Where the springs are fixed: FL, FR, RL, RR (+X forward, +Y right) */
	inline const FVector WheelMounts[4] = {
		FVector(125.0, -74.0, -10.0),
		FVector(125.0, 74.0, -10.0),
		FVector(-125.0, -74.0, -10.0),
		FVector(-125.0, 74.0, -10.0)
	};
}

/** What is happening at the door. */
enum class EDoorAction : uint8
{
	None,
	WalkToDoor,
	OpenFromOutside,
	SitDown,
	CloseFromInside,
	SlideAcross,
	OpenFromInside,
	StandUp,
	CloseFromOutside,
	JumpOut,
	/** Somebody sits there: out with him */
	PullOut,
	/** The same from the passenger seat */
	PushOut,
	/** Not his car: two wires under the wheel */
	Hotwire,
	/** Not his car either: through the window, or with a tool. See ECarLock */
	BreakIn,
	/** Pulls at the handle, and that is all */
	Rattle
};

/** Something hard touched the car during the last physics step. */
struct FCarHit
{
	TWeakObjectPtr<const UBoxComponent> Other;
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::ZeroVector;
};

/** How somebody without a key gets into a parked car */
enum class ECarLock : uint8
{
	Open,
	/** An old car: an elbow through the window. Fast and loud */
	Old,
	/** A slim tool beside the window. Nobody hears it, but it takes a while */
	Newer,
	/** Only opens to its own key, or to something that says it is the key: see UHasanPhoneComponent::HasCloner */
	Clever
};

/** What somebody who sits beside the driver wants from him */
enum class ERideAsk : uint8
{
	None,
	Faster,
	/** Does not want to watch it: be there at once */
	Skip,
	/** Out, here */
	Stop
};

/** See AHasanCar::GetFacts. The same car always answers the same, apart from what has happened to it. */
struct FCarFacts
{
	int32 Year = 2000;
	int32 Kilometres = 0;
	/** In francs, as it stands there. 0: nobody may sell it */
	int32 Value = 0;
	/** The same without its dents and flat tyres */
	int32 Worth = 0;
	/** 0..1 */
	float Damage = 0.f;
	int32 FlatTyres = 0;
	ECarLock Lock = ECarLock::Open;
	bool bAlarm = false;
	/** Its owner can look where it is. Whoever buys it has to take that out first */
	bool bTracker = false;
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

	/** Hasan walks to the nearer door and gets in; from the passenger side he slides across. Called by AHasanCharacter when you press F near the car. */
	void EnterCar(AHasanCharacter* NewDriver);

	/** Knocked out: puts him next to the car and gives him back to the player, at once. */
	void DropDriver();

	/** Hasan opens the door and gets out on the driver's side. At speed he jumps out and rolls. */
	void ExitCar();

	void SetBodyColor(const FLinearColor& NewColor);
	const FLinearColor& GetBodyColor() const { return BodyColor; }
	/** How somebody on the phone would call it: red, silver and so on */
	const TCHAR* GetPaintName() const;
	/** No dents, new windows, tyres and bumpers. Not for a car that has burnt out */
	void Repair();
	/** Stands there, asleep, until somebody needs it. Works even where there is no ground yet. */
	void Park(const FTransform& Place);

	/** Not Hasan's own: one paint all over, without his grey wing, the stripes and the spoiler. */
	void MakeOrdinary(const FLinearColor& NewColor);

	/** Forward speed, negative when reversing. */
	UFUNCTION(BlueprintPure, Category = "Car")
	float GetSpeedKmh() const;

	/** Everything of the car that can be seen and hit. */
	void GetVisibleMeshes(TArray<UProceduralMeshComponent*>& OutMeshes) const;

	// ---- Trunk ----
	/** For so long (seconds) it stands with the handbrake on and nobody gets out, because he talks to somebody through the window */
	void Hold(float Seconds) { HoldTime = FMath::Max(HoldTime, Seconds); }
	bool IsHeld() const { return HoldTime > 0.f; }
	/** Turns the camera around the car (degrees from its nose), as if the player did it */
	void PointCamera(float Yaw) { CameraYaw = Yaw; LastLookTime = GetWorld()->GetTimeSeconds() + 5.f; }
	/** How many wheels are on the road right now, 0..4 */
	int32 GetNumWheelsDown() const { return NumWheelsDown; }
	/** Somebody has the feet on the pedals: Hasan or somebody in the traffic */
	bool IsDriven() const { return CanDrive() || bTrafficDriver; }
	/** Hasan's own car: his weapons are in its trunk. */
	void SetOwnedByHasan(bool bOwned) { bHasansCar = bOwned; }
	bool IsOwnedByHasan() const { return bHasansCar; }
	/** Somebody has lent it to him: no wires, no alarm, and nobody phones the police */
	void GiveKey() { bHotwired = true; }
	/** His own car, a borrowed one, or one that he has started already */
	bool HasKey() const { return bHasansCar || bHotwired; }
	/** Hangs on the hook of a crane: one axle rolls freely, the other one is in the air. See UTowCraneComponent */
	void SetTowed(bool bNewTowed, float Braking = 0.f);
	bool IsTowed() const { return bTowed; }
	/** 0..1, only if it slows the car down */
	float GetBraking() const { return IsDriven() && GetSpeedKmh() > 2.f ? FMath::Max(BrakeInput, bHandbrake ? 1.f : 0.f) : 0.f; }
	/** The doors are not locked (any more) */
	void Unlock() { bUnlocked = true; }
	/** He shoots out of the driver's window */
	void OpenForGun();
	void OpenTrunk(bool bOpen) { bTrunkOpen = bOpen; }

	/** What a mechanic with a phone finds out about it */
	FCarFacts GetFacts() const;
	/** Where he stands to open it (in the world, on the road) */
	FVector GetTrunkPlace() const;
	/** Puts these weapons on the floor of the trunk (slots of UHasanWeaponsComponent). */
	/** PartMasks: what is fixed to every gun, by slot (see UGunPartsComponent), or null */
	void ShowInTrunk(const TArray<int32>& Slots, const int32* PartMasks = nullptr);

	/** An explosion at Location. Dents, broken windows, a push; too much of it and the car blows up itself. */
	void TakeBlast(const FVector& Location, float Power, double Radius);
	/** Burnt out, or its engine is full of water */
	bool IsWrecked() const { return bWrecked || bFlooded; }
	/** It does not start, until somebody finds out why */
	void SetBrokenDown(bool bBroken) { bBrokenDown = bBroken; }
	bool IsBrokenDown() const { return bBrokenDown; }
	/** The engine has swallowed water: it never starts again, and nothing burns any more */
	void Drown();

	/** Shot or blown up: the air goes out. Wheel: 0 front left, 1 front right, 2 rear left, 3 rear right. */
	void BurstTyre(int32 Wheel);
	/** The same without a bang, and back again: somebody has put on a new one */
	void SetFlatTyre(int32 Wheel, bool bFlat);
	/** 0 = full of air, 1 = flat */
	float GetFlat(int32 Wheel) const { return Wheels[Wheel].Flat; }
	/** How much a wheel slides or spins over the road: 0 = it rolls, 1 = smoke */
	float GetSlip(int32 Wheel) const { return Wheels[Wheel].Slip; }

	/** A bullet hits one of these meshes. Point and Way in the world, Push in kg cm/s, Power: 1 breaks a window. */
	ECarSurface TakeBullet(UProceduralMeshComponent* Mesh, int32 Section, const FVector& Point, const FVector& Way, float Push, float Power);

	UFUNCTION(BlueprintPure, Category = "Car")
	bool HasDriver() const { return Driver != nullptr; }
	bool IsDrivenBy(const AHasanCharacter* Somebody) const { return Driver == Somebody; }
	/** Whoever sits behind the wheel, or null */
	AHasanCharacter* GetHasan() const { return Driver; }

	// ---- Traffic: somebody else at the wheel, see ATraffic ----
	/** The car drives as DriveTraffic says, until the driver is taken out again or Hasan gets in. */
	void SetTrafficDriver(bool bThere);
	bool HasTrafficDriver() const { return bTrafficDriver; }
	/** Pedals 0..1, SteerDegrees: of the front wheels, positive = right. bHold: stands with the handbrake on. */
	void DriveTraffic(float Gas, float Braking, float SteerDegrees, bool bHold);
	/** Hasan wants this car while somebody sits in it. HasTrafficDriver is already false then. */
	TFunction<void(AHasanCar& Car, AHasanCharacter& Hasan)> OnTrafficDriverOut;
	/**
	 * This one drives, and Hasan gets in on the right and only rides along. Null: nobody any more. Needs SetTrafficDriver, too.
	 * bWaits: they have come for him, so it does not matter from where he comes. Otherwise he takes the car if he goes to the left door.
	 */
	void SetChauffeur(ACitizen* Somebody, bool bWaits = true) { Chauffeur = Somebody; bChauffeurWaits = bWaits; }
	ACitizen* GetChauffeur() const { return Chauffeur.Get(); }
	/** Hasan sits in here, but somebody else has the wheel */
	bool IsRidingAlong() const { return Driver != nullptr && bRidesAlong; }
	/** He sits, and the door is shut */
	bool IsSettled() const { return CanDrive(); }
	/** What he wants. Every wish only once */
	ERideAsk TakeRideAsk();
	/** Puts this person behind the wheel, for OnTrafficDriverOut: Hasan drags them out as soon as the door is open. */
	void SeatDriver(ACitizen* Somebody);
	/** Somebody sits beside him: he only gets in on the left now. Null: the seat is free */
	void SetPassenger(ACitizen* Somebody) { Passenger = Somebody; }
	ACitizen* GetPassenger() const { return Passenger.Get(); }
	/** Where the middle of somebody on a front seat is, and one push at a door: it swings open and shut again by itself. Side: -1 left, 1 right */
	FVector GetSeatPlace(float Side) const;
	void ThrowDoorOpen(int32 Door) { SetDoorAngle(Door, DoorOpenAngle); DoorHold[Door] = 0.65f; }
	/** Something lifts the car: water, an explosion. Upwards: acceleration in cm/s2, Where: a point in the world. */
	void PushUp(double Upwards, const FVector& Where);
	/** The hardest crash since the last question: speed lost in cm/s. */
	float TakeKnock();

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

	/** The doors, left and right; they turn around their hinges. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<UProceduralMeshComponent>> DoorMeshes;

	/** Bends open in a crash. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> BonnetMesh;

	/** Front and rear; they hang down or fall off. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<UProceduralMeshComponent>> BumperMeshes;

	/** The rear window with the spoiler. Opens upwards, below it is the trunk. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> HatchMesh;

	/** Moves up/down with the suspension and turns with the steering (one per wheel). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<USceneComponent>> WheelHubs;

	/** The visible wheel inside each hub; spins with speed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<UProceduralMeshComponent>> WheelMeshes;

	/** Dents, broken windows, engine smoke. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UCarDamageComponent> Damage;

	/** Squealing, scrubbing and flapping tyres */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UTyreSoundComponent> TyreSound;

	/** The engine, from idling to the red line */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UEngineSoundComponent> EngineSound;

	/** Floating and sinking */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UCarWaterComponent> Lake;

	/** The bottle for a short burst. Has to be fitted first */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UCarNitrousComponent> Nitrous;

	/** Horn, alarm and lights */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UCarElectricsComponent> Electrics;

	/** Only in patrol cars: see UPoliceCarComponent::Make */
	UPROPERTY(Transient)
	TObjectPtr<UPoliceCarComponent> PoliceKit;

	/** Only on the tow car: see UTowCraneComponent::Make */
	UPROPERTY(Transient)
	TObjectPtr<UTowCraneComponent> Crane;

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
	TObjectPtr<UInputAction> CameraAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> NextStationAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LastStationAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> NextSongAction;

	/** G: sets off the sticky bombs, also from the driver's seat */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SetOffAction;

	/** Points a pistol or a small machine gun out of the window */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CarAimAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CarFireAction;

	/** One button for both, for the controller */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CarShootAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> HornAction;

	/** Off, dipped, full */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LightsAction;

	/** Seatbelt, only in his own car */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> BeltAction;

	/** Slow motion: see UHasanInstinctComponent */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InstinctAction;

	/** Only with a bottle in the car. On the controller it is the button of the instinct, held down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> NitrousAction;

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

	// ---- Tuning: driving. Every car can have its own values ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float MaxSpeedKmh = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float MaxReverseKmh = 45.f;

	/** Acceleration at standstill (cm/s^2). 900 = 0 to 100 km/h in about 5 s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float Acceleration = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float BrakeDeceleration = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float MaxSteerAngle = 40.f;

	/** At this speed (km/h) and above the steering is calmest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float CalmSteerKmh = 165.f;

	/** Steering left at that speed, as a fraction of MaxSteerAngle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float SteerAtTopSpeed = 0.42f;

	/** Tyre grip: 1 = like a real road tyre. Together with SideGrip this decides how tight the car turns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float TyreGrip = 2.0f;

	/** The rear tyres hold a little less than the front ones: pushed hard, the tail steps out before the nose does. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float RearGrip = 0.86f;

	/** ... until it hangs out about this far (degrees). Then the rear tyres hold again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float DriftAngle = 10.f;

	/** The same two after the handbrake was pulled, until the drift is over: then it may slide as far as he wants. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float RearGripInDrift = 0.76f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float DriftAngleInDrift = 14.f;

	/** Without the handbrake the car catches itself when the tail hangs out further than this (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float CatchAngle = 11.f;

	/** How firmly it does that. 0 = not at all. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float CatchStrength = 1.f;

	/** The rear wheels start to spin when the engine pushes harder than this (cm/s^2), and then only push this much. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float Traction = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float SpinningTraction = 700.f;

	/** Tyre grip while nobody sits in the car: how hard it is to shove away in a crash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float EmptyCarGrip = 1.05f;

	/** How fast sideways sliding is cancelled (per second). Higher = more grip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float SideGrip = 13.f;

	/** Rear grip while the handbrake is on. Low = handbrake turns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float HandbrakeRearGrip = 1.2f;

	/** Slows the car when coasting (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning|Driving")
	float RollingResistance = 0.25f;

	// ---- Getting in and out ----
	/** Where Hasan stands to open the driver's door, measured from the middle of the car (cm: forward, right). Mirrored for the other door. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	FVector2D DoorStandOffset = FVector2D(-74.f, -134.f);

	/** Where he stands to push it shut again: beside its edge, so it does not hit him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	FVector2D DoorCloseOffset = FVector2D(-50.f, -164.f);

	/** How wide the door opens (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float DoorOpenAngle = 66.f;

	/** Above this speed Hasan jumps out instead of stopping first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float MaxExitSpeedKmh = 20.f;

	/** Motion blur at 120 km/h and above, 0 = off. Fades in from 25 km/h, never on foot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float SpeedBlur = 0.45f;

	/** How far the camera looks into a curve (degrees), 0 = stays right behind the car. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float CurveLookAngle = 15.f;

	/** A frontal crash that costs more speed than this (km/h) throws him through the windscreen, unless he wears the belt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Car")
	float WindscreenKmh = 68.f;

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
	/** Nearer or further away, see UAutoPlayerSettings. */
	void ChangeCamera();
	void NextStation();
	void LastStation();
	void NextSong();
	void SetOffBombs();
	void AimOn() { SetGun(true, bCarFire); }
	void AimOff() { SetGun(false, bCarFire); }
	void FireOn() { SetGun(bCarAim, true); }
	void FireOff() { SetGun(bCarAim, false); }
	void ShootOn() { SetGun(true, true); }
	void ShootOff() { SetGun(false, false); }
	void SetGun(bool bAim, bool bFire);
	void HornOn();
	void HornOff();
	void NextLights();
	void SwitchBelt();
	void UseInstinct();
	void ReleaseInstinct();
	void NitrousOn();
	void NitrousOff();
	void UpdateNitrous(float DeltaSeconds);
	/** Seconds that the button of the instinct is down, negative = it is not */
	float InstinctHeld = -1.f;
	bool bNitrousKey = false;
	bool bRidesAlong = false;
	ERideAsk RideAsk = ERideAsk::None;
	/** When he wanted to get out the last time. Twice = he jumps */
	double StopAskedTime = -100.0;
	TWeakObjectPtr<ACitizen> Chauffeur;
	bool bChauffeurWaits = false;
	void HandbrakeOn();
	void HandbrakeOff();
	void ClearInputs();

	UFUNCTION()
	void OnChassisHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	/** Turns the hits of the last frame into dents, sparks and splinters. */
	void HandleCrashes(float DeltaSeconds);

	void UpdatePhysics(float DeltaSeconds);
	/** Bumpers, sills and roof do not sink into the road after a jump or a rollover. Returns how deep they are (cm). */
	float KeepBodyOffRoad(float DeltaSeconds);

	// ---- Getting in and out, step by step ----
	void StartDoorAction(EDoorAction NewAction);
	void UpdateDoorAction(float DeltaSeconds);
	/** Position and Yaw as if it was the driver's door; mirrored when he uses the other one. */
	void PlaceDriver(const FVector2D& Position, float Height, float Yaw);
	/** Which door he uses: 0 = left, 1 = right. */
	/** Where the one in the seat is on the way out (0..1), and the end of it */
	void DragVictim(float Out, bool bOnFeet);
	void ThrowVictim();
	int32 GetDoor() const { return DoorSide < 0.f ? 0 : 1; }
	/** His hand goes to a place on the door he uses (measured from the hinges of the left door). */
	void HoldDoor(const FVector& Place, float Reach);
	void SetDoorAngle(int32 Door, float Degrees);
	/** Can he stand next to this door, or is there a wall? Side: -1 left, 1 right. */
	bool IsDoorFree(float Side, const AActor* Hasan) const;
	/** Gives Hasan back to the player, standing next to the car. */
	void ReleaseDriver();
	/** Hasan rolls over the road, the car drives on alone. */
	void BailOut();
	/** Out of the window of a car that floats or lies on the ground of the lake */
	void SwimOut();
	/** ... or through the windscreen. Speed: of the car just before the crash */
	void FlyOut(const FVector& Speed);
	/** He sits and has shut the door: drives off, or first has to start it without a key */
	void SitReady();
	bool CanDrive() const { return Driver != nullptr && DoorAction == EDoorAction::None; }

	/** A parked car stands like a rock until somebody drives it, so nobody can shove it around. */
	void UpdateParking(float DeltaSeconds);
	/** ... or crashes into it: unfreezes parked cars that this one is about to hit. */
	void WakeCarsAhead();

	EDoorAction DoorAction = EDoorAction::None;
	float DoorTime = 0.f;
	/** The way round the car to the door (car space) and how far along he is. */
	TArray<FVector2D> WalkPath;
	int32 WalkIndex = 0;
	FVector2D WalkPosition = FVector2D(0.f, 0.f);
	float WalkYaw = 0.f;
	float StillTime = 0.f;
	float AwakeUntil = 0.f;
	/** Nobody inside, but still rolling after he jumped out. */
	bool bRollingOn = false;
	/** See Hold */
	float HoldTime = 0.f;
	/** How far each door is open (degrees). */
	float DoorAngles[2] = { 0.f, 0.f };
	/** Somebody still gets through: seconds until it falls shut */
	float DoorHold[2] = { 0.f, 0.f };
	/** The door Hasan uses: -1 = driver's side (left), 1 = passenger side */
	float DoorSide = -1.f;

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Driver;

	bool bTrafficDriver = false;
	bool bTowed = false;
	/** Brakes together with the car in front of it, 0..1 */
	float TowBraking = 0.f;
	/** Sits in his way */
	TWeakObjectPtr<ACitizen> Seated;
	TWeakObjectPtr<ACitizen> Passenger;
	float KnockToTell = 0.f;

	bool bHasansCar = false;
	/** He has started it once: the wires stay together */
	bool bHotwired = false;
	bool bBelt = false;
	/** He took it from somebody, and nobody has lent it to him */
	bool bStolen = false;
	/** He has opened it once */
	bool bUnlocked = false;
	/** Without noise: then the alarm has not noticed anything */
	bool bQuietly = false;
	ECarLock Opening = ECarLock::Open;
	int32 OpenStep = 0;
	/** One picture of EDoorAction::BreakIn */
	void BreakOpen(float DeltaSeconds);
	bool bCarAim = false;
	bool bCarFire = false;
	int32 HotwireStep = 0;
	/** Set while physics still knows the speed before the crash, done at the end of the frame */
	FVector ThrownOut = FVector::ZeroVector;
	bool bTrunkOpen = false;
	/** How far the tailgate is open: 0 = shut, 1 = up */
	float HatchOpen = 0.f;
	float HatchSpeed = 0.f;
	void UpdateHatch(float DeltaSeconds);

	/** What lies in the trunk */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> TrunkMeshes;

	/** Wheel mount points in the car's local space: FL, FR, RL, RR. */
	TArray<FVector> WheelMounts;

	struct FCarWheel
	{
		/** How far it has rolled (radians) */
		float Turned = 0.f;
		/** How much faster than the road it turns (cm/s) */
		float Spin = 0.f;
		/** 0 = it rolls, 1 = it slides or spins with smoke */
		float Slip = 0.f;
		/** 0 = full of air, 1 = flat */
		float Flat = 0.f;
		bool bBurst = false;
		/** Driven on the flat tyre (cm). After a while the rubber is gone and the rim runs on the road */
		float FlatWay = 0.f;
		bool bRubberGone = false;
		FTyreTrack Track;
		FBloodyFoot Blood;
		float NextPuff = 0.f;
	};
	FCarWheel Wheels[4];

	/** The rubber of a wheel as it was made, and where it is in the model */
	TArray<FVector> TyrePoints;
	TArray<FVector> TyreNormals;
	int32 TyreSection = -1;

	/** 0 = first gear. Every change is a short break in the push */
	int32 Gear = 0;
	float ShiftTime = 0.f;

	/** Changes gear and returns how hard the engine pushes, 1 = like Acceleration says. */
	float UpdateGears(float DeltaSeconds, float ForwardSpeed, float Pedal);
	float GetTyreRadius(int32 Wheel) const;
	/** Marks on the road, smoke, squealing, sparks from the rim. RoadPoint: null = in the air */
	void ShowSlip(int32 Wheel, const FHitResult* Road, const FVector& Across, const FVector& Slide, float DeltaSeconds);
	/** A flat tyre is pressed flat where it stands on the road. */
	void SquashTyre(int32 Wheel);

	/** 1 = he pulled the handbrake (or crashed) and still slides, 0 = he just drives */
	float Drifting = 0.f;

	float ThrottleInput = 0.f;
	float BrakeInput = 0.f;
	float SteerInput = 0.f;
	bool bHandbrake = true;

	/** Camera distance and height, on their way to what the player chose. */
	float CarArmLength = 650.f;
	float CarCameraRise = 150.f;
	float CameraYaw = 0.f;
	float CameraPitch = 0.f;
	float LastLookTime = -100.f;
	/** Looking into the curve: how far it is now (degrees) and how fast that changes. */
	float CurveLook = 0.f;
	float CurveLookSpeed = 0.f;
	/** Camera on its way between Hasan (0) and the car (1). */
	float CameraBlend = 1.f;
	/** The point Hasan's camera hangs on, in the world; it trails behind him */
	FVector HasanCameraPivot = FVector::ZeroVector;
	bool bHasHasanPivot = false;
	bool bCameraToCar = true;
	float HasanViewPitch = -10.f;

	/** The car you see stands this much higher than its physics box, so that nothing sinks into the road on a hard landing. */
	float BodyLift = 0.f;
	/** The body scrapes over the road: how fast and where (0 = not at all). */
	float ScrapeSpeed = 0.f;
	FVector ScrapePoint = FVector::ZeroVector;

	TArray<FCarHit> NewHits;
	FVector VelocityBefore = FVector::ZeroVector;
	float NextSparkTime = 0.f;
	float NextScrapeTime = 0.f;
	float SmokeTime = 0.f;

	/** Everybody else has a normal number on the plates instead of Hasan's name */
	void WritePlates();
	/** Everything new, as it came out of the factory */
	void BuildLook();
	bool bPlatesDone = false;
	/** What is written on them */
	FString Plate;

	/** Parked cars are frozen. Let this one move for a while. */
	void WakeUp(float Seconds);
	void UpdateFire(float DeltaSeconds);
	void BlowUp();
	/** Bullets and explosions so far; 1 = that was too much */
	float BulletHurt = 0.f;
	float BlastHurt = 0.f;
	/** Seconds until it blows up, negative = it does not */
	float BlowUpIn = -1.f;
	/** Seconds that it still burns */
	float BurnTime = 0.f;
	float NextFlame = 0.f;
	bool bWrecked = false;
	int32 NumWheelsDown = 0;
	bool bFlooded = false;
	bool bBrokenDown = false;

	bool bBuiltDefaultInput = false;
	float ControlChangedTime = -100.f;
};

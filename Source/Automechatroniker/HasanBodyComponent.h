// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "BodyWounds.h"
#include "HasanLook.h"
#include "ProceduralMeshComponent.h"
#include "HasanBodyComponent.generated.h"

/** Hasan's bones. The order must match BONES in Tools/Blender/hasan.py. */
enum class EHasanBone : uint8
{
	Pelvis, Chest, Head,
	UpperArmL, ForearmL, UpperArmR, ForearmR,
	ThighL, ShinL, FootL, ThighR, ShinR, FootR,
	Count
};

/** How every bone is turned, compared to the bone it hangs on. */
struct FHasanPose
{
	static constexpr int32 NumBones = static_cast<int32>(EHasanBone::Count);

	FQuat Rotation[NumBones];

	/** How far the hips sink below standing height (cm). Only counts with HipDropWeight: 0 = the lower foot decides. */
	float HipDrop = 0.f;
	float HipDropWeight = 0.f;

	FQuat& operator[](EHasanBone Bone) { return Rotation[static_cast<int32>(Bone)]; }

	FHasanPose();

	/** Mixes another pose in: 0 = only this one, 1 = only the other one. */
	void Blend(const FHasanPose& Other, float Alpha);

	/** Left and right swapped. */
	FHasanPose Mirrored() const;

	static FHasanPose Idle(float Time);
	/** RunAlpha: 0 = walking, 1 = running. StepPhase goes round once per two steps (radians) that cover CycleLength (cm). */
	static FHasanPose Walk(float StepPhase, float RunAlpha, float CycleLength, float Sneak = 0.f);
	/** Low on his knees, back round: standing still while he hides */
	static FHasanPose Sneaking(float Time);
	/** His back against a wall: standing, or down behind a low one. bArmed: a pistol ready beside his head */
	static FHasanPose Cover(float Time, float Low, bool bArmed);
	/** Knees bent and arms back, about to jump. */
	static FHasanPose BeforeJump();
	/** Rising: 1 = just left the floor, 0 = highest point, -1 = about to land. RunAlpha: 0 = from standing, 1 = a leap, left leg first. */
	static FHasanPose Jump(float Rising, float RunAlpha);
	/** Knees bent after a landing, or ducking under a car roof. */
	static FHasanPose Crouch();
	/** Hands on the knees, wheezing. */
	static FHasanPose OutOfBreath(float Time);
	/** Curled up for a roll. */
	static FHasanPose Curl();
	/** Climbing. 1 hangs with stretched arms, 2 chest over the edge, 3 a knee on top, 4 low on both feet, 5 to 7 vaulting: takes off, over it, down */
	static FHasanPose Climb(int32 Stage, float Time);
	/** In the water: treading it, breaststroke, crawl, diving. */
	static FHasanPose Swim(const struct FSwimPose& Now);
	/** On a bicycle or a scooter. Hands and feet are put on it afterwards. */
	static FHasanPose Ride(const struct FRidePose& Now);
	/** Falling out of the sky, and hanging below a parachute */
	static FHasanPose Chute(const struct FChutePose& Now);
	/** Small things he does while waiting. Kind: 0 phone, 1 scratches his belly, 2 stretches. */
	static FHasanPose Bored(int32 Kind, float Time);
	/** Halfway into the car: one leg in, head down. */
	static FHasanPose StepIntoCar();
	/** Steer: -1 (left) to 1 (right) */
	static FHasanPose Drive(float Steer);
};

/** Where he is while he climbs: see UHasanClimbComponent. */
struct FClimbPose
{
	/** Between these two poses (0 = as always), and how far (0..1) */
	float StageA = 0.f;
	float StageB = 0.f;
	float Part = 0.f;
	float Seconds = 0.f;
	/** 1 = the lower foot stands on something */
	float Floor = 1.f;
	/** Left, right: 1 = holds on to its place in the world */
	float Hands[2] = { 0.f, 0.f };
	FVector Places[2] = { FVector::ZeroVector, FVector::ZeroVector };
};

/** In the water: see UHasanSwimComponent. */
struct FSwimPose
{
	/** 1 = he swims */
	float Amount = 0.f;
	/** 0 = upright, 1 = flat */
	float Level = 0.f;
	/** 1 = crawl */
	float Haste = 0.f;
	/** 1 = below the surface */
	float Under = 0.f;
	/** Degrees, up or down */
	float Tilt = 0.f;
	/** 1 = he does not move any more */
	float Limp = 0.f;
	/** One stroke = 1 */
	float Phase = 0.f;
	float Seconds = 0.f;
	/** Height of his hips above where his feet would stand (cm) */
	float Hips = 95.f;
};

/** On a bicycle or a scooter: see UHasanVeloComponent. Places in its own space (cm), X = forwards */
struct FRidePose
{
	/** 1 = he rides */
	float Amount = 0.f;
	/** On a board instead of a saddle */
	bool bStands = false;
	/** Its own space, seen from the ground below him: how it leans and climbs */
	FTransform Place;
	FVector Hips = FVector(0.0, 0.0, 94.0);
	/** How far he leans over the handlebar (degrees) */
	float Lean = 0.f;
	/** 1 = out of the saddle, with everything he has */
	float Power = 0.f;
	/** Radians, 0 = the left pedal is up */
	float Crank = 0.f;
	/** 0..1 */
	float Fast = 0.f;
	/** -1..1: into a curve */
	float Turn = 0.f;
	/** 1 = it does not move, and his left foot is on the ground */
	float Stands = 0.f;
	/** Left, right: the middle of the grips, and where the balls of his feet are */
	FVector Grips[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector Feet[2] = { FVector::ZeroVector, FVector::ZeroVector };
};

/** In the air with a parachute: see UHasanChuteComponent. */
struct FChutePose
{
	float Amount = 0.f;
	/** 0 = belly down in the wind, 1 = below the cloth */
	float Hangs = 0.f;
	/** 1 = head first */
	float Dive = 0.f;
	/** -1..1 */
	float Turn = 0.f;
	/** 1 = both brakes down to his hips */
	float Flare = 0.f;
	float Seconds = 0.f;
	/** How far he swings: forwards (+ = the legs go ahead) and to the side (degrees) */
	FVector2D Swing = FVector2D::ZeroVector;
};

/** Fighting for his balance: see UHasanBalanceComponent. */
struct FBalancePose
{
	/** 0..1: how much of it one sees */
	float Amount = 0.f;
	/** Degrees, forwards and to the right */
	FVector2D Lean = FVector2D::ZeroVector;
	/** 0..1: how wildly he waves his arms */
	float Flail = 0.f;
	float Seconds = 0.f;
	/** Left, right: these places in the world are where his feet stand, and so high they are lifted (cm) */
	FVector Feet[2] = { FVector::ZeroVector, FVector::ZeroVector };
	float Lift[2] = { 0.f, 0.f };
	/** The hand that found something to hold on to: 0 left, 1 right, -1 none */
	int32 HoldHand = -1;
	float HoldPart = 0.f;
	FVector HoldPlace = FVector::ZeroVector;
};

/** What the body has to know about the gun in his hands. In the gun's own space: its middle is where the right hand holds it. */
struct FGunHold
{
	/** Long guns: against the shoulder, both hands on them all the time. Others hang in one hand until he aims */
	bool bLong = false;
	/** One stretched arm, gun tilted, like a gangster; the left hand only helps to reload */
	bool bOneHand = false;
	/** Grenades: he swings his arm back and throws */
	bool bThrown = false;
	/** The tube of a rocket launcher lies on his shoulder */
	bool bShoulder = false;
	/** From the hand back to the end of the stock (cm) */
	float Stock = 0.f;
	/** Where the left hand supports it */
	FVector Support = FVector::ZeroVector;
	/** Where the magazine or the shells go in */
	FVector Magazine = FVector::ZeroVector;
};

/**
 * Hasan's low-poly body. It bends its own vertices every frame (about 3,000 triangles, cheap),
 * so there is no skeleton asset or animation file to import.
 * It looks at what the character is doing and picks standing, walking, running, jumping or driving.
 */
UCLASS(ClassGroup = (Automechatroniker), meta = (BlueprintSpawnableComponent))
class AUTOMECHATRONIKER_API UHasanBodyComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UHasanBodyComponent(const FObjectInitializer& ObjectInitializer);

	virtual ~UHasanBodyComponent() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 0 = standing, 1 = sitting behind the wheel. The car moves this while he gets in or out. */
	void SetSeated(float NewSeated) { Seated = FMath::Clamp(NewSeated, 0.f, 1.f); }
	/** Which door he uses: -1 = left, 1 = right. The hand next to its hinges does the work. */
	void SetDoorSide(float NewSide) { DoorSide = NewSide < 0.f ? -1.f : 1.f; }
	/** 0..1: his hand on something, for example a door handle. It stays there while the thing moves. */
	void SetReach(float NewReach) { Reach = FMath::Clamp(NewReach, 0.f, 1.f); }
	/** What the hand holds on to: a place on this component, in its own space. */
	void SetHandTarget(const USceneComponent* Thing, const FVector& PlaceOnIt);
	/** 0..1: leans out and ducks, so the head gets under the edge of the roof. */
	void SetDuck(float NewDuck) { Duck = FMath::Clamp(NewDuck, 0.f, 1.f); }
	/** The car he gets into: his feet step over its sill and stay above its floor and above the road (null = no car). */
	void SetCar(const USceneComponent* NewCar) { Car = NewCar; }
	/** Moving across the seats: -1 = to the left, 1 = to the right, 0 = sitting still. */
	void SetSlide(float NewSlide) { Slide = FMath::Clamp(NewSlide, -1.f, 1.f); }
	/** While sitting: 1 = hands on the wheel, 0 = hands on his legs. */
	void SetHandsOnWheel(float NewAlpha) { HandsOnWheel = FMath::Clamp(NewAlpha, 0.f, 1.f); }
	/** Guard, blows, dodging: see UHasanMeleeComponent. */
	TUniquePtr<struct FPersonActing> Acting;
	/** On: he keeps looking ahead and his legs walk in any direction, also without a gun. */
	void SetStrafing(bool bNewStrafing) { bStrafing = bNewStrafing; }
	/** A wound at this place on his skin (in the world). It stays until he washes: see Wash. */
	void AddWound(const FVector& Place, float Size);
	void AddStain(const FVector& Place, float Size);
	void Wash();
	FVector GetFootPlace(bool bLeft) const;
	/** Goes up by one whenever a foot lands. Even numbers: the left one. */
	int32 GetStepCount() const { return StepCount; }

	/** Low and quiet */
	/** Climbing: 1 = follow this pose, 0 = finished, glide back to normal */
	void SetClimb(float Amount, const FClimbPose& NewClimb) { WantedClimb = Amount; if (Amount > 0.f) { ClimbPose = NewClimb; } }
	void SetSwim(const FSwimPose& NewSwim) { bSwims = NewSwim.Amount > 0.f; if (bSwims) { SwimPose = NewSwim; } }
	void SetRide(const FRidePose& NewRide) { RidePose = NewRide; }
	void SetChute(const FChutePose& NewChute) { ChutePose = NewChute; }
	/** Amount: 0 = dry, 1 = dripping. Line: up to this height above his feet (cm) */
	void SetWet(float Amount, float Line);
	/** Somewhere on his clothes, where a drop falls off (in the world). Below: not higher than this above his feet */
	FVector FindDripPlace(float Below) const;
	/** Something heavy lies over his right shoulder, and that arm holds it. 0..1 */
	void SetLoad(float NewLoad) { Load = FMath::Clamp(NewLoad, 0.f, 1.f); }
	/** 0..1: holds something flat in his right hand, in front of his chest, to look at it. Where it lies then: GetReadPlace */
	void SetReading(float NewReading) { Reading = FMath::Clamp(NewReading, 0.f, 1.f); }
	/** In the world. X = to the top of the page, Z = to his eyes */
	FTransform GetReadPlace() const;
	void SetSneaking(bool bNewSneaking) { bSneaking = bNewSneaking; }
	/** Something under the hoodie makes him this much thicker all around (cm). */
	void SetPadding(float NewPadding) { WantedPadding = NewPadding; }
	float GetSneak() const { return SneakAlpha; }
	/** 0 = fine, 1 = he drags one leg and holds his side */
	void SetLimping(float NewLimp) { WantedLimp = NewLimp; }

	/** Everything back to standing next to the car. */
	void ResetCarPose();
	/** Walk on the spot at this speed (cm/s) while something else moves him. Negative = use his real speed. */
	void SetScriptedSpeed(float NewSpeed) { ScriptedSpeed = NewSpeed; }
	/** On: bends his knees and swings the arms back for a jump. */
	void SetAboutToJump(bool bAboutToJump) { WantedJumpPrep = bAboutToJump ? 1.f : 0.f; }
	/** On: rolls over the ground head over heels. Off: finishes the roll and gets up. */
	void SetTumbling(bool bNewTumbling) { bTumbling = bNewTumbling; }
	/** Still rolling or getting up. */
	bool IsTumbling() const { return bTumbling || bLimp || TumbleAlpha > 0.03f; }
	/** 0 = upright, 1 = rolled up like a ball. */
	float GetBall() const { return FMath::Max(TumbleAlpha, RollAmount); }
	/** How far a gun sticks out of his back in cm: rolling over it lifts him a bit. */
	void SetBackLoad(float Thickness) { BackLoad = Thickness; }
	float GetBackLoad() const { return BackLoad; }
	/** The quick roll while he aims. Angle: 0..360 degrees forwards, or negative to roll backwards. Amount: 0 = standing, 1 = a ball. */
	void SetRoll(float Angle, float Amount) { RollAngle = Angle; RollAmount = FMath::Clamp(Amount, 0.f, 1.f); }
	void SetSteer(float NewSteer) { TargetSteer = NewSteer; }

	/** Puts a gun into his hands, or takes it away (null). It is attached to this component and follows the hands. */
	void SetGun(USceneComponent* NewGun, const FGunHold& Hold);
	/** 0 = gun lowered, 1 = ready to shoot at a place in the world. While he aims he can walk in every direction. */
	void SetGunAim(float NewRaised, const FVector& AimAt) { GunRaised = FMath::Clamp(NewRaised, 0.f, 1.f); GunAimAt = AimAt; }
	/** 0..1: reaches for his pocket or his back, where the guns are. */
	void SetGunDraw(float NewDraw) { GunDraw = FMath::Clamp(NewDraw, 0.f, 1.f); }
	/** The left hand while reloading: 0 = on the gun, 1 = at the magazine, 2 = at his belt. */
	void SetGunReload(float NewReload) { GunReload = FMath::Clamp(NewReload, 0.f, 2.f); }
	/** 0 = arm ready, 0.3 = far back, 0.5 = the grenade leaves the hand, 1 = arm down again */
	void SetGunThrow(float NewThrow) { GunThrow = NewThrow; }
	/** The gun jumps back (cm) and its muzzle up (degrees). Support: the left hand moves back with a pump (cm). */
	void SetGunKick(float Back, float Up, float Support) { GunKickBack = Back; GunKickUp = Up; GunPump = Support; }
	/**
	 * A second gun hangs in his left hand. Middle: the place on it where he carries it, in its own space.
	 * Amount: 0 = the hand is empty, 1 = he carries it. Where the gun is then: GetLeftCarryPlace.
	 */
	void SetLeftCarry(const FVector& Middle, float Amount) { CarryBalance = Middle; LeftCarry = FMath::Clamp(Amount, 0.f, 1.f); }
	/** All in the space of this component */
	const FTransform& GetLeftCarryPlace() const { return LeftCarryPlace; }
	/** The model as it was drawn, and as it is bent right now, point by point. In the space of this component */
	const TArray<FVector>& GetRestPositions() const { return RestSections[0].Positions; }
	const TArray<FVector>& GetRestNormals() const { return RestSections[0].Normals; }
	const TArray<FVector>& GetBentPositions() const { return BentPositions.Num() > 0 ? BentPositions : RestSections[0].Positions; }
	const TArray<FVector>& GetBentNormals() const { return BentNormals.Num() > 0 ? BentNormals : RestSections[0].Normals; }
	/** Does he need his left hand for a car right now? */
	bool IsLeftHandBusy() const { return WantedClimb > 0.f || Seated > 0.f || ScriptedSpeed >= 0.f || (Reach > 0.f && DoorSide < 0.f); }
	/** Moves a place on his back (measured on the standing model) along with his chest. */
	const FTransform& GetChestMove() const { return ChestMove; }
	/** What he wears, and what the barber has left. BeardLength: how far it stands off (cm) */
	/** Belly: 0 = as he was modelled, 1 = the largest one. Muscle: the same for arms and shoulders */
	void Dress(const FHasanLook& NewLook, float BeardLength, float Belly, float Muscle = 0.f);
	/** He has something to do and does not get bored. */
	void SetAttentive(bool bNewAttentive) { bAttentive = bNewAttentive; }

	void SetBalance(const FBalancePose& NewBalance) { Balance = NewBalance; }
	/** After some beers: 0..1, and the clock it sways to */
	void SetSway(float Amount, float Seconds) { SwayAmount = Amount; SwayTime = Seconds; }
	/** 0..1: leans with his back against a wall. Low: 1 = sits down behind it */
	void SetCover(float Amount, float Low) { CoverAlpha = Amount; CoverLow = Low; }
	/** 0..1: he does not look, only the gun is held over a wall or around a corner, at this place in the world. */
	void SetBlindGun(float Amount, const FVector& Place) { BlindAlpha = Amount; BlindPlace = Amount > 0.f && !Place.IsNearlyZero() ? Place : BlindPlace; }
	/** Nothing holds him up any more: from his last pose on he falls like a real body, with this speed. */
	void Collapse(const FVector& Velocity);
	/** Gets up from the way he lies there; it takes this many seconds. The character has to stand in the right place already. */
	void Recover(float Seconds);
	bool IsLimp() const { return bLimp; }
	class FPersonRagdoll& GetRagdoll() { return *Ragdoll; }

	/** Where the left hand holds things, in the world. */
	FVector GetLeftPalm() const;
	FVector GetRightPalm() const;
	/** His 3D model, standing with his arms down */
	static const struct FAutoModel& GetModel();
	/** More in the car than out of it */
	bool IsSitting() const { return Seated > 0.45f; }
	/** Is a car, or getting into one, using his hands? */
	bool IsBusyWithCar() const { return Seated > 0.f || Reach > 0.f || ScriptedSpeed >= 0.f; }

	/** Bends the model into a pose. bFeetOnGround moves the body up or down so the lower foot touches the floor. */
	/** OnRoad 1 = whatever is lowest touches the road, for rolling and lying. */
	void ApplyPose(const FHasanPose& Pose, float GroundAlpha, const FVector& Offset = FVector::ZeroVector, float OnRoad = 0.f);

private:
	struct FSectionCopy
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		/** Where a vest under the hoodie pushes every vertex, 0 to 1 long */
		TArray<FVector> Outwards;
	};

	/** Draws him with the bones like this. In the space of this component */
	void FindLimpBones(FQuat* OutRotation, FVector* OutPosition) const;
	void BendSkin(const FQuat* BoneRotation, const FVector* BonePosition);
	/** Both feet stay where they stand, and the hips go down as far as they need to. */
	void PlantFeet(FQuat* BoneRotation, FVector* BonePosition) const;
	/** Two bones from the hip to the ankle; the knee bends further to where it already points. */
	static void PlaceAnkle(FQuat* BoneRotation, FVector* BonePosition, int32 Thigh, const FVector& Ankle, const FVector& KneeWay);

	/** The model as it was drawn, before bending. */
	TArray<FSectionCopy> RestSections;

	/** Reused every frame. */
	TArray<FVector> BentPositions;
	TArray<FVector> BentNormals;

	FHasanPose MakeIdlePose(float DeltaTime);

	/** The left arm hangs a little away from his body and the hand closes around the second gun. */
	void CarryOnTheLeft(FQuat* BoneRotation, FVector* BonePosition);

	/** Works out where the gun is and moves both arms to it. */
	void HoldGun(FQuat* BoneRotation, FVector* BonePosition);
	/** Two bones from the shoulder to the wrist, and the hand turned the way it holds something. */
	void PlaceHand(FQuat* BoneRotation, FVector* BonePosition, bool bRight, const FVector& Wrist, const FQuat& HandTurn, float Strength);
	/** Finds the points of both hands and closes the fingers once. */
	void PrepareHands();

	/** One point of a hand: how much it follows the wrist, and where it is with closed fingers. */
	struct FHandPoint
	{
		int32 Vertex = 0;
		int32 Hand = 0; // 0 left, 1 right
		float Weight = 0.f;
		FVector Position = FVector::ZeroVector;
		FVector Normal = FVector::ZeroVector;
	};
	TArray<FHandPoint> HandPoints;

	int32 FindVertex(const FVector& Place) const;
	void PaintBlood();
	FBodyWounds Wounds;
	TArray<FColor> BloodColors;
	float PaintPause = 0.f;
	bool bPaintNeeded = false;
	FClimbPose ClimbPose;
	FSwimPose SwimPose;
	FRidePose RidePose;
	FChutePose ChutePose;
	/** Both hands on the brakes of the parachute */
	void HoldBrakes(FQuat* BoneRotation, FVector* BonePosition);
	/** Hands on the grips, feet on the pedals, and all of him leans with it */
	void HoldVelo(FQuat* BoneRotation, FVector* BonePosition, bool bHands);
	bool bSwims = false;
	float SwimAlpha = 0.f;
	float Wet = 0.f;
	float WetLine = 0.f;
	float WantedClimb = 0.f;
	float Load = 0.f;
	float Reading = 0.f;
	FTransform ReadPlace;
	float ClimbAlpha = 0.f;
	float SnackAlpha = 0.f;
	bool bSneaking = false;
	float SneakAlpha = 0.f;
	float Padding = 0.f;
	float WantedPadding = 0.f;
	float WantedLimp = 0.f;
	float LimpAlpha = 0.f;
	bool bStrafing = false;
	float StrafeAlpha = 0.f;
	int32 StepCount = 0;
	FVector FootPlace[2] = { FVector::ZeroVector, FVector::ZeroVector };

	FQuat WristTurn[2] = { FQuat::Identity, FQuat::Identity };
	FVector WristPlace[2] = { FVector::ZeroVector, FVector::ZeroVector };
	float Fist[2] = { 0.f, 0.f };
	FVector LeftPalm = FVector::ZeroVector;
	FVector RightPalm = FVector::ZeroVector;

	FVector CarryBalance = FVector::ZeroVector;
	float LeftCarry = 0.f;
	FTransform LeftCarryPlace;
	FTransform ChestMove;
	bool bAttentive = false;
	FHasanLook Wears;
	/** The head as it has been modelled: the hair can be cut, and the beard grows */
	TArray<FVector> HeadPositions;
	TArray<FVector> FlatNormals;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Hat;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Glasses;

	TUniquePtr<class FPersonRagdoll> Ragdoll;
	bool bLimp = false;
	FBalancePose Balance;
	float SwayAmount = 0.f;
	float SwayTime = 0.f;
	/** 0..1: he carries it in front of him when he walks */
	float BellySize = 0.f;
	float CoverAlpha = 0.f;
	float CoverLow = 0.f;
	float BlindAlpha = 0.f;
	FVector BlindPlace = FVector::ZeroVector;
	/** The bones in the last picture, and where he lay when he began to get up */
	FQuat LastRotation[FHasanPose::NumBones];
	FVector LastPosition[FHasanPose::NumBones];
	FQuat LyingRotation[FHasanPose::NumBones];
	FVector LyingPosition[FHasanPose::NumBones];
	float RecoverTime = 0.f;
	float RecoverLength = 0.f;

	TWeakObjectPtr<USceneComponent> Gun;
	FGunHold GunHold;
	FVector GunAimAt = FVector::ZeroVector;
	float GunRaised = 0.f;
	float GunDraw = 0.f;
	float GunReload = 0.f;
	float GunThrow = 0.f;
	float GunKickBack = 0.f;
	float GunKickUp = 0.f;
	float GunPump = 0.f;
	/** Up and down angle of the shot (degrees), + = up */
	float AimPitch = 0.f;
	/** Walking sideways while aiming: the legs turn this far (degrees) */
	float LegYaw = 0.f;

	/** Bends the arm (and if need be the back) until the hand is where it should be. */
	void ReachForTarget(FQuat* BoneRotation, FVector* BonePosition) const;
	/** Lifts the knees where a foot would go through the car or the road. */
	void StepOverSill(FQuat* BoneRotation, FVector* BonePosition) const;

	/** How far the character hovers over the floor (cm). */
	float FloorGap = 0.f;
	bool bTumbling = false;
	/** 0 = on his feet, 1 = rolling */
	float TumbleAlpha = 0.f;
	float RollAngle = 0.f;
	float RollAmount = 0.f;
	float BackLoad = 0.f;
	/** Degrees rolled so far */
	float TumbleAngle = 0.f;
	float Seated = 0.f;
	float Reach = 0.f;
	float DoorSide = -1.f;
	float Duck = 0.f;
	float Slide = 0.f;
	float HandsOnWheel = 1.f;
	TWeakObjectPtr<const USceneComponent> Car;
	TWeakObjectPtr<const USceneComponent> HandThing;
	FVector HandPlace = FVector::ZeroVector;
	float ScriptedSpeed = -1.f;
	float TargetSteer = 0.f;
	float Steer = 0.f;
	float StepPhase = 0.f;
	float MoveAlpha = 0.f;
	float RunAlpha = 0.f;
	float AirAlpha = 0.f;
	float IdleTime = 0.f;

	/** Leaning forwards/backwards and sideways (degrees), on springs. */
	float LeanAngle = 0.f;
	float LeanSpeed = 0.f;
	float TipAngle = 0.f;
	float TipSpeed = 0.f;
	float LastSpeed = 0.f;
	float LastYaw = 0.f;

	/** 0 = fresh, 1 = needs a break. Fills up while running. */
	float Tiredness = 0.f;
	bool bCatchingBreath = false;
	float BreathAlpha = 0.f;
	/** Bent knees after a jump: a spring that gives way and comes back up. */
	float LandAlpha = 0.f;
	float LandSpeed = 0.f;
	/** Bent knees before a jump. */
	float JumpPrep = 0.f;
	float WantedJumpPrep = 0.f;
	/** In the air: 1 = going up, -1 = coming down. */
	float Rising = 0.f;
	float TakeOffSpeed = 330.f;
	float FallSpeed = 0.f;
	float JumpRunAlpha = 0.f;
	bool bLeftLegLeads = true;
	bool bWasInAir = false;
	int32 BoredKind = 0;
	float BoredTime = 0.f;
	float StandingTime = 0.f;
};

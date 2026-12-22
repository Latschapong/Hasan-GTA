// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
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
	static FHasanPose Walk(float StepPhase, float RunAlpha, float CycleLength);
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
	/** Small things he does while waiting. Kind: 0 phone, 1 scratches his belly, 2 stretches. */
	static FHasanPose Bored(int32 Kind, float Time);
	/** Halfway into the car: one leg in, head down. */
	static FHasanPose StepIntoCar();
	/** Steer: -1 (left) to 1 (right) */
	static FHasanPose Drive(float Steer);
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
	/** Everything back to standing next to the car. */
	void ResetCarPose();
	/** Walk on the spot at this speed (cm/s) while something else moves him. Negative = use his real speed. */
	void SetScriptedSpeed(float NewSpeed) { ScriptedSpeed = NewSpeed; }
	/** On: bends his knees and swings the arms back for a jump. */
	void SetAboutToJump(bool bAboutToJump) { WantedJumpPrep = bAboutToJump ? 1.f : 0.f; }
	/** On: rolls over the ground head over heels. Off: finishes the roll and gets up. */
	void SetTumbling(bool bNewTumbling) { bTumbling = bNewTumbling; }
	/** Still rolling or getting up. */
	bool IsTumbling() const { return bTumbling || TumbleAlpha > 0.03f; }
	void SetSteer(float NewSteer) { TargetSteer = NewSteer; }

	/** Bends the model into a pose. bFeetOnGround moves the body up or down so the lower foot touches the floor. */
	void ApplyPose(const FHasanPose& Pose, float GroundAlpha, const FVector& Offset = FVector::ZeroVector);

private:
	struct FSectionCopy
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
	};

	/** The model as it was drawn, before bending. */
	TArray<FSectionCopy> RestSections;

	/** Reused every frame. */
	TArray<FVector> BentPositions;
	TArray<FVector> BentNormals;

	FHasanPose MakeIdlePose(float DeltaTime);

	/** Bends the arm (and if need be the back) until the hand is where it should be. */
	void ReachForTarget(FQuat* BoneRotation, FVector* BonePosition) const;
	/** Lifts the knees where a foot would go through the car or the road. */
	void StepOverSill(FQuat* BoneRotation, FVector* BonePosition) const;

	/** How far the character hovers over the floor (cm). */
	float FloorGap = 0.f;
	bool bTumbling = false;
	/** 0 = on his feet, 1 = rolling */
	float TumbleAlpha = 0.f;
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

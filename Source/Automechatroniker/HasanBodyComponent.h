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

	FQuat& operator[](EHasanBone Bone) { return Rotation[static_cast<int32>(Bone)]; }

	FHasanPose();

	/** Mixes another pose in: 0 = only this one, 1 = only the other one. */
	void Blend(const FHasanPose& Other, float Alpha);

	static FHasanPose Idle(float Time);
	/** RunAlpha: 0 = walking, 1 = running. StepPhase goes round once per two steps (radians). */
	static FHasanPose Walk(float StepPhase, float RunAlpha);
	static FHasanPose Jump();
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

	/** Sit behind the wheel instead of standing. */
	void SetDriving(bool bNewDriving);
	void SetSteer(float NewSteer) { TargetSteer = NewSteer; }

	/** Bends the model into a pose. bFeetOnGround moves the body up or down so the lower foot touches the floor. */
	void ApplyPose(const FHasanPose& Pose, float GroundAlpha);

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

	bool bDriving = false;
	float TargetSteer = 0.f;
	float Steer = 0.f;
	float StepPhase = 0.f;
	float MoveAlpha = 0.f;
	float RunAlpha = 0.f;
	float AirAlpha = 0.f;
	float IdleTime = 0.f;
};

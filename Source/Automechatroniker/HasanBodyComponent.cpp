// Grand Theft Automechatroniker

#include "HasanBodyComponent.h"
#include "AutoModel.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "ModelData/Hasan.inl"

namespace
{
	/** The bone each bone hangs on (-1 = none). Parents always come before their children. */
	const int32 BoneParents[FHasanPose::NumBones] = { -1, 0, 1, 1, 3, 1, 5, 0, 7, 8, 0, 10, 11 };

	/** Height of the ankle joint when the foot stands flat on the floor. */
	constexpr double AnkleHeight = 9.0;

	/** Positive = the arm or leg swings forward. */
	FQuat Swing(float Degrees)
	{
		return FQuat(FVector(0.0, 1.0, 0.0), -FMath::DegreesToRadians(Degrees));
	}

	/** Positive = lean forward (chest, head). */
	FQuat Lean(float Degrees)
	{
		return Swing(-Degrees);
	}

	/** Positive = turn to the right. */
	FQuat Turn(float Degrees)
	{
		return FQuat(FVector(0.0, 0.0, 1.0), FMath::DegreesToRadians(Degrees));
	}

	/** Positive = lift the arm away from the body. Side: -1 left, 1 right. */
	FQuat Spread(float Degrees, float Side)
	{
		return FQuat(FVector(1.0, 0.0, 0.0), -FMath::DegreesToRadians(Degrees * Side));
	}
}

FHasanPose::FHasanPose()
{
	for (FQuat& Bone : Rotation)
	{
		Bone = FQuat::Identity;
	}
}

void FHasanPose::Blend(const FHasanPose& Other, float Alpha)
{
	if (Alpha <= 0.001f)
	{
		return;
	}
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		Rotation[Bone] = FQuat::Slerp(Rotation[Bone], Other.Rotation[Bone], FMath::Min(Alpha, 1.f));
	}
}

FHasanPose FHasanPose::Idle(float Time)
{
	FHasanPose Pose;
	const float Breath = FMath::Sin(Time * 1.7f);
	Pose[EHasanBone::Chest] = Lean(-1.f + 1.2f * Breath);
	// Looks left and right now and then, in case Herr Buenzli is coming
	Pose[EHasanBone::Head] = Turn(22.f * FMath::Pow(FMath::Sin(Time * 0.45f), 5.f)) * Lean(2.f - 1.2f * Breath);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(2.f + Breath, Side) * Swing(-3.f);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(14.f);
	}
	return Pose;
}

FHasanPose FHasanPose::Walk(float StepPhase, float RunAlpha)
{
	FHasanPose Pose;

	const float LegSwing = FMath::Lerp(27.f, 44.f, RunAlpha);
	const float LegForward = FMath::Lerp(2.f, 12.f, RunAlpha);
	const float KneeStand = FMath::Lerp(6.f, 18.f, RunAlpha);
	const float KneeLift = FMath::Lerp(42.f, 78.f, RunAlpha);
	const float ArmSwing = FMath::Lerp(24.f, 46.f, RunAlpha);
	const float ElbowBend = FMath::Lerp(18.f, 82.f, RunAlpha);
	const float Sway = FMath::Sin(StepPhase);

	Pose[EHasanBone::Pelvis] = Turn(5.f * Sway);
	Pose[EHasanBone::Chest] = Lean(FMath::Lerp(3.f, 13.f, RunAlpha)) * Turn(-11.f * Sway);
	Pose[EHasanBone::Head] = Lean(FMath::Lerp(-2.f, -9.f, RunAlpha)) * Turn(6.f * Sway);

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const float Phase = StepPhase + (bLeft ? 0.f : UE_PI);

		const float Thigh = LegForward + LegSwing * FMath::Sin(Phase);
		// The knee bends while the leg travels forward, and is nearly straight while it carries him
		const float Knee = KneeStand + KneeLift * FMath::Square(FMath::Max(0.f, FMath::Cos(Phase + 0.25f)));
		// The foot stays level with the ground, but never bends further than an ankle can
		const float Foot = FMath::Clamp((Knee - Thigh) * 0.75f, -32.f, 22.f);

		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Swing(Thigh);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-Knee);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(Foot);

		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(FMath::Lerp(3.f, 9.f, RunAlpha), Side) * Swing(-ArmSwing * FMath::Sin(Phase));
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(ElbowBend - 10.f * FMath::Sin(Phase));
	}
	return Pose;
}

FHasanPose FHasanPose::Jump()
{
	FHasanPose Pose;
	Pose[EHasanBone::Chest] = Lean(8.f);
	Pose[EHasanBone::Head] = Lean(-6.f);
	Pose[EHasanBone::ThighL] = Swing(48.f);
	Pose[EHasanBone::ShinL] = Swing(-70.f);
	Pose[EHasanBone::ThighR] = Swing(8.f);
	Pose[EHasanBone::ShinR] = Swing(-38.f);
	Pose[EHasanBone::FootL] = Swing(-15.f);
	Pose[EHasanBone::FootR] = Swing(-25.f);
	Pose[EHasanBone::UpperArmL] = Spread(48.f, -1.f) * Swing(18.f);
	Pose[EHasanBone::UpperArmR] = Spread(48.f, 1.f) * Swing(18.f);
	Pose[EHasanBone::ForearmL] = Swing(40.f);
	Pose[EHasanBone::ForearmR] = Swing(40.f);
	return Pose;
}

FHasanPose FHasanPose::Drive(float Steer)
{
	FHasanPose Pose;
	Pose[EHasanBone::Pelvis] = Lean(-14.f);
	Pose[EHasanBone::Chest] = Lean(-2.f);
	Pose[EHasanBone::Head] = Turn(18.f * Steer) * Lean(13.f);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Swing(81.f);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-15.f);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-25.f);
		// One hand goes up while the other goes down
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(-10.f, Side) * Swing(48.f + 16.f * Steer * -Side);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(42.f);
	}
	return Pose;
}

UHasanBodyComponent::UHasanBodyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void UHasanBodyComponent::BeginPlay()
{
	Super::BeginPlay();

	const FAutoModel& Model = AutoData_Hasan::Model;
	AutoModels::Build(this, Model);

	RestSections.SetNum(Model.NumSections);
	for (int32 SectionIndex = 0; SectionIndex < Model.NumSections; ++SectionIndex)
	{
		AutoModels::ReadSection(Model, SectionIndex, RestSections[SectionIndex].Positions, RestSections[SectionIndex].Normals);
	}
}

void UHasanBodyComponent::SetDriving(bool bNewDriving)
{
	bDriving = bNewDriving;
	TargetSteer = 0.f;
	Steer = 0.f;
	MoveAlpha = 0.f;
	AirAlpha = 0.f;
}

void UHasanBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsVisible())
	{
		return;
	}

	if (bDriving)
	{
		Steer = FMath::FInterpTo(Steer, TargetSteer, DeltaTime, 8.f);
		ApplyPose(FHasanPose::Drive(Steer), 0.f);
		return;
	}

	float Speed = 0.f;
	bool bInAir = false;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Speed = static_cast<float>(Character->GetVelocity().Size2D());
		bInAir = Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling();
	}

	// Speeds in cm/s: standing below 20, a normal walk is 380, sprinting is 680
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Clamp((Speed - 20.f) / 130.f, 0.f, 1.f), DeltaTime, 12.f);
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::Clamp((Speed - 400.f) / 230.f, 0.f, 1.f), DeltaTime, 8.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, bInAir ? 1.f : 0.f, DeltaTime, 14.f);
	IdleTime += DeltaTime;

	// Steps follow the distance covered, so the feet do not slide much
	const float StrideLength = FMath::Lerp(200.f, 310.f, RunAlpha);
	StepPhase = FMath::Fmod(StepPhase + Speed * DeltaTime / StrideLength * UE_TWO_PI, UE_TWO_PI);

	FHasanPose Pose = FHasanPose::Idle(IdleTime);
	Pose.Blend(FHasanPose::Walk(StepPhase, RunAlpha), MoveAlpha);
	Pose.Blend(FHasanPose::Jump(), AirAlpha);
	ApplyPose(Pose, 1.f - AirAlpha);
}

void UHasanBodyComponent::ApplyPose(const FHasanPose& Pose, float GroundAlpha)
{
	const FAutoModel& Model = AutoData_Hasan::Model;
	if (RestSections.Num() != Model.NumSections)
	{
		return; // not built yet
	}

	// ---- Bones: walk down from the pelvis ----
	FQuat BoneRotation[FHasanPose::NumBones];
	FVector BonePosition[FHasanPose::NumBones];
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		const FVector Joint(AutoData_Hasan::Joints[Bone]);
		const int32 Parent = BoneParents[Bone];
		if (Parent < 0)
		{
			BoneRotation[Bone] = Pose.Rotation[Bone];
			BonePosition[Bone] = Joint;
		}
		else
		{
			const FVector ParentJoint(AutoData_Hasan::Joints[Parent]);
			BoneRotation[Bone] = BoneRotation[Parent] * Pose.Rotation[Bone];
			BonePosition[Bone] = BonePosition[Parent] + BoneRotation[Parent].RotateVector(Joint - ParentJoint);
		}
	}

	// ---- Put the lower foot on the floor ----
	const double LowerAnkle = FMath::Min(
		BonePosition[static_cast<int32>(EHasanBone::FootL)].Z,
		BonePosition[static_cast<int32>(EHasanBone::FootR)].Z);
	const FVector Drop(0.0, 0.0, (AnkleHeight - LowerAnkle) * GroundAlpha);
	for (FVector& Position : BonePosition)
	{
		Position += Drop;
	}

	// ---- Skin: every vertex follows up to two bones ----
	const TArray<FVector2D> NoUVs;
	const TArray<FColor> NoColors;
	const TArray<FProcMeshTangent> NoTangents;

	for (int32 SectionIndex = 0; SectionIndex < Model.NumSections; ++SectionIndex)
	{
		const FSectionCopy& Rest = RestSections[SectionIndex];
		const uint8* Skin = Model.Skin + Model.Sections[SectionIndex].FirstVertex * 3;
		const int32 NumVertices = Rest.Positions.Num();
		BentPositions.SetNum(NumVertices);
		BentNormals.SetNum(NumVertices);

		for (int32 Index = 0; Index < NumVertices; ++Index)
		{
			const int32 BoneA = Skin[Index * 3];
			const int32 BoneB = Skin[Index * 3 + 1];
			const double WeightB = Skin[Index * 3 + 2] / 255.0;

			FVector Position = BonePosition[BoneA] + BoneRotation[BoneA].RotateVector(Rest.Positions[Index] - FVector(AutoData_Hasan::Joints[BoneA]));
			FVector Normal = BoneRotation[BoneA].RotateVector(Rest.Normals[Index]);
			if (WeightB > 0.0)
			{
				const FVector PositionB = BonePosition[BoneB] + BoneRotation[BoneB].RotateVector(Rest.Positions[Index] - FVector(AutoData_Hasan::Joints[BoneB]));
				const FVector NormalB = BoneRotation[BoneB].RotateVector(Rest.Normals[Index]);
				Position = FMath::Lerp(Position, PositionB, WeightB);
				Normal = FMath::Lerp(Normal, NormalB, WeightB).GetSafeNormal();
			}
			BentPositions[Index] = Position;
			BentNormals[Index] = Normal;
		}

		UpdateMeshSection(SectionIndex, BentPositions, BentNormals, NoUVs, NoColors, NoTangents);
	}
}

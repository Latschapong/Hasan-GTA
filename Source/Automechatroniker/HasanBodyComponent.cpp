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

	/** Distance covered in one full cycle (two steps, cm) at normal stride, so that the foot on the ground stands still. */
	constexpr float WalkCycleLength = 120.f;
	constexpr float RunCycleLength = 265.f;

	/** Height of the ankle joint when the foot stands flat on the floor. */
	constexpr double AnkleHeight = 9.0;
	/** Heel and ball of the foot under the shoe, seen from the ankle. */
	const FVector SoleHeel(-9.0, 0.0, -AnkleHeight);
	const FVector SoleBall(11.0, 0.0, -AnkleHeight);
	const FVector SoleTip(17.0, 0.0, -AnkleHeight);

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

	/** Positive = tip over to the right (hips, chest, head). */
	FQuat Tip(float Degrees)
	{
		return FQuat(FVector(1.0, 0.0, 0.0), -FMath::DegreesToRadians(Degrees));
	}

	/** Positive = lift the arm away from the body. Side: -1 left, 1 right. */
	FQuat Spread(float Degrees, float Side)
	{
		return FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(Degrees) * Side);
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
	// Shifts his weight from one leg to the other, belly first
	const float Shift = FMath::Clamp(1.8f * FMath::Sin(Time * 0.42f), -1.f, 1.f);

	Pose[EHasanBone::Pelvis] = Tip(-3.5f * Shift) * Turn(-4.f * Shift);
	Pose[EHasanBone::Chest] = Tip(5.f * Shift) * Lean(-4.f + 1.6f * Breath);
	// Looks left and right now and then, in case Herr Buenzli is coming
	Pose[EHasanBone::Head] = Turn(32.f * FMath::Pow(FMath::Sin(Time * 0.31f), 5.f) + 4.f * Shift) * Tip(-3.f * Shift) * Lean(5.f - 1.5f * Breath);

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		// The free leg bends a little and points outwards
		const float Free = FMath::Max(0.f, bLeft ? Shift : -Shift);
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Tip(3.5f * Shift) * Turn(Side * (6.f + 10.f * Free)) * Swing(3.f + 11.f * Free);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-4.f - 17.f * Free);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(1.f + 6.f * Free);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(-1.f + 1.5f * Breath, Side) * Swing(-4.f + 4.f * Shift * Side);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(20.f + 3.f * Breath);
	}
	return Pose;
}

FHasanPose FHasanPose::Bored(int32 Kind, float Time)
{
	FHasanPose Pose = Idle(0.f);
	if (Kind == 0)
	{
		// Another voice note from Mama
		Pose[EHasanBone::Head] = Lean(24.f) * Turn(9.f);
		Pose[EHasanBone::UpperArmR] = Turn(-24.f) * Swing(26.f);
		Pose[EHasanBone::ForearmR] = Swing(92.f + 3.f * FMath::Sin(Time * 9.f));
		Pose[EHasanBone::UpperArmL] = Spread(1.f, -1.f) * Swing(-8.f);
	}
	else if (Kind == 1)
	{
		Pose[EHasanBone::Chest] = Lean(-9.f);
		Pose[EHasanBone::Head] = Lean(6.f) * Tip(-7.f);
		Pose[EHasanBone::UpperArmL] = Turn(38.f) * Swing(-2.f + 3.f * FMath::Sin(Time * 13.f));
		Pose[EHasanBone::ForearmL] = Swing(72.f + 9.f * FMath::Sin(Time * 13.f));
	}
	else
	{
		const float Sway = 8.f * FMath::Sin(Time * 2.2f);
		Pose[EHasanBone::Chest] = Lean(-13.f) * Tip(Sway);
		Pose[EHasanBone::Head] = Lean(-14.f) * Tip(-Sway);
		Pose[EHasanBone::UpperArmL] = Spread(150.f, -1.f);
		Pose[EHasanBone::UpperArmR] = Spread(150.f, 1.f);
		Pose[EHasanBone::ForearmL] = Spread(35.f, -1.f);
		Pose[EHasanBone::ForearmR] = Spread(35.f, 1.f);
	}
	return Pose;
}

FHasanPose FHasanPose::OutOfBreath(float Time)
{
	FHasanPose Pose;
	const float Pant = FMath::Sin(Time * 7.5f);
	Pose[EHasanBone::Pelvis] = Lean(24.f);
	Pose[EHasanBone::Chest] = Lean(24.f + 5.f * Pant);
	Pose[EHasanBone::Head] = Lean(-14.f - 5.f * Pant);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 10.f) * Swing(50.f);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-44.f);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(18.f);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(12.f, Side) * Swing(56.f - 4.f * Pant);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(14.f);
	}
	return Pose;
}

namespace
{
	/**
	 * How people really walk and run: joint angles in degrees over one full step cycle (left heel down = 0,
	 * then every 5 %), following the usual curves from gait studies.
	 * Hip: + = thigh forward. Knee: + = bent. Ankle: + = toes up.
	 */
	constexpr int32 GaitSamples = 20;
	constexpr float WalkHip[GaitSamples] = { 30, 28, 25, 21, 16, 10.5f, 5, 0, -4.5f, -8, -10, -9.5f, -5, 4, 14, 23, 30, 34, 34, 32 };
	constexpr float WalkKnee[GaitSamples] = { 5, 12, 18, 19, 16, 12.5f, 9, 6.5f, 5.5f, 7, 11, 20, 36, 52, 61, 60, 49, 31, 14, 4 };
	constexpr float WalkAnkle[GaitSamples] = { 0, -6, -4, 1, 4, 6, 7.5f, 9, 10, 9.5f, 6, -4, -16, -17, -8, -1, 2, 3, 2, 1 };
	constexpr float RunHip[GaitSamples] = { 36, 34, 30, 23, 14, 4, -4, -8, -7, -1, 9, 21, 33, 43, 50, 53, 52, 48, 43, 39 };
	constexpr float RunKnee[GaitSamples] = { 14, 26, 37, 41, 37, 28, 19, 15, 20, 38, 62, 84, 97, 100, 92, 76, 54, 31, 15, 10 };
	constexpr float RunAnkle[GaitSamples] = { 4, 13, 21, 23, 17, 5, -10, -21, -22, -16, -9, -4, 0, 4, 6, 7, 7, 6, 5, 4 };

	/** Smooth value of a cycle at T (0..1, goes round). */
	float GaitCurve(const float (&Table)[GaitSamples], float T)
	{
		const float X = (T - FMath::FloorToFloat(T)) * GaitSamples;
		const int32 Index = FMath::FloorToInt32(X);
		const float F = X - Index;
		const float A = Table[(Index + GaitSamples - 1) % GaitSamples];
		const float B = Table[Index % GaitSamples];
		const float C = Table[(Index + 1) % GaitSamples];
		const float D = Table[(Index + 2) % GaitSamples];
		return B + 0.5f * F * (C - A + F * (2.f * A - 5.f * B + 4.f * C - D + F * (3.f * (B - C) + D - A)));
	}
}

FHasanPose FHasanPose::Walk(float StepPhase, float RunAlpha, float Stride)
{
	FHasanPose Pose;

	const float Cycle = StepPhase / UE_TWO_PI;
	const float Forward = FMath::Cos(StepPhase);                          // + = left leg in front
	const float Loaded = FMath::Cos(StepPhase - UE_TWO_PI * 0.17f);       // + = left leg carries him
	const float Bounce = FMath::Cos(2.f * StepPhase - UE_PI * 0.4f);      // twice per cycle: every step

	// The hip of the free leg sinks and turns forward with it; the shoulders turn the other way
	const float HipDrop = FMath::Lerp(4.5f, 5.f, RunAlpha) * Loaded;
	const float HipTurn = FMath::Lerp(6.f, 8.f, RunAlpha) * Forward * Stride;
	const float ShoulderTurn = FMath::Lerp(8.f, 14.f, RunAlpha) * Forward * Stride;
	const float TrunkLean = FMath::Lerp(2.5f, 9.f, RunAlpha) + FMath::Lerp(1.2f, 2.5f, RunAlpha) * Bounce;
	Pose[EHasanBone::Pelvis] = Turn(HipTurn) * Tip(HipDrop) * Lean(FMath::Lerp(2.f, 6.f, RunAlpha));
	Pose[EHasanBone::Chest] = Tip(-1.5f * HipDrop) * Turn(-HipTurn - ShoulderTurn) * Lean(TrunkLean);
	// The eyes stay level and look where he goes
	Pose[EHasanBone::Head] = Turn(ShoulderTurn * 0.9f) * Tip(0.5f * HipDrop) * Lean(-0.8f * TrunkLean - FMath::Lerp(0.f, 5.f, RunAlpha));

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const float T = Cycle + (bLeft ? 0.f : 0.5f);

		const float Hip = FMath::Lerp(GaitCurve(WalkHip, T), GaitCurve(RunHip, T), RunAlpha) * Stride;
		const float Knee = FMath::Lerp(GaitCurve(WalkKnee, T), GaitCurve(RunKnee, T), RunAlpha) * FMath::Min(1.1f, FMath::Lerp(0.55f, 1.f, Stride));
		const float Ankle = FMath::Lerp(GaitCurve(WalkAnkle, T), GaitCurve(RunAnkle, T), RunAlpha) * FMath::Min(Stride, 1.f);

		// Legs hang straight down although the hips tilt and turn; toes point outwards a bit
		const float ToesOut = Side * FMath::Lerp(8.f, 5.f, RunAlpha);
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Tip(-HipDrop) * Turn(ToesOut - HipTurn * 0.8f) * Swing(Hip + FMath::Lerp(-3.f, 4.f, RunAlpha));
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-Knee);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(Ankle);

		// The arm swings against its leg, a moment late, and further forward than back. The elbow follows
		const float Back = FMath::Cos(UE_TWO_PI * (T - 0.04f));
		const float BackLate = FMath::Cos(UE_TWO_PI * (T - 0.10f));
		const float Arm = FMath::Lerp(1.f - 17.f * Back, -10.f - 36.f * Back, RunAlpha) * Stride;
		const float Elbow = FMath::Lerp(20.f - 11.f * BackLate, 84.f - 16.f * BackLate, RunAlpha);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(FMath::Lerp(1.f, 9.f, RunAlpha), Side)
			* Turn(-Side * FMath::Max(0.f, Arm) * 0.6f) * Swing(Arm);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * FMath::Lerp(6.f, 16.f, RunAlpha)) * Swing(Elbow);
	}
	return Pose;
}

FHasanPose FHasanPose::Crouch()
{
	FHasanPose Pose;
	Pose[EHasanBone::Pelvis] = Lean(16.f);
	Pose[EHasanBone::Chest] = Lean(16.f);
	Pose[EHasanBone::Head] = Lean(-14.f);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 14.f) * Swing(68.f);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-88.f);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(36.f);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(34.f, Side) * Swing(10.f);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(38.f);
	}
	return Pose;
}

FHasanPose FHasanPose::Curl()
{
	FHasanPose Pose;
	Pose[EHasanBone::Chest] = Lean(38.f);
	Pose[EHasanBone::Head] = Lean(30.f);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 16.f) * Swing(bLeft ? 104.f : 92.f);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(bLeft ? -108.f : -96.f);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-20.f);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(22.f, Side) * Turn(-Side * 20.f) * Swing(74.f);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(88.f);
	}
	return Pose;
}

FHasanPose FHasanPose::StepIntoCar()
{
	FHasanPose Pose = Crouch();
	Pose[EHasanBone::Pelvis] = Lean(12.f);
	Pose[EHasanBone::Chest] = Lean(24.f) * Tip(12.f);
	Pose[EHasanBone::Head] = Lean(10.f);
	// Right leg first
	Pose[EHasanBone::ThighR] = Swing(86.f);
	Pose[EHasanBone::ShinR] = Swing(-62.f);
	Pose[EHasanBone::ThighL] = Swing(34.f);
	Pose[EHasanBone::ShinL] = Swing(-48.f);
	Pose[EHasanBone::FootL] = Swing(12.f);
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
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(-Side * 13.f) * Spread(2.f, Side) * Swing(52.f + 7.f * Steer * -Side);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(30.f);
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

FHasanPose UHasanBodyComponent::MakeIdlePose(float DeltaTime)
{
	IdleTime += DeltaTime;
	FHasanPose Pose = FHasanPose::Idle(IdleTime);

	// After standing around for a while he gets bored: phone, belly, stretching, and again
	const bool bStanding = MoveAlpha < 0.05f && AirAlpha < 0.05f && BreathAlpha < 0.05f && Seated <= 0.f && Reach <= 0.f;
	StandingTime = bStanding ? StandingTime + DeltaTime : 0.f;
	const float ActionLength = 3.6f;
	const float Pause = 4.5f;
	if (StandingTime > Pause)
	{
		BoredTime += DeltaTime;
		const float FadeIn = FMath::Clamp(BoredTime / 0.5f, 0.f, 1.f);
		const float FadeOut = FMath::Clamp((ActionLength - BoredTime) / 0.5f, 0.f, 1.f);
		const float Alpha = FMath::Min(FadeIn, FadeOut);
		Pose.Blend(FHasanPose::Bored(BoredKind, BoredTime), Alpha * Alpha * (3.f - 2.f * Alpha));
		if (BoredTime >= ActionLength)
		{
			BoredKind = (BoredKind + 1) % 3;
			BoredTime = 0.f;
			StandingTime = 0.f;
		}
	}
	else
	{
		BoredTime = 0.f;
	}
	return Pose;
}

void UHasanBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsVisible())
	{
		return;
	}

	Steer = FMath::FInterpTo(Steer, TargetSteer, DeltaTime, 8.f);

	float Speed = 0.f;
	bool bInAir = false;
	if (ScriptedSpeed >= 0.f || Seated > 0.f)
	{
		Speed = FMath::Max(ScriptedSpeed, 0.f);
	}
	else if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Speed = static_cast<float>(Character->GetVelocity().Size2D());
		bInAir = Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling();
	}

	// Unreal keeps a character about 2 cm above the floor. He should stand on it, not hover
	float WantedGap = 0.f;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		const UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
		if (MoveComp && MoveComp->IsMovingOnGround() && MoveComp->CurrentFloor.IsWalkableFloor())
		{
			WantedGap = FMath::Clamp(MoveComp->CurrentFloor.GetDistanceToFloor(), 0.f, 6.f);
		}
	}
	FloorGap = FMath::FInterpTo(FloorGap, WantedGap, DeltaTime, 15.f);

	// Speeds in cm/s: standing below 15, a brisk walk is 210, running starts at about 260
	const bool bScripted = ScriptedSpeed >= 0.f || Seated > 0.f || bTumbling || TumbleAlpha > 0.f;
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Clamp((Speed - 15.f) / 60.f, 0.f, 1.f), DeltaTime, Speed > 15.f ? 9.f : 6.f);
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::Clamp((Speed - 235.f) / 170.f, 0.f, 1.f), DeltaTime, 6.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, bInAir ? 1.f : 0.f, DeltaTime, 14.f);

	// His weight: he leans into a start, leans back while stopping and into a curve.
	// Springs let the body swing on a little after the feet have stopped
	const float Yaw = static_cast<float>(GetComponentRotation().Yaw);
	if (DeltaTime > 0.f)
	{
		const float Push = bScripted || bInAir ? 0.f : (Speed - LastSpeed) / DeltaTime;
		const float TurnRate = bScripted || bInAir ? 0.f : FRotator::NormalizeAxis(Yaw - LastYaw) / DeltaTime;
		const float WantedLean = FMath::Clamp(Push * 0.013f, -13.f, 11.f);
		const float WantedTip = FMath::Clamp(TurnRate * Speed * 0.00007f, -9.f, 9.f);
		const float Step = FMath::Min(DeltaTime, 1.f / 30.f);
		LeanSpeed += ((WantedLean - LeanAngle) * 95.f - LeanSpeed * 11.f) * Step;
		LeanAngle += LeanSpeed * Step;
		TipSpeed += ((WantedTip - TipAngle) * 95.f - TipSpeed * 13.f) * Step;
		TipAngle += TipSpeed * Step;
	}
	LastSpeed = Speed;
	LastYaw = Yaw;

	// Knees give way when he lands
	if (bWasInAir && !bInAir)
	{
		LandAlpha = 0.75f;
	}
	bWasInAir = bInAir;
	LandAlpha = FMath::FInterpTo(LandAlpha, 0.f, DeltaTime, 6.f);

	// About five seconds of sprinting and he needs a moment as soon as he stops
	Tiredness = FMath::Clamp(Tiredness + (RunAlpha > 0.5f ? DeltaTime / 5.f : -DeltaTime / 4.f), 0.f, 1.f);
	if (Tiredness >= 0.95f)
	{
		bCatchingBreath = true;
	}
	else if (Tiredness <= 0.05f)
	{
		bCatchingBreath = false;
	}
	const bool bPanting = bCatchingBreath && Speed < 20.f && !bInAir && Seated <= 0.f && Reach <= 0.f;
	BreathAlpha = FMath::FInterpTo(BreathAlpha, bPanting ? 1.f : 0.f, DeltaTime, bPanting ? 4.f : 8.f);

	// Steps follow the distance covered, so the feet do not slide. Slow walking means shorter steps
	const float Stride = FMath::Lerp(FMath::Clamp(0.35f + Speed / 220.f, 0.5f, 1.35f), FMath::Clamp(0.72f + Speed / 1400.f, 0.85f, 1.2f), RunAlpha);
	const float CycleLength = FMath::Lerp(WalkCycleLength, RunCycleLength, RunAlpha) * Stride;
	StepPhase = FMath::Fmod(StepPhase + Speed * DeltaTime / CycleLength * UE_TWO_PI, UE_TWO_PI);

	FHasanPose Pose = MakeIdlePose(DeltaTime);
	Pose.Blend(FHasanPose::OutOfBreath(IdleTime), BreathAlpha);
	Pose.Blend(FHasanPose::Walk(StepPhase, RunAlpha, Stride), MoveAlpha);
	if (!bScripted)
	{
		// Leaning starts at the ankles: the legs take a part, the belly the rest, and the arms go out for balance
		const float Brake = FMath::Max(0.f, -LeanAngle);
		Pose[EHasanBone::Pelvis] = Tip(TipAngle * 0.6f) * Lean(LeanAngle * 0.55f) * Pose[EHasanBone::Pelvis];
		Pose[EHasanBone::Chest] = Tip(TipAngle * 0.4f) * Lean(LeanAngle * 0.7f) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Tip(-TipAngle * 0.6f) * Lean(-LeanAngle * 0.8f) * Pose[EHasanBone::Head];
		Pose[EHasanBone::ShinL] = Swing(-1.6f * Brake) * Pose[EHasanBone::ShinL];
		Pose[EHasanBone::ShinR] = Swing(-1.6f * Brake) * Pose[EHasanBone::ShinR];
		Pose[EHasanBone::ThighL] = Swing(1.5f * Brake) * Pose[EHasanBone::ThighL];
		Pose[EHasanBone::ThighR] = Swing(1.5f * Brake) * Pose[EHasanBone::ThighR];
		Pose[EHasanBone::UpperArmL] = Spread(1.1f * Brake, -1.f) * Pose[EHasanBone::UpperArmL];
		Pose[EHasanBone::UpperArmR] = Spread(1.1f * Brake, 1.f) * Pose[EHasanBone::UpperArmR];
	}
	Pose.Blend(FHasanPose::Crouch(), LandAlpha);
	Pose.Blend(FHasanPose::Jump(), AirAlpha);

	// Getting into the car: stand -> step in -> sit
	if (Seated > 0.f)
	{
		Pose.Blend(FHasanPose::StepIntoCar(), FMath::Clamp(Seated * 2.f, 0.f, 1.f));
		Pose.Blend(FHasanPose::Drive(Steer), FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f));
	}
	// Left hand on the door
	if (Reach > 0.f)
	{
		FQuat& UpperArm = Pose[EHasanBone::UpperArmL];
		FQuat& Forearm = Pose[EHasanBone::ForearmL];
		UpperArm = FQuat::Slerp(UpperArm, Turn(-28.f) * Swing(58.f), Reach);
		Forearm = FQuat::Slerp(Forearm, Swing(18.f), Reach);
	}

	// ---- Rolling over the road after a jump from a moving car ----
	if (bTumbling)
	{
		// Faster on a fast road, but slow enough to see
		TumbleAngle += FMath::Clamp(Speed * 0.7f, 260.f, 820.f) * DeltaTime;
		TumbleAlpha = FMath::FInterpTo(TumbleAlpha, 1.f, DeltaTime, 11.f);
	}
	else if (TumbleAlpha > 0.f)
	{
		const float Rest = 360.f - FMath::Fmod(TumbleAngle, 360.f);
		if (TumbleAngle > 0.f && Rest > 330.f * DeltaTime)
		{
			TumbleAngle += 330.f * DeltaTime; // last half turn onto his feet
		}
		else
		{
			TumbleAngle = 0.f;
			LandAlpha = 1.f;
			TumbleAlpha = FMath::FInterpTo(TumbleAlpha, 0.f, DeltaTime, 4.f);
			TumbleAlpha = TumbleAlpha < 0.02f ? 0.f : TumbleAlpha;
		}
	}
	if (TumbleAlpha > 0.f)
	{
		Pose.Blend(FHasanPose::Curl(), TumbleAlpha);
		const FQuat Roll = Lean(TumbleAngle);
		Pose[EHasanBone::Pelvis] = Roll * Pose[EHasanBone::Pelvis];
		// He turns around the middle of the ball, not around his hips
		const FVector Middle(16.0, 0.0, 16.0);
		const FVector Pelvis(AutoData_Hasan::Joints[0]);
		const FVector Offset = FVector(0.0, 0.0, 44.0) - Roll.RotateVector(Middle) - Pelvis;
		ApplyPose(Pose, (1.f - AirAlpha) * (1.f - TumbleAlpha), Offset * TumbleAlpha);
		return;
	}


	// The body moves over the leg that carries him, and running has a moment with both feet in the air
	const float Onto = -FMath::Cos(StepPhase - UE_TWO_PI * 0.17f) * FMath::Lerp(2.6f, 1.6f, RunAlpha) * MoveAlpha;
	const float Flight = FMath::Square(FMath::Max(0.f, FMath::Cos(2.f * StepPhase - UE_TWO_PI * 0.88f))) * 6.f * RunAlpha * MoveAlpha;
	const float OnFeet = (1.f - AirAlpha) * (1.f - FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f));
	ApplyPose(Pose, OnFeet, FVector(0.f, Onto, Flight) * OnFeet);
}

void UHasanBodyComponent::ApplyPose(const FHasanPose& Pose, float GroundAlpha, const FVector& Offset)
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

	// ---- Put the lowest heel or ball of the foot on the floor ----
	double LowestSole = UE_BIG_NUMBER;
	for (const EHasanBone Foot : { EHasanBone::FootL, EHasanBone::FootR })
	{
		const int32 Bone = static_cast<int32>(Foot);
		for (const FVector& Sole : { SoleHeel, SoleBall })
		{
			LowestSole = FMath::Min(LowestSole, BonePosition[Bone].Z + BoneRotation[Bone].RotateVector(Sole).Z);
		}
	}
	FVector Drop = Offset - FVector(0.0, 0.0, LowestSole * GroundAlpha);
	if (Offset.Z != 0.0)
	{
		Drop.Z += FMath::Max(0.0, -LowestSole - Drop.Z); // feet never dip into the road while rolling
	}

	// The shoe has no toe joint: when he pushes off, the foot gives way instead of digging its tip into the floor
	if (GroundAlpha > 0.f)
	{
		for (const EHasanBone Foot : { EHasanBone::FootL, EHasanBone::FootR })
		{
			const int32 Bone = static_cast<int32>(Foot);
			const double Dip = -(BonePosition[Bone].Z + Drop.Z + BoneRotation[Bone].RotateVector(SoleTip).Z);
			if (Dip > 0.0)
			{
				BoneRotation[Bone] = BoneRotation[Bone] * Swing(FMath::Min(60.f * static_cast<float>(Dip) / 17.f, 45.f) * GroundAlpha);
			}
		}
	}
	Drop.Z -= FloorGap;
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

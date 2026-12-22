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
	/** Heel and ball of the foot under the shoe, seen from the ankle. */
	const FVector SoleHeel(-9.0, 0.0, -AnkleHeight);
	const FVector SoleBall(11.0, 0.0, -AnkleHeight);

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
	// Shifts his weight from one leg to the other, belly first
	const float Shift = FMath::Clamp(1.8f * FMath::Sin(Time * 0.42f), -1.f, 1.f);

	Pose[EHasanBone::Pelvis] = Tip(3.5f * Shift) * Turn(-4.f * Shift);
	Pose[EHasanBone::Chest] = Tip(-5.f * Shift) * Lean(-4.f + 1.6f * Breath);
	// Looks left and right now and then, in case Herr Buenzli is coming
	Pose[EHasanBone::Head] = Turn(32.f * FMath::Pow(FMath::Sin(Time * 0.31f), 5.f) + 4.f * Shift) * Tip(3.f * Shift) * Lean(5.f - 1.5f * Breath);

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		// The free leg bends a little and points outwards
		const float Free = FMath::Max(0.f, bLeft ? Shift : -Shift);
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Tip(-3.5f * Shift) * Turn(Side * (6.f + 10.f * Free)) * Swing(3.f + 11.f * Free);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-4.f - 17.f * Free);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(1.f + 6.f * Free);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(4.f + 1.5f * Breath, Side) * Swing(-4.f + 4.f * Shift * Side);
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
		Pose[EHasanBone::UpperArmL] = Spread(6.f, -1.f) * Swing(-8.f);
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
		Pose[EHasanBone::UpperArmL] = Spread(138.f, -1.f);
		Pose[EHasanBone::UpperArmR] = Spread(138.f, 1.f);
		Pose[EHasanBone::ForearmL] = Swing(38.f);
		Pose[EHasanBone::ForearmR] = Swing(38.f);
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

FHasanPose FHasanPose::Walk(float StepPhase, float RunAlpha)
{
	FHasanPose Pose;

	// Walking is a relaxed swagger, running is hard work for a man of his size
	const float LegSwing = FMath::Lerp(28.f, 45.f, RunAlpha);
	const float LegForward = FMath::Lerp(2.f, 13.f, RunAlpha);
	const float KneeStand = FMath::Lerp(5.f, 20.f, RunAlpha);
	const float KneeLift = FMath::Lerp(44.f, 82.f, RunAlpha);
	const float ArmSwing = FMath::Lerp(27.f, 50.f, RunAlpha);
	const float ElbowBend = FMath::Lerp(22.f, 84.f, RunAlpha);
	const float Sway = FMath::Sin(StepPhase);
	const float Weight = FMath::Cos(StepPhase);        // which leg carries him
	const float Bounce = FMath::Cos(StepPhase * 2.f);  // twice per round: every step

	const float HipRoll = FMath::Lerp(5.f, 3.5f, RunAlpha) * Weight;
	Pose[EHasanBone::Pelvis] = Tip(HipRoll) * Turn(FMath::Lerp(8.f, 7.f, RunAlpha) * Sway);
	Pose[EHasanBone::Chest] = Tip(-2.1f * HipRoll) * Lean(FMath::Lerp(-3.f, 15.f, RunAlpha) + FMath::Lerp(1.5f, 4.f, RunAlpha) * Bounce)
		* Turn(-FMath::Lerp(15.f, 19.f, RunAlpha) * Sway);
	Pose[EHasanBone::Head] = Tip(1.2f * HipRoll) * Lean(FMath::Lerp(4.f, -13.f, RunAlpha) - FMath::Lerp(3.f, 5.f, RunAlpha) * Bounce)
		* Turn(FMath::Lerp(7.f, 11.f, RunAlpha) * Sway);

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const float Phase = StepPhase + (bLeft ? 0.f : UE_PI);

		const float Thigh = LegForward + LegSwing * FMath::Sin(Phase);
		// The knee bends while the leg travels forward, and is nearly straight while it carries him
		const float Knee = KneeStand + KneeLift * FMath::Square(FMath::Max(0.f, FMath::Cos(Phase + 0.25f)));
		// The foot stays level with the ground, but never bends further than an ankle can
		const float Foot = FMath::Clamp((Knee - Thigh) * 0.75f, -32.f, 22.f);

		// Legs hang straight down although the hips roll; toes point outwards a bit
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Tip(-HipRoll) * Turn(Side * FMath::Lerp(9.f, 5.f, RunAlpha)) * Swing(Thigh);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-Knee);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(Foot);

		// Arms stay clear of the belly and swing slightly across it
		const float Arm = -ArmSwing * FMath::Sin(Phase - 0.2f);
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(FMath::Lerp(8.f, 16.f, RunAlpha), Side)
			* Turn(-Side * FMath::Max(0.f, Arm) * 0.5f) * Swing(Arm);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(ElbowBend + 0.45f * Arm);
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

	// Speeds in cm/s: standing below 20, a normal walk is 380, sprinting is 680
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Clamp((Speed - 20.f) / 130.f, 0.f, 1.f), DeltaTime, 10.f);
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::Clamp((Speed - 400.f) / 230.f, 0.f, 1.f), DeltaTime, 7.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, bInAir ? 1.f : 0.f, DeltaTime, 14.f);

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

	// Steps follow the distance covered, so the feet do not slide much
	const float StrideLength = FMath::Lerp(195.f, 300.f, RunAlpha);
	StepPhase = FMath::Fmod(StepPhase + Speed * DeltaTime / StrideLength * UE_TWO_PI, UE_TWO_PI);

	FHasanPose Pose = MakeIdlePose(DeltaTime);
	Pose.Blend(FHasanPose::OutOfBreath(IdleTime), BreathAlpha);
	Pose.Blend(FHasanPose::Walk(StepPhase, RunAlpha), MoveAlpha);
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

	ApplyPose(Pose, (1.f - AirAlpha) * (1.f - FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f)));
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

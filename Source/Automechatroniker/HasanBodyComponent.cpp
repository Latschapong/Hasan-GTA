// Grand Theft Automechatroniker

#include "HasanBodyComponent.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "AutoPlayerSettings.h"
#include "HasanCar.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "PersonRagdoll.h"
#include "PoseMath.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "ModelData/Hasan.inl"

using namespace PoseMath;

namespace
{
	/** The bone each bone hangs on (-1 = none). Parents always come before their children. */
	const int32 BoneParents[FHasanPose::NumBones] = { -1, 0, 1, 1, 3, 1, 5, 0, 7, 8, 0, 10, 11 };

	/** Height of the ankle joint when the foot stands flat on the floor. */
	constexpr double AnkleHeight = 9.0;
	/** Heel and ball of the foot under the shoe, seen from the ankle. */
	const FVector SoleHeel(-9.0, 0.0, -AnkleHeight);
	const FVector SoleBall(11.0, 0.0, -AnkleHeight);
	const FVector SoleTip(17.0, 0.0, -AnkleHeight);

	/** For the ragdoll, which knows everybody on the street as one of these */
	const FPersonModel& HasanAsPerson()
	{
		static FVector3f Joints[PersonModels::RightWrist + 1];
		static const FPersonModel Person = []()
		{
			for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
			{
				Joints[Bone] = AutoData_Hasan::Joints[Bone];
			}
			Joints[PersonModels::LeftWrist] = FVector3f(1.5f, -32.6f, 87.5f);
			Joints[PersonModels::RightWrist] = FVector3f(1.5f, 32.6f, 87.5f);
			return FPersonModel{ TEXT("Hasan"), &AutoData_Hasan::Model, Joints, nullptr, 0, false, false, 1.f };
		}();
		return Person;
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
	const float Part = FMath::Min(Alpha, 1.f);
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		Rotation[Bone] = FQuat::Slerp(Rotation[Bone], Other.Rotation[Bone], Part);
	}
	// A pose without its own height has no say in how high the hips are
	const float Own = HipDropWeight * (1.f - Part);
	const float Theirs = Other.HipDropWeight * Part;
	HipDrop = Own + Theirs > 0.f ? (HipDrop * Own + Other.HipDrop * Theirs) / (Own + Theirs) : 0.f;
	HipDropWeight = Own + Theirs;
}

FHasanPose FHasanPose::Mirrored() const
{
	FHasanPose Pose = *this;
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		// UpperArmL.. (3, 4) swap with UpperArmR.. (5, 6), ThighL.. (7, 8, 9) with ThighR.. (10, 11, 12)
		const int32 Source = Bone < 3 ? Bone : Bone < 7 ? (Bone < 5 ? Bone + 2 : Bone - 2) : (Bone < 10 ? Bone + 3 : Bone - 3);
		const FQuat& Q = Rotation[Source];
		Pose.Rotation[Bone] = FQuat(-Q.X, Q.Y, -Q.Z, Q.W);
	}
	return Pose;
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
	/** Length of thigh and shin (cm), and the height of the hip joint when he stands. */
	constexpr float ThighLength = 39.f;
	constexpr float ShinLength = 40.05f;
	constexpr float HipHeight = 88.f;
	/** From the ankle to the tip of the shoe. */
	constexpr float ShoeTip = 18.f;

	/** Angles of one leg in degrees, seen from the side. Hip and foot against the vertical / the floor, knee: + = bent. */
	struct FLegAngles
	{
		float Hip = 0.f;
		float Knee = 0.f;
		float Foot = 0.f;
	};

	/**
	 * One leg over a full cycle (T = 0: heel touches down, 0..1). The foot is planned first and the leg follows:
	 * on the floor it stays exactly where it landed while the body moves over it, rolling from heel to toe.
	 * Then it swings forward close to the floor and slows down before it lands. That is what makes steps soft.
	 */
	FLegAngles FindLeg(float T, float RunAlpha, float CycleLength, float HipZ)
	{
		const float OnFloor = FMath::Lerp(0.61f, 0.25f, RunAlpha);
		const float Strike = FMath::Lerp(17.f * FMath::Min(1.f, CycleLength / 130.f), 7.f, RunAlpha); // toes up when the heel lands
		const float PushOff = FMath::Lerp(44.f * FMath::Min(1.f, CycleLength / 130.f), 50.f, RunAlpha); // heel up when the toes leave
		const float Front = FMath::Lerp(0.225f * CycleLength, 28.f, RunAlpha);

		// Height of the ankle when the heel or the toes just touch the floor. The shoe is stiff, so it rolls over its tip
		auto AnkleAbove = [](float Pitch)
		{
			const float Angle = FMath::DegreesToRadians(FMath::Abs(Pitch));
			return 9.f * FMath::Cos(Angle) + (Pitch > 0.f ? 9.f : ShoeTip) * FMath::Sin(Angle);
		};
		// Where the ankle is while the foot stands on the floor. Pitch: + = toes up
		auto Stand = [CycleLength, Front, &AnkleAbove](float Time, float Pitch, float& X, float& Z)
		{
			const float FlatX = Front - CycleLength * Time;
			const float Angle = FMath::DegreesToRadians(FMath::Abs(Pitch));
			if (Pitch > 0.f)
			{
				X = FlatX - 9.f + 9.f * FMath::Cos(Angle) - 9.f * FMath::Sin(Angle); // on the heel
			}
			else
			{
				X = FlatX + ShoeTip - ShoeTip * FMath::Cos(Angle) + 9.f * FMath::Sin(Angle); // on the toes
			}
			Z = AnkleAbove(Pitch);
		};

		FLegAngles Leg;
		float X = 0.f;
		float Z = 0.f;
		if (T < OnFloor)
		{
			const float Part = T / OnFloor;
			Leg.Foot = Strike * (1.f - SmoothRamp(Part / 0.22f)) - PushOff * FMath::Pow(FMath::Clamp((Part - 0.55f) / 0.45f, 0.f, 1.f), 1.7f);
			Stand(T, Leg.Foot, X, Z);
		}
		else
		{
			const float Part = (T - OnFloor) / (1.f - OnFloor);
			float X0 = 0.f;
			float Z0 = 0.f;
			float X1 = 0.f;
			float Z1 = 0.f;
			Stand(OnFloor, -PushOff, X0, Z0);
			Stand(0.f, Strike, X1, Z1);
			Leg.Foot = FMath::Lerp(-PushOff, Strike, SmoothRamp(Part / FMath::Lerp(0.72f, 0.95f, RunAlpha)));

			// Smooth way through the air: starts and ends moving backwards with the floor
			const float Speed0 = -CycleLength * (1.f - OnFloor) * FMath::Lerp(0.35f, 0.18f, RunAlpha);
			const float Speed1 = -CycleLength * (1.f - OnFloor) * FMath::Lerp(0.55f, 0.30f, RunAlpha);
			const float P2 = Part * Part;
			const float P3 = P2 * Part;
			X = X0 * (2.f * P3 - 3.f * P2 + 1.f) + Speed0 * (P3 - 2.f * P2 + Part) + X1 * (3.f * P2 - 2.f * P3) + Speed1 * (P3 - P2);
			// The whole shoe stays clear of the floor until it lands. Running: the heel comes up behind him
			const float Lift = FMath::Lerp(2.8f * FMath::Min(1.f, CycleLength / 110.f), 25.f, RunAlpha);
			const float Bow = FMath::Sin(UE_PI * FMath::Pow(Part, FMath::Lerp(0.85f, 0.72f, RunAlpha)));
			Z = AnkleAbove(Leg.Foot) + Lift * FMath::Lerp(Bow, Bow * Bow, RunAlpha) + 1.6f * RunAlpha * Bow;
		}

		// ---- Two bones reach from the hip to the ankle, knee to the front ----
		const float Down = HipZ - Z;
		const float Distance = FMath::Clamp(FMath::Sqrt(X * X + Down * Down), 25.f, ThighLength + ShinLength - 0.25f);
		const float Reach = FMath::RadiansToDegrees(FMath::Atan2(X, Down));
		const float AtHip = FMath::Acos(FMath::Clamp((ThighLength * ThighLength + Distance * Distance - ShinLength * ShinLength) / (2.f * ThighLength * Distance), -1.f, 1.f));
		const float AtKnee = FMath::Acos(FMath::Clamp((ThighLength * ThighLength + ShinLength * ShinLength - Distance * Distance) / (2.f * ThighLength * ShinLength), -1.f, 1.f));
		Leg.Hip = Reach + FMath::RadiansToDegrees(AtHip);
		Leg.Knee = 180.f - FMath::RadiansToDegrees(AtKnee);
		return Leg;
	}
}

FHasanPose FHasanPose::Sneaking(float Time)
{
	FHasanPose Pose;
	const float Breath = FMath::Sin(Time * 1.7f);
	Pose[EHasanBone::Pelvis] = Turn(12.f) * Lean(22.f);
	Pose[EHasanBone::Chest] = Turn(-6.f) * Lean(16.f + 1.5f * Breath);
	Pose[EHasanBone::Head] = Turn(26.f * FMath::Pow(FMath::Sin(Time * 0.6f), 3.f) - 6.f) * Lean(-30.f - 1.f * Breath);
	// Left foot in front, the right one on its toes behind him
	Pose[EHasanBone::ThighL] = Lean(-22.f) * Turn(-20.f) * Swing(74.f);
	Pose[EHasanBone::ShinL] = Swing(-84.f);
	Pose[EHasanBone::FootL] = Swing(10.f);
	Pose[EHasanBone::ThighR] = Lean(-22.f) * Turn(4.f) * Swing(22.f);
	Pose[EHasanBone::ShinR] = Swing(-92.f);
	Pose[EHasanBone::FootR] = Swing(42.f);
	for (const float Side : { -1.f, 1.f })
	{
		Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(10.f, Side) * Swing(24.f);
		Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 14.f) * Swing(58.f);
	}
	return Pose;
}

FHasanPose FHasanPose::Cover(float Time, float Low, bool bArmed)
{
	const float Breath = FMath::Sin(Time * 2.3f);
	// Looks to one side, then to the other
	const float Look = FMath::Clamp(2.2f * FMath::Sin(Time * 0.9f), -1.f, 1.f);
	FHasanPose Standing;
	Standing[EHasanBone::Pelvis] = Lean(-7.f);
	Standing[EHasanBone::Chest] = Lean(3.f + 1.5f * Breath);
	Standing[EHasanBone::Head] = Turn(58.f * Look) * Lean(4.f);
	FHasanPose Sitting;
	Sitting[EHasanBone::Pelvis] = Lean(-6.f);
	Sitting[EHasanBone::Chest] = Lean(17.f + 1.5f * Breath);
	Sitting[EHasanBone::Head] = Turn(52.f * Look) * Lean(6.f);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const EHasanBone Thigh = bLeft ? EHasanBone::ThighL : EHasanBone::ThighR;
		const EHasanBone Shin = bLeft ? EHasanBone::ShinL : EHasanBone::ShinR;
		const EHasanBone Foot = bLeft ? EHasanBone::FootL : EHasanBone::FootR;
		const EHasanBone Upper = bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR;
		const EHasanBone Fore = bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR;
		Standing[Thigh] = Turn(Side * 9.f) * Swing(bLeft ? 24.f : 17.f);
		Standing[Shin] = Swing(bLeft ? -22.f : -10.f);
		Standing[Foot] = Swing(bLeft ? 5.f : 0.f);
		// One foot flat, the other one on its toes under him
		Sitting[Thigh] = Turn(Side * 14.f) * Swing(bLeft ? 118.f : 104.f);
		Sitting[Shin] = Swing(bLeft ? -138.f : -146.f);
		Sitting[Foot] = Swing(bLeft ? 26.f : 48.f);
		// Flat hands on the wall behind him, or the elbows on his knees
		Standing[Upper] = Spread(15.f, Side) * Swing(-13.f);
		Standing[Fore] = Swing(12.f);
		Sitting[Upper] = Spread(13.f, Side) * Swing(34.f);
		Sitting[Fore] = Turn(-Side * 16.f) * Swing(52.f);
	}
	if (bArmed)
	{
		for (FHasanPose* Pose : { &Standing, &Sitting })
		{
			(*Pose)[EHasanBone::UpperArmR] = Spread(9.f, 1.f) * Swing(26.f);
			(*Pose)[EHasanBone::ForearmR] = Turn(-8.f) * Swing(122.f);
		}
	}
	Standing.Blend(Sitting, Low);
	return Standing;
}

FHasanPose FHasanPose::Walk(float StepPhase, float RunAlpha, float CycleLength, float Sneak)
{
	FHasanPose Pose;

	const float Cycle = StepPhase / UE_TWO_PI;
	const float Forward = FMath::Cos(StepPhase);                          // + = left leg in front
	const float Loaded = FMath::Cos(StepPhase - UE_TWO_PI * FMath::Lerp(0.28f, 0.13f, RunAlpha)); // + = left leg carries him
	const float Swing01 = FMath::Lerp(FMath::Clamp(CycleLength / 135.f, 0.35f, 1.1f), 1.f, RunAlpha);

	// Walking he is highest over the standing leg, running lowest: there the knee works like a spring
	const float HipZ = FMath::Lerp(
		85.1f - 2.f * FMath::Clamp((CycleLength - 110.f) / 45.f, 0.f, 1.f) + 1.5f * Swing01 * FMath::Cos(2.f * (StepPhase - UE_TWO_PI * 0.31f)) + 1.8f * (1.f - Swing01),
		80.5f - 3.6f * FMath::Cos(2.f * (StepPhase - UE_TWO_PI * 0.13f)), RunAlpha) - 23.f * Sneak;
	Pose.HipDrop = HipHeight - HipZ;
	Pose.HipDropWeight = 1.f;

	// The hip of the free leg sinks and turns forward with it; the shoulders turn the other way
	const float HipDip = FMath::Lerp(3.f, 4.f, RunAlpha) * Loaded * Swing01;
	const float HipTurn = FMath::Lerp(6.f, 8.f, RunAlpha) * Forward * Swing01;
	const float ShoulderTurn = FMath::Lerp(6.f, 13.f, RunAlpha) * Forward * Swing01;
	const float PelvisLean = FMath::Lerp(1.5f, 6.f, RunAlpha);
	const float TrunkLean = 27.f * Sneak + FMath::Lerp(2.f, 9.f, RunAlpha) + FMath::Lerp(0.6f, 2.f, RunAlpha) * FMath::Cos(2.f * StepPhase - UE_PI * 0.4f);
	Pose[EHasanBone::Pelvis] = Turn(HipTurn) * Tip(HipDip) * Lean(PelvisLean);
	Pose[EHasanBone::Chest] = Tip(-1.4f * HipDip) * Turn(-HipTurn - ShoulderTurn) * Lean(TrunkLean);
	// The eyes stay level and look where he goes
	Pose[EHasanBone::Head] = Turn(ShoulderTurn * 0.95f) * Tip(0.4f * HipDip) * Lean(-0.85f * TrunkLean - PelvisLean * 0.5f);

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const float Raw = Cycle + (bLeft ? 0.f : 0.5f);
		const float T = Raw - FMath::FloorToFloat(Raw);
		// The tilted hips lift one hip joint and lower the other
		const FLegAngles Leg = FindLeg(T, RunAlpha, CycleLength, HipZ - Side * 9.8f * FMath::Sin(FMath::DegreesToRadians(HipDip)));

		// Legs hang straight down although the hips tilt and turn; toes point outwards a bit
		const float ToesOut = Side * FMath::Lerp(8.f, 5.f, RunAlpha);
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Lean(-PelvisLean) * Tip(-HipDip) * Turn(ToesOut - HipTurn * 0.85f) * Swing(Leg.Hip);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-Leg.Knee);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(Leg.Foot - Leg.Hip + Leg.Knee);

		// The arm swings against its leg, a moment late, and further forward than back. The elbow follows
		const float Back = FMath::Cos(UE_TWO_PI * (T - 0.04f));
		const float BackLate = FMath::Cos(UE_TWO_PI * (T - 0.10f));
		const float Arm = FMath::Lerp(1.f - 17.f * Back, -10.f - 36.f * Back, RunAlpha) * Swing01;
		const float Elbow = 38.f * Sneak + FMath::Lerp(18.f - 9.f * BackLate, 84.f - 16.f * BackLate, RunAlpha);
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

FHasanPose FHasanPose::BeforeJump()
{
	FHasanPose Pose;
	Pose[EHasanBone::Pelvis] = Lean(22.f);
	Pose[EHasanBone::Chest] = Lean(16.f);
	Pose[EHasanBone::Head] = Lean(-20.f);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 9.f) * Swing(72.f);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-92.f);
		Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(42.f);
		// Arms back, ready to swing up
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(8.f, Side) * Swing(-46.f);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(20.f);
	}
	return Pose;
}

namespace
{
	/** Legs and arms in the air: degrees forward (thigh, upper arm), bent (knee, elbow), toes up (foot). */
	struct FAirPose
	{
		float PelvisLean, ChestLean, HeadLean;
		float ThighL, KneeL, FootL;
		float ThighR, KneeR, FootR;
		float ArmL, ElbowL, ArmR, ElbowR, ArmsOut;
	};

	FHasanPose MakeAirPose(const FAirPose& Air)
	{
		FHasanPose Pose;
		Pose[EHasanBone::Pelvis] = Lean(Air.PelvisLean);
		Pose[EHasanBone::Chest] = Lean(Air.ChestLean);
		Pose[EHasanBone::Head] = Lean(Air.HeadLean);
		Pose[EHasanBone::ThighL] = Turn(-7.f) * Swing(Air.ThighL);
		Pose[EHasanBone::ThighR] = Turn(7.f) * Swing(Air.ThighR);
		Pose[EHasanBone::ShinL] = Swing(-Air.KneeL);
		Pose[EHasanBone::ShinR] = Swing(-Air.KneeR);
		Pose[EHasanBone::FootL] = Swing(Air.FootL);
		Pose[EHasanBone::FootR] = Swing(Air.FootR);
		Pose[EHasanBone::UpperArmL] = Spread(Air.ArmsOut, -1.f) * Swing(Air.ArmL);
		Pose[EHasanBone::UpperArmR] = Spread(Air.ArmsOut, 1.f) * Swing(Air.ArmR);
		Pose[EHasanBone::ForearmL] = Swing(Air.ElbowL);
		Pose[EHasanBone::ForearmR] = Swing(Air.ElbowR);
		return Pose;
	}
}

FHasanPose FHasanPose::Jump(float Rising, float RunAlpha)
{
	// From standing: pushes off with both legs, arms fly up, draws the knees in, reaches for the floor
	static const FAirPose StandUp = { 7.f, 2.f, -8.f, 7.f, 10.f, -40.f, 3.f, 8.f, -42.f, 74.f, 42.f, 78.f, 40.f, 12.f };
	static const FAirPose StandTop = { 12.f, 13.f, -8.f, 62.f, 74.f, -10.f, 52.f, 70.f, -14.f, 46.f, 50.f, 50.f, 48.f, 27.f };
	static const FAirPose StandDown = { 9.f, 9.f, 12.f, 36.f, 34.f, 2.f, 30.f, 32.f, 0.f, 12.f, 40.f, 16.f, 38.f, 38.f };
	// From a run: one long step through the air, left leg in front
	static const FAirPose RunUp = { 9.f, 5.f, -6.f, 74.f, 78.f, 4.f, -20.f, 10.f, -42.f, -40.f, 72.f, 48.f, 86.f, 10.f };
	static const FAirPose RunTop = { 9.f, 8.f, -4.f, 64.f, 46.f, 2.f, -12.f, 58.f, -26.f, -24.f, 62.f, 32.f, 74.f, 20.f };
	static const FAirPose RunDown = { 7.f, 9.f, 6.f, 42.f, 20.f, 6.f, 6.f, 62.f, -14.f, -4.f, 52.f, 12.f, 58.f, 30.f };

	const float Up = SmoothRamp((Rising - 0.15f) / 0.75f);
	const float Down = SmoothRamp((-Rising - 0.05f) / 0.75f);
	FHasanPose Pose = MakeAirPose(StandTop);
	Pose.Blend(MakeAirPose(StandUp), Up);
	Pose.Blend(MakeAirPose(StandDown), Down);
	if (RunAlpha > 0.f)
	{
		FHasanPose Leap = MakeAirPose(RunTop);
		Leap.Blend(MakeAirPose(RunUp), Up);
		Leap.Blend(MakeAirPose(RunDown), Down);
		Pose.Blend(Leap, RunAlpha);
	}
	return Pose;
}

FHasanPose FHasanPose::Climb(int32 Stage, float Time)
{
	// He is heavy: hanging and pulling himself up his legs look for something to stand on
	const float Kick = FMath::Sin(Time * 13.f);
	switch (Stage)
	{
	case 1:
		return MakeAirPose({ -3.f, -5.f, -20.f, 20.f + 16.f * Kick, 34.f - 12.f * Kick, -34.f, 16.f - 16.f * Kick, 32.f + 12.f * Kick, -34.f, 168.f, 8.f, 168.f, 8.f, 8.f });
	case 2:
		return MakeAirPose({ 16.f, 26.f, -34.f, 24.f + 13.f * Kick, 40.f, -30.f, 20.f - 13.f * Kick, 38.f, -34.f, 42.f, 40.f, 42.f, 40.f, 24.f });
	case 3:
		return MakeAirPose({ 42.f, 22.f, -44.f, 34.f, 26.f, -40.f, 128.f, 118.f, -30.f, 62.f, 20.f, 62.f, 20.f, 16.f });
	case 4:
	{
		FHasanPose Pose = Crouch();
		Pose[EHasanBone::Chest] = Lean(27.f);
		Pose[EHasanBone::UpperArmL] = Spread(16.f, -1.f) * Swing(48.f);
		Pose[EHasanBone::UpperArmR] = Spread(20.f, 1.f) * Swing(42.f);
		return Pose;
	}
	case 5:
		return MakeAirPose({ 16.f, 16.f, -16.f, -16.f, 22.f, -40.f, 62.f, 70.f, -8.f, 52.f, 16.f, -22.f, 40.f, 14.f });
	case 6:
	{
		// Weight on the left hand, both legs pass on the right
		FHasanPose Pose = MakeAirPose({ 14.f, 10.f, -14.f, 86.f, 56.f, -16.f, 98.f, 44.f, -12.f, 20.f, 8.f, 30.f, 40.f, 34.f });
		Pose[EHasanBone::Pelvis] = Turn(-14.f) * Tip(-40.f) * Pose[EHasanBone::Pelvis];
		Pose[EHasanBone::Chest] = Tip(14.f) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Tip(18.f) * Pose[EHasanBone::Head];
		return Pose;
	}
	case 7:
		return MakeAirPose({ 9.f, 14.f, -4.f, 44.f, 30.f, 2.f, 14.f, 46.f, -20.f, 24.f, 46.f, 16.f, 50.f, 32.f });
	default:
		return Idle(Time);
	}
}

namespace
{
	/** Arms and legs of one moment in the water: degrees forward and out (upper arm, thigh), bent (elbow, knee), toes */
	struct FSwimStroke
	{
		float Arm, ArmOut, Elbow, Thigh, ThighOut, Knee, Toes;
	};

	FSwimStroke MixStrokes(const FSwimStroke& A, const FSwimStroke& B, float Part)
	{
		return { FMath::Lerp(A.Arm, B.Arm, Part), FMath::Lerp(A.ArmOut, B.ArmOut, Part), FMath::Lerp(A.Elbow, B.Elbow, Part), FMath::Lerp(A.Thigh, B.Thigh, Part),
			FMath::Lerp(A.ThighOut, B.ThighOut, Part), FMath::Lerp(A.Knee, B.Knee, Part), FMath::Lerp(A.Toes, B.Toes, Part) };
	}
}

FHasanPose FHasanPose::Ride(const FRidePose& Now)
{
	FHasanPose Pose;
	const float Side = FMath::Sin(Now.Crank);
	const float Bend = Now.Lean + 9.f * Now.Power + 5.f * Now.Fast;
	// The hips do a third of it, the back does the rest. His weight goes over the leg that pushes
	Pose[EHasanBone::Pelvis] = Tip(-4.f * Side * Now.Power) * Turn(4.f * Side * (0.4f + Now.Power)) * Lean(0.45f * Bend);
	Pose[EHasanBone::Chest] = Tip(3.f * Side * Now.Power) * Lean(0.62f * Bend);
	// He looks where he wants to go
	Pose[EHasanBone::Head] = Turn(24.f * Now.Turn) * Lean(-0.8f * Bend + 4.f);
	for (const float Which : { -1.f, 1.f })
	{
		const bool bLeft = Which < 0.f;
		Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(9.f, Which) * Swing(42.f);
		Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(24.f);
		Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Which * (Now.bStands ? 9.f : 3.f)) * Swing(Now.bStands ? 12.f : 55.f);
		Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(Now.bStands ? -14.f : -62.f);
	}
	return Pose;
}

FHasanPose FHasanPose::Chute(const FChutePose& Now)
{
	// ---- Belly down, arms and legs out. The wind shakes all of it ----
	FHasanPose Falls;
	const float Shakes = 2.2f * FMath::Sin(Now.Seconds * 23.f) + 1.4f * FMath::Sin(Now.Seconds * 37.f);
	Falls[EHasanBone::Pelvis] = Tip(26.f * Now.Turn) * Lean(74.f + 34.f * Now.Dive + 0.6f * Shakes);
	Falls[EHasanBone::Chest] = Lean(-13.f + 9.f * Now.Dive);
	Falls[EHasanBone::Head] = Lean(-38.f + 22.f * Now.Dive);
	// ---- Hanging in the straps ----
	FHasanPose Hangs;
	const float Dangles = FMath::Sin(Now.Seconds * 1.7f);
	const FQuat Swings = FRotator(Now.Swing.X, 0.0, Now.Swing.Y).Quaternion();
	Hangs[EHasanBone::Pelvis] = Swings * Lean(-5.f);
	Hangs[EHasanBone::Chest] = Lean(5.f + 6.f * Now.Flare);
	Hangs[EHasanBone::Head] = Turn(22.f * Now.Turn) * Lean(9.f + 8.f * Now.Flare);
	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const EHasanBone Arm = bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR;
		const EHasanBone Elbow = bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR;
		const EHasanBone Thigh = bLeft ? EHasanBone::ThighL : EHasanBone::ThighR;
		const EHasanBone Shin = bLeft ? EHasanBone::ShinL : EHasanBone::ShinR;
		const EHasanBone Foot = bLeft ? EHasanBone::FootL : EHasanBone::FootR;
		const float Own = 1.8f * FMath::Sin(Now.Seconds * 19.f + 2.f * Side);
		// Head first the arms go back along his sides
		Falls[Arm] = Spread(FMath::Lerp(84.f, 14.f, Now.Dive) + Own, Side) * Swing(FMath::Lerp(28.f, -26.f, Now.Dive));
		Falls[Elbow] = Swing(FMath::Lerp(58.f, 6.f, Now.Dive) + Own);
		Falls[Thigh] = Spread(FMath::Lerp(21.f, 5.f, Now.Dive), Side) * Swing(-7.f + Own);
		Falls[Shin] = Swing(FMath::Lerp(-46.f, -10.f, Now.Dive) - Own);
		Falls[Foot] = Swing(-34.f);
		Hangs[Arm] = Spread(34.f, Side) * Swing(150.f);
		Hangs[Elbow] = Swing(30.f);
		// Before the landing the legs reach for the ground
		Hangs[Thigh] = Spread(5.f, Side) * Swing(FMath::Lerp(17.f + 5.f * Side * Dangles, 34.f + 5.f * Side, Now.Flare));
		Hangs[Shin] = Swing(FMath::Lerp(-27.f - 6.f * Side * Dangles, -30.f, Now.Flare));
		Hangs[Foot] = Swing(FMath::Lerp(-22.f, 6.f, Now.Flare));
	}
	Falls.Blend(Hangs, Now.Hangs);
	return Falls;
}

FHasanPose FHasanPose::Swim(const FSwimPose& Now)
{
	// ---- Upright: the arms push the water aside, the legs pedal ----
	FHasanPose Tread;
	const float Around = Now.Phase * UE_TWO_PI;
	Tread[EHasanBone::Pelvis] = Lean(9.f + 2.f * FMath::Sin(Around));
	Tread[EHasanBone::Chest] = Lean(5.f);
	Tread[EHasanBone::Head] = Lean(-9.f);
	// ---- Breaststroke: glides, pulls to the sides, gathers, kicks ----
	static const FSwimStroke Strokes[] = {
		{ 171.f, 5.f, 6.f, -4.f, 5.f, 6.f, -42.f },
		{ 128.f, 58.f, 26.f, -5.f, 5.f, 8.f, -40.f },
		{ 62.f, 34.f, 96.f, 22.f, 16.f, 62.f, -6.f },
		{ 118.f, 6.f, 84.f, 62.f, 34.f, 104.f, 24.f },
		{ 166.f, 3.f, 14.f, 24.f, 33.f, 22.f, 6.f } };
	static const float Times[] = { 0.22f, 0.44f, 0.6f, 0.78f, 0.93f };
	const float Turned = FMath::Frac(Now.Phase);
	int32 Next = 0;
	while (Next < 5 && Turned > Times[Next])
	{
		++Next;
	}
	const int32 Last = (Next + 4) % 5;
	const float From = Next == 0 ? Times[4] - 1.f : Times[Last];
	const float To = Next == 5 ? Times[0] + 1.f : Times[Next];
	const FSwimStroke Stroke = MixStrokes(Strokes[Last], Strokes[Next % 5], SmoothRamp((Turned - From) / (To - From)));
	FHasanPose Breast;
	const float Gather = Stroke.Knee / 104.f;
	// On the surface his head and his back come up to breathe
	Breast[EHasanBone::Pelvis] = Lean(FMath::Lerp(80.f - 7.f * Gather, 89.f - Now.Tilt, Now.Under));
	Breast[EHasanBone::Chest] = Lean(FMath::Lerp(-9.f - 13.f * Gather, -3.f, Now.Under));
	Breast[EHasanBone::Head] = Lean(FMath::Lerp(-42.f - 6.f * Gather, -46.f, Now.Under));

	// ---- Crawl ----
	FHasanPose Crawl;
	const float Roll = 24.f * FMath::Sin(Around);
	Crawl[EHasanBone::Pelvis] = Lean(83.f) * Turn(-0.45f * Roll);
	Crawl[EHasanBone::Chest] = Lean(-7.f) * Turn(-0.8f * Roll);
	// Looks ahead, and breathes on the right side
	Crawl[EHasanBone::Head] = Turn(0.8f * Roll + 36.f * FMath::Max(0.f, -FMath::Sin(Around))) * Lean(-34.f);

	FHasanPose Limp;
	Limp[EHasanBone::Pelvis] = Lean(74.f) * Tip(9.f * FMath::Sin(Now.Seconds * 0.7f));
	Limp[EHasanBone::Chest] = Lean(16.f);
	Limp[EHasanBone::Head] = Lean(24.f);

	for (const float Side : { -1.f, 1.f })
	{
		const bool bLeft = Side < 0.f;
		const EHasanBone Arm = bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR;
		const EHasanBone Elbow = bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR;
		const EHasanBone Thigh = bLeft ? EHasanBone::ThighL : EHasanBone::ThighR;
		const EHasanBone Shin = bLeft ? EHasanBone::ShinL : EHasanBone::ShinR;
		const EHasanBone Foot = bLeft ? EHasanBone::FootL : EHasanBone::FootR;

		const float Pedal = FMath::Sin(Around * 1.6f + (bLeft ? 0.f : UE_PI));
		const float Bent = FMath::Cos(Around * 1.6f + (bLeft ? 0.f : UE_PI));
		Tread[Arm] = Turn(-Side * 24.f * FMath::Sin(Around * 1.3f)) * Spread(50.f + 7.f * FMath::Cos(Around * 2.6f), Side) * Swing(34.f);
		Tread[Elbow] = Swing(42.f + 12.f * FMath::Cos(Around * 1.3f));
		Tread[Thigh] = Turn(Side * 15.f) * Swing(38.f + 22.f * Pedal);
		Tread[Shin] = Swing(-58.f - 26.f * Bent);
		Tread[Foot] = Swing(-12.f + 16.f * Bent);

		Breast[Arm] = Spread(Stroke.ArmOut, Side) * Swing(Stroke.Arm);
		Breast[Elbow] = Swing(Stroke.Elbow);
		Breast[Thigh] = Spread(Stroke.ThighOut, Side) * Swing(Stroke.Thigh);
		Breast[Shin] = Swing(-Stroke.Knee);
		Breast[Foot] = Swing(Stroke.Toes);

		// Under him from the front to the hip, and then with a high elbow over the water to the front again
		const float Way = FMath::Frac(Now.Phase + (bLeft ? 0.f : 0.5f));
		const float Pull = FMath::Clamp(Way / 0.58f, 0.f, 1.f);
		const float Back = FMath::Clamp((Way - 0.58f) / 0.42f, 0.f, 1.f);
		const float High = FMath::Sin(UE_PI * Back);
		const float ArmAngle = Back <= 0.f ? FMath::Lerp(172.f, -22.f, SmoothRamp(Pull)) : FMath::Lerp(-22.f, 172.f, SmoothRamp(Back));
		Crawl[Arm] = Spread(4.f + 66.f * High, Side) * Swing(ArmAngle);
		Crawl[Elbow] = Swing(8.f + 38.f * FMath::Sin(UE_PI * Pull) + 74.f * High);
		const float Kick = FMath::Sin(Around * 3.f + (bLeft ? 0.f : UE_PI));
		Crawl[Thigh] = Swing(2.f + 15.f * Kick);
		Crawl[Shin] = Swing(-13.f + 10.f * FMath::Sin(Around * 3.f + (bLeft ? 0.f : UE_PI) - 1.1f));
		Crawl[Foot] = Swing(-44.f);

		Limp[Arm] = Spread(22.f, Side) * Swing(86.f + 5.f * FMath::Sin(Now.Seconds * 0.9f + Side));
		Limp[Elbow] = Swing(28.f);
		Limp[Thigh] = Spread(6.f, Side) * Swing(24.f + 4.f * FMath::Sin(Now.Seconds * 0.8f - Side));
		Limp[Shin] = Swing(-24.f);
		Limp[Foot] = Swing(-26.f);
	}
	Breast.Blend(Crawl, SmoothRamp(Now.Haste));
	Tread.Blend(Breast, SmoothRamp(Now.Level));
	Tread.Blend(Limp, SmoothRamp(Now.Limp));
	return Tread;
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

const FAutoModel& UHasanBodyComponent::GetModel()
{
	return AutoData_Hasan::Model;
}

UHasanBodyComponent::UHasanBodyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Acting = MakeUnique<FPersonActing>();
	Ragdoll = MakeUnique<FPersonRagdoll>();
}

UHasanBodyComponent::~UHasanBodyComponent() = default;

void UHasanBodyComponent::BeginPlay()
{
	Super::BeginPlay();

	const FAutoModel& Model = AutoData_Hasan::Model;
	AutoModels::Build(this, Model);

	RestSections.SetNum(Model.NumSections);
	for (int32 SectionIndex = 0; SectionIndex < Model.NumSections; ++SectionIndex)
	{
		AutoModels::ReadSection(Model, SectionIndex, RestSections[SectionIndex].Positions, RestSections[SectionIndex].Normals);
		// A vest covers the belly and the chest, and ends at the shoulders and at the belt
		FSectionCopy& Rest = RestSections[SectionIndex];
		const uint8* Skin = Model.Skin + Model.Sections[SectionIndex].FirstVertex * 3;
		for (int32 Index = 0; Index < Rest.Positions.Num(); ++Index)
		{
			const FVector& Place = Rest.Positions[Index];
			const double WeightB = Skin[Index * 3 + 2] / 255.0;
			const double Torso = (Skin[Index * 3] <= static_cast<uint8>(EHasanBone::Chest) ? 1.0 - WeightB : 0.0) + (Skin[Index * 3 + 1] <= static_cast<uint8>(EHasanBone::Chest) ? WeightB : 0.0);
			const double Covers = SmoothRamp(static_cast<float>((Place.Z - 86.0) / 10.0)) * SmoothRamp(static_cast<float>((152.0 - Place.Z) / 11.0));
			Rest.Outwards.Add(FVector(Place.X, Place.Y * 0.55, 0.0).GetSafeNormal() * (Torso * Torso * Covers));
		}
	}
	PrepareHands();
	HeadPositions = RestSections[0].Positions;
	FlatNormals = RestSections[0].Normals;

	for (TObjectPtr<UProceduralMeshComponent>* Extra : { &Hat, &Glasses })
	{
		*Extra = NewObject<UProceduralMeshComponent>(GetOwner());
		(*Extra)->SetupAttachment(this);
		(*Extra)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(*Extra)->RegisterComponent();
	}
	Dress(Wears, 0.f, 0.f);
}

void UHasanBodyComponent::Dress(const FHasanLook& NewLook, float BeardLength, float Belly, float Muscle)
{
	Wears = NewLook;
	BellySize = Belly;
	if (HeadPositions.Num() == 0)
	{
		return; // not built yet, BeginPlay does it
	}
	// ---- Colours: every part of the body has its own picture. The skin and his glasses are the same on all of them ----
	constexpr int32 NumLooks = static_cast<int32>(UE_ARRAY_COUNT(AutoData_Hasan::Looks));
	const auto GetFile = [](int32 Index)
	{
		return AutoData_Hasan::Looks[FMath::Clamp(Index, 0, NumLooks - 1)];
	};
	// head, hair, hoodie, jeans, shoe, hand, glasses
	const TArray<const TCHAR*> Files = { GetFile(Wears.Get(EWear::Beard)), GetFile(Wears.Get(EWear::Dye)), GetFile(Wears.Get(EWear::Top)), GetFile(Wears.Get(EWear::Trousers)), GetFile(Wears.Get(EWear::Shoes)), GetFile(0), GetFile(0) };
	// The same picture as on the model, but blood can be painted on it
	if (UMaterialInterface* Material = AutoMaterials::PersonMix(this, TEXT("T_HasanParts.png"), Files))
	{
		SetMaterial(0, Material);
	}
	PaintBlood();

	// ---- Hair: between where it was modelled and the skin below it. Whatever has to disappear goes into the head ----
	TArray<FVector>& Rest = RestSections[0].Positions;
	const FVector HeadMiddle(-1.5, 0.0, 166.0);
	const int32 Cut = Wears.Get(EWear::Cut);
	const bool bHat = Wears.Get(EWear::Hat) > 0;
	const int32 FirstHair = AutoData_Hasan::PartStarts[1];
	for (int32 Index = FirstHair; Index < AutoData_Hasan::PartStarts[2]; ++Index)
	{
		const FVector& Long = HeadPositions[Index];
		const int32* Below = &AutoData_Hasan::Scalp[(Index - FirstHair) * 3];
		const FVector Skin(0.01 * Below[0], 0.01 * Below[1], 0.01 * Below[2]);
		// Undercut: long on top, nearly nothing at the sides. Short: the same everywhere, and none in the neck
		const float Top = SmoothRamp(static_cast<float>((Long.Z - 169.5) / 3.5));
		const float Neck = SmoothRamp(static_cast<float>((160.0 - Long.Z) / 4.0));
		float Part = Cut == 1 ? FMath::Lerp(0.14f, 0.9f, Top) : Cut == 2 ? 0.3f : 1.f;
		float Hidden = Cut == 0 ? 0.f : Cut == 3 ? 1.f : Neck;
		if (bHat)
		{
			const float Under = SmoothRamp(static_cast<float>((Long.Z - 167.5 - 0.12 * Long.X) / 2.5));
			Part = FMath::Lerp(Part, FMath::Min(Part, 0.1f), Under);
		}
		Rest[Index] = FMath::Lerp(Skin + (Long - Skin) * Part, HeadMiddle + (Skin - HeadMiddle) * 0.55, static_cast<double>(Hidden));
	}

	// ---- Beard: chin and cheeks grow, the mouth stays free ----
	for (int32 Index = 0; Index < FirstHair; ++Index)
	{
		const FVector& Shaved = HeadPositions[Index];
		const double Side = FMath::Abs(Shaved.Y);
		const float Low = SmoothRamp(static_cast<float>((160.6 + 0.3 * FMath::Max(0.0, Side - 3.0) - Shaved.Z) / 2.6)) * SmoothRamp(static_cast<float>((Shaved.Z - 151.0) / 2.5));
		const float Front = SmoothRamp(static_cast<float>((Shaved.X - 0.2) / 3.0));
		const float Mouth = Side < 3.0 && Shaved.Z > 157.0 && Shaved.X > 6.0 ? 0.f : 1.f;
		const float Chin = 1.f - SmoothRamp(static_cast<float>((Side - 1.6) / 3.4)); // hangs down there, and stays close to the cheeks
		const float Grows = Low * Front * Mouth * BeardLength;
		Rest[Index] = Shaved + RestSections[0].Normals[Index] * (FMath::Lerp(0.14, 0.42, static_cast<double>(Chin)) * Grows) - FVector(-0.25 * Chin * Grows, 0.0, FMath::Lerp(0.15, 1.0, static_cast<double>(Chin)) * Grows * SmoothRamp(static_cast<float>((158.0 - Shaved.Z) / 3.0)));
	}

	// ---- Belly: under the hoodie, round in front and at the sides, and it hangs over the belt a bit ----
	const uint8* Bones = AutoData_Hasan::Model.Skin;
	for (int32 Index = AutoData_Hasan::PartStarts[2]; Index < AutoData_Hasan::PartStarts[4]; ++Index)
	{
		const FVector& Flat = HeadPositions[Index];
		const double WeightB = Bones[Index * 3 + 2] / 255.0;
		const double Torso = (Bones[Index * 3] <= static_cast<uint8>(EHasanBone::Chest) ? 1.0 - WeightB : 0.0) + (Bones[Index * 3 + 1] <= static_cast<uint8>(EHasanBone::Chest) ? WeightB : 0.0);
		const double Away = (Flat.Z - 106.0) / (Flat.Z > 106.0 ? 38.0 : 25.0);
		const double Dome = FMath::Max(0.0, 1.0 - Away * Away);
		const double Round = Dome * Dome;
		const FVector Way = FVector(Flat.X, 0.6 * Flat.Y, 0.0).GetSafeNormal();
		const double InFront = FMath::Clamp(0.42 + 0.58 * Way.X, 0.0, 1.0);
		const double Out = Belly * Torso * Torso * Round * InFront;
		Rest[Index] = Flat + Way * (13.0 * Out) - FVector(0.0, 0.0, 2.5 * Out);
		RestSections[0].Normals[Index] = (FlatNormals[Index] + FVector(0.0, 0.0, 1.5 * Away * Dome * Belly * Torso * InFront)).GetSafeNormal();
	}

	// ---- Muscles: upper arms, shoulders and chest get wider, the sleeves with them ----
	if (Muscle > 0.01f)
	{
		for (int32 Index = AutoData_Hasan::PartStarts[2]; Index < AutoData_Hasan::PartStarts[3]; ++Index)
		{
			const FVector& Flat = HeadPositions[Index];
			const double WeightB = Bones[Index * 3 + 2] / 255.0;
			const auto IsUpper = [](uint8 Bone) { return Bone == static_cast<uint8>(EHasanBone::UpperArmL) || Bone == static_cast<uint8>(EHasanBone::UpperArmR); };
			const double Arm = (IsUpper(Bones[Index * 3]) ? 1.0 - WeightB : 0.0) + (IsUpper(Bones[Index * 3 + 1]) ? WeightB : 0.0);
			const double Chest = (1.0 - Arm) * SmoothRamp(static_cast<float>((Flat.Z - 112.0) / 14.0)) * SmoothRamp(static_cast<float>((146.0 - Flat.Z) / 8.0));
			Rest[Index] += FlatNormals[Index] * (Muscle * (1.9 * Arm + 1.5 * Chest));
		}
	}

	// ---- Glasses and hats ----
	for (int32 Index = AutoData_Hasan::PartStarts[6]; Index < AutoData_Hasan::PartStarts[7]; ++Index)
	{
		Rest[Index] = Wears.Get(EWear::Glasses) == 0 ? HeadPositions[Index] : HeadMiddle;
	}
	const auto Put = [](UProceduralMeshComponent* Target, const FAutoModel* Model)
	{
		Target->ClearAllMeshSections();
		if (Model)
		{
			AutoModels::Build(Target, *Model);
		}
	};
	Put(Hat, HasanStyle::GetHat(Wears.Get(EWear::Hat)));
	Put(Glasses, HasanStyle::GetGlasses(Wears.Get(EWear::Glasses)));
}

FHasanPose UHasanBodyComponent::MakeIdlePose(float DeltaTime)
{
	IdleTime += DeltaTime;
	FHasanPose Pose = FHasanPose::Idle(IdleTime);

	// After standing around for a while he gets bored: phone, belly, stretching, and again
	const bool bStanding = MoveAlpha < 0.05f && AirAlpha < 0.05f && BreathAlpha < 0.05f && Seated <= 0.f && Reach <= 0.f && Balance.Amount <= 0.f && RecoverTime >= RecoverLength && !bAttentive;
	StandingTime = bStanding ? StandingTime + DeltaTime : 0.f;
	if (LeftCarry > 0.f && BoredTime <= 0.f)
	{
		BoredKind = 0; // not with a rifle in that hand
	}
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

	Acting->Update(DeltaTime);
	SneakAlpha = FMath::FInterpTo(SneakAlpha, bSneaking ? 1.f : 0.f, DeltaTime, 8.f);
	ClimbAlpha = WantedClimb > ClimbAlpha ? FMath::Min(WantedClimb, ClimbAlpha + DeltaTime * 9.f) : FMath::Max(WantedClimb, ClimbAlpha - DeltaTime * 4.5f);
	SwimAlpha = FMath::FInterpConstantTo(SwimAlpha, bSwims ? 1.f : 0.f, DeltaTime, 3.2f);
	LimpAlpha = FMath::FInterpTo(LimpAlpha, WantedLimp, DeltaTime, 2.5f);
	StrafeAlpha = FMath::FInterpTo(StrafeAlpha, bStrafing ? 1.f : 0.f, DeltaTime, 9.f);
	bPaintNeeded |= Wounds.Update(DeltaTime);
	PaintPause -= DeltaTime;
	if (bPaintNeeded && PaintPause <= 0.f)
	{
		bPaintNeeded = false;
		PaintPause = 0.2f;
		PaintBlood();
	}

	// ---- Fallen: the ragdoll says where everything is ----
	if (bLimp)
	{
		Ragdoll->Update(GetWorld(), DeltaTime, GetOwner());
		FQuat BoneRotation[FHasanPose::NumBones];
		FVector BonePosition[FHasanPose::NumBones];
		FindLimpBones(BoneRotation, BonePosition);
		Fist[0] = Fist[1] = 0.f;
		BendSkin(BoneRotation, BonePosition);
		return;
	}
	RecoverTime += DeltaTime;

	Steer = FMath::FInterpTo(Steer, TargetSteer, DeltaTime, 8.f);
	Padding = FMath::FInterpTo(Padding, WantedPadding, DeltaTime, 6.f);
	{
		const FVector ToTarget = GetComponentTransform().InverseTransformPosition(GunAimAt) - FVector(0.0, 0.0, 145.0);
		AimPitch = Gun.IsValid() && GunRaised > 0.f ? FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Z, FMath::Max(1.0, ToTarget.Size2D())))), -60.f, 60.f) : 0.f;
	}

	float Speed = 0.f;
	float ClimbSpeed = 0.f;
	bool bInAir = false;
	if (ScriptedSpeed >= 0.f || Seated > 0.f)
	{
		Speed = FMath::Max(ScriptedSpeed, 0.f);
	}
	else if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Speed = static_cast<float>(Character->GetVelocity().Size2D());
		ClimbSpeed = static_cast<float>(Character->GetVelocity().Z);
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

	// Speeds in cm/s: standing below 15, walking is 170, running starts at about 260
	const bool bScripted = ScriptedSpeed >= 0.f || Seated > 0.f || bTumbling || TumbleAlpha > 0.f || RollAmount > 0.f;
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Clamp((Speed - 15.f) / 60.f, 0.f, 1.f), DeltaTime, Speed > 15.f ? 9.f : 6.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, bInAir ? 1.f : 0.f, DeltaTime, 18.f);
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::Clamp((Speed - 235.f) / 170.f, 0.f, 1.f), DeltaTime, 6.f);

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

	// ---- Jumping: which leg goes first, and how far through the jump he is ----
	if (bInAir)
	{
		if (!bWasInAir)
		{
			// The leg that is on its way forward leads
			bLeftLegLeads = StepPhase > UE_HALF_PI && StepPhase < 3.f * UE_HALF_PI;
			TakeOffSpeed = FMath::Max(ClimbSpeed, 220.f);
			JumpRunAlpha = FMath::Clamp((Speed - 90.f) / 160.f, 0.f, 1.f);
		}
		Rising = FMath::Clamp(ClimbSpeed / TakeOffSpeed, -1.f, 1.f);
		FallSpeed = -ClimbSpeed;
	}
	else if (bWasInAir)
	{
		// The knees catch his weight: a spring that gives way and comes back up. Running on takes less of it
		LandSpeed = FMath::Clamp(FallSpeed / 330.f, 0.2f, 1.7f) * FMath::Lerp(23.f, 11.f, FMath::Clamp(Speed / 400.f, 0.f, 1.f));
		StepPhase = bLeftLegLeads ? 0.f : UE_PI; // the front foot is the one that lands
	}
	bWasInAir = bInAir;
	{
		const float Step = FMath::Min(DeltaTime, 1.f / 30.f);
		LandSpeed -= (LandAlpha * 110.f + LandSpeed * 17.f) * Step;
		LandAlpha = FMath::Clamp(LandAlpha + LandSpeed * Step, 0.f, 1.f);
	}
	JumpPrep = FMath::FInterpTo(JumpPrep, bInAir ? 0.f : WantedJumpPrep, DeltaTime, 24.f);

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
	const float CycleLength = FMath::Lerp(FMath::Clamp(62.f + Speed * 0.55f, 70.f, 158.f), FMath::Clamp(165.f + Speed * 0.27f, 200.f, 335.f), RunAlpha);
	// Aiming, he looks at the target and walks in any direction: the legs turn, and backwards the steps run backwards
	float WantedLegYaw = 0.f;
	float StepWay = 1.f;
	const float Sideways = FMath::Max(GunRaised, StrafeAlpha);
	if (Sideways > 0.05f && Speed > 20.f && !bScripted)
	{
		const FVector Way = GetComponentTransform().InverseTransformVectorNoScale(GetOwner()->GetVelocity());
		WantedLegYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
		if (FMath::Abs(WantedLegYaw) > 100.f)
		{
			StepWay = -1.f;
			WantedLegYaw -= WantedLegYaw > 0.f ? 180.f : -180.f;
		}
		WantedLegYaw *= Sideways;
	}
	LegYaw = FMath::FInterpTo(LegYaw, WantedLegYaw, DeltaTime, 10.f);
	const float Steps = StepPhase + StepWay * (bInAir ? 0.f : Speed) * DeltaTime / CycleLength * UE_TWO_PI;
	const float PhaseBefore = StepPhase;
	StepPhase = FMath::Fmod(Steps + UE_TWO_PI, UE_TWO_PI);
	if (MoveAlpha > 0.4f && !bInAir && !bScripted)
	{
		// The left foot lands at 0, the right one half a cycle later
		if (FMath::Abs(StepPhase - PhaseBefore) > UE_PI)
		{
			StepCount += StepCount % 2 == 0 ? 2 : 1;
		}
		else if ((PhaseBefore < UE_PI) != (StepPhase < UE_PI))
		{
			StepCount += StepCount % 2 == 0 ? 1 : 2;
		}
	}

	FHasanPose Pose = MakeIdlePose(DeltaTime);
	Pose.Blend(FHasanPose::OutOfBreath(IdleTime), BreathAlpha);
	const float Low = SneakAlpha * (1.f - AirAlpha);
	if (Low > 0.01f)
	{
		Pose.Blend(FHasanPose::Sneaking(IdleTime), Low);
	}
	Pose.Blend(FHasanPose::Walk(StepPhase, RunAlpha, CycleLength, Low), MoveAlpha);
	if (CoverAlpha > 0.f)
	{
		Pose.Blend(FHasanPose::Cover(IdleTime, CoverLow, Gun.IsValid() && !GunHold.bLong), SmoothRamp(CoverAlpha));
	}
	if (BlindAlpha * CoverLow > 0.f)
	{
		// Shooting over it without looking: down on his heels, the head below the edge
		const float Ducks = SmoothRamp(BlindAlpha) * CoverLow;
		FHasanPose Ducked = FHasanPose::Cover(IdleTime, 1.f, false);
		Ducked[EHasanBone::Pelvis] = Lean(10.f);
		Ducked[EHasanBone::Chest] = Lean(20.f);
		Ducked[EHasanBone::Head] = Turn(24.f) * Lean(26.f);
		Pose.Blend(Ducked, Ducks);
	}
	if (LimpAlpha > 0.01f && !bScripted)
	{
		// Whenever the bad right leg has to carry him he gives way to that side and drags himself over it
		const float OnBadLeg = MoveAlpha * FMath::Max(0.f, -FMath::Cos(StepPhase - UE_TWO_PI * 0.28f));
		const float Pant = FMath::Sin(IdleTime * 4.4f);
		Pose.HipDrop += 4.f * LimpAlpha * OnBadLeg;
		Pose[EHasanBone::Pelvis] = Tip(7.f * OnBadLeg * LimpAlpha) * Pose[EHasanBone::Pelvis];
		Pose[EHasanBone::Chest] = Tip((-4.f - 9.f * OnBadLeg) * LimpAlpha) * Lean((11.f + 7.f * OnBadLeg + 2.5f * Pant) * LimpAlpha) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Tip(4.f * LimpAlpha) * Lean((4.f - 2.f * Pant) * LimpAlpha) * Pose[EHasanBone::Head];
		Pose[EHasanBone::ThighR] = Turn(12.f * LimpAlpha) * Pose[EHasanBone::ThighR];
		// The left hand holds his side, unless it carries a gun
		const float Holds = LimpAlpha * (1.f - LeftCarry) * (1.f - RunAlpha) * (1.f - GunRaised);
		Pose[EHasanBone::UpperArmL] = FQuat::Slerp(Pose[EHasanBone::UpperArmL], Turn(38.f) * Swing(-2.f), Holds);
		Pose[EHasanBone::ForearmL] = FQuat::Slerp(Pose[EHasanBone::ForearmL], Swing(76.f), Holds);
	}
	if (!bScripted)
	{
		// Leaning starts at the ankles: the legs take a part, the belly the rest, and the arms go out for balance
		const float Brake = FMath::Max(0.f, -LeanAngle);
		Pose.HipDropWeight *= 1.f - FMath::Clamp(Brake / 5.f, 0.f, 1.f); // bent knees: let the feet find the floor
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
	if (Gun.IsValid())
	{
		// Half of the turn in the hips, half in the legs; the chest stays with the target
		const float InHips = LegYaw * 0.5f;
		Pose[EHasanBone::Pelvis] = Turn(InHips) * Pose[EHasanBone::Pelvis];
		Pose[EHasanBone::ThighL] = Turn(LegYaw - InHips) * Pose[EHasanBone::ThighL];
		Pose[EHasanBone::ThighR] = Turn(LegYaw - InHips) * Pose[EHasanBone::ThighR];
		const float Looks = GunRaised * (1.f - BlindAlpha);
		// Ready to shoot, he stands like somebody who means it: one foot forward, knees soft, weight on the front foot
		const float Stand = SmoothRamp(Looks) * (1.f - MoveAlpha) * (1.f - SneakAlpha);
		if (Stand > 0.f)
		{
			const bool bLeftFront = !GunHold.bOneHand;
			const float Way = bLeftFront ? 1.f : -1.f;
			FHasanPose Stance = Pose;
			Stance[EHasanBone::Pelvis] = Turn(Way * 16.f) * Lean(3.f);
			Stance[bLeftFront ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Way * -16.f) * Spread(3.f, -Way) * Swing(22.f);
			Stance[bLeftFront ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-20.f);
			Stance[bLeftFront ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-2.f);
			Stance[bLeftFront ? EHasanBone::ThighR : EHasanBone::ThighL] = Turn(Way * 20.f) * Spread(7.f, Way) * Swing(-6.f);
			Stance[bLeftFront ? EHasanBone::ShinR : EHasanBone::ShinL] = Swing(-14.f);
			Stance[bLeftFront ? EHasanBone::FootR : EHasanBone::FootL] = Swing(20.f);
			Pose.Blend(Stance, Stand);
		}
		// A long gun: left shoulder forward, cheek on the stock. One hand: that shoulder forward, the other arm hangs.
		// The chest takes a part of looking up and down, the head the rest
		const float InPelvis = InHips + (GunHold.bOneHand ? -16.f : 16.f) * Stand;
		const float Side = GunHold.bShoulder ? 14.f
			: GunHold.bLong ? 34.f
			: GunHold.bThrown ? (GunThrow < 0.3f ? FMath::Lerp(20.f, 42.f, SmoothRamp(GunThrow / 0.3f)) : FMath::Lerp(42.f, -28.f, SmoothRamp((GunThrow - 0.3f) / 0.28f)))
			: GunHold.bOneHand ? -42.f : 6.f;
		const FQuat AimChest = Turn(Side - InPelvis) * Lean((GunHold.bLong ? 9.f : 3.f) - 0.35f * AimPitch);
		const FQuat AimHead = Tip(GunHold.bShoulder ? -4.f : GunHold.bLong ? 17.f : GunHold.bThrown ? 0.f : 5.f) * Turn(-Side) * Lean((GunHold.bLong && !GunHold.bShoulder ? 17.f : 3.f) - 0.6f * AimPitch);
		Pose[EHasanBone::Chest] = FQuat::Slerp(Pose[EHasanBone::Chest], AimChest, Looks);
		Pose[EHasanBone::Head] = FQuat::Slerp(Pose[EHasanBone::Head], AimHead, Looks);
		if (GunHold.bOneHand || GunHold.bThrown)
		{
			Pose[EHasanBone::UpperArmL] = FQuat::Slerp(Pose[EHasanBone::UpperArmL], Spread(9.f, -1.f) * Swing(-10.f), Looks * (1.f - MoveAlpha));
			Pose[EHasanBone::ForearmL] = FQuat::Slerp(Pose[EHasanBone::ForearmL], Swing(28.f), Looks * (1.f - MoveAlpha));
		}
	}
	else if (FMath::Abs(LegYaw) > 0.5f)
	{
		const float InHips = LegYaw * 0.4f;
		Pose[EHasanBone::Pelvis] = Turn(InHips) * Pose[EHasanBone::Pelvis];
		Pose[EHasanBone::Chest] = Turn(-InHips) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::ThighL] = Turn(LegYaw - InHips) * Pose[EHasanBone::ThighL];
		Pose[EHasanBone::ThighR] = Turn(LegYaw - InHips) * Pose[EHasanBone::ThighR];
	}
	if (Seated <= 0.f && Reach <= 0.f)
	{
		Acting->Apply(Pose, MoveAlpha, StepPhase);
	}
	if (Load > 0.f)
	{
		// Bent under the weight, the loaded shoulder up, the head out of the way
		Pose[EHasanBone::Chest] = Tip(-7.f * Load) * Lean(9.f * Load) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Tip(-13.f * Load) * Lean(-7.f * Load) * Pose[EHasanBone::Head];
		Pose[EHasanBone::UpperArmL] = Spread(12.f * Load, -1.f) * Pose[EHasanBone::UpperArmL];
	}
	const float Carries = SmoothRamp((BellySize - 0.2f) / 0.6f) * (1.f - Seated) * (Balance.Amount > 0.f ? 0.f : 1.f);
	if (Carries > 0.f)
	{
		// The belly goes first: leaning back against it, the arms have to go around it, and he waddles from one leg to the other
		const float Waddle = MoveAlpha * FMath::Cos(StepPhase - UE_TWO_PI * 0.28f);
		Pose[EHasanBone::Chest] = Tip(-5.f * Carries * Waddle) * Lean(-6.f * Carries) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Lean(5.f * Carries) * Pose[EHasanBone::Head];
		for (const float Side : { -1.f, 1.f })
		{
			FQuat& UpperArm = Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR];
			FQuat& Thigh = Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR];
			UpperArm = Spread(10.f * Carries, Side) * UpperArm;
			Thigh = Spread(3.5f * Carries, Side) * Thigh;
		}
	}
	if (SwayAmount > 0.f && Seated <= 0.f)
	{
		// The head is always a bit late
		const float Sway = SwayAmount * (1.f - Balance.Amount);
		Pose[EHasanBone::Chest] = Tip(11.f * Sway * FMath::Sin(SwayTime * 0.94f)) * Lean(Sway * (7.f + 7.f * FMath::Sin(SwayTime * 0.71f))) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Tip(9.f * Sway * FMath::Sin(SwayTime * 0.94f - 0.9f)) * Lean(Sway * (9.f + 6.f * FMath::Sin(SwayTime * 0.71f - 0.9f))) * Pose[EHasanBone::Head];
		for (const float Side : { -1.f, 1.f })
		{
			FQuat& UpperArm = Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR];
			UpperArm = Spread(Sway * (8.f + 6.f * FMath::Sin(SwayTime * 1.3f + Side)), Side) * UpperArm;
		}
	}
	if (Balance.Amount > 0.f)
	{
		// The hips go where he falls, the chest swings back, and the arms turn like the sails of a mill
		const float Ahead = static_cast<float>(Balance.Lean.X);
		const float Aside = static_cast<float>(Balance.Lean.Y);
		const float Wild = Balance.Flail;
		FHasanPose Reeling;
		Reeling[EHasanBone::Pelvis] = Tip(0.62f * Aside) * Lean(0.62f * Ahead + 5.f);
		Reeling[EHasanBone::Chest] = Turn(9.f * Wild * FMath::Sin(Balance.Seconds * 8.f)) * Tip(0.3f * Aside) * Lean(0.3f * Ahead + 7.f);
		Reeling[EHasanBone::Head] = Tip(-0.7f * Aside) * Lean(-0.6f * Ahead + 6.f);
		for (const float Side : { -1.f, 1.f })
		{
			const bool bLeft = Side < 0.f;
			// The arm on the high side goes up, the other one reaches for the ground
			const float High = FMath::Clamp(-Side * Aside / 22.f, -1.f, 1.f);
			const float Circle = Balance.Seconds * 10.5f + (bLeft ? 0.f : 2.3f);
			Reeling[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(16.f + Wild * (52.f + 26.f * High + 24.f * FMath::Sin(Circle)), Side) * Swing(-Ahead * 0.9f + Wild * 38.f * FMath::Cos(Circle));
			Reeling[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(26.f + Wild * (16.f + 18.f * FMath::Sin(Circle + 1.1f)));
		}
		Pose.Blend(Reeling, Balance.Amount);
	}
	if (RecoverTime < RecoverLength)
	{
		// On all fours, then on one knee, then up
		const float Part = RecoverTime / RecoverLength;
		Pose.Blend(FHasanPose::Climb(4, RecoverTime), 1.f - SmoothRamp((Part - 0.62f) / 0.38f));
		Pose.Blend(FHasanPose::Climb(3, RecoverTime), 1.f - SmoothRamp((Part - 0.4f) / 0.3f));
	}
	Pose.Blend(FHasanPose::Crouch(), LandAlpha);
	Pose.Blend(FHasanPose::BeforeJump(), JumpPrep * FMath::Lerp(0.85f, 0.35f, FMath::Clamp(Speed / 400.f, 0.f, 1.f)));
	if (AirAlpha > 0.f)
	{
		const FHasanPose InAir = FHasanPose::Jump(Rising, JumpRunAlpha);
		Pose.Blend(bLeftLegLeads ? InAir : InAir.Mirrored(), AirAlpha);
	}

	// Getting into the car: stand -> step in -> sit
	if (Seated > 0.f)
	{
		const FHasanPose StepIn = FHasanPose::StepIntoCar();
		Pose.Blend(DoorSide > 0.f ? StepIn.Mirrored() : StepIn, FMath::Clamp(Seated * 2.f, 0.f, 1.f));
		Pose.Blend(FHasanPose::Drive(Steer), FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f));
		// Hands on his legs as long as there is no wheel in front of him
		const float Lap = FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f) * (1.f - HandsOnWheel);
		for (const float Side : { -1.f, 1.f })
		{
			FQuat& UpperArm = Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR];
			FQuat& Forearm = Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR];
			UpperArm = FQuat::Slerp(UpperArm, Spread(9.f, Side) * Swing(26.f), Lap);
			Forearm = FQuat::Slerp(Forearm, Turn(-Side * 14.f) * Swing(44.f), Lap);
		}
		SnackAlpha = FMath::FInterpTo(SnackAlpha, Acting->GetAct() == EPersonAct::Eat ? 1.f : 0.f, DeltaTime, 6.f);
		if (SnackAlpha > 0.01f)
		{
			Acting->EatInSeat(Pose, SnackAlpha * FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f));
		}
		// Shooting out of the window: chest and eyes turn to the target, the left hand stays on the wheel
		if (GunRaised > 0.f && Gun.IsValid())
		{
			const FVector ToTarget = GetComponentTransform().InverseTransformPosition(GunAimAt);
			const float Way = FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X))), -110.f, 130.f);
			const float Up = SmoothRamp(GunRaised);
			Pose[EHasanBone::Chest] = Turn(Way * 0.42f * Up) * Pose[EHasanBone::Chest];
			Pose[EHasanBone::Head] = Turn(Way * 0.4f * Up) * Lean(-0.6f * AimPitch * Up) * Pose[EHasanBone::Head];
		}
		// Mind the head: hips first, the shoulders stay outside, then he ducks and follows
		if (Duck > 0.f)
		{
			Pose[EHasanBone::Pelvis] = Tip(DoorSide * 8.f * Duck) * Lean(8.f * Duck) * Pose[EHasanBone::Pelvis];
			Pose[EHasanBone::Chest] = Tip(DoorSide * 20.f * Duck) * Lean(20.f * Duck) * Pose[EHasanBone::Chest];
			Pose[EHasanBone::Head] = Tip(DoorSide * -6.f * Duck) * Lean(14.f * Duck) * Pose[EHasanBone::Head];
		}
		// Sliding across the seats: knees up over the gear stick, one hand on the other seat
		if (Slide != 0.f)
		{
			const float Amount = FMath::Abs(Slide);
			const float Way = Slide > 0.f ? 1.f : -1.f;
			Pose[EHasanBone::Pelvis] = Tip(9.f * Slide) * Pose[EHasanBone::Pelvis];
			Pose[EHasanBone::Chest] = Tip(-7.f * Slide) * Lean(10.f * Amount) * Pose[EHasanBone::Chest];
			Pose[EHasanBone::Head] = Turn(22.f * Slide) * Lean(9.f * Amount) * Pose[EHasanBone::Head];
			for (const float Side : { -1.f, 1.f })
			{
				const bool bLeft = Side < 0.f;
				const float First = Side == Way ? 1.f : 0.55f;
				FQuat& Thigh = Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR];
				FQuat& Shin = Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR];
				Thigh = Swing(20.f * Amount * First) * Thigh;
				Shin = Swing(-52.f * Amount * First) * Shin;
			}
			FQuat& Arm = Pose[Way > 0.f ? EHasanBone::UpperArmR : EHasanBone::UpperArmL];
			Arm = FQuat::Slerp(Arm, Spread(34.f, Way) * Swing(-12.f), Amount);
		}
	}
	// Reaching for the door handle: knees and back bend, the arm follows in ApplyPose
	if (Reach > 0.f && Seated <= 0.f)
	{
		const float Bend = Reach * (1.f - MoveAlpha);
		Pose[EHasanBone::Pelvis] = Lean(8.f * Bend) * Pose[EHasanBone::Pelvis];
		Pose[EHasanBone::Chest] = Lean(10.f * Bend) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Lean(6.f * Bend) * Turn(DoorSide * 14.f * Bend) * Pose[EHasanBone::Head];
		for (const EHasanBone Thigh : { EHasanBone::ThighL, EHasanBone::ThighR })
		{
			Pose[Thigh] = Swing(30.f * Bend) * Pose[Thigh];
		}
		for (const EHasanBone Shin : { EHasanBone::ShinL, EHasanBone::ShinR })
		{
			Pose[Shin] = Swing(-44.f * Bend) * Pose[Shin];
		}
		for (const EHasanBone Foot : { EHasanBone::FootL, EHasanBone::FootR })
		{
			Pose[Foot] = Swing(22.f * Bend) * Pose[Foot];
		}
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
			LandSpeed = 0.f;
			TumbleAlpha = FMath::FInterpTo(TumbleAlpha, 0.f, DeltaTime, 4.f);
			TumbleAlpha = TumbleAlpha < 0.02f ? 0.f : TumbleAlpha;
		}
	}
	const float Ball = FMath::Max(TumbleAlpha, RollAmount);
	if (Ball > 0.f)
	{
		Pose.Blend(FHasanPose::Curl(), Ball);
		// The quick roll goes over the right shoulder, not over the head
		const FQuat Roll = RollAmount > TumbleAlpha ? Turn(-20.f) * Lean(RollAngle) * Turn(20.f) : Lean(TumbleAngle);
		Pose[EHasanBone::Pelvis] = Roll * Pose[EHasanBone::Pelvis];
		// He turns around the middle of the ball, not around his hips
		const FVector Middle(16.0, 0.0, 16.0);
		const FVector Pelvis(AutoData_Hasan::Joints[0]);
		const FVector Offset = FVector(0.0, 0.0, 44.0) - Roll.RotateVector(Middle) - Pelvis;
		ApplyPose(Pose, (1.f - AirAlpha) * (1.f - Ball), Offset * Ball, Ball);
		return;
	}


	// The body moves over the leg that carries him
	const float Onto = -FMath::Cos(StepPhase - UE_TWO_PI * FMath::Lerp(0.28f, 0.13f, RunAlpha)) * FMath::Lerp(2.4f, 1.4f, RunAlpha) * MoveAlpha;
	float OnFeet = (1.f - AirAlpha) * (1.f - FMath::Clamp(Seated * 2.f - 1.f, 0.f, 1.f));
	if (ClimbAlpha > 0.f)
	{
		FHasanPose Now = FHasanPose::Climb(FMath::RoundToInt(ClimbPose.StageA), ClimbPose.Seconds);
		Now.Blend(FHasanPose::Climb(FMath::RoundToInt(ClimbPose.StageB), ClimbPose.Seconds), ClimbPose.Part);
		const float Amount = SmoothRamp(ClimbAlpha);
		Pose.Blend(Now, Amount);
		OnFeet = FMath::Lerp(OnFeet, ClimbPose.Floor, Amount);
	}
	if (SwimAlpha > 0.f)
	{
		const float Amount = SmoothRamp(SwimAlpha);
		Pose.Blend(FHasanPose::Swim(SwimPose), Amount);
		OnFeet *= 1.f - Amount;
		if (Amount > 0.5f)
		{
			ApplyPose(Pose, OnFeet, FVector(0.0, 0.0, (SwimPose.Hips - AutoData_Hasan::Joints[0].Z) * Amount), 0.f);
			return;
		}
	}
	if (ChutePose.Amount > 0.f)
	{
		const float Amount = SmoothRamp(ChutePose.Amount);
		Pose.Blend(FHasanPose::Chute(ChutePose), Amount);
		ApplyPose(Pose, OnFeet * (1.f - Amount));
		return;
	}
	if (RidePose.Amount > 0.f)
	{
		const float Amount = SmoothRamp(RidePose.Amount);
		Pose.Blend(FHasanPose::Ride(RidePose), Amount);
		const FVector Hips = RidePose.Hips + FVector(15.0, 0.0, 2.5 + 1.5 * FMath::Cos(2.f * RidePose.Crank)) * RidePose.Power + FVector(3.0, -3.0, -1.0) * RidePose.Stands;
		ApplyPose(Pose, OnFeet * (1.f - Amount), (Hips - FVector(AutoData_Hasan::Joints[0])) * Amount, 0.f);
		return;
	}
	// Against the wall behind him
	const double Back = -29.0 * SmoothRamp(CoverAlpha);
	const float Lies = Acting->GetLying() * (Seated > 0.f || Reach > 0.f ? 0.f : 1.f);
	ApplyPose(Pose, OnFeet * (1.f - Lies), FVector(Acting->GetLunge() + Back, Onto, 0.f) * (OnFeet * (1.f - Lies)), Lies);
}

void UHasanBodyComponent::SetHandTarget(const USceneComponent* Thing, const FVector& PlaceOnIt)
{
	HandThing = Thing;
	HandPlace = PlaceOnIt;
}

void UHasanBodyComponent::ResetCarPose()
{
	Seated = 0.f;
	Reach = 0.f;
	Duck = 0.f;
	Slide = 0.f;
	HandsOnWheel = 1.f;
	ScriptedSpeed = -1.f;
	HandThing = nullptr;
	Car = nullptr;
}

void UHasanBodyComponent::StepOverSill(FQuat* BoneRotation, FVector* BonePosition) const
{
	const FTransform& Body = GetComponentTransform();
	const FTransform& CarPlace = Car->GetComponentTransform();
	for (const EHasanBone Leg : { EHasanBone::ThighL, EHasanBone::ThighR })
	{
		const int32 Thigh = static_cast<int32>(Leg);
		const int32 Foot = Thigh + 2;

		// ---- How far is the shoe below what it should stand on? ----
		double Lift = 0.0;
		for (const FVector& Sole : { SoleHeel, SoleBall, SoleTip })
		{
			const FVector InCar = CarPlace.InverseTransformPosition(Body.TransformPosition(BonePosition[Foot] + BoneRotation[Foot].RotateVector(Sole)));
			// Road outside, floor inside, and in between the foot goes up over the sill
			const double Inside = FMath::Clamp((HasanCarShape::SillSide + 16.0 - FMath::Abs(InCar.Y)) / 14.0, 0.0, 1.0);
			Lift = FMath::Max(Lift, HasanCarShape::GroundHeight + HasanCarShape::FloorHeight * Inside - InCar.Z);
		}
		if (Lift <= 0.0)
		{
			continue;
		}

		// Same place, but higher
		PlaceAnkle(BoneRotation, BonePosition, Thigh, BonePosition[Foot] + FVector(0.0, 0.0, Lift), FVector(12.0, 0.0, 0.0));
	}
}

void UHasanBodyComponent::PlaceAnkle(FQuat* BoneRotation, FVector* BonePosition, int32 Thigh, const FVector& Ankle, const FVector& KneeWay)
{
	const int32 Shin = Thigh + 1;
	const int32 Foot = Thigh + 2;
	const FVector Hip = BonePosition[Thigh];
	const FVector ToAnkle = Ankle - Hip;
	const FVector ThighNow = BonePosition[Shin] - Hip;
	const FVector ShinNow = BonePosition[Foot] - BonePosition[Shin];
	const double ThighLong = ThighNow.Size();
	const double ShinLong = ShinNow.Size();
	const FVector Way = ToAnkle.GetSafeNormal();
	const double Distance = FMath::Clamp(ToAnkle.Size(), 16.0, ThighLong + ShinLong - 0.2);
	const FVector Forward = ThighNow + KneeWay;
	const FVector KneeSide = (Forward - Way * FVector::DotProduct(Forward, Way)).GetSafeNormal();
	const double Along = (ThighLong * ThighLong + Distance * Distance - ShinLong * ShinLong) / (2.0 * Distance);
	const FVector ToKnee = Way * Along + KneeSide * FMath::Sqrt(FMath::Max(0.0, ThighLong * ThighLong - Along * Along));

	BoneRotation[Thigh] = FQuat::FindBetweenNormals(ThighNow.GetSafeNormal(), ToKnee.GetSafeNormal()) * BoneRotation[Thigh];
	BoneRotation[Shin] = FQuat::FindBetweenNormals(ShinNow.GetSafeNormal(), (Way * Distance - ToKnee).GetSafeNormal()) * BoneRotation[Shin];
	BonePosition[Shin] = Hip + ToKnee;
	BonePosition[Foot] = Hip + Way * Distance;
}

void UHasanBodyComponent::PlantFeet(FQuat* BoneRotation, FVector* BonePosition) const
{
	constexpr double LegLong = 77.6;
	constexpr double DeepestHips = 27.0;
	const int32 Thighs[] = { static_cast<int32>(EHasanBone::ThighL), static_cast<int32>(EHasanBone::ThighR) };
	const double Amount = Balance.Amount;
	FVector Ankles[2];
	double Lower = 0.0;
	for (int32 Leg = 0; Leg < 2; ++Leg)
	{
		const FVector Place = GetComponentTransform().InverseTransformPosition(Balance.Feet[Leg]) + FVector(0.0, 0.0, AnkleHeight + Balance.Lift[Leg]);
		Ankles[Leg] = FMath::Lerp(BonePosition[Thighs[Leg] + 2], Place, Amount);
		const FVector& Hip = BonePosition[Thighs[Leg]];
		const double Beside = FMath::Min((Ankles[Leg] - Hip).Size2D(), LegLong * 0.95);
		const double Highest = Ankles[Leg].Z + FMath::Sqrt(LegLong * LegLong - Beside * Beside);
		// A foot in the air has nothing to say yet
		const double Say = 1.0 - FMath::Clamp(Balance.Lift[Leg] / 7.0, 0.0, 1.0);
		Lower = FMath::Max(Lower, (Hip.Z - Highest) * Say);
	}
	Lower = FMath::Min(Lower, DeepestHips);
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		BonePosition[Bone].Z -= Lower;
	}
	for (int32 Leg = 0; Leg < 2; ++Leg)
	{
		const int32 Foot = Thighs[Leg] + 2;
		const double Side = Leg == 0 ? -1.0 : 1.0;
		PlaceAnkle(BoneRotation, BonePosition, Thighs[Leg], Ankles[Leg], FVector(26.0, Side * 5.0, 0.0));
		// Flat on the ground; in the air, or too far behind, the toes hang down
		const double Hangs = FMath::Clamp(BonePosition[Foot].Z - Ankles[Leg].Z + 0.5 * Balance.Lift[Leg], 0.0, 14.0);
		const FQuat Flat = Turn(static_cast<float>(Side) * 9.f) * Swing(-3.2f * static_cast<float>(Hangs));
		BoneRotation[Foot] = FQuat::Slerp(BoneRotation[Foot], Flat, Balance.Amount);
	}
}

void UHasanBodyComponent::ReachForTarget(FQuat* BoneRotation, FVector* BonePosition) const
{
	const bool bRightHand = DoorSide > 0.f;
	const int32 Chest = static_cast<int32>(EHasanBone::Chest);
	const int32 Upper = static_cast<int32>(bRightHand ? EHasanBone::UpperArmR : EHasanBone::UpperArmL);
	const int32 Fore = Upper + 1;

	// Shoulder -> elbow -> palm in the model as it was drawn
	const FVector UpperRest = FVector(AutoData_Hasan::Joints[Fore]) - FVector(AutoData_Hasan::Joints[Upper]);
	const FVector ForeRest(5.5, DoorSide * 5.0, -32.0);
	const double UpperLength = UpperRest.Size();
	const double ForeLength = ForeRest.Size();
	const double ArmLength = (UpperLength + ForeLength) * 0.985;

	const FVector Target = GetComponentTransform().InverseTransformPosition(HandThing->GetComponentTransform().TransformPosition(HandPlace));

	// ---- Too far away for the arm: the back helps ----
	double BackLeft = FMath::DegreesToRadians(34.0) * Reach;
	for (int32 Try = 0; Try < 3 && BackLeft > 0.001; ++Try)
	{
		const FVector ToTarget = Target - BonePosition[Upper];
		const double Missing = ToTarget.Size() - ArmLength * 0.95;
		const FVector Back = BonePosition[Upper] - BonePosition[Chest];
		const FVector Axis = FVector::CrossProduct(Back, ToTarget).GetSafeNormal();
		if (Missing <= 0.0 || Axis.IsNearlyZero())
		{
			break;
		}
		const double Angle = FMath::Min(Missing / Back.Size() * 1.2, BackLeft) * (Try == 0 ? Reach : 1.0);
		BackLeft -= Angle;
		const FQuat Bend(Axis, Angle);
		BoneRotation[Chest] = Bend * BoneRotation[Chest];
		// Chest = 1, then head and both arms
		for (int32 Bone = Chest + 1; Bone <= static_cast<int32>(EHasanBone::ForearmR); ++Bone)
		{
			BoneRotation[Bone] = Bend * BoneRotation[Bone];
			BonePosition[Bone] = BonePosition[Chest] + Bend.RotateVector(BonePosition[Bone] - BonePosition[Chest]);
		}
	}

	// ---- Two bones from the shoulder to the target, the elbow hangs down and out ----
	const FVector ToTarget = Target - BonePosition[Upper];
	const FVector Way = ToTarget.GetSafeNormal();
	const double Distance = FMath::Clamp(ToTarget.Size(), FMath::Abs(ForeLength - UpperLength) + 4.0, ArmLength);
	const FVector Hang = FVector(-0.25, DoorSide * 0.45, -1.0);
	const FVector ElbowSide = (Hang - Way * FVector::DotProduct(Hang, Way)).GetSafeNormal();
	const double Along = (UpperLength * UpperLength + Distance * Distance - ForeLength * ForeLength) / (2.0 * Distance);
	const double Out = FMath::Sqrt(FMath::Max(0.0, UpperLength * UpperLength - Along * Along));
	const FVector ToElbow = Way * Along + ElbowSide * Out;
	const FVector ToHand = Way * Distance - ToElbow;

	auto Aim = [](const FQuat& Now, const FVector& Rest, const FVector& Wanted)
	{
		return FQuat::FindBetweenNormals(Now.RotateVector(Rest).GetSafeNormal(), Wanted.GetSafeNormal()) * Now;
	};
	BoneRotation[Upper] = FQuat::Slerp(BoneRotation[Upper], Aim(BoneRotation[Upper], UpperRest, ToElbow), Reach);
	BoneRotation[Fore] = FQuat::Slerp(BoneRotation[Fore], Aim(BoneRotation[Fore], ForeRest, ToHand), Reach);
	BonePosition[Fore] = BonePosition[Upper] + BoneRotation[Upper].RotateVector(UpperRest);
}

// ---------------------------------------------------------------------------------------------
// Guns
// ---------------------------------------------------------------------------------------------

namespace
{
	/** The wrists as he was drawn (cm); left, right. */
	const FVector WristJoints[2] = { FVector(1.5, -32.6, 87.5), FVector(1.5, 32.6, 87.5) };
	/** The hollow of the hand, seen from the wrist: this far along the hand, and this far towards the palm */
	constexpr double PalmAlong = 9.6;
	constexpr double PalmDepth = 2.7;

	int32 ForearmOf(int32 Hand)
	{
		return static_cast<int32>(Hand == 0 ? EHasanBone::ForearmL : EHasanBone::ForearmR);
	}

	/** The hand as he was drawn: X = along the fingers, Z = thumb side, Y = to the right of that (left hand: palm, right hand: back). */
	FQuat HandAtRest(int32 Hand)
	{
		const FVector Along = (WristJoints[Hand] - FVector(AutoData_Hasan::Joints[ForearmOf(Hand)])).GetSafeNormal();
		return FRotationMatrix::MakeFromXZ(Along, FVector(1.0, 0.0, 0.0)).ToQuat();
	}
}

void UHasanBodyComponent::PrepareHands()
{
	const FAutoModel& Model = AutoData_Hasan::Model;
	const TArray<FVector>& Positions = RestSections[0].Positions;
	const TArray<FVector>& Normals = RestSections[0].Normals;
	for (int32 Hand = 0; Hand < 2; ++Hand)
	{
		const FQuat Frame = HandAtRest(Hand);
		const double ToPalm = Hand == 0 ? 1.0 : -1.0;
		for (int32 Vertex = 0; Vertex < Positions.Num(); ++Vertex)
		{
			if (Model.Skin[Vertex * 3] != ForearmOf(Hand) && Model.Skin[Vertex * 3 + 1] != ForearmOf(Hand))
			{
				continue;
			}
			// X along the hand, Y to the palm, Z to the thumb
			FVector Local = Frame.Inverse().RotateVector(Positions[Vertex] - WristJoints[Hand]);
			FVector Normal = Frame.Inverse().RotateVector(Normals[Vertex]);
			if (Local.X < -1.5)
			{
				continue;
			}
			FHandPoint Point;
			Point.Vertex = Vertex;
			Point.Hand = Hand;
			Point.Weight = static_cast<float>(FMath::Clamp((Local.X + 1.5) / 3.0, 0.0, 1.0));

			// The thumb lies along the top, the fingers bend at two knuckles around the grip
			const bool bThumb = Local.Z > 4.2 || (Local.Y * ToPalm > 1.2 && Local.X < 9.0 && Local.Z > 1.6);
			if (!bThumb)
			{
				for (const FVector2D& Knuckle : { FVector2D(13.2, 58.0), FVector2D(9.8, 62.0) })
				{
					const double Bend = FMath::DegreesToRadians(Knuckle.Y) * FMath::Clamp((Local.X - Knuckle.X + 0.7) / 1.4, 0.0, 1.0);
					const FQuat Curl(FVector(0.0, 0.0, 1.0), Bend * ToPalm);
					const FVector Pivot(Knuckle.X, 0.4 * ToPalm, 0.0);
					Local = Pivot + Curl.RotateVector(Local - Pivot);
					Normal = Curl.RotateVector(Normal);
				}
			}
			Point.Position = WristJoints[Hand] + Frame.RotateVector(Local);
			Point.Normal = Frame.RotateVector(Normal);
			HandPoints.Add(Point);
		}
	}
}

void UHasanBodyComponent::SetGun(USceneComponent* NewGun, const FGunHold& Hold)
{
	Gun = NewGun;
	GunHold = Hold;
}

FVector UHasanBodyComponent::GetLeftPalm() const
{
	return GetComponentTransform().TransformPosition(LeftPalm);
}

FVector UHasanBodyComponent::GetRightPalm() const
{
	return GetComponentTransform().TransformPosition(RightPalm);
}

FTransform UHasanBodyComponent::GetReadPlace() const
{
	const FTransform& World = GetComponentTransform();
	return FTransform(World.GetRotation() * ReadPlace.GetRotation(), World.TransformPosition(ReadPlace.GetLocation()));
}

void UHasanBodyComponent::PlaceHand(FQuat* BoneRotation, FVector* BonePosition, bool bRight, const FVector& Wrist, const FQuat& HandTurn, float Strength)
{
	const int32 Hand = bRight ? 1 : 0;
	const double Side = bRight ? 1.0 : -1.0;
	const int32 Fore = ForearmOf(Hand);
	const int32 Upper = Fore - 1;
	const FVector UpperRest = FVector(AutoData_Hasan::Joints[Fore]) - FVector(AutoData_Hasan::Joints[Upper]);
	const FVector ForeRest = WristJoints[Hand] - FVector(AutoData_Hasan::Joints[Fore]);
	const double UpperLength = UpperRest.Size();
	const double ForeLength = ForeRest.Size();

	const FVector ToTarget = Wrist - BonePosition[Upper];
	const FVector Way = ToTarget.GetSafeNormal();
	const double Distance = FMath::Clamp(ToTarget.Size(), FMath::Abs(ForeLength - UpperLength) + 6.0, (UpperLength + ForeLength) * 0.99);
	const FVector Hang(-0.15, Side * (bRight && GunHold.bLong ? 0.95 : 0.35), -1.0); // elbows down, the one behind a long gun also out
	const FVector ElbowSide = (Hang - Way * FVector::DotProduct(Hang, Way)).GetSafeNormal();
	const double Along = (UpperLength * UpperLength + Distance * Distance - ForeLength * ForeLength) / (2.0 * Distance);
	const FVector ToElbow = Way * Along + ElbowSide * FMath::Sqrt(FMath::Max(0.0, UpperLength * UpperLength - Along * Along));

	auto Aim = [](const FQuat& Now, const FVector& Rest, const FVector& Wanted)
	{
		return FQuat::FindBetweenNormals(Now.RotateVector(Rest).GetSafeNormal(), Wanted.GetSafeNormal()) * Now;
	};
	BoneRotation[Upper] = FQuat::Slerp(BoneRotation[Upper], Aim(BoneRotation[Upper], UpperRest, ToElbow), Strength);
	BonePosition[Fore] = BonePosition[Upper] + BoneRotation[Upper].RotateVector(UpperRest);

	// The forearm turns with the hand as far as it can, the wrist does the rest
	const FQuat Pointing = Aim(BoneRotation[Fore], ForeRest, Way * Distance - ToElbow);
	const FVector Axis = Pointing.RotateVector(ForeRest).GetSafeNormal();
	const FVector ThumbNow = (Pointing * HandAtRest(Hand)).RotateVector(FVector(0.0, 0.0, 1.0));
	const FVector ThumbWanted = HandTurn.RotateVector(FVector(0.0, 0.0, 1.0));
	const FVector FlatNow = (ThumbNow - Axis * FVector::DotProduct(ThumbNow, Axis)).GetSafeNormal();
	const FVector FlatWanted = (ThumbWanted - Axis * FVector::DotProduct(ThumbWanted, Axis)).GetSafeNormal();
	const double Twist = FMath::Atan2(FVector::DotProduct(FVector::CrossProduct(FlatNow, FlatWanted), Axis), FVector::DotProduct(FlatNow, FlatWanted));
	BoneRotation[Fore] = FQuat::Slerp(BoneRotation[Fore], FQuat(Axis, FMath::Clamp(Twist * 0.7, -1.5, 1.5)) * Pointing, Strength);

	WristPlace[Hand] = BonePosition[Fore] + BoneRotation[Fore].RotateVector(ForeRest);
	WristTurn[Hand] = FQuat::Slerp(FQuat::Identity, HandTurn * (BoneRotation[Fore] * HandAtRest(Hand)).Inverse(), Strength);
	Fist[Hand] = Strength;
}

void UHasanBodyComponent::CarryOnTheLeft(FQuat* BoneRotation, FVector* BonePosition)
{
	const int32 ForeL = static_cast<int32>(EHasanBone::ForearmL);
	const FQuat& ChestTurn = BoneRotation[static_cast<int32>(EHasanBone::Chest)];

	// The arm swings, but such a weight keeps the hand nearly level: fingers down, thumb to the front
	const FQuat HandNow = BoneRotation[ForeL] * HandAtRest(0);
	const FVector WristNow = BonePosition[ForeL] + BoneRotation[ForeL].RotateVector(WristJoints[0] - FVector(AutoData_Hasan::Joints[ForeL]));
	const FQuat Level = ChestTurn * FRotationMatrix::MakeFromXZ(FVector(0.08, 0.0, -1.0), FVector(1.0, 0.1, 0.08)).ToQuat();
	const FQuat HandTurn = FQuat::Slerp(HandNow, Level, 0.7f);
	PlaceHand(BoneRotation, BonePosition, false, WristNow + ChestTurn.RotateVector(FVector(0.0, -5.0, 2.0)), HandTurn, LeftCarry);

	// The barrel points where the thumb points, the sights look up the arm
	const FQuat Turned = HandTurn * FRotationMatrix::MakeFromXZ(FVector(0.0, 0.0, 1.0), FVector(-1.0, 0.0, 0.0)).ToQuat();
	LeftPalm = WristPlace[0] + HandTurn.RotateVector(FVector(PalmAlong, PalmDepth, 0.0));
	LeftCarryPlace = FTransform(Turned, LeftPalm - Turned.RotateVector(CarryBalance));
}

void UHasanBodyComponent::HoldGun(FQuat* BoneRotation, FVector* BonePosition)
{
	const int32 Chest = static_cast<int32>(EHasanBone::Chest);
	const int32 ForeR = static_cast<int32>(EHasanBone::ForearmR);

	// ---- 1) Hanging in the right hand while the arm swings: where the hand is, the gun is ----
	const FQuat HandNow = BoneRotation[ForeR] * HandAtRest(1);
	const FVector WristNow = BonePosition[ForeR] + BoneRotation[ForeR].RotateVector(WristJoints[1] - FVector(AutoData_Hasan::Joints[ForeR]));
	FQuat Turned = HandNow;
	FVector Place = WristNow + HandNow.RotateVector(FVector(PalmAlong, -PalmDepth, 0.0));

	// ---- 2) A long gun lies across the belly, muzzle to the lower left ----
	const FQuat& ChestTurn = BoneRotation[Chest];
	const FVector ChestPlace = BonePosition[Chest] - ChestTurn.RotateVector(FVector(AutoData_Hasan::Joints[Chest]));
	if (GunHold.bLong)
	{
		Turned = ChestTurn * FRotationMatrix::MakeFromXZ(FVector(0.62, -0.62, -0.48), FVector(0.45, 0.0, 1.0)).ToQuat();
		Place = ChestPlace + ChestTurn.RotateVector(FVector(23.0, 13.0, 113.0));
	}

	// ---- 3) Aiming: in front of the eye, turned around the shoulder ----
	if (GunRaised > 0.f)
	{
		const FVector Sway = BonePosition[Chest] - FVector(AutoData_Hasan::Joints[Chest]);
		const FVector Pivot = FVector(0.0, 8.0, 145.0) + Sway;
		FVector Way = GetComponentTransform().InverseTransformPosition(GunAimAt) - Pivot;
		if (Way.Size() < 250.0)
		{
			Way = Way.GetSafeNormal() * 250.0; // too close to look along the barrel
		}
		// A long gun rests on the front of his shoulder. One hand: as far out as the arm reaches, level and a bit to the right, or the sleeve hides the gun from the player
		const FVector Grip = GunHold.bLong ? FVector(GunHold.Stock + 9.0, 4.0, 0.0) : GunHold.bOneHand ? FVector(75.0, 14.0, -5.0) : FVector(44.0, -3.0, 5.0);
		// First around the shoulder, then exactly from the gun to the target
		const FQuat Look = FRotationMatrix::MakeFromXZ(Way, FVector(0.0, 0.0, 1.0)).ToQuat();
		const FVector AimPlace = Pivot + Look.RotateVector(GunHold.bShoulder ? FVector(27.0, 13.0, -3.0) : Grip);
		const FQuat Straight = FRotationMatrix::MakeFromXZ(Pivot + Way - AimPlace, FVector(0.0, 0.0, 1.0)).ToQuat();
		const FQuat AimTurn = GunHold.bOneHand ? Straight * Tip(-18.f) : Straight; // top of the gun to the left
		const float Up = SmoothRamp(GunRaised);
		if (BlindAlpha > 0.f && !GunHold.bThrown)
		{
			// Only the arms: the eyes stay behind the wall
			const FVector There = GetComponentTransform().InverseTransformPosition(BlindPlace);
			const FQuat Along = FRotationMatrix::MakeFromXZ(GetComponentTransform().InverseTransformPosition(GunAimAt) - There, FVector(0.0, 0.0, 1.0)).ToQuat();
			const float Part = SmoothRamp(BlindAlpha);
			Place = FMath::Lerp(Place, FMath::Lerp(AimPlace, There, static_cast<double>(Part)), static_cast<double>(Up));
			Turned = FQuat::Slerp(Turned, FQuat::Slerp(AimTurn, Along, Part), Up);
		}
		else if (GunHold.bThrown)
		{
			// Beside the head, far back, over the shoulder to the front, and down
			const FVector Places[] = { FVector(6.0, 27.0, 14.0), FVector(-20.0, 30.0, 12.0), FVector(44.0, 8.0, 18.0), FVector(26.0, -8.0, -28.0) };
			const FVector Fingers[] = { FVector(-0.1, 0.1, 1.0), FVector(-0.75, 0.1, 0.6), FVector(0.85, -0.05, 0.5), FVector(0.6, -0.4, -0.7) };
			const float Times[] = { 0.f, 0.3f, 0.52f, 0.95f };
			int32 Key = 0;
			while (Key < 2 && GunThrow > Times[Key + 1])
			{
				++Key;
			}
			const double Part = SmoothRamp((GunThrow - Times[Key]) / (Times[Key + 1] - Times[Key]));
			const FVector Hand = Pivot + Look.RotateVector(FMath::Lerp(Places[Key], Places[Key + 1], Part));
			const FVector Along = Look.RotateVector(FMath::Lerp(Fingers[Key], Fingers[Key + 1], Part));
			Place = FMath::Lerp(Place, Hand, static_cast<double>(Up));
			Turned = FQuat::Slerp(Turned, FRotationMatrix::MakeFromXZ(Along, Look.RotateVector(FVector(-0.25, -1.0, 0.0))).ToQuat(), Up);
		}
		else
		{
			Place = FMath::Lerp(Place, AimPlace, static_cast<double>(Up));
			Turned = FQuat::Slerp(Turned, AimTurn, Up);
		}
	}

	// ---- 4) Reloading tips the gun over, every shot throws it back, and new guns come from the belt ----
	const float Reloading = FMath::Min(1.f, GunReload);
	if (!GunHold.bLong && Reloading > 0.f)
	{
		// A small gun comes up in front of his chest, where both hands and his eyes can get to it
		const float Up = SmoothRamp(Reloading) * (1.f - SmoothRamp(GunRaised));
		Place = FMath::Lerp(Place, ChestPlace + ChestTurn.RotateVector(FVector(40.0, 8.0, 122.0)), static_cast<double>(Up));
		Turned = FQuat::Slerp(Turned, ChestTurn, Up);
	}
	Turned = Turned * Swing(GunKickUp + 14.f * Reloading) * Tip(-26.f * Reloading);
	Place += Turned.RotateVector(FVector(-GunKickBack, 0.0, 0.0));
	if (GunDraw > 0.f)
	{
		const FVector Belt = ChestPlace + ChestTurn.RotateVector(FVector(-9.0, 24.0, 98.0));
		const float Down = SmoothRamp(GunDraw);
		Place = FMath::Lerp(Place, Belt, static_cast<double>(Down));
		Turned = FQuat::Slerp(Turned, ChestTurn * Swing(-70.f), Down);
	}

	// ---- The hands follow the gun ----
	const float Right = GunHold.bLong ? 1.f : FMath::Clamp(FMath::Max(GunRaised, FMath::Max(GunDraw, Reloading)) * 6.f, 0.f, 1.f);
	const FQuat RightTurn = Turned * Swing(-10.f);
	const FVector RightWrist = Place - RightTurn.RotateVector(FVector(PalmAlong, -PalmDepth, 0.0));
	PlaceHand(BoneRotation, BonePosition, true, RightWrist, RightTurn, Right);
	Place += (WristPlace[1] - RightWrist) * Right; // an arm only reaches so far: the gun stays in the hand
	RightPalm = Place;
	Fist[1] = 1.f;
	if (Right <= 0.f)
	{
		WristTurn[1] = FQuat::Identity;
	}

	const float Left = GunHold.bLong ? 1.f - GunDraw : FMath::Max(Reloading, GunHold.bOneHand || GunHold.bThrown ? 0.f : SmoothRamp(GunRaised * 1.4f - 0.4f)) * (1.f - GunDraw);
	if (Left > 0.f)
	{
		// Long guns lie in the open hand, a pistol is held from the left side
		const FQuat Under = FRotationMatrix::MakeFromXZ(FVector(0.5, 0.85, 0.16), FVector(0.85, -0.5, 0.0)).ToQuat();
		const FQuat Beside = FRotationMatrix::MakeFromXZ(FVector(0.93, 0.3, -0.2), FVector(0.0, 0.0, 1.0)).ToQuat();
		FQuat LeftTurn = Turned * (GunHold.bLong ? Under : Beside);
		FVector Palm = Place + Turned.RotateVector(GunHold.Support - FVector(GunPump, 0.0, 0.0));
		if (GunReload > 0.f)
		{
			const FVector Magazine = Place + Turned.RotateVector(GunHold.Magazine);
			const FVector Pocket = ChestPlace + ChestTurn.RotateVector(FVector(10.0, -21.0, 97.0));
			const float ToBelt = SmoothRamp(GunReload - 1.f);
			Palm = FMath::Lerp(FMath::Lerp(Palm, Magazine, static_cast<double>(SmoothRamp(GunReload))), Pocket, static_cast<double>(ToBelt));
			LeftTurn = FQuat::Slerp(LeftTurn, ChestTurn * Swing(-55.f), ToBelt);
		}
		const FVector LeftWrist = Palm - LeftTurn.RotateVector(FVector(PalmAlong, PalmDepth, 0.0));
		PlaceHand(BoneRotation, BonePosition, false, LeftWrist, LeftTurn, Left);
		LeftPalm = WristPlace[0] + LeftTurn.RotateVector(FVector(PalmAlong, PalmDepth, 0.0));
	}

	Gun->SetRelativeLocationAndRotation(Place, Turned);
}

void UHasanBodyComponent::HoldBrakes(FQuat* BoneRotation, FVector* BonePosition)
{
	const float Part = SmoothRamp(ChutePose.Amount * ChutePose.Hangs);
	const int32 Chest = static_cast<int32>(EHasanBone::Chest);
	const FQuat Upright = FRotator(ChutePose.Swing.X, 0.0, ChutePose.Swing.Y).Quaternion();
	for (int32 Hand = 0; Hand < 2; ++Hand)
	{
		// The one on the side of the curve is pulled further
		const double Way = Hand == 1 ? 1.0 : -1.0;
		const double Pull = FMath::Clamp(0.16 + FMath::Max(0.0, Way * ChutePose.Turn) * 0.55 + ChutePose.Flare * 0.95, 0.0, 1.0);
		const FVector Grip = BonePosition[Chest] + Upright.RotateVector(FVector(15.0 + 5.0 * Pull, Way * (27.0 + 5.0 * Pull), 76.0 - 78.0 * Pull));
		const FQuat Turned = Upright * FRotationMatrix::MakeFromXZ(FVector(0.35 + 0.8 * Pull, 0.0, 1.0 - 1.1 * Pull), FVector(0.0, -Way, 0.0)).ToQuat();
		PlaceHand(BoneRotation, BonePosition, Hand == 1, Grip - Turned.RotateVector(FVector(PalmAlong, -Way * PalmDepth, 0.0)), Turned, Part);
		Fist[Hand] = 0.9f * Part;
	}
}

void UHasanBodyComponent::HoldVelo(FQuat* BoneRotation, FVector* BonePosition, bool bHands)
{
	const float Amount = SmoothRamp(RidePose.Amount);
	const FTransform& Place = RidePose.Place;
	const FQuat Turned = Place.GetRotation();
	if (bHands)
	{
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			// The palm on the grip, the fingers around it, the thumbs towards each other
			const double Way = Hand == 1 ? 1.0 : -1.0;
			const FQuat Grips = Turned * FRotationMatrix::MakeFromXZ(FVector(0.9, 0.0, -0.36), FVector(0.0, -Way, 0.0)).ToQuat();
			const FVector Grip = Place.TransformPosition(RidePose.Grips[Hand]);
			PlaceHand(BoneRotation, BonePosition, Hand == 1, Grip - Grips.RotateVector(FVector(PalmAlong, -Way * (PalmDepth + 0.6), 0.0)), Grips, Amount);
			Fist[Hand] = 0.85f * Amount;
		}
		return;
	}
	// ---- All of him leans and climbs with it ----
	const FQuat Part = FQuat::Slerp(FQuat::Identity, Turned, Amount);
	const FVector Shift = Place.GetLocation() * Amount;
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		BoneRotation[Bone] = Part * BoneRotation[Bone];
		BonePosition[Bone] = Part.RotateVector(BonePosition[Bone]) + Shift;
	}
	for (int32 Leg = 0; Leg < 2; ++Leg)
	{
		const int32 Thigh = static_cast<int32>(Leg == 0 ? EHasanBone::ThighL : EHasanBone::ThighR);
		const float Side = Leg == 0 ? -1.f : 1.f;
		// The toes point down where the foot comes up again
		const float Behind = -FMath::Sin(RidePose.Crank + (Leg == 0 ? 0.f : UE_PI));
		FQuat Foot = Turned * (RidePose.bStands ? Turn(Side * (Leg == 0 ? 8.f : 30.f)) : Turn(Side * 4.f) * Swing(-9.f - 13.f * Behind));
		FVector Ball = Place.TransformPosition(RidePose.Feet[Leg]);
		if (Leg == 0 && RidePose.Stands > 0.f)
		{
			// On his toes, the leg is not that long
			Ball = FMath::Lerp(Ball, Place.GetLocation() + FVector(2.0, -27.0, 0.6), static_cast<double>(RidePose.Stands));
			Foot = FQuat::Slerp(Foot, Turn(-12.f) * Swing(-36.f), RidePose.Stands);
		}
		const FVector Ankle = Ball - Foot.RotateVector(SoleBall);
		PlaceAnkle(BoneRotation, BonePosition, Thigh, FMath::Lerp(BonePosition[Thigh + 2], Ankle, static_cast<double>(Amount)), Turned.RotateVector(FVector(24.0, Side * 3.0, 6.0)));
		BoneRotation[Thigh + 2] = FQuat::Slerp(BoneRotation[Thigh + 2], Foot, Amount);
	}
}

void UHasanBodyComponent::ApplyPose(const FHasanPose& Pose, float GroundAlpha, const FVector& Offset, float OnRoad)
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
	// Walking and running know how high the hips are (both feet may be in the air). Never below the floor, though
	const double OwnDrop = FMath::Max(-static_cast<double>(Pose.HipDrop), -LowestSole);
	FVector Drop = Offset + FVector(0.0, 0.0, FMath::Lerp(-LowestSole, OwnDrop, static_cast<double>(Pose.HipDropWeight)) * GroundAlpha);
	if (OnRoad > 0.f)
	{
		// Rolling or lying: the shoulders, the back or the knees touch the road, whatever is lowest. A few hundred points are enough to know
		double Lowest = LowestSole;
		const TArray<FVector>& Skinned = RestSections[0].Positions;
		for (int32 Index = 0; Index < Skinned.Num(); Index += 16)
		{
			const uint8* Skin = Model.Skin + Index * 3;
			const int32 Bone = Skin[2] > 127 ? Skin[1] : Skin[0];
			Lowest = FMath::Min(Lowest, BonePosition[Bone].Z + BoneRotation[Bone].RotateVector(Skinned[Index] - FVector(AutoData_Hasan::Joints[Bone])).Z);
		}
		const int32 Chest = static_cast<int32>(EHasanBone::Chest);
		const FVector Behind = BoneRotation[Chest].RotateVector(FVector(-1.0, 0.0, 0.0));
		Lowest -= BackLoad * FMath::Clamp(-Behind.Z * 1.6, 0.0, 1.0);
		Drop.Z = FMath::Max(FMath::Lerp(Drop.Z, -Lowest, static_cast<double>(OnRoad)), -Lowest);
	}

	// The shoe has no toe joint: when he pushes off, the foot gives way instead of digging its tip into the floor
	if (GroundAlpha > 0.f)
	{
		for (const EHasanBone Foot : { EHasanBone::FootL, EHasanBone::FootR })
		{
			const int32 Bone = static_cast<int32>(Foot);
			for (int32 Try = 0; Try < 3; ++Try)
			{
				const double Dip = -(BonePosition[Bone].Z + Drop.Z + BoneRotation[Bone].RotateVector(SoleTip).Z);
				if (Dip > 0.0)
				{
					BoneRotation[Bone] = BoneRotation[Bone] * Swing(FMath::Min(60.f * static_cast<float>(Dip) / 17.f, 45.f) * GroundAlpha);
				}
			}
		}
	}
	Drop.Z -= FloorGap * (1.f - RidePose.Amount);
	for (FVector& Position : BonePosition)
	{
		Position += Drop;
	}
	if (Seated > 0.f && Car.IsValid())
	{
		StepOverSill(BoneRotation, BonePosition);
	}
	if (Reach > 0.f && HandThing.IsValid())
	{
		ReachForTarget(BoneRotation, BonePosition);
	}
	if (Balance.Amount > 0.f)
	{
		PlantFeet(BoneRotation, BonePosition);
	}
	if (RidePose.Amount > 0.f)
	{
		HoldVelo(BoneRotation, BonePosition, false);
	}
	if (RecoverTime < RecoverLength)
	{
		const float Part = SmoothRamp(RecoverTime / (0.55f * RecoverLength));
		for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
		{
			BoneRotation[Bone] = FQuat::Slerp(LyingRotation[Bone], BoneRotation[Bone], Part);
			BonePosition[Bone] = FMath::Lerp(LyingPosition[Bone], BonePosition[Bone], static_cast<double>(Part));
		}
	}
	Fist[0] = Fist[1] = Acting->GetFists();
	WristTurn[0] = WristTurn[1] = FQuat::Identity;
	for (int32 Foot = 0; Foot < 2; ++Foot)
	{
		const int32 Bone = static_cast<int32>(Foot == 0 ? EHasanBone::FootL : EHasanBone::FootR);
		FootPlace[Foot] = BonePosition[Bone] + BoneRotation[Bone].RotateVector(SoleHeel * 0.5 + SoleBall * 0.5);
	}
	if (Gun.IsValid())
	{
		HoldGun(BoneRotation, BonePosition);
	}
	else
	{
		// Where something small in his hand would be
		const int32 ForeR = static_cast<int32>(EHasanBone::ForearmR);
		const FVector WristNow = BonePosition[ForeR] + BoneRotation[ForeR].RotateVector(WristJoints[1] - FVector(AutoData_Hasan::Joints[ForeR]));
		RightPalm = WristNow + (BoneRotation[ForeR] * HandAtRest(1)).RotateVector(FVector(PalmAlong, -PalmDepth - 1.5, 0.0));
	}
	if (Acting->GetAct() == EPersonAct::BenchPress)
	{
		// Both fists around the same bar, as high as the arms have it, the palms towards his feet
		FVector Wrists[2];
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			const int32 Fore = static_cast<int32>(Hand == 0 ? EHasanBone::ForearmL : EHasanBone::ForearmR);
			Wrists[Hand] = BonePosition[Fore] + BoneRotation[Fore].RotateVector(WristJoints[Hand] - FVector(AutoData_Hasan::Joints[Fore]));
		}
		const FVector Middle = 0.5 * (Wrists[0] + Wrists[1]) + FVector(0.0, 0.0, PalmAlong);
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			const double Way = Hand == 1 ? 1.0 : -1.0;
			const FQuat Turned = FRotationMatrix::MakeFromXZ(FVector(-0.25, 0.0, 1.0), FVector(0.0, -Way, 0.0)).ToQuat();
			const FVector Grip = Middle + FVector(0.0, 37.0 * Way, 0.0);
			PlaceHand(BoneRotation, BonePosition, Hand == 1, Grip - Turned.RotateVector(FVector(PalmAlong, -Way * (PalmDepth + 1.0), 0.0)), Turned, 1.f);
			(Hand == 1 ? RightPalm : LeftPalm) = Grip;
		}
	}
	if (RidePose.Amount > 0.f)
	{
		HoldVelo(BoneRotation, BonePosition, true);
	}
	if (ChutePose.Amount * ChutePose.Hangs > 0.02f)
	{
		HoldBrakes(BoneRotation, BonePosition);
	}
	if (LeftCarry > 0.f)
	{
		CarryOnTheLeft(BoneRotation, BonePosition);
	}
	if (Load > 0.01f)
	{
		// The right hand on the legs that hang down in front of him
		const FQuat& ChestTurn = BoneRotation[static_cast<int32>(EHasanBone::Chest)];
		const FVector Place = BonePosition[static_cast<int32>(EHasanBone::UpperArmR)] + ChestTurn.RotateVector(FVector(33.0, -4.0, -17.0));
		const FQuat Turned = ChestTurn * FRotationMatrix::MakeFromXZ(FVector(0.35, -0.9, 0.1), FVector(0.0, 0.1, 1.0)).ToQuat();
		PlaceHand(BoneRotation, BonePosition, true, Place, Turned, Load);
		Fist[1] = 0.4f * Load;
	}
	if (Reading > 0.01f)
	{
		// Palm up, fingers to the left around the back of it, and the thumb free on top
		const FQuat& ChestTurn = BoneRotation[static_cast<int32>(EHasanBone::Chest)];
		const FQuat Page = ChestTurn * FRotationMatrix::MakeFromZX(FVector(-0.72, 0.08, 0.7), FVector(0.7, 0.0, 0.72)).ToQuat();
		const FQuat Turned = Page * FRotationMatrix::MakeFromXZ(FVector(0.5, -0.86, 0.0), FVector(0.86, 0.5, 0.0)).ToQuat();
		const FVector Wrist = BonePosition[static_cast<int32>(EHasanBone::UpperArmR)] + ChestTurn.RotateVector(FVector(28.0, -4.0, -25.0));
		const float Part = SmoothRamp(Reading);
		PlaceHand(BoneRotation, BonePosition, true, Wrist, Turned, Part);
		Fist[1] = 0.3f * Part;
		ReadPlace = FTransform(Page, WristPlace[1] + Turned.RotateVector(FVector(PalmAlong + 1.5, -PalmDepth - 0.4, 0.0)));
	}
	for (int32 Hand = 0; Hand < 2 && WantedClimb > 0.f; ++Hand)
	{
		if (ClimbPose.Hands[Hand] > 0.01f)
		{
			// Fingers over the edge, palm down
			const bool bRight = Hand == 1;
			const FQuat Turned = FRotationMatrix::MakeFromXZ(FVector(0.97, 0.0, -0.24), FVector(0.0, bRight ? -1.0 : 1.0, 0.0)).ToQuat();
			const FVector Palm = GetComponentTransform().InverseTransformPosition(ClimbPose.Places[Hand]);
			PlaceHand(BoneRotation, BonePosition, bRight, Palm - Turned.RotateVector(FVector(PalmAlong, 0.0, 0.0)), Turned, ClimbPose.Hands[Hand]);
			Fist[Hand] = 0.35f * ClimbPose.Hands[Hand];
		}
	}
	if (Balance.HoldPart > 0.01f && Balance.HoldHand >= 0)
	{
		// The flat hand against the wall, or on the roof of a car
		const bool bRight = Balance.HoldHand == 1;
		const FVector Palm = GetComponentTransform().InverseTransformPosition(Balance.HoldPlace);
		const FVector Way = FVector(Palm.X, Palm.Y, 0.0).GetSafeNormal();
		const FQuat Turned = FRotationMatrix::MakeFromXZ(FVector(0.0, 0.0, 1.0) + Way * 0.45, FVector::CrossProduct(Way, FVector(0.0, 0.0, 1.0)) * (bRight ? 1.0 : -1.0)).ToQuat();
		PlaceHand(BoneRotation, BonePosition, bRight, Palm - Way * 4.0 - Turned.RotateVector(FVector(PalmAlong, 0.0, 0.0)), Turned, Balance.HoldPart);
		Fist[bRight ? 1 : 0] = 0.12f * Balance.HoldPart;
	}
	BendSkin(BoneRotation, BonePosition);
}

void UHasanBodyComponent::BendSkin(const FQuat* BoneRotation, const FVector* BonePosition)
{
	const FAutoModel& Model = AutoData_Hasan::Model;
	if (RestSections.Num() != Model.NumSections)
	{
		return; // not built yet
	}
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		LastRotation[Bone] = BoneRotation[Bone];
		LastPosition[Bone] = BonePosition[Bone];
	}
	const int32 ChestBone = static_cast<int32>(EHasanBone::Chest);
	const int32 HeadBone = static_cast<int32>(EHasanBone::Head);
	const FTransform HeadMove(BoneRotation[HeadBone], BonePosition[HeadBone] - BoneRotation[HeadBone].RotateVector(FVector(AutoData_Hasan::Joints[HeadBone])));
	Hat->SetRelativeTransform(HeadMove);
	Glasses->SetRelativeTransform(HeadMove);
	ChestMove = FTransform(BoneRotation[ChestBone], BonePosition[ChestBone] - BoneRotation[ChestBone].RotateVector(FVector(AutoData_Hasan::Joints[ChestBone])));

	// ---- Arms: a hand that turns takes the sleeve along little by little, not all of it in the elbow ----
	struct FTwistedBone
	{
		FQuat Start;
		FVector Axis;
		double Length = 0.0;
	};
	FTwistedBone Twisted[FHasanPose::NumBones];
	for (int32 Hand = 0; Hand < 2; ++Hand)
	{
		const int32 Fore = ForearmOf(Hand);
		const int32 Upper = Fore - 1;
		const FVector Joints[] = { FVector(AutoData_Hasan::Joints[Upper]), FVector(AutoData_Hasan::Joints[Fore]), WristJoints[Hand] };
		for (int32 Part = 0; Part < 2; ++Part)
		{
			const int32 Bone = Upper + Part;
			const int32 Before = Part == 0 ? static_cast<int32>(EHasanBone::Chest) : Upper;
			FTwistedBone& Twist = Twisted[Bone];
			Twist.Length = (Joints[Part + 1] - Joints[Part]).Size();
			Twist.Axis = (Joints[Part + 1] - Joints[Part]) / Twist.Length;
			// As if the joint had only bent, without any turning around the bone
			Twist.Start = FQuat::FindBetweenNormals(BoneRotation[Before].RotateVector(Twist.Axis), BoneRotation[Bone].RotateVector(Twist.Axis)) * BoneRotation[Before];
		}
	}
	auto TurnAt = [BoneRotation, &Twisted](int32 Bone, const FVector& Place)
	{
		const FTwistedBone& Twist = Twisted[Bone];
		if (Twist.Length <= 0.0)
		{
			return BoneRotation[Bone];
		}
		const double Along = FVector::DotProduct(Place - FVector(AutoData_Hasan::Joints[Bone]), Twist.Axis) / Twist.Length;
		return FQuat::Slerp(Twist.Start, BoneRotation[Bone], FMath::Clamp(Along, 0.0, 1.0));
	};

	// ---- Skin: every vertex follows up to two bones ----
	const TArray<FVector2D> NoUVs;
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

			// Both bones meet in the joint of the second one: turning around it keeps elbows, knees and shoulders full,
			// a straight mix of two places would squash them flat
			const int32 Pivot = WeightB > 0.0 ? BoneB : BoneA;
			const FVector Arm = Rest.Positions[Index] + Rest.Outwards[Index] * Padding - FVector(AutoData_Hasan::Joints[Pivot]);
			FQuat Turn = TurnAt(BoneA, Rest.Positions[Index]);
			if (WeightB > 0.0)
			{
				Turn = FQuat::Slerp(Turn, TurnAt(BoneB, Rest.Positions[Index]), WeightB);
			}
			const FVector Position = BonePosition[Pivot] + Turn.RotateVector(Arm);
			const FVector Normal = Turn.RotateVector(Rest.Normals[Index]);
			BentPositions[Index] = Position;
			BentNormals[Index] = Normal;
		}

		// Hands that hold something: closed fingers, and the wrist bends
		for (int32 Point = 0; SectionIndex == 0 && Point < HandPoints.Num(); ++Point)
		{
			const FHandPoint& Hand = HandPoints[Point];
			if (Fist[Hand.Hand] <= 0.f)
			{
				continue;
			}
			const int32 Bone = static_cast<int32>(Hand.Hand == 0 ? EHasanBone::ForearmL : EHasanBone::ForearmR);
			const FVector Closed = FMath::Lerp(Rest.Positions[Hand.Vertex], Hand.Position, static_cast<double>(Fist[Hand.Hand]));
			const FVector ClosedNormal = FMath::Lerp(Rest.Normals[Hand.Vertex], Hand.Normal, static_cast<double>(Fist[Hand.Hand]));
			const FVector Place = BonePosition[Bone] + BoneRotation[Bone].RotateVector(Closed - FVector(AutoData_Hasan::Joints[Bone]));
			const FQuat Wrist = FQuat::Slerp(FQuat::Identity, WristTurn[Hand.Hand], Hand.Weight);
			BentPositions[Hand.Vertex] = WristPlace[Hand.Hand] + Wrist.RotateVector(Place - WristPlace[Hand.Hand]);
			BentNormals[Hand.Vertex] = Wrist.RotateVector(BoneRotation[Bone].RotateVector(ClosedNormal)).GetSafeNormal();
		}

		UpdateMeshSection(SectionIndex, BentPositions, BentNormals, NoUVs, SectionIndex == 0 ? BloodColors : TArray<FColor>(), NoTangents);
	}
}

// ---------------------------------------------------------------------------------------------
// Falling and getting up
// ---------------------------------------------------------------------------------------------

void UHasanBodyComponent::FindLimpBones(FQuat* OutRotation, FVector* OutPosition) const
{
	Ragdoll->GetBones(OutRotation, OutPosition);
	const FTransform& Place = GetComponentTransform();
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		OutRotation[Bone] = Place.GetRotation().Inverse() * OutRotation[Bone];
		OutPosition[Bone] = Place.InverseTransformPosition(OutPosition[Bone]);
	}
}

void UHasanBodyComponent::Collapse(const FVector& Velocity)
{
	if (bLimp)
	{
		Ragdoll->PushAll(Velocity);
		return;
	}
	bLimp = true;
	bTumbling = false;
	TumbleAlpha = TumbleAngle = 0.f;
	RollAmount = 0.f;
	RecoverLength = 0.f;
	Balance = FBalancePose();
	const FTransform& Place = GetComponentTransform();
	FQuat WorldRotation[FHasanPose::NumBones];
	FVector WorldPosition[FHasanPose::NumBones];
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		WorldRotation[Bone] = Place.GetRotation() * LastRotation[Bone];
		WorldPosition[Bone] = Place.TransformPosition(LastPosition[Bone]);
	}
	Ragdoll->Start(HasanAsPerson(), 1.f, WorldRotation, WorldPosition, Velocity);
}

void UHasanBodyComponent::Recover(float Seconds)
{
	if (!bLimp)
	{
		return;
	}
	bLimp = false;
	FindLimpBones(LyingRotation, LyingPosition);
	RecoverTime = 0.f;
	RecoverLength = Seconds;
	MoveAlpha = RunAlpha = AirAlpha = LandAlpha = 0.f;
	LeanAngle = LeanSpeed = TipAngle = TipSpeed = 0.f;
	bWasInAir = false;
}

// ---------------------------------------------------------------------------------------------
// Blood on his clothes
// ---------------------------------------------------------------------------------------------

int32 UHasanBodyComponent::FindVertex(const FVector& Place) const
{
	const FVector Local = GetComponentTransform().InverseTransformPosition(Place);
	int32 Best = -1;
	double Nearest = UE_BIG_NUMBER;
	for (int32 Index = 0; Index < BentPositions.Num(); ++Index)
	{
		const double Far = (BentPositions[Index] - Local).SizeSquared();
		if (Far < Nearest)
		{
			Nearest = Far;
			Best = Index;
		}
	}
	return Best;
}

void UHasanBodyComponent::AddWound(const FVector& Place, float Size)
{
	const EBloodAmount Blood = UAutoPlayerSettings::Get()->GetBlood();
	if (Blood == EBloodAmount::None)
	{
		return;
	}
	Size *= Blood == EBloodAmount::Less ? 0.6f : 1.f;
	const int32 Vertex = FindVertex(Place);
	if (Vertex >= 0 && RestSections.Num() > 0)
	{
		Wounds.Add(RestSections[0].Positions[Vertex], Size, /*bStain*/ false);
		bPaintNeeded = true;
		PaintPause = 0.f;
	}
}

void UHasanBodyComponent::AddStain(const FVector& Place, float Size)
{
	if (UAutoPlayerSettings::Get()->GetBlood() != EBloodAmount::All)
	{
		return;
	}
	const int32 Vertex = FindVertex(Place);
	if (Vertex >= 0 && RestSections.Num() > 0)
	{
		Wounds.Add(RestSections[0].Positions[Vertex], Size, /*bStain*/ true);
		bPaintNeeded = true;
	}
}

void UHasanBodyComponent::Wash()
{
	Wounds.Clear();
	bPaintNeeded = true;
	PaintPause = 0.f;
}

void UHasanBodyComponent::SetWet(float Amount, float Line)
{
	// Painted again only when one would see it
	if (FMath::Abs(Amount - Wet) > 0.03f || (Amount <= 0.f && Wet > 0.f) || FMath::Abs(Line - WetLine) > 4.f)
	{
		Wet = Amount;
		WetLine = Line;
		bPaintNeeded = true;
	}
}

FVector UHasanBodyComponent::FindDripPlace(float Below) const
{
	if (RestSections.Num() == 0 || RestSections[0].Positions.Num() == 0)
	{
		return GetComponentLocation();
	}
	const FAutoModel& Model = AutoData_Hasan::Model;
	const uint8* Skin = Model.Skin + Model.Sections[0].FirstVertex * 3;
	const TArray<FVector>& Drawn = RestSections[0].Positions;
	int32 Best = 0;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		Best = FMath::RandRange(0, Drawn.Num() - 1);
		if (Drawn[Best].Z < Below)
		{
			break;
		}
	}
	const int32 Bone = Skin[Best * 3];
	return GetComponentTransform().TransformPosition(LastPosition[Bone] + LastRotation[Bone].RotateVector(Drawn[Best] - FVector(AutoData_Hasan::Joints[Bone])));
}

void UHasanBodyComponent::PaintBlood()
{
	const TArray<FVector>& Drawn = RestSections[0].Positions;
	const uint8* Skin = AutoData_Hasan::Model.Skin + AutoData_Hasan::Model.Sections[0].FirstVertex * 3;
	BloodColors.SetNum(Drawn.Num());
	for (int32 Index = 0; Index < Drawn.Num(); ++Index)
	{
		const float Blood = Wounds.IsEmpty() ? 0.f : Wounds.GetBlood(Drawn[Index], Index);
		float Dark = 0.f;
		if (Wet > 0.f)
		{
			// Cloth gets dark, skin and hair only shine a little
			const int32 Bone = Skin[Index * 3 + 2] > 127 ? Skin[Index * 3 + 1] : Skin[Index * 3];
			const bool bHand = (Bone == ForearmOf(0) || Bone == ForearmOf(1)) && Drawn[Index].Z < WristJoints[0].Z;
			const float Cloth = Bone == static_cast<int32>(EHasanBone::Head) || bHand ? 0.22f : 1.f;
			Dark = FMath::Min(1.f, 1.5f * Wet) * Cloth * SmoothRamp((WetLine - static_cast<float>(Drawn[Index].Z)) / 9.f + 0.5f);
		}
		BloodColors[Index] = FColor(static_cast<uint8>(255.f * (1.f - Blood)), 255, 255, static_cast<uint8>(255.f * (1.f - Dark)));
	}
}

FVector UHasanBodyComponent::GetFootPlace(bool bLeft) const
{
	return GetComponentTransform().TransformPosition(FootPlace[bLeft ? 0 : 1]);
}

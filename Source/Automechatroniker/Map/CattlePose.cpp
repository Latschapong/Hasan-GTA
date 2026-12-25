// Grand Theft Automechatroniker

#include "CattlePose.h"

int32 CattlePose::ParentOf(int32 Bone)
{
	static constexpr int32 Parents[FCattlePose::NumBones] = { -1, 0, 1, 0, 0, 4, 0, 6, 0, 8, 0, 10 };
	return Parents[Bone];
}

float CattlePose::StepLength(float Run)
{
	return FMath::Lerp(84.f, 215.f, Run);
}

FCattlePose CattlePose::Make(const FCattleActing& Acting)
{
	FCattlePose Pose;
	const auto At = [](ECattleBone Bone) { return static_cast<int32>(Bone); };
	const auto Wave = [](float Turns) { return static_cast<float>(FMath::Sin(Turns * UE_TWO_PI)); };
	const float Alive = 1.f - Acting.Dead;
	const float Stands = (1.f - Acting.Lie) * Alive;
	const float Moves = Acting.Walk * Stands;

	// ---- Legs: on the ground they go back evenly, then they swing forward with a bent knee ----
	constexpr ECattleBone Legs[4] = { ECattleBone::BackL, ECattleBone::FrontL, ECattleBone::BackR, ECattleBone::FrontR };
	constexpr float WalkPhase[4] = { 0.f, 0.25f, 0.5f, 0.75f };
	constexpr float RunPhase[4] = { 0.f, 0.5f, 0.12f, 0.62f };
	const float OnGround = FMath::Lerp(0.64f, 0.4f, Acting.Run);
	const float Reach = FMath::Lerp(17.f, 30.f, Acting.Run);
	for (int32 Leg = 0; Leg < 4; ++Leg)
	{
		const bool bFront = Leg % 2 == 1;
		const bool bLeft = Leg < 2;
		const float Turn = Acting.Steps + FMath::Lerp(WalkPhase[Leg], RunPhase[Leg], Acting.Run);
		const float Phase = Turn - static_cast<float>(FMath::FloorToInt32(Turn));
		const float Swing = FMath::Max(0.f, (Phase - OnGround) / (1.f - OnGround));
		const float Along = Phase < OnGround ? 1.f - 2.f * Phase / OnGround : -static_cast<float>(FMath::Cos(Swing * UE_PI));
		const float Bent = Wave(Swing * 0.5f) * FMath::Lerp(38.f, 70.f, Acting.Run);
		float Upper = (Reach * Along + (bFront ? 0.45f : 0.3f) * Bent) * Moves;
		float Lower = Bent * (bFront ? -1.f : -0.75f) * Moves;

		// Lies: the front legs folded under the chest, the back ones under the belly
		Upper += Acting.Lie * (bFront ? 62.f : 58.f);
		Lower += Acting.Lie * (bFront ? -146.f : 28.f);
		// Dead: stiff, not all of them the same
		Upper += Acting.Dead * (bFront ? (bLeft ? 16.f : 4.f) : (bLeft ? -12.f : -3.f));
		Lower += Acting.Dead * (bFront ? -9.f : 6.f);
		Pose.Pitch[At(Legs[Leg])] = Upper;
		Pose.Pitch[At(Legs[Leg]) + 1] = Lower;
		Pose.Roll[At(Legs[Leg])] = Acting.Lie * (bLeft ? 1.f : -1.f) * (bFront ? 4.f : 16.f);
	}
	Pose.Down = Acting.Lie * 58.f;

	// ---- Body ----
	Pose.Pitch[At(ECattleBone::Body)] = Moves * (Acting.Run * 5.f * Wave(Acting.Steps + 0.1f) + 0.5f * Wave(Acting.Steps * 2.f));
	Pose.Roll[At(ECattleBone::Body)] = Moves * (1.f - Acting.Run) * 1.2f * Wave(Acting.Steps);
	Pose.Down += Moves * FMath::Lerp(1.6f, 6.f, Acting.Run) * (0.5f + 0.5f * Wave(Acting.Steps * FMath::Lerp(2.f, 1.f, Acting.Run)));

	// ---- Neck and head: down into the grass, tearing it off, or up and chewing ----
	const float Down = Acting.Graze * Stands;
	const float Tear = Down * Wave(Acting.Time * 0.8f) * (0.6f + 0.4f * Wave(Acting.Time * 0.13f));
	Pose.Pitch[At(ECattleBone::Neck)] = -68.f * Down + 2.5f * Tear - Moves * (1.f - Down) * (6.f - 3.f * Wave(Acting.Steps * 2.f)) - 14.f * Acting.Dead + 1.2f * Alive * Wave(Acting.Time * 0.21f);
	Pose.Pitch[At(ECattleBone::Head)] = 10.f * Down + 4.f * Tear + Moves * 4.f + 10.f * Acting.Dead + Alive * (1.f - Down) * 1.1f * Wave(Acting.Time * 1.1f);
	Pose.Yaw[At(ECattleBone::Neck)] = Alive * (0.55f * Acting.LookYaw + Down * 14.f * Wave(Acting.Time * 0.07f));
	Pose.Yaw[At(ECattleBone::Head)] = Alive * 0.45f * Acting.LookYaw;
	Pose.Roll[At(ECattleBone::Head)] = Alive * (1.f - Down) * 2.f * Wave(Acting.Time * 1.1f + 0.25f);

	Pose.Stretch = 10.f * Down;

	// ---- Tail: hangs, and now and then it hits after a fly ----
	const float Flick = FMath::Max(0.f, Wave(Acting.Time * 0.09f) - 0.35f) * Alive;
	Pose.Yaw[At(ECattleBone::Tail)] = 48.f * Flick * Wave(Acting.Time * 1.3f) + Moves * 5.f * Wave(Acting.Steps);
	Pose.Pitch[At(ECattleBone::Tail)] = -9.f * Flick - 38.f * Acting.Run * Moves;
	return Pose;
}

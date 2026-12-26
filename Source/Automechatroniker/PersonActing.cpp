// Grand Theft Automechatroniker

#include "PersonActing.h"
#include "PoseMath.h"

using namespace PoseMath;

namespace
{
	/** One blow or dodge: draw back until WindAt, there at HitAt, stays until HoldTo, back to normal at 1. */
	struct FMoveKeys
	{
		FHasanPose Wind;
		FHasanPose Hit;
		float WindAt = 0.25f;
		float HitAt = 0.42f;
		float HoldTo = 0.55f;
		/** The legs take part (a kick), or go on walking */
		float Legs = 0.f;
	};

	constexpr float FightTurn = 24.f;

	/** Left foot in front, knees soft, weight in the middle */
	void StandToFight(FHasanPose& Pose, float Weight = 0.f)
	{
		Pose[EHasanBone::Pelvis] = Turn(FightTurn) * Lean(4.f + 5.f * Weight);
		Pose[EHasanBone::ThighL] = Turn(-FightTurn) * Spread(4.f, -1.f) * Swing(25.f + 6.f * Weight);
		Pose[EHasanBone::ShinL] = Swing(-27.f - 10.f * Weight);
		Pose[EHasanBone::FootL] = Swing(-2.f);
		Pose[EHasanBone::ThighR] = Turn(14.f) * Spread(10.f, 1.f) * Swing(-9.f + 5.f * Weight);
		Pose[EHasanBone::ShinR] = Swing(-20.f - 6.f * Weight);
		Pose[EHasanBone::FootR] = Swing(24.f);
	}

	FHasanPose FistsUp(float Time)
	{
		const float Bounce = FMath::Sin(Time * 5.2f);
		FHasanPose Pose;
		StandToFight(Pose, 0.35f + 0.2f * Bounce);
		Pose[EHasanBone::Chest] = Turn(-4.f + 2.f * FMath::Sin(Time * 2.6f)) * Lean(9.f + 1.5f * Bounce);
		Pose[EHasanBone::Head] = Turn(-FightTurn + 4.f) * Lean(2.f);
		Pose[EHasanBone::UpperArmL] = Turn(12.f) * Swing(48.f + 3.f * Bounce);
		Pose[EHasanBone::ForearmL] = Turn(10.f) * Swing(92.f);
		Pose[EHasanBone::UpperArmR] = Spread(8.f, 1.f) * Turn(-22.f) * Swing(34.f - 3.f * Bounce);
		Pose[EHasanBone::ForearmR] = Turn(-14.f) * Swing(118.f);
		return Pose;
	}

	FMoveKeys MakeMove(EPersonMove Move)
	{
		FMoveKeys Keys;
		FHasanPose& Wind = Keys.Wind;
		FHasanPose& Hit = Keys.Hit;
		Wind = FistsUp(0.f);
		Hit = Wind;
		switch (Move)
		{
		case EPersonMove::Jab:
			Keys.WindAt = 0.18f;
			Keys.HitAt = 0.4f;
			Keys.HoldTo = 0.5f;
			Wind[EHasanBone::Chest] = Turn(-14.f) * Lean(8.f);
			Wind[EHasanBone::UpperArmL] = Turn(8.f) * Swing(30.f);
			Hit[EHasanBone::Chest] = Turn(20.f) * Lean(13.f);
			Hit[EHasanBone::Head] = Turn(-FightTurn - 18.f) * Lean(0.f);
			Hit[EHasanBone::UpperArmL] = Turn(-28.f) * Swing(86.f);
			Hit[EHasanBone::ForearmL] = Swing(6.f);
			break;
		case EPersonMove::Cross:
			Keys.WindAt = 0.22f;
			Keys.HitAt = 0.42f;
			Wind[EHasanBone::Chest] = Turn(20.f) * Lean(8.f);
			Wind[EHasanBone::UpperArmR] = Spread(12.f, 1.f) * Swing(8.f);
			Hit[EHasanBone::Chest] = Turn(-56.f) * Lean(14.f);
			Hit[EHasanBone::Head] = Turn(30.f) * Lean(-2.f);
			Hit[EHasanBone::UpperArmR] = Turn(26.f) * Swing(88.f);
			Hit[EHasanBone::ForearmR] = Swing(5.f);
			break;
		case EPersonMove::Hook:
			Keys.WindAt = 0.36f;
			Keys.HitAt = 0.54f;
			Keys.HoldTo = 0.66f;
			Wind[EHasanBone::Chest] = Turn(44.f) * Tip(10.f) * Lean(10.f);
			Wind[EHasanBone::Head] = Turn(-60.f);
			Wind[EHasanBone::UpperArmR] = Spread(62.f, 1.f) * Turn(34.f) * Swing(20.f);
			Wind[EHasanBone::ForearmR] = Turn(-40.f) * Swing(70.f);
			Hit[EHasanBone::Chest] = Turn(-78.f) * Tip(-6.f) * Lean(16.f);
			Hit[EHasanBone::Head] = Turn(48.f) * Lean(-4.f);
			Hit[EHasanBone::UpperArmR] = Spread(16.f, 1.f) * Turn(4.f) * Swing(84.f);
			Hit[EHasanBone::ForearmR] = Turn(-52.f) * Swing(34.f);
			break;
		case EPersonMove::Elbow:
			// The forearm folded, the whole back behind it
			Keys.WindAt = 0.4f;
			Keys.HitAt = 0.56f;
			Keys.HoldTo = 0.68f;
			Wind[EHasanBone::Chest] = Turn(30.f) * Lean(2.f);
			Wind[EHasanBone::Head] = Turn(-44.f) * Lean(4.f);
			Wind[EHasanBone::UpperArmR] = Spread(40.f, 1.f) * Swing(-10.f);
			Wind[EHasanBone::ForearmR] = Turn(-30.f) * Swing(128.f);
			Hit[EHasanBone::Pelvis] = Turn(-14.f) * Lean(6.f);
			Hit[EHasanBone::Chest] = Turn(-62.f) * Lean(12.f);
			Hit[EHasanBone::Head] = Turn(70.f) * Tip(-8.f) * Lean(14.f);
			Hit[EHasanBone::UpperArmR] = Turn(-8.f) * Spread(88.f, 1.f);
			Hit[EHasanBone::ForearmR] = Turn(-78.f) * Swing(118.f);
			break;
		case EPersonMove::Kick:
			Keys.WindAt = 0.3f;
			Keys.HitAt = 0.5f;
			Keys.HoldTo = 0.6f;
			Keys.Legs = 1.f;
			Wind[EHasanBone::ThighR] = Swing(-26.f);
			Wind[EHasanBone::ShinR] = Swing(-62.f);
			Hit[EHasanBone::Pelvis] = Turn(-8.f) * Lean(-16.f);
			Hit[EHasanBone::Chest] = Lean(8.f);
			Hit[EHasanBone::ThighR] = Swing(92.f);
			Hit[EHasanBone::ShinR] = Swing(-8.f);
			Hit[EHasanBone::FootR] = Swing(-14.f);
			Hit[EHasanBone::ThighL] = Swing(14.f);
			Hit[EHasanBone::ShinL] = Swing(-16.f);
			Hit[EHasanBone::FootL] = Swing(16.f);
			break;
		case EPersonMove::BellyPush:
			Keys.WindAt = 0.34f;
			Keys.HitAt = 0.55f;
			Keys.HoldTo = 0.68f;
			Keys.Legs = 1.f;
			Wind[EHasanBone::Pelvis] = Lean(24.f);
			Wind[EHasanBone::Chest] = Lean(18.f);
			Wind[EHasanBone::Head] = Lean(-26.f);
			Hit[EHasanBone::Pelvis] = Lean(-22.f);
			Hit[EHasanBone::Chest] = Lean(-20.f);
			Hit[EHasanBone::Head] = Lean(26.f);
			for (const float Side : { -1.f, 1.f })
			{
				const EHasanBone Upper = Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR;
				const EHasanBone Fore = Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR;
				Wind[Upper] = Spread(20.f, Side) * Swing(20.f);
				Wind[Fore] = Swing(60.f);
				Hit[Upper] = Spread(46.f, Side) * Swing(-52.f);
				Hit[Fore] = Swing(26.f);
			}
			break;
		case EPersonMove::SwingSide:
			Keys.WindAt = 0.34f;
			Keys.HitAt = 0.52f;
			Keys.HoldTo = 0.64f;
			Wind[EHasanBone::Chest] = Turn(52.f) * Lean(6.f);
			Wind[EHasanBone::Head] = Turn(-64.f);
			Wind[EHasanBone::UpperArmR] = Spread(74.f, 1.f) * Turn(46.f) * Swing(20.f);
			Wind[EHasanBone::ForearmR] = Swing(62.f);
			Hit[EHasanBone::Chest] = Turn(-66.f) * Lean(14.f);
			Hit[EHasanBone::Head] = Turn(38.f);
			Hit[EHasanBone::UpperArmR] = Spread(12.f, 1.f) * Turn(10.f) * Swing(80.f);
			Hit[EHasanBone::ForearmR] = Turn(-16.f) * Swing(14.f);
			break;
		case EPersonMove::SwingDown:
			Keys.WindAt = 0.4f;
			Keys.HitAt = 0.56f;
			Keys.HoldTo = 0.68f;
			Wind[EHasanBone::Chest] = Turn(10.f) * Lean(-16.f);
			Wind[EHasanBone::Head] = Turn(-FightTurn) * Lean(12.f);
			Wind[EHasanBone::UpperArmR] = Spread(10.f, 1.f) * Swing(166.f);
			Wind[EHasanBone::ForearmR] = Swing(74.f);
			Hit[EHasanBone::Pelvis] = Turn(FightTurn) * Lean(14.f);
			Hit[EHasanBone::Chest] = Turn(-38.f) * Lean(34.f);
			Hit[EHasanBone::Head] = Turn(12.f) * Lean(-22.f);
			Hit[EHasanBone::UpperArmR] = Turn(6.f) * Swing(62.f);
			Hit[EHasanBone::ForearmR] = Swing(12.f);
			break;
		case EPersonMove::GunButt:
			Keys.WindAt = 0.3f;
			Keys.HitAt = 0.48f;
			Wind[EHasanBone::Chest] = Turn(34.f) * Lean(2.f);
			Hit[EHasanBone::Chest] = Turn(-52.f) * Lean(16.f);
			Hit[EHasanBone::Head] = Turn(24.f);
			break;
		case EPersonMove::Shove:
			Keys.WindAt = 0.3f;
			Keys.HitAt = 0.5f;
			Keys.HoldTo = 0.64f;
			for (const float Side : { -1.f, 1.f })
			{
				const EHasanBone Upper = Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR;
				const EHasanBone Fore = Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR;
				Wind[Upper] = Spread(14.f, Side) * Swing(20.f);
				Wind[Fore] = Swing(110.f);
				Hit[Upper] = Swing(80.f);
				Hit[Fore] = Swing(10.f);
			}
			Wind[EHasanBone::Chest] = Turn(-FightTurn) * Lean(-6.f);
			Hit[EHasanBone::Chest] = Turn(-FightTurn) * Lean(22.f);
			Hit[EHasanBone::Head] = Lean(-10.f);
			break;
		case EPersonMove::Takedown:
			Keys.WindAt = 0.22f;
			Keys.HitAt = 0.5f;
			Keys.HoldTo = 0.82f;
			Keys.Legs = 1.f;
			Wind[EHasanBone::Chest] = Turn(-FightTurn) * Lean(8.f);
			Hit[EHasanBone::Pelvis] = Turn(FightTurn) * Lean(14.f);
			Hit[EHasanBone::Chest] = Turn(-FightTurn) * Lean(24.f);
			Hit[EHasanBone::Head] = Lean(-6.f);
			for (const float Side : { -1.f, 1.f })
			{
				const EHasanBone Upper = Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR;
				const EHasanBone Fore = Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR;
				Wind[Upper] = Spread(22.f, Side) * Swing(88.f);
				Wind[Fore] = Turn(-Side * 44.f) * Swing(30.f);
				Hit[Upper] = Spread(6.f, Side) * Swing(62.f);
				Hit[Fore] = Turn(-Side * 62.f) * Swing(64.f);
			}
			break;
		case EPersonMove::Throw:
			Keys.WindAt = 0.38f;
			Keys.HitAt = 0.55f;
			Keys.HoldTo = 0.66f;
			Wind[EHasanBone::Chest] = Turn(34.f) * Lean(-12.f);
			Wind[EHasanBone::Head] = Turn(-44.f);
			Wind[EHasanBone::UpperArmR] = Spread(34.f, 1.f) * Swing(132.f);
			Wind[EHasanBone::ForearmR] = Swing(84.f);
			Hit[EHasanBone::Chest] = Turn(-56.f) * Lean(26.f);
			Hit[EHasanBone::Head] = Turn(30.f) * Lean(-10.f);
			Hit[EHasanBone::UpperArmR] = Swing(84.f);
			Hit[EHasanBone::ForearmR] = Swing(10.f);
			break;
		case EPersonMove::PickUp:
			Keys.WindAt = 0.3f;
			Keys.HitAt = 0.5f;
			Keys.HoldTo = 0.6f;
			Keys.Legs = 1.f;
			for (FHasanPose* Pose : { &Wind, &Hit })
			{
				const float Down = Pose == &Hit ? 1.f : 0.55f;
				(*Pose)[EHasanBone::Pelvis] = Lean(30.f * Down);
				(*Pose)[EHasanBone::Chest] = Lean(42.f * Down) * Turn(-12.f * Down);
				(*Pose)[EHasanBone::Head] = Lean(-14.f * Down);
				for (const float Side : { -1.f, 1.f })
				{
					(*Pose)[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 10.f) * Swing(86.f * Down);
					(*Pose)[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-84.f * Down);
					(*Pose)[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(28.f * Down);
				}
				(*Pose)[EHasanBone::UpperArmL] = Spread(20.f, -1.f) * Swing(50.f * Down);
				(*Pose)[EHasanBone::ForearmL] = Swing(40.f);
				(*Pose)[EHasanBone::UpperArmR] = Swing(74.f * Down);
				(*Pose)[EHasanBone::ForearmR] = Swing(6.f);
			}
			break;
		case EPersonMove::FlinchHigh:
			Keys.WindAt = 0.1f;
			Keys.HitAt = 0.2f;
			Keys.HoldTo = 0.35f;
			Wind[EHasanBone::Head] = Turn(-34.f) * Tip(-14.f) * Lean(-20.f);
			Wind[EHasanBone::Chest] = Turn(-22.f) * Lean(-12.f);
			Wind[EHasanBone::UpperArmL] = Spread(34.f, -1.f) * Swing(26.f);
			Wind[EHasanBone::ForearmL] = Swing(40.f);
			Wind[EHasanBone::UpperArmR] = Spread(26.f, 1.f) * Swing(-14.f);
			Wind[EHasanBone::ForearmR] = Swing(48.f);
			Hit = Wind;
			Hit[EHasanBone::Head] = Turn(-24.f) * Lean(4.f);
			break;
		case EPersonMove::FlinchLow:
			Keys.WindAt = 0.12f;
			Keys.HitAt = 0.24f;
			Keys.HoldTo = 0.5f;
			Wind[EHasanBone::Pelvis] = Lean(16.f);
			Wind[EHasanBone::Chest] = Lean(38.f);
			Wind[EHasanBone::Head] = Lean(-10.f);
			for (const float Side : { -1.f, 1.f })
			{
				Wind[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(-Side * 34.f) * Swing(26.f);
				Wind[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 30.f) * Swing(84.f);
			}
			Hit = Wind;
			break;
		case EPersonMove::FlinchBack:
			Keys.WindAt = 0.1f;
			Keys.HitAt = 0.2f;
			Keys.HoldTo = 0.3f;
			Wind[EHasanBone::Chest] = Lean(-26.f);
			Wind[EHasanBone::Head] = Lean(-24.f);
			for (const float Side : { -1.f, 1.f })
			{
				Wind[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(50.f, Side) * Swing(-30.f);
				Wind[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(20.f);
			}
			Hit = Wind;
			break;
		case EPersonMove::DodgeLeft:
		case EPersonMove::DodgeRight:
		{
			const float Side = Move == EPersonMove::DodgeLeft ? -1.f : 1.f;
			Keys.WindAt = 0.2f;
			Keys.HitAt = 0.4f;
			Keys.HoldTo = 0.6f;
			Keys.Legs = 1.f;
			Hit[EHasanBone::Pelvis] = Turn(FightTurn) * Tip(Side * 14.f) * Lean(12.f);
			Hit[EHasanBone::Chest] = Tip(Side * 26.f) * Lean(18.f);
			Hit[EHasanBone::Head] = Tip(Side * -12.f) * Turn(-FightTurn) * Lean(-10.f);
			for (const float Leg : { -1.f, 1.f })
			{
				const float Load = Leg == Side ? 1.f : 0.35f;
				Hit[Leg < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Tip(Side * -14.f) * Spread(12.f, Leg) * Swing(20.f + 34.f * Load);
				Hit[Leg < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-26.f - 44.f * Load);
				Hit[Leg < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(6.f + 10.f * Load);
			}
			Wind = Hit;
			break;
		}
		case EPersonMove::DodgeBack:
			Keys.WindAt = 0.2f;
			Keys.HitAt = 0.4f;
			Keys.HoldTo = 0.55f;
			Hit[EHasanBone::Pelvis] = Turn(FightTurn) * Lean(-12.f);
			Hit[EHasanBone::Chest] = Lean(-26.f);
			Hit[EHasanBone::Head] = Turn(-FightTurn) * Lean(20.f);
			Wind = Hit;
			break;
		default:
			break;
		}
		return Keys;
	}
}

void FPersonActing::SetAct(EPersonAct NewAct)
{
	if (NewAct != Act)
	{
		LastAct = Act;
		Act = NewAct;
		ActTime = 0.f;
		ActAlpha = 0.f;
	}
}

float FPersonActing::GetMouthPart(float NewActTime)
{
	const float Turnaround = FMath::Fmod(NewActTime, 2.3f) / 2.3f;
	return SmoothRamp(Turnaround / 0.24f) * (1.f - SmoothRamp((Turnaround - 0.42f) / 0.24f));
}

void FPersonActing::EatInSeat(FHasanPose& Pose, float Amount) const
{
	const FHasanPose Eats = MakeAct(EPersonAct::Eat, ActTime, 0.f, 0.f);
	for (const EHasanBone Bone : { EHasanBone::Head, EHasanBone::UpperArmR, EHasanBone::ForearmR })
	{
		Pose[Bone] = FQuat::Slerp(Pose[Bone], Eats.Rotation[static_cast<int32>(Bone)], Amount);
	}
}

void FPersonActing::Start(EPersonMove NewMove, float Length, bool bNewMirrored)
{
	Move = NewMove;
	MoveTime = 0.f;
	MoveLength = FMath::Max(0.05f, Length);
	bMirrored = bNewMirrored;
}

float FPersonActing::GetLunge() const
{
	if (Move != EPersonMove::BellyPush)
	{
		return 0.f;
	}
	const float Part = GetMovePart();
	return 27.f * FMath::SmoothStep(0.3f, 0.55f, Part) * (1.f - FMath::SmoothStep(0.68f, 1.f, Part));
}

float FPersonActing::GetHitPart(EPersonMove OfMove)
{
	return MakeMove(OfMove).HitAt;
}

void FPersonActing::Update(float DeltaTime)
{
	ActTime += DeltaTime;
	const bool bSlow = Act == EPersonAct::Kneel || Act == EPersonAct::Crawl || Act == EPersonAct::LieOnBack || LastAct == EPersonAct::Crawl || LastAct == EPersonAct::LieOnBack;
	ActAlpha = FMath::Min(1.f, ActAlpha + DeltaTime / (bSlow ? 0.8f : 0.24f));
	if (Move != EPersonMove::None)
	{
		MoveTime += DeltaTime;
		if (MoveTime >= MoveLength)
		{
			Move = EPersonMove::None;
		}
	}
}

bool FPersonActing::KeepsLegs(EPersonAct OfAct)
{
	return OfAct != EPersonAct::Cower && OfAct != EPersonAct::Kneel && OfAct != EPersonAct::Wrench && OfAct != EPersonAct::LieOnBack && OfAct != EPersonAct::Crawl && OfAct != EPersonAct::Sit && OfAct != EPersonAct::Lounge && OfAct != EPersonAct::Sleep && OfAct != EPersonAct::BenchPress;
}

float FPersonActing::GetLying() const
{
	const auto Lies = [](EPersonAct OfAct)
	{
		return OfAct == EPersonAct::LieOnBack || OfAct == EPersonAct::Crawl || OfAct == EPersonAct::Sleep || OfAct == EPersonAct::BenchPress ? 1.f : 0.f;
	};
	return FMath::Lerp(Lies(LastAct), Lies(Act), SmoothRamp(ActAlpha));
}

void FPersonActing::MixIn(FHasanPose& Pose, const FHasanPose& Other, float Upper, float Legs)
{
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		const bool bLeg = Bone == 0 || Bone >= static_cast<int32>(EHasanBone::ThighL);
		const float Part = bLeg ? Legs : Upper;
		if (Part > 0.001f)
		{
			Pose.Rotation[Bone] = FQuat::Slerp(Pose.Rotation[Bone], Other.Rotation[Bone], FMath::Min(1.f, Part));
		}
	}
	Pose.HipDropWeight *= 1.f - FMath::Clamp(Legs, 0.f, 1.f);
}

FHasanPose FPersonActing::MakeAct(EPersonAct OfAct, float Time, float StepPhase, float MoveAlpha)
{
	FHasanPose Pose = FHasanPose::Idle(Time);
	const float Shiver = FMath::Sin(Time * 23.f) + 0.6f * FMath::Sin(Time * 31.f + 1.f);
	const float Breath = FMath::Sin(Time * 6.f);
	switch (OfAct)
	{
	case EPersonAct::Guard:
		return FistsUp(Time);
	case EPersonAct::Block:
		Pose = FistsUp(Time);
		Pose[EHasanBone::Chest] = Turn(-8.f) * Lean(18.f);
		Pose[EHasanBone::Head] = Turn(-FightTurn + 8.f) * Lean(12.f);
		Pose[EHasanBone::UpperArmL] = Turn(20.f) * Swing(72.f);
		Pose[EHasanBone::ForearmL] = Turn(14.f) * Swing(104.f);
		Pose[EHasanBone::UpperArmR] = Turn(-20.f) * Swing(66.f);
		Pose[EHasanBone::ForearmR] = Turn(-14.f) * Swing(110.f);
		break;
	case EPersonAct::HandsUp:
		Pose[EHasanBone::Chest] = Lean(-3.f + 0.5f * Shiver);
		Pose[EHasanBone::Head] = Lean(3.f) * Tip(1.5f * Shiver);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(82.f + Shiver, Side) * Turn(-Side * 8.f);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Spread(82.f + 2.f * Shiver, Side) * Swing(14.f);
			Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 8.f) * Swing(9.f);
			Pose[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-15.f);
			Pose[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(6.f);
		}
		break;
	case EPersonAct::Cower:
		Pose[EHasanBone::Pelvis] = Lean(34.f);
		Pose[EHasanBone::Chest] = Lean(44.f + 0.8f * Shiver);
		Pose[EHasanBone::Head] = Lean(24.f + Shiver);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 8.f) * Swing(122.f);
			Pose[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-128.f);
			Pose[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(40.f);
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(26.f, Side) * Turn(-Side * 14.f) * Swing(126.f + Shiver);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 46.f) * Swing(98.f);
		}
		break;
	case EPersonAct::HoldBelly:
		Pose[EHasanBone::Pelvis] = Lean(10.f);
		Pose[EHasanBone::Chest] = Lean(24.f + 2.f * Breath);
		Pose[EHasanBone::Head] = Lean(6.f);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(-Side * 16.f) * Swing(18.f);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 56.f) * Swing(76.f);
		}
		break;
	case EPersonAct::HoldArm:
		Pose[EHasanBone::Chest] = Turn(-10.f) * Tip(6.f) * Lean(15.f + 2.f * Breath);
		Pose[EHasanBone::Head] = Turn(22.f) * Lean(14.f);
		Pose[EHasanBone::UpperArmR] = Swing(4.f);
		Pose[EHasanBone::ForearmR] = Turn(-24.f) * Swing(34.f);
		Pose[EHasanBone::UpperArmL] = Turn(42.f) * Swing(38.f);
		Pose[EHasanBone::ForearmL] = Turn(52.f) * Swing(62.f);
		break;
	case EPersonAct::Wave:
	{
		const float Beat = FMath::Sin(Time * 7.f);
		Pose[EHasanBone::Chest] = Tip(3.f * Beat) * Lean(-2.f);
		Pose[EHasanBone::Head] = Lean(-4.f);
		Pose[EHasanBone::UpperArmR] = Spread(118.f + 7.f * Beat, 1.f) * Swing(12.f);
		Pose[EHasanBone::ForearmR] = Spread(46.f + 24.f * Beat, 1.f) * Swing(10.f);
		Pose[EHasanBone::UpperArmL] = Spread(12.f, -1.f) * Swing(4.f);
		Pose[EHasanBone::ForearmL] = Swing(16.f);
		break;
	}
	case EPersonAct::Thumb:
	{
		const float Tired = FMath::Sin(Time * 1.1f);
		Pose[EHasanBone::Chest] = Turn(5.f) * Lean(-1.f);
		Pose[EHasanBone::Head] = Turn(8.f * FMath::Sin(Time * 0.5f)) * Lean(1.f);
		Pose[EHasanBone::UpperArmR] = Spread(58.f + 3.f * Tired, 1.f) * Swing(20.f);
		Pose[EHasanBone::ForearmR] = Spread(16.f, 1.f) * Swing(24.f + 5.f * Tired);
		Pose[EHasanBone::UpperArmL] = Turn(18.f) * Spread(5.f, -1.f) * Swing(20.f);
		Pose[EHasanBone::ForearmL] = Turn(26.f) * Swing(74.f);
		break;
	}
	case EPersonAct::Scold:
	{
		const float Beat = FMath::Sin(Time * 8.f);
		Pose[EHasanBone::Chest] = Turn(-14.f) * Lean(8.f + 3.f * Beat);
		Pose[EHasanBone::Head] = Turn(8.f) * Lean(-2.f + 5.f * Beat);
		Pose[EHasanBone::UpperArmR] = Spread(6.f, 1.f) * Swing(62.f + 9.f * Beat);
		Pose[EHasanBone::ForearmR] = Swing(52.f - 26.f * Beat);
		Pose[EHasanBone::UpperArmL] = Spread(24.f, -1.f) * Swing(-18.f);
		Pose[EHasanBone::ForearmL] = Turn(52.f) * Swing(62.f); // hand on the hip
		break;
	}
	case EPersonAct::Kneel:
		Pose[EHasanBone::Pelvis] = Lean(6.f);
		Pose[EHasanBone::Chest] = Lean(10.f + 3.f * Breath);
		Pose[EHasanBone::Head] = Lean(-16.f + Shiver);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 8.f) * Swing(8.f);
			Pose[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-100.f);
			Pose[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-42.f);
			// Hands folded in front of the face
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(-Side * 8.f) * Swing(52.f + 5.f * Breath);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 22.f) * Swing(82.f + Shiver);
		}
		break;
	case EPersonAct::LieOnBack:
	{
		const float Push = FMath::Sin(Time * 2.6f);
		Pose[EHasanBone::Pelvis] = Lean(-78.f);
		Pose[EHasanBone::Chest] = Lean(26.f + 2.f * Breath);
		Pose[EHasanBone::Head] = Lean(24.f) * Turn(6.f * Push);
		Pose[EHasanBone::UpperArmR] = Turn(-6.f) * Swing(66.f + 5.f * Breath + Shiver); // "please, no"
		Pose[EHasanBone::ForearmR] = Swing(22.f + 2.f * Shiver);
		Pose[EHasanBone::UpperArmL] = Spread(26.f, -1.f) * Swing(-34.f);
		Pose[EHasanBone::ForearmL] = Swing(28.f);
		for (const float Side : { -1.f, 1.f })
		{
			const float Leg = 26.f + 20.f * Push * Side;
			Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 9.f) * Swing(24.f + Leg);
			Pose[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-20.f - 1.5f * Leg);
			Pose[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-8.f);
		}
		break;
	}
	case EPersonAct::Crawl:
	{
		const float Pull = FMath::Sin(StepPhase);
		Pose[EHasanBone::Pelvis] = Turn(5.f * Pull) * Lean(85.f) * Tip(4.f * Pull);
		Pose[EHasanBone::Chest] = Turn(-9.f * Pull) * Lean(-12.f);
		Pose[EHasanBone::Head] = Lean(-34.f) * Turn(9.f * Pull);
		for (const float Side : { -1.f, 1.f })
		{
			// One arm reaches out while the other one pulls him on
			const float Reach = 0.5f - 0.5f * Pull * Side;
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(FMath::Lerp(44.f, 20.f, Reach), Side) * Swing(FMath::Lerp(74.f, 152.f, Reach));
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 24.f) * Swing(FMath::Lerp(96.f, 26.f, Reach));
			// The right leg does not work any more
			const float Knee = Side < 0.f ? 0.5f + 0.5f * Pull : 0.06f;
			Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Spread(8.f + 26.f * Knee, Side) * Swing(4.f + 34.f * Knee);
			Pose[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-6.f - 50.f * Knee);
			Pose[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-52.f);
		}
		break;
	}
	case EPersonAct::Held:
		Pose[EHasanBone::Pelvis] = Lean(-7.f);
		Pose[EHasanBone::Chest] = Lean(-9.f + Shiver) * Turn(3.f * FMath::Sin(Time * 4.f));
		Pose[EHasanBone::Head] = Lean(-16.f) * Turn(7.f * FMath::Sin(Time * 3.1f));
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(-Side * 16.f) * Swing(46.f + 3.f * Shiver);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 34.f) * Swing(112.f);
		}
		break;
	case EPersonAct::Grab:
		Pose[EHasanBone::Chest] = Turn(14.f) * Lean(4.f);
		Pose[EHasanBone::Head] = Turn(-10.f) * Tip(12.f);
		Pose[EHasanBone::UpperArmL] = Spread(22.f, -1.f) * Turn(16.f) * Swing(80.f);
		Pose[EHasanBone::ForearmL] = Turn(78.f) * Swing(24.f);
		break;
	case EPersonAct::Sit:
		return FHasanPose::Drive(0.f);
	case EPersonAct::Phone:
	{
		const float Talk = FMath::Sin(Time * 5.2f) * (0.5f + 0.5f * FMath::Sin(Time * 1.3f));
		Pose[EHasanBone::Chest] = Lean(6.f + 2.f * Talk);
		Pose[EHasanBone::Head] = Tip(9.f) * Lean(4.f) * Turn(6.f * FMath::Sin(Time * 0.9f));
		Pose[EHasanBone::UpperArmR] = Turn(-21.f) * Spread(65.f + 1.5f * Talk, 1.f) * Swing(70.f);
		Pose[EHasanBone::ForearmR] = Turn(16.f) * Spread(-15.f, 1.f) * Swing(135.f);
		Pose[EHasanBone::UpperArmL] = Spread(10.f, -1.f) * Swing(20.f + 16.f * Talk);
		Pose[EHasanBone::ForearmL] = Turn(14.f) * Swing(58.f + 26.f * Talk);
		break;
	}
	case EPersonAct::Wrench:
	{
		// Pulls slowly, and quickly back with the ratchet
		const float Beat = FMath::Fmod(Time * 1.7f, 1.f);
		const float Work = Beat < 0.7f ? FMath::SmoothStep(0.f, 1.f, Beat / 0.7f) : 1.f - FMath::SmoothStep(0.f, 1.f, (Beat - 0.7f) / 0.3f);
		Pose[EHasanBone::Pelvis] = Lean(9.f);
		Pose[EHasanBone::Chest] = Lean(17.f - 5.f * Work) * Turn(-5.f + 9.f * Work);
		Pose[EHasanBone::Head] = Lean(12.f) * Turn(4.f * FMath::Sin(Time * 0.6f));
		Pose[EHasanBone::ThighL] = Turn(-14.f) * Swing(104.f);
		Pose[EHasanBone::ShinL] = Swing(-95.f);
		Pose[EHasanBone::FootL] = Swing(-4.f);
		Pose[EHasanBone::ThighR] = Turn(12.f) * Swing(2.f);
		Pose[EHasanBone::ShinR] = Swing(-94.f);
		Pose[EHasanBone::FootR] = Swing(-38.f);
		Pose[EHasanBone::UpperArmR] = Turn(-12.f) * Spread(10.f, 1.f) * Swing(44.f - 9.f * Work);
		Pose[EHasanBone::ForearmR] = Turn(-14.f) * Swing(30.f + 24.f * Work);
		Pose[EHasanBone::UpperArmL] = Turn(10.f) * Spread(8.f, -1.f) * Swing(50.f);
		Pose[EHasanBone::ForearmL] = Turn(14.f) * Swing(24.f);
		break;
	}
	case EPersonAct::BendOver:
	{
		const float Work = FMath::Sin(Time * 5.f) * (0.6f + 0.4f * FMath::Sin(Time * 1.9f));
		Pose[EHasanBone::Chest] = Lean(47.f + 2.f * Work) * Turn(4.f * Work);
		Pose[EHasanBone::Head] = Lean(-6.f) * Turn(6.f * FMath::Sin(Time * 0.7f));
		Pose[EHasanBone::UpperArmR] = Turn(-6.f) * Spread(11.f, 1.f) * Swing(52.f + 5.f * Work);
		Pose[EHasanBone::ForearmR] = Turn(-14.f) * Swing(42.f + 9.f * Work);
		Pose[EHasanBone::UpperArmL] = Turn(6.f) * Spread(11.f, -1.f) * Swing(58.f);
		Pose[EHasanBone::ForearmL] = Turn(14.f) * Swing(36.f - 4.f * Work);
		break;
	}
	case EPersonAct::Haul:
	{
		const float Weight = FMath::Sin(Time * 1.9f);
		Pose[EHasanBone::Chest] = Lean(-7.f + 0.8f * Weight);
		Pose[EHasanBone::Head] = Turn(-13.f) * Tip(-7.f);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(9.f, Side) * Swing(8.f + 0.6f * Weight);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(47.f - 0.8f * Weight);
		}
		break;
	}
	case EPersonAct::RubEyes:
	{
		// A cough shakes him from time to time
		const float Rub = FMath::Sin(Time * 13.f);
		const float Coughs = FMath::Max(0.f, FMath::Sin(Time * 2.1f)) * FMath::Abs(FMath::Sin(Time * 9.f));
		Pose[EHasanBone::Chest] = Lean(17.f + 13.f * Coughs) * Tip(4.f * FMath::Sin(Time * 1.3f));
		Pose[EHasanBone::Head] = Lean(15.f + 9.f * Coughs) * Turn(9.f * FMath::Sin(Time * 1.7f));
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(Side * 9.f) * Spread(32.f, Side) * Swing(106.f + 2.f * Rub * Side);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 24.f) * Swing(108.f + 4.f * Rub * Side);
		}
		break;
	}
	case EPersonAct::Fiddle:
	{
		const float Work = FMath::Sin(Time * 7.f) * (0.6f + 0.4f * FMath::Sin(Time * 2.3f));
		Pose[EHasanBone::Chest] = Lean(11.f + 1.5f * Work);
		Pose[EHasanBone::Head] = Lean(17.f) * Tip(5.f * FMath::Sin(Time * 0.8f)) * Turn(5.f * FMath::Sin(Time * 0.5f));
		Pose[EHasanBone::UpperArmR] = Turn(-10.f) * Spread(9.f, 1.f) * Swing(28.f + 3.f * Work);
		Pose[EHasanBone::ForearmR] = Turn(-20.f) * Swing(98.f + 5.f * Work);
		Pose[EHasanBone::UpperArmL] = Turn(10.f) * Spread(9.f, -1.f) * Swing(32.f);
		Pose[EHasanBone::ForearmL] = Turn(20.f) * Swing(100.f - 3.f * Work);
		break;
	}
	case EPersonAct::Read:
	{
		// The thumb does the work, and he forgets everything around him
		const float Thumb = FMath::Sin(Time * 8.f) * FMath::Max(0.f, FMath::Sin(Time * 1.1f));
		Pose[EHasanBone::Chest] = Lean(5.f + 1.2f * FMath::Sin(Time * 1.4f));
		Pose[EHasanBone::Head] = Lean(25.f) * Turn(8.f + 2.f * FMath::Sin(Time * 0.6f));
		Pose[EHasanBone::UpperArmR] = Turn(-22.f) * Spread(4.f, 1.f) * Swing(27.f);
		Pose[EHasanBone::ForearmR] = Turn(-8.f) * Swing(93.f + 1.5f * Thumb);
		Pose[EHasanBone::UpperArmL] = Spread(5.f, -1.f) * Swing(3.f);
		Pose[EHasanBone::ForearmL] = Swing(14.f);
		break;
	}
	case EPersonAct::Film:
	{
		const float Tremble = FMath::Sin(Time * 11.f) + FMath::Sin(Time * 6.3f);
		Pose[EHasanBone::Chest] = Lean(-3.f);
		Pose[EHasanBone::Head] = Lean(3.f);
		Pose[EHasanBone::UpperArmR] = Turn(-26.f) * Swing(58.f + 0.6f * Tremble);
		Pose[EHasanBone::ForearmR] = Swing(74.f);
		Pose[EHasanBone::UpperArmL] = Turn(39.f) * Swing(56.f + 0.6f * Tremble);
		Pose[EHasanBone::ForearmL] = Swing(73.f);
		break;
	}
	case EPersonAct::Lounge:
	{
		const float Looks = FMath::Sin(Time * 0.45f);
		Pose[EHasanBone::Pelvis] = Lean(-20.f);
		Pose[EHasanBone::Chest] = Lean(6.f + 1.2f * FMath::Sin(Time * 1.5f));
		Pose[EHasanBone::Head] = Turn(16.f * Looks) * Lean(9.f);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 13.f) * Swing(62.f);
			Pose[Side < 0.f ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-74.f - 6.f * Side);
			Pose[Side < 0.f ? EHasanBone::FootL : EHasanBone::FootR] = Swing(-6.f + 4.f * Side);
		}
		// Hands on the thighs
		Pose[EHasanBone::UpperArmR] = Spread(11.f, 1.f) * Swing(-8.f);
		Pose[EHasanBone::ForearmR] = Turn(-32.f) * Swing(47.f);
		Pose[EHasanBone::UpperArmL] = Spread(9.f, -1.f) * Swing(-2.f);
		Pose[EHasanBone::ForearmL] = Turn(20.f) * Swing(40.f);
		break;
	}
	case EPersonAct::Sleep:
	{
		const float Air = FMath::Sin(Time * 1.25f);
		Pose[EHasanBone::Pelvis] = Lean(-90.f);
		Pose[EHasanBone::Chest] = Lean(5.f + 1.6f * Air);
		Pose[EHasanBone::Head] = Turn(-24.f) * Lean(13.f + 0.8f * Air);
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Turn(-Side * 14.f) * Spread(5.f, Side) * Swing(12.f + 1.2f * Air);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 60.f) * Swing(78.f);
		}
		Pose[EHasanBone::ThighL] = Turn(-10.f) * Swing(44.f);
		Pose[EHasanBone::ShinL] = Swing(-92.f);
		Pose[EHasanBone::FootL] = Swing(-18.f);
		Pose[EHasanBone::ThighR] = Turn(12.f) * Swing(4.f);
		Pose[EHasanBone::ShinR] = Swing(-6.f);
		Pose[EHasanBone::FootR] = Swing(-22.f);
		break;
	}
	case EPersonAct::BenchPress:
	{
		// StepPhase is how high the bar is. The hands stay equally far apart: below the elbows go out, above the arms do
		const float Up = SmoothRamp(StepPhase);
		Pose[EHasanBone::Pelvis] = Lean(-90.f);
		Pose[EHasanBone::Chest] = Lean(-7.f + 2.f * Up);
		Pose[EHasanBone::Head] = Lean(10.f - 6.f * Up);
		for (const float Side : { -1.f, 1.f })
		{
			const bool bLeft = Side < 0.f;
			Pose[bLeft ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = FQuat::Slerp(Spread(62.f, Side) * Swing(-36.f), Turn(Side * 25.f) * Swing(88.f), Up);
			Pose[bLeft ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Swing(FMath::Lerp(100.f, 6.f, Up));
			Pose[bLeft ? EHasanBone::ThighL : EHasanBone::ThighR] = Turn(Side * 9.f) * Spread(15.f, Side) * Swing(-11.f);
			Pose[bLeft ? EHasanBone::ShinL : EHasanBone::ShinR] = Swing(-80.f);
			Pose[bLeft ? EHasanBone::FootL : EHasanBone::FootR] = Swing(1.f);
		}
		break;
	}
	case EPersonAct::Wash:
	{
		const float Rub = FMath::Sin(Time * 11.f);
		Pose[EHasanBone::Chest] = Lean(5.f + FMath::Sin(Time * 1.7f));
		Pose[EHasanBone::Head] = Lean(15.f + 2.f * Rub) * Tip(5.f * FMath::Sin(Time * 1.1f));
		for (const float Side : { -1.f, 1.f })
		{
			Pose[Side < 0.f ? EHasanBone::UpperArmL : EHasanBone::UpperArmR] = Spread(26.f, Side) * Turn(-Side * 12.f) * Swing(124.f + 4.f * Rub * Side);
			Pose[Side < 0.f ? EHasanBone::ForearmL : EHasanBone::ForearmR] = Turn(-Side * 44.f) * Swing(104.f + 6.f * Rub * Side);
		}
		break;
	}
	case EPersonAct::Eat:
	{
		// Up, a bite, down, and then he chews
		const float Up = GetMouthPart(Time);
		const float Chews = (1.f - Up) * FMath::Sin(Time * 9.f);
		Pose[EHasanBone::Chest] = Lean(4.f + 4.f * Up);
		Pose[EHasanBone::Head] = Lean(3.f + 9.f * Up + 1.1f * Chews) * Turn(-5.f * Up);
		Pose[EHasanBone::UpperArmR] = Turn(FMath::Lerp(-24.f, -15.f, Up)) * Spread(6.f + 9.f * Up, 1.f) * Swing(FMath::Lerp(20.f, 48.f, Up));
		Pose[EHasanBone::ForearmR] = Turn(-20.f - 11.f * Up) * Swing(FMath::Lerp(82.f, 112.f, Up));
		break;
	}
	default:
		break;
	}
	(void)MoveAlpha;
	return Pose;
}

void FPersonActing::Apply(FHasanPose& Pose, float MoveAlpha, float StepPhase) const
{
	const float Now = SmoothRamp(ActAlpha);
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		const EPersonAct Which = Layer == 0 ? LastAct : Act;
		// The old act stays below while the new one comes in; without a new one it fades out
		const float Strength = Layer == 1 ? Now : Act == EPersonAct::None ? 1.f - Now : 1.f - 0.999f * Now;
		if (Which != EPersonAct::None && Strength > 0.f)
		{
			MixIn(Pose, MakeAct(Which, ActTime, Which == EPersonAct::BenchPress ? Lift : StepPhase, MoveAlpha), Strength, Strength * (KeepsLegs(Which) ? 1.f - MoveAlpha : 1.f));
		}
	}

	if (Move == EPersonMove::None)
	{
		return;
	}
	const FMoveKeys Keys = MakeMove(Move);
	const float Part = GetMovePart();
	float Amount = 1.f;
	float ToHit = 0.f;
	if (Part < Keys.WindAt)
	{
		Amount = SmoothRamp(Part / Keys.WindAt);
	}
	else if (Part < Keys.HitAt)
	{
		const float Way = (Part - Keys.WindAt) / (Keys.HitAt - Keys.WindAt);
		ToHit = Way * Way; // faster and faster until it lands
	}
	else
	{
		ToHit = 1.f;
		Amount = 1.f - SmoothRamp((Part - Keys.HoldTo) / (1.f - Keys.HoldTo));
	}
	FHasanPose Now2 = Keys.Wind;
	Now2.Blend(Keys.Hit, ToHit);
	MixIn(Pose, bMirrored ? Now2.Mirrored() : Now2, Amount, Amount * FMath::Max(Keys.Legs, 1.f - MoveAlpha));
}

float FPersonActing::GetFists() const
{
	const auto Closed = [](EPersonAct Of) { return Of == EPersonAct::Guard || Of == EPersonAct::Block || Of == EPersonAct::Grab || Of == EPersonAct::BenchPress ? 1.f : Of == EPersonAct::Eat ? 0.55f : Of == EPersonAct::Read ? 0.35f : 0.f; };
	const float Acted = FMath::Lerp(Closed(LastAct), Closed(Act), ActAlpha);
	return (Move >= EPersonMove::Jab && Move <= EPersonMove::BellyPush) || Move == EPersonMove::Elbow ? 1.f : Acted;
}

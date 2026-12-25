// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** The bones of a cow or a goat, in the order of Tools/Blender/cattle.py. */
enum class ECattleBone : uint8
{
	Body, Neck, Head, Tail, FrontL, FrontLowL, FrontR, FrontLowR, BackL, BackLowL, BackR, BackLowR, Num
};

/** What an animal does with its body, each from 0 to 1 and already softened over time. */
struct FCattleActing
{
	/** Head down in the grass */
	float Graze = 0.f;
	/** Lies on its belly */
	float Lie = 0.f;
	/** Stretched out on its side: the box around it has fallen over */
	float Dead = 0.f;
	float Walk = 0.f;
	/** 1 = a gallop */
	float Run = 0.f;
	/** Counts steps: one whole number for each round of all four legs */
	float Steps = 0.f;
	/** Seconds, for chewing, tail and ears */
	float Time = 0.f;
	/** Degrees, positive = to the right */
	float LookYaw = 0.f;
};

/** Degrees for each bone, and how far the body has to come down (cm at the size of a cow). */
struct FCattlePose
{
	static constexpr int32 NumBones = static_cast<int32>(ECattleBone::Num);
	/** Positive = nose up, or the hoof forward */
	float Pitch[NumBones] = {};
	float Yaw[NumBones] = {};
	float Roll[NumBones] = {};
	float Down = 0.f;
	/** Stretches the neck: the neck and the head each move this far out (cm at the size of a cow) */
	float Stretch = 0.f;
};

/** No Unreal objects in here, so it can be tested and drawn without Unreal. */
namespace CattlePose
{
	/** The bone that carries this one, or -1 */
	int32 ParentOf(int32 Bone);
	FCattlePose Make(const FCattleActing& Acting);
	/** How far one round of all four legs carries it, in cm at the size of a cow. */
	float StepLength(float Run);
}

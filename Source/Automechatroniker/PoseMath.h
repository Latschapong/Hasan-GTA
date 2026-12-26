// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** Turns of single bones, named after what they look like. Used by Hasan and by everybody else on the street. */
namespace PoseMath
{
	/** Positive = the arm or leg swings forward. */
	inline FQuat Swing(float Degrees)
	{
		return FQuat(FVector(0.0, 1.0, 0.0), -FMath::DegreesToRadians(Degrees));
	}

	/** Positive = lean forward (chest, head). */
	inline FQuat Lean(float Degrees)
	{
		return Swing(-Degrees);
	}

	/** Positive = turn to the right. */
	inline FQuat Turn(float Degrees)
	{
		return FQuat(FVector(0.0, 0.0, 1.0), FMath::DegreesToRadians(Degrees));
	}

	/** Positive = tip over to the right (hips, chest, head). */
	inline FQuat Tip(float Degrees)
	{
		return FQuat(FVector(1.0, 0.0, 0.0), -FMath::DegreesToRadians(Degrees));
	}

	/** Positive = lift the arm away from the body. Side: -1 left, 1 right. */
	inline FQuat Spread(float Degrees, float Side)
	{
		return FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(Degrees) * Side);
	}

	/** 0..1 with a soft start and a soft end */
	inline float SmoothRamp(float X)
	{
		const float T = FMath::Clamp(X, 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
}

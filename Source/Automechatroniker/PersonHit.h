// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** What hurts somebody. */
enum class EHitKind : uint8
{
	Bullet,
	/** One of the nine of a shotgun shell */
	Pellet,
	Fist,
	/** Something blunt and heavy in the hand */
	Tool,
	Thrown,
	Blast,
	Car,
	/** Fell on the ground or against a wall */
	Ground
};

/** One blow or bullet, for citizens and for Hasan. */
struct FPersonHit
{
	EHitKind Kind = EHitKind::Fist;
	/** Where on the body, in the world */
	FVector Point = FVector::ZeroVector;
	/** Which way it goes */
	FVector Way = FVector(1.0, 0.0, 0.0);
	/** 100 = everything a normal person can take */
	float Damage = 0.f;
	/** How fast it throws the body back (cm/s) */
	float Push = 0.f;
	/** How far away it was fired (cm) */
	float Range = 0.f;
	/** A blow with the whole body behind it: knocks down */
	bool bHeavy = false;
	/** Who did it; may be null */
	AActor* By = nullptr;
};

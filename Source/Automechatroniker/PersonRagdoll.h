// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "HasanBodyComponent.h"

class UWorld;
class AActor;
struct FPersonModel;

/**
 * A body without control: sixteen points that fall, held together by sticks. Heavy hips, loose arms, knees and elbows that only bend one way.
 * Home-made, so that it needs no physics asset and works with the bodies we draw ourselves.
 */
class FPersonRagdoll
{
public:
	enum EPoint : int32
	{
		HipL, HipR, ShoulderL, ShoulderR, Neck, HeadTop,
		ElbowL, ElbowR, WristL, WristR, KneeL, KneeR, AnkleL, AnkleR, ToeL, ToeR,
		NumPoints
	};

	/** Takes over from the last pose. All in the world: how the bones are turned and where their joints are. Size: of the person, 1 = as drawn. */
	void Start(const FPersonModel& Model, float Size, const FQuat* BoneRotation, const FVector* BonePosition, const FVector& Velocity);

	/** A hit: this much speed (cm/s) for everything near the place. */
	void Push(const FVector& Place, const FVector& Speed, double Radius);
	/** Something drags or throws the whole body. */
	void PushAll(const FVector& Speed);
	/** Sets the speed of one point, for instance the neck of somebody who is thrown to the ground. */
	void SetSpeed(EPoint Point, const FVector& Speed);

	void Update(UWorld* World, float DeltaTime, const AActor* Ignored);

	/** The other way round: how the bones are turned now. All in the world. */
	void GetBones(FQuat* BoneRotation, FVector* BonePosition) const;

	/**
	 * Hangs over a shoulder: the hips are kept at this place, the belly lies on it. Right: the right side of the one who carries.
	 * Axis: his middle, on the ground; the body does not go through him up to this height (cm). Called for every picture.
	 */
	void Hold(const FVector& Hips, const FVector& Right, const FVector& Axis, double Height);
	void LetGo() { bHeld = false; WakeUp(); }
	bool IsHeld() const { return bHeld; }

	bool IsResting() const { return !bHeld && (Rest > 0.6f || Age > 12.f); }
	void WakeUp() { Rest = 0.f; Age = FMath::Min(Age, 6.f); }
	FVector GetMiddle() const { return (Points[HipL] + Points[HipR]) * 0.5; }
	FVector GetPoint(EPoint Point) const { return Points[Point]; }
	double GetSpeed() const;
	/** How hard something hit the ground or a wall in the last update (cm/s), and where. */
	float GetImpact(FVector& OutPlace, FVector& OutNormal) const;
	bool LiesOnBelly() const;
	/** From the hips to the head */
	FVector GetSpine() const { return (Points[Neck] - GetMiddle()).GetSafeNormal(); }

private:
	void Solve();
	/** How thick the body is there (cm) */
	double GetRadius(int32 Point) const;
	/** Pushes a point out of a surface and brakes it there. */
	void KeepOut(int32 Point, const FVector& Place, const FVector& Normal);
	FVector GetFront() const;
	FQuat GetFrame(bool bChest, const FVector* From) const;

	const FPersonModel* Who = nullptr;
	double Scale = 1.0;
	FVector Points[NumPoints];
	FVector Before[NumPoints];
	/** As the person was drawn */
	FVector Drawn[NumPoints];
	/** The floor below each point, looked up once per picture */
	FVector FloorPlace[NumPoints];
	FVector FloorNormal[NumPoints];
	bool bFloor[NumPoints] = {};
	/** The same for walls, cars and the like */
	FVector WallPlace[NumPoints];
	FVector WallNormal[NumPoints];
	bool bWall[NumPoints] = {};
	/** Near the hips, and surely outside of everything */
	FVector Inside = FVector::ZeroVector;
	double StepBehind = 0.0;
	bool bHeld = false;
	/** Left, right: now and in the last picture */
	FVector HeldHips[2];
	FVector HeldBefore[2];
	FVector HeldAxis = FVector::ZeroVector;
	double HeldHeight = 0.0;
	float Rest = 0.f;
	float Age = 0.f;
	float Impact = 0.f;
	FVector ImpactPlace = FVector::ZeroVector;
	FVector ImpactNormal = FVector(0.0, 0.0, 1.0);
};

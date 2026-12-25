// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "HasanBodyComponent.h"

/** What a person does with the whole body until something changes. */
enum class EPersonAct : uint8
{
	None,
	/** Fists up, left foot in front */
	Guard,
	/** Arms in front of the face, the next blow does less */
	Block,
	HandsUp,
	/** Crouched, arms over the head */
	Cower,
	/** Walking with a hand on the belly or on the other arm */
	HoldBelly,
	HoldArm,
	/** Scolding with one arm */
	Scold,
	/** On the knees, begging */
	Kneel,
	/** On the back, one hand up, pushing away with the legs */
	LieOnBack,
	/** Dragging on, face down. Goes with the speed */
	Crawl,
	/** Somebody has an arm around the neck */
	Held,
	/** An arm around somebody's neck */
	Grab,
	/** Sitting in a car seat */
	Sit,
	/** A phone at the ear, the other arm explains */
	Phone,
	/** Both hands at something in front of the belly, eyes on it: a lock */
	Fiddle,
	/** Something small in the right hand, eyes on it: his phone */
	Read,
	/** Holds a phone up with both hands and films */
	Film,
	/** Deep in a sofa */
	Lounge,
	/** Asleep on the back, hands on the belly */
	Sleep,
	/** Both hands in the hair, under a shower */
	Wash,
	/** Something in the right hand goes to the mouth again and again */
	Eat,
	/** On one knee, both hands at something low in front: turns a bolt */
	Wrench,
	/** Standing, bent over something at the height of the belly: an engine */
	BendOver,
	/** Something large in front of the belly, both hands below it */
	Haul,
	/** Both hands in front of the eyes, bent over, coughing */
	RubEyes,
	/** On his back on a bench, a bar in both hands: see SetLift */
	BenchPress,
	/** One arm above the head, from side to side: here! */
	Wave,
	/** The right arm out over the road, something in front of the belly in the left hand */
	Thumb
};

/** A short movement on top of that. */
enum class EPersonMove : uint8
{
	None,
	Jab, Cross, Hook, Kick,
	/** With the whole belly */
	BellyPush,
	/** With something in the hand */
	SwingSide, SwingDown,
	/** With the gun in the hand */
	GunButt,
	Shove,
	/** From behind: over the head and down */
	Takedown,
	Throw, PickUp,
	FlinchHigh, FlinchLow, FlinchBack,
	DodgeLeft, DodgeRight, DodgeBack,
	/** Through a window */
	Elbow
};

/** Mixes these poses over standing, walking and running. The same for Hasan and for everybody else. */
struct FPersonActing
{
	void SetAct(EPersonAct NewAct);
	EPersonAct GetAct() const { return Act; }
	/** Seconds since this act began */
	float GetActTime() const { return ActTime; }

	/** Length in seconds. bMirrored: with the other hand, or to the other side. */
	void Start(EPersonMove NewMove, float Length, bool bNewMirrored = false);
	void StopMove() { Move = EPersonMove::None; }
	EPersonMove GetMove() const { return Move; }
	/** 0..1 through the movement, 1 = none going on */
	float GetMovePart() const { return Move == EPersonMove::None ? 1.f : FMath::Min(1.f, MoveTime / MoveLength); }
	/** When a blow lands, as a part of the movement */
	static float GetHitPart(EPersonMove OfMove);

	void Update(float DeltaTime);

	/** MoveAlpha: 0 = standing, 1 = walking or running: then the legs go on with their steps. Crawling: StepPhase is its rhythm. */
	void Apply(FHasanPose& Pose, float MoveAlpha, float StepPhase) const;

	/** The belly push throws the whole body forward (cm) */
	float GetLunge() const;
	/** 0..1: how far the hands are closed */
	float GetFists() const;

	/** While he eats: 0 = the hand is down, 1 = at his mouth. NewActTime: see GetActTime */
	static float GetMouthPart(float NewActTime);
	/** Behind the wheel only his right arm and his head eat. Amount: 0..1 */
	void EatInSeat(FHasanPose& Pose, float Amount) const;

	/** 0 = the bar is on his chest, 1 = the arms are long */
	void SetLift(float NewLift) { Lift = NewLift; }

	/** 0..1: how much of the body lies on the ground, so that the feet do not decide the height alone */
	float GetLying() const;

private:
	static FHasanPose MakeAct(EPersonAct OfAct, float Time, float StepPhase, float MoveAlpha);
	static bool KeepsLegs(EPersonAct OfAct);
	static void MixIn(FHasanPose& Pose, const FHasanPose& Other, float Upper, float Legs);

	EPersonAct Act = EPersonAct::None;
	EPersonAct LastAct = EPersonAct::None;
	float ActTime = 0.f;
	float ActAlpha = 1.f;
	float Lift = 1.f;
	EPersonMove Move = EPersonMove::None;
	float MoveTime = 0.f;
	float MoveLength = 1.f;
	bool bMirrored = false;
};

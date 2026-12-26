// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class ACitizen;
class UWorld;

/**
 * Helps whoever aims with a stick, as much as the settings say. A mouse needs no help and never gets any.
 * Nobody from the story, nobody dead and nobody behind a wall counts as a target.
 */
class FAimHelp
{
public:
	/** How he has looked around last */
	void NoteStick(const FVector2D& Axis);
	void NoteMouse() { bStick = false; }

	/** Once per frame while he aims. Shooter: him, or the car he sits in. Returns how far the view turns by itself in this frame. */
	FRotator Update(UWorld* World, const FVector& Eye, const FRotator& View, const AActor* Shooter, float DeltaSeconds);
	/** He does not aim now. */
	void Stop();

	/** 1 = as always */
	float GetStickSpeed() const { return StickSpeed; }
	const ACitizen* GetTarget() const;
	/** The strong help holds on to somebody */
	bool IsLocked() const { return bLocked; }

private:
	/** The best one within this angle (degrees) around the middle of the picture, or null */
	ACitizen* FindTarget(UWorld* World, const FVector& Eye, const FRotator& View, const AActor* Shooter, double Cone) const;

	TWeakObjectPtr<ACitizen> Target;
	FVector2D Stick = FVector2D::ZeroVector;
	/** Where the target was in the last frame */
	FRotator LastWay = FRotator::ZeroRotator;
	float StickSpeed = 1.f;
	/** Seconds since he has moved the stick */
	float StickRest = 0.f;
	float SearchPause = 0.f;
	/** Seconds the target has been behind something */
	float CoveredTime = 0.f;
	bool bStick = false;
	bool bAiming = false;
	bool bLocked = false;
};

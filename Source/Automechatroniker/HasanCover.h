// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanCover.generated.h"

class AHasanCharacter;

/**
 * Behind a wall or a car. He leans his back against it, creeps along it, and stops at its corners.
 * Aiming, he stands up behind a low one or steps out from behind a high one; shooting without aiming, only the gun goes over the top or around the corner.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanCoverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanCoverComponent();

	/** Behind the next wall that way, or out again. False if there is nothing to hide behind. */
	bool Switch(const FVector& Way);
	void Leave();
	void Update(float DeltaSeconds);

	bool IsOn() const { return bOn; }
	/** Hidden down there. Not while he looks over it. */
	bool IsLow() const { return bOn && bLow && !bPeeking; }
	/** He looks out and aims like everywhere else. */
	bool IsPeeking() const { return bOn && bPeeking; }
	/** The gun alone goes over the top or around the corner. */
	bool IsBlind() const { return bOn && !bPeeking && bBlind; }
	/** So much lower than crouching his head is while he sits behind something (cm). */
	double GetDucked() const { return bOn && bLow && !bPeeking ? 22.0 : 0.0; }
	/** Where the stick points. */
	void SetStick(const FVector& NewStick) { Stick = NewStick; }
	/** Into the wall */
	FVector GetWay() const { return -Out; }

private:
	/** One ray to the wall, this high above his feet. */
	bool FindWall(const FVector& From, const FVector& Way, double Reach, double Height, FHitResult& OutHit) const;
	/** Low enough to look and shoot over it? */
	bool MeasureTop(const FVector& Wall, const FVector& Way);
	void Turn(double Yaw, float DeltaSeconds, double Quick) const;

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	bool bOn = false;
	bool bLow = false;
	bool bPeeking = false;
	bool bBlind = false;
	/** On the way back behind the corner */
	bool bReturning = false;
	/** The wall next to him, and away from it */
	FVector WallPlace = FVector::ZeroVector;
	FVector Out = FVector::ForwardVector;
	/** Its upper edge above his feet (cm) */
	double Top = 100.0;
	FVector Stick = FVector::ZeroVector;
	/** Speed along the wall, + = to his right when he looks at it */
	double Creeping = 0.0;
	/** The wall ends there: to the left, to the right (looking at it) */
	bool bCorner[2] = { false, false };
	/** The corner from which he looks out: -1, 1, or 0 */
	int32 PeekSide = 0;
	/** Where he stood before he stepped out */
	FVector Hideout = FVector::ZeroVector;
	float PullingAway = 0.f;
	float Seconds = 0.f;
	/** 0..1: how much of it one sees */
	float Leaning = 0.f;
	float Blind = 0.f;
};

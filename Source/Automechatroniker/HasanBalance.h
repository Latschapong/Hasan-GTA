// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanBalance.generated.h"

class AHasanCar;
class AHasanCharacter;

/**
 * Keeps Hasan on his feet, or not. A push throws his weight beside his feet; he steps after it, waves his arms and grabs what is near.
 * If the feet come too late he falls, and lies the way he fell: nothing of it is a finished animation.
 * Cars, blows and explosions all end up here.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanBalanceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanBalanceComponent();

	/** A push against his body (cm/s, along the ground). Small ones he does not even notice. */
	void Push(const FVector& Speed);
	/** Off his feet at once, with this speed. */
	void Fall(const FVector& Velocity);
	/** Back to normal without getting up, for instance when he wakes up somewhere else. */
	void Stop();
	void Update(float DeltaSeconds);

	bool IsReeling() const { return bReeling; }
	bool IsFallen() const { return bFallen; }
	/** The player has no control over his legs. */
	bool IsBusy() const { return bReeling || bFallen || GettingUp > 0.f; }
	/** Where the stick points while he reels: against the fall helps. */
	void SetStick(const FVector& NewStick) { Stick = NewStick; }
	/** For this long no car can hit him: he has just come out of one. */
	void IgnoreCars(float Seconds) { SafeFromCars = FMath::Max(SafeFromCars, Seconds); }

private:
	void Reel(float DeltaSeconds);
	void StartStep(int32 Foot);
	void Land();
	void Lie(float DeltaSeconds);
	void GetUp();
	void StopReeling();
	void UpdateCars(float DeltaSeconds);
	void ShowPose(float DeltaSeconds);
	/** Something to hold on to in the direction he falls. */
	void LookForHold();
	/** Height of the ground below a place, or false if there is none */
	bool FindGround(const FVector& Place, double& OutZ) const;

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	bool bReeling = false;
	bool bFallen = false;
	float GettingUp = 0.f;

	// ---- Reeling: his weight, and both feet (left, right), in the world ----
	FVector Weight = FVector::ZeroVector;
	FVector Speed = FVector::ZeroVector;
	/** What the character movement was told in the last picture */
	FVector ToldSpeed = FVector::ZeroVector;
	FVector Feet[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector StepFrom = FVector::ZeroVector;
	FVector StepTo = FVector::ZeroVector;
	FVector Support = FVector::ZeroVector;
	FVector Stick = FVector::ZeroVector;
	/** The foot in the air, or -1 */
	int32 Stepping = -1;
	float StepPart = 0.f;
	float StepTime = 0.25f;
	int32 NumSteps = 0;
	float CalmTime = 0.f;
	float ReelTime = 0.f;
	/** 0..1: how much of it one sees */
	float Shown = 0.f;
	/** Leaning (degrees, forwards and to the right), on a spring */
	FVector2D LeanNow = FVector2D::ZeroVector;
	FVector2D LeanChange = FVector2D::ZeroVector;
	float Flail = 0.f;
	/** The hand on a wall or a car: 0 left, 1 right, -1 none */
	int32 HoldHand = -1;
	float HoldPart = 0.f;
	float HoldPause = 0.f;
	FVector HoldPlace = FVector::ZeroVector;

	// ---- Lying there ----
	float FallenTime = 0.f;
	float RestTime = 0.f;
	float SinceImpact = 1.f;
	float SafeFromCars = 0.f;
	float SinceCar = 1.f;
};

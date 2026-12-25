// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanVelo.generated.h"

class AHasanCharacter;
class AVelo;
class UWaterSoundComponent;
struct FHitResult;

/**
 * Hasan on a bicycle or an electric scooter. The stick pedals, brakes and steers, and every tap on the sprint button steps harder:
 * that costs breath, and the fitter he gets the faster he is. He leans into the curves, hops over kerbs, and falls off properly.
 */
UCLASS(ClassGroup = (Automechatroniker))
class AUTOMECHATRONIKER_API UHasanVeloComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	/** Called by Hasan every frame. */
	void Update(float DeltaSeconds);

	bool IsRiding() const { return Velo != nullptr; }
	AVelo* GetVelo() const { return Velo; }
	/** cm/s, along the way it points */
	float GetSpeed() const { return Speed; }

	/** The nearest one, if there is any. False: no */
	bool TryMount();
	/** The same button again. From a fast one he jumps */
	void GetOff();
	/** He flies off it at this speed. Does not decide what happens to him */
	void ThrowOff(const FVector& Velocity);
	/** Off at once, without any show, for instance because he wakes up somewhere else */
	void Stop();

	/** Right: X, forwards: Y, as the stick says it */
	void SetStick(const FVector2D& NewStick) { Stick = NewStick; }
	/** The sprint button: one step on the pedals */
	void Tap();
	/** The jump button */
	void Hop();
	/** The aim button: the front brake. Careful with it */
	void SetFrontBrake(bool bNewBrake) { bFrontBrake = bNewBrake; }
	/** The attack button */
	void RingBell();
	/** He looks around himself: the camera does not turn back for a while */
	void NoteLook() { SinceLook = 0.f; }

	/** What the screen says when one stands near him. Empty: nothing */
	FString GetHint() const;

private:
	void Mount(AVelo& NewVelo);
	/** Bends down to it, one leg over it */
	void Climb(float DeltaSeconds);
	void Ride(float DeltaSeconds);
	void Pedal(float DeltaSeconds, bool bGround);
	void Steer(float DeltaSeconds, bool bGround);
	/** What the front wheel runs into. True: he does not sit on it any more */
	bool LookAhead(float DeltaSeconds);
	/** How it stands on the ground */
	void FindGround(float DeltaSeconds, bool bGround);
	void Hold();
	void PayRent(float DeltaSeconds);
	void Crash(const FVector& Velocity);
	void LetGo();
	void ShowPose(float DeltaSeconds);
	void UpdateSound();
	void UpdateCamera(float DeltaSeconds);
	/** In the space of his feet */
	FTransform FindPlace() const;

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;
	UPROPERTY(Transient)
	TObjectPtr<AVelo> Velo;
	UPROPERTY(Transient)
	TObjectPtr<UWaterSoundComponent> Sound;

	FVector2D Stick = FVector2D::ZeroVector;
	/** Seconds since he took it. Below MountTime he is still getting on */
	float RideTime = 0.f;
	FVector MountFrom = FVector::ZeroVector;
	float MountYaw = 0.f;

	float Speed = 0.f;
	/** Degrees, and degrees per second */
	double Yaw = 0.0;
	float TurnRate = 0.f;
	float Lean = 0.f;
	float Pitch = 0.f;
	/** The middle of it above his feet (cm) */
	float Rise = 0.f;
	/** 0..1: how hard he steps right now */
	float Effort = 0.f;
	float Crank = 0.f;
	/** 1 = the pedals turn, 0 = it only rolls */
	float Pedalling = 0.f;
	double Way = 0.0;
	bool bFrontBrake = false;
	float FrontTime = 0.f;
	float AirTime = 0.f;
	float SinceLook = 10.f;
	float BellPause = 0.f;
	/** After too many beers */
	float DrunkTime = 0.f;
	float RentTime = 0.f;
	int32 Paid = 0;
	bool bBlocked = false;
	bool bExplained[2] = { false, false };

	/** 0..1: how much of him is on it. Goes on for a moment after he got off */
	float Amount = 0.f;
	/** Where he sat when he got off, in the world */
	FTransform LastPlace;
	FVector LastGrips[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bLastScooter = false;
	TWeakObjectPtr<AVelo> LastVelo;
};

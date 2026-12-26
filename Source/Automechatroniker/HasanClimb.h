// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanClimb.generated.h"

class AHasanCharacter;

/** The four ways to get past an obstacle */
enum class EClimb : uint8
{
	StepUp,    // up to the chest: hands on it, a knee, up
	PullUp,    // higher: jumps, hangs, pulls himself up
	Vault,     // thin and low: over it with one hand
	ClimbOver, // thin and high: pulls himself up and drops down behind it
};

/**
 * Climbing and vaulting. The jump button in front of a wall, a fence or a car starts it, and in the air he grabs
 * ledges by himself. It measures the obstacle with a few rays; while he climbs, this moves him instead of the walking code.
 */
UCLASS(ClassGroup = (Automechatroniker))
class AUTOMECHATRONIKER_API UHasanClimbComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Climbs if there is something to climb. Way: where he wants to go. Reach: how far away it may be (cm). */
	bool TryStart(const FVector& Way, float Reach, bool bRunning);
	/** Called by Hasan every frame. */
	void Update(float DeltaSeconds);
	/** Lets go at once: hit by something, or knocked out. */
	void Cancel();
	bool IsClimbing() const { return Seconds >= 0.f; }
	EClimb GetKind() const { return Kind; }

private:
	/** Out: distance in front of the wall. Up: his feet above the top edge. Floor: 1 = his feet stand on something. */
	struct FKey
	{
		float Time = 0.f;
		float Out = 0.f;
		float Up = 0.f;
		float Stage = 0.f;
		float HandL = 0.f;
		float HandR = 0.f;
		float Floor = 0.f;
	};

	void Finish();
	void SetKeys(std::initializer_list<FKey> NewKeys);
	AHasanCharacter* GetHasan() const;

	EClimb Kind = EClimb::StepUp;
	TArray<FKey> Keys;
	/** The edge in front of him, and the way over it */
	FVector Edge = FVector::ZeroVector;
	FVector Into = FVector::ForwardVector;
	/** Seconds since he started, negative = he does not climb */
	float Seconds = -1.f;
	float Pace = 1.f;
	float EndSpeed = 0.f;
	bool bFallsAtTheEnd = false;
	bool bGrabbed = false;
};

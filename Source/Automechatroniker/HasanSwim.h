// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanSwim.generated.h"

class AHasanCharacter;
class UWaterSoundComponent;
struct FPostProcessSettings;

/**
 * Hasan in the water. As soon as it reaches his chest he swims: on the surface, or below it as long as he has air.
 * While he swims, this moves him instead of the walking code. His clothes stay wet for a while after that.
 */
UCLASS(ClassGroup = (Automechatroniker))
class AUTOMECHATRONIKER_API UHasanSwimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	/** Called by Hasan every frame. */
	void Update(float DeltaSeconds);
	/** Out of it at once, for instance because he wakes up somewhere else. */
	void Stop();

	bool IsSwimming() const { return bSwimming; }
	bool IsDiving() const { return bSwimming && bDiving; }
	/** Right: X, forwards: Y, as the stick says it */
	void SetStick(const FVector2D& NewStick) { Stick = NewStick; }
	/** The crouch button: down, or up again */
	void Dive();
	/** The jump button: up to the surface, and there onto the shore */
	void Rise();

	/** What is left of his breath, 1 to 0 */
	float GetAir() const { return Air; }
	/** He sits in a car that is full of water: for this picture there is nothing to breathe. */
	void HoldBreath() { bHoldsBreath = true; }

	/** 0 = dry, 1 = dripping */
	float GetWetness() const { return Wetness; }
	/** Rain, or a broken hydrant */
	void MakeWet(float Amount) { Wetness = FMath::Max(Wetness, FMath::Min(1.f, Amount)); WetLine = 200.f; }
	void Dry();
	/** Water up to his knees or hips slows him down. 1 = dry legs */
	float GetWadePace() const;

	/** The look of the world through dark green water. Amount: 0 = none */
	static void ShowMurk(FPostProcessSettings& Picture, float Amount);

private:
	void Enter(double Surface);
	/** bWalks: there is ground under his feet */
	void Leave(bool bWalks);
	void SwimOn(float DeltaSeconds, double Surface);
	void ShowPose(float DeltaSeconds, double Surface);
	void UpdateAir(float DeltaSeconds, bool bUnder);
	void UpdateWetness(float DeltaSeconds, double Depth);
	void UpdateView(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	/** The world below the surface */
	UPROPERTY(Transient)
	TObjectPtr<UWaterSoundComponent> Murmur;

	FVector2D Stick = FVector2D::ZeroVector;
	FVector Speed = FVector::ZeroVector;
	bool bSwimming = false;
	bool bDiving = false;
	bool bHoldsBreath = false;
	bool bExplained = false;
	float DiveTime = 0.f;
	/** Seconds that he swims against a wall */
	float PushTime = 0.f;
	/** One arm stroke = 1 */
	float Phase = 0.f;
	float Level = 0.f;
	float Haste = 0.f;
	float Under = 0.f;
	float Tilt = 0.f;
	float Seconds = 0.f;
	float LimpPart = 0.f;

	float Air = 1.f;
	float DrownPause = 0.f;
	float BubblePause = 0.f;

	/** How deep he stands in it (cm above his feet) */
	double Wading = 0.0;
	float WadeRing = 0.f;
	float Wetness = 0.f;
	/** Up to here his clothes are wet (cm above his feet) */
	float WetLine = 0.f;
	float DripPause = 0.f;
	int32 LastPrint = 0;
	/** The camera is below the surface, 0..1 */
	float Murk = 0.f;
};

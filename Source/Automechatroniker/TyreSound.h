// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TyreSound.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/**
 * Mixes what the tyres sound like, without a break while the car slides: recordings of real tyres (Art/Sounds) that run in a circle,
 * louder and higher the more it slides. A long squeal for the tyres that slide, a rough and lower skid for wheels that spin or lock.
 * Only the flapping of a flat tyre is calculated, because it has to follow the speed.
 */
struct FTyreMix
{
	/** What is wanted: all from 0 to 1, the speed in cm/s */
	float Slide = 0.f;
	float Spin = 0.f;
	float Flat = 0.f;
	float Speed = 0.f;
	float Volume = 1.f;

	/** Adds this many 16 bit mono samples. */
	void Make(TArray<uint8>& Bytes, int32 NumSamples);
	/** Nothing to hear any more */
	bool IsQuiet() const { return NowSlide < 0.004f && NowSpin < 0.004f && NowFlat < 0.004f; }

private:
	/** A recording that goes round and round, at any speed */
	struct FLoop
	{
		double At = 0.0;
		float Loud = 0.f;
		float Next(const TArray<uint8>& Samples, float Pace, float Wanted, FRandomStream& Random);
	};

	FRandomStream Dice{ 4711 };
	FLoop Squeal;
	FLoop Skid;
	float Low = 0.f;
	float Turn = 0.f;
	float Flap = 0.f;
	float NowSlide = 0.f;
	float NowSpin = 0.f;
	float NowFlat = 0.f;
	float NowVolume = 0.f;
};

UCLASS()
class AUTOMECHATRONIKER_API UTyreSoundComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTyreSoundComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Every frame: how much the tyres slide sideways or locked, how much the driven ones spin, how flat the flattest is (all 0 to 1), and the speed in cm/s. */
	void SetSlip(float Slide, float Spin, float Flat, float Speed);

private:
	FTyreMix Mix;

	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> Wave;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;
};

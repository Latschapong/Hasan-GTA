// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TyreSound.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/**
 * Rubber on the road, calculated without a break while the car slides, so that the tone glides instead of starting again and again:
 * the rough scrubbing of the tread, two tyres that squeal a little out of tune and let go now and then, the roar of a wheel that spins,
 * and the flapping of a flat one.
 */
struct FTyreNoise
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
	/** Lets a narrow part of the tones through (a band-pass filter). */
	struct FBand
	{
		float In1 = 0.f;
		float In2 = 0.f;
		float Out1 = 0.f;
		float Out2 = 0.f;
		float Run(float In, float Tone, float Narrow);
	};

	struct FTyre
	{
		float Phase = 0.f;
		float Jump = 0.f;
		float Loud = 1.f;
		float Wander = 0.f;
		float WanderTo = 0.f;
		float Hold = 0.f;
		float HoldTo = 0.f;
	};

	float Random() { return Dice.FRandRange(-1.f, 1.f); }

	FRandomStream Dice{ 4711 };
	FTyre Tyres[2];
	FBand Throat[3];
	FBand Scrub;
	FBand Roar;
	float Low = 0.f;
	float Soft = 0.f;
	float Turn = 0.f;
	float Flap = 0.f;
	float NowSlide = 0.f;
	float NowSpin = 0.f;
	float NowFlat = 0.f;
	float NowVolume = 0.f;
	int32 UntilNext = 0;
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
	FTyreNoise Noise;

	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> Wave;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;
};

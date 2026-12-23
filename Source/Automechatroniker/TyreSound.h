// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "TyreSound.generated.h"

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
	FRandomStream Dice{ 4711 };
	FSoundLoop Squeal;
	FSoundLoop Skid;
	float Low = 0.f;
	float Turn = 0.f;
	float Flap = 0.f;
	float NowSlide = 0.f;
	float NowSpin = 0.f;
	float NowFlat = 0.f;
	float NowVolume = 0.f;
};

UCLASS()
class AUTOMECHATRONIKER_API UTyreSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** Every frame: how much the tyres slide sideways or locked, how much the driven ones spin, how flat the flattest is (all 0 to 1), and the speed in cm/s. */
	void SetSlip(float Slide, float Spin, float Flat, float Speed);

protected:
	virtual bool HasSound() const override;
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FTyreMix Mix;
};

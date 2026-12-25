// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "EngineSound.generated.h"

/**
 * Mixes the engine from recordings of real ones (Art/Sounds): loops at eight different revs, all as long as a whole number of engine cycles.
 * Two neighbours always run in step and fade into each other, so it climbs through the revs without a break. Off the gas it is quieter and duller.
 */
struct FEngineMix
{
	/** Ignitions per second when it idles and at the red line. Times 30 = turns per minute (four cylinders) */
	static constexpr float Idling = 26.f;
	static constexpr float RedLine = 240.f;

	bool bOn = false;
	/** Ignitions per second */
	float Rate = Idling;
	/** How far the pedal is down, 0 to 1 */
	float Gas = 0.f;
	float Volume = 1.f;

	/** Adds this many 16 bit mono samples. */
	void Make(TArray<uint8>& Bytes, int32 NumSamples);
	/** Nothing to hear any more */
	bool IsQuiet() const { return !bOn && Running < 0.002f && StartAt < 0; }

private:
	bool bWasOn = false;
	/** The sample of the starter that comes next, -1 = it is not turning */
	int32 StartAt = -1;
	/** 0 = it stands still, 1 = it runs */
	float Running = 0.f;
	/** Counts the engine cycles (two turns each) */
	double Cycles = 0.0;
	float NowRate = Idling;
	float NowGas = 0.f;
	float NowVolume = 0.f;
	float Dull = 0.f;
};

UCLASS()
class AUTOMECHATRONIKER_API UEngineSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** Every frame: does it run, how fast does it turn (0 = idling, 1 = red line), and how far is the pedal down (0 to 1). Switched on, it starts first. */
	void SetEngine(bool bOn, float Revs, float Gas);

protected:
	virtual bool HasSound() const override { return !Mix.IsQuiet(); }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FEngineMix Mix;
};

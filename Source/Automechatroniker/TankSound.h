// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "TankSound.generated.h"

/** A tank: the engine all the time, the tracks when it moves. Two recordings that go round */
UCLASS()
class AUTOMECHATRONIKER_API UTankSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	bool bRuns = true;
	/** 0 = stands, 1 = as fast as it can */
	float Pace = 0.f;

protected:
	virtual double GetReach() const override { return 15000.0; }
	virtual bool HasSound() const override { return bRuns || Engine.Loud > 0.004f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice{ 87 };
	FSoundLoop Engine;
	FSoundLoop Tracks;
	float Dull = 0.f;
	float PaceNow = 0.f;
};

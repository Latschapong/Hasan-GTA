// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "HelicopterSound.generated.h"

/** The rotor: one recording that goes round, a little higher while the helicopter comes closer */
UCLASS()
class AUTOMECHATRONIKER_API UHelicopterSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** 0..1 */
	float Wanted = 1.f;
	/** 1 = as it was recorded */
	float Pace = 1.f;

protected:
	virtual double GetReach() const override { return 26000.0; }
	virtual bool HasSound() const override { return Wanted > 0.01f || Loop.Loud > 0.004f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice{ 117 };
	FSoundLoop Loop;
	/** What the air leaves of it: far away only the low beat arrives */
	float Dull = 0.f;
	float PaceNow = 1.f;
};

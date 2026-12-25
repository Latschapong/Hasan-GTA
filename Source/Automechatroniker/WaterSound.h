// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "WaterSound.generated.h"

/** The rushing of the water */
UCLASS()
class AUTOMECHATRONIKER_API UWaterSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** 0..1 */
	float Wanted = 0.f;

protected:
	virtual bool HasSound() const override { return Wanted > 0.01f || Loop.Loud > 0.004f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice{ 118 };
	FSoundLoop Loop;
};

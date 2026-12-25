// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "WaterSound.generated.h"

/** What rushes there */
enum class EHissingSound : uint8
{
	Water,
	/** The nozzle of a spray can */
	Spray,
	/** With his ears below the surface */
	Underwater,
	/** The back wheel of a bicycle that rolls by itself */
	Freewheel,
	/** The motor of an electric scooter */
	Motor,
	/** Around the ears of somebody who falls out of the sky */
	Wind
};

/** The rushing of the water, the hissing of a spray can, the world under water, or what a bicycle does */
UCLASS()
class AUTOMECHATRONIKER_API UWaterSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** 0..1 */
	float Wanted = 0.f;
	EHissingSound Recording = EHissingSound::Water;
	/** 1 = as it was recorded, less = deeper */
	float Pace = 1.f;

protected:
	virtual bool HasSound() const override { return Wanted > 0.01f || Loop.Loud > 0.004f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice{ 118 };
	FSoundLoop Loop;
};

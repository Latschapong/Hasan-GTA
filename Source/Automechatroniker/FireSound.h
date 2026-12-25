// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "FireSound.generated.h"

/** The crackling: one recording for everything that burns */
UCLASS()
class AUTOMECHATRONIKER_API UFireSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** 0..1, already weaker because of the distance */
	float Wanted = 0.f;

protected:
	virtual bool HasSound() const override { return Wanted > 0.01f || Loop.Loud > 0.004f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice{ 815 };
	FSoundLoop Loop;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "HasanEars.generated.h"

/** After an explosion close by there is only a high whistle for a while, and the world is far away. */
UCLASS()
class AUTOMECHATRONIKER_API UHasanEarsComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 0..1 */
	void Stun(float Strength);
	float GetRinging() const { return Ringing; }
	/** 1 = his head is under water */
	void SetMuffled(float NewMuffled) { Muffled = NewMuffled; }

protected:
	virtual bool HasSound() const override { return Ringing > 0.01f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	void SetWorldVolume(float NewVolume);

	float Ringing = 0.f;
	/** Follows Ringing sample by sample, without steps */
	float Loud = 0.f;
	double Tone = 0.0;
	float WorldVolume = 1.f;
	float Muffled = 0.f;
};

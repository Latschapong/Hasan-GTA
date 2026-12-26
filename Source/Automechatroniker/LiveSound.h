// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LiveSound.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/** A recording that goes round and round, at any speed (16 bit, mono) */
struct FSoundLoop
{
	double At = 0.0;
	float Loud = 0.f;

	/** The next sample. Pace: 1 = as it was recorded. Wanted: how loud it should get, softly */
	float Next(const TArray<uint8>& Samples, float Pace, float Wanted, FRandomStream& Random);

	/** The sound between two samples, Position from 0 to the number of samples */
	static float Read(const TArray<uint8>& Samples, double Position);
};

/**
 * A sound that is mixed while it plays, always a moment ahead of the loudspeaker, because it follows what the car does: tyres and engine.
 * The further away the player is, the quieter it gets.
 */
UCLASS(Abstract)
class AUTOMECHATRONIKER_API ULiveSoundComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveSoundComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	/** How far away one can still hear it (cm) */
	virtual double GetReach() const { return 6600.0; }
	/** Is there anything to hear, now or in a moment? */
	virtual bool HasSound() const { return false; }
	/** Adds this many samples (16 bit, mono). */
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) {}

private:
	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> Wave;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;
};

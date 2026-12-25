// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanInstinct.generated.h"

/**
 * The mechanic's instinct: for a few seconds everything else is slow, and Hasan sees at once where a thing breaks (and where people do).
 * Works on foot and behind the wheel. The bar refills by itself, and twice as fast for somebody who drives fast.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanInstinctComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanInstinctComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** On, if there is enough in the bar, or off */
	void Switch();
	void Stop() { bOn = false; }
	/** Something with a lot of caffeine */
	void Fill() { Part = 1.f; }
	bool IsOn() const { return bOn; }
	/** 0..1: what is left in the bar */
	float GetPart() const { return Part; }
	/** 0..1, softly: how much of it one can see */
	float GetShown() const { return Shown; }

	/** How fast the world still goes */
	static constexpr float Slowness = 0.35f;

private:
	float Part = 1.f;
	float Shown = 0.f;
	bool bOn = false;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CarWater.generated.h"

class AHasanCar;

/** A car in the lake: it floats for a moment, the heavy nose goes down first, the engine dies, and when it is full it sinks. */
UCLASS(ClassGroup = (Automechatroniker))
class AUTOMECHATRONIKER_API UCarWaterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Called by the car every frame, before its physics */
	void Update(float DeltaSeconds);

	/** The water is over the sills: no door opens any more, he has to climb out of the window */
	bool IsInDeepWater() const { return Under > 62.0; }
	/** 0 = dry inside, 1 = full */
	float GetFilled() const { return Filled; }

private:
	void ShowWater(float DeltaSeconds, const AHasanCar& Car, double Surface);

	/** How far its floor is below the surface (cm) */
	double Under = 0.0;
	float Filled = 0.f;
	/** Seconds that the engine has been swallowing water */
	float Choking = 0.f;
	bool bCoughed = false;
	float FoamPause = 0.f;
	float BubblePause = 0.f;
	/** Air that still comes up after it has gone down (seconds) */
	float AirLeft = 14.f;
	/** The camera is below the surface, 0..1 */
	float Murk = 0.f;
};

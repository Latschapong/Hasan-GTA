// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "HasanCarWheels.generated.h"

/** Front wheels: these steer. Values start from Epic's sports car template, softened a bit. */
UCLASS()
class AUTOMECHATRONIKER_API UHasanCarWheelFront : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UHasanCarWheelFront();
};

/** Rear wheels: these lock up with the handbrake, for SA-style handbrake turns. */
UCLASS()
class AUTOMECHATRONIKER_API UHasanCarWheelRear : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UHasanCarWheelRear();
};

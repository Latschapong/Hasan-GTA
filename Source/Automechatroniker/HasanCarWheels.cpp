// Grand Theft Automechatroniker

#include "HasanCarWheels.h"

UHasanCarWheelFront::UHasanCarWheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	bAffectedByHandbrake = false;
	bAffectedByEngine = true;
	MaxSteerAngle = 40.f;
	WheelRadius = 39.f;
	WheelWidth = 35.f;
	FrictionForceMultiplier = 3.f;
	CorneringStiffness = 1000.f;
	MaxBrakeTorque = 4500.f;
	SpringRate = 250.f;
	SpringPreload = 50.f;
	SuspensionMaxRaise = 8.f;
	SuspensionMaxDrop = 12.f;
}

UHasanCarWheelRear::UHasanCarWheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedBySteering = false;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
	MaxSteerAngle = 0.f;
	WheelRadius = 39.f;
	WheelWidth = 35.f;
	FrictionForceMultiplier = 3.f;
	CorneringStiffness = 1000.f;
	MaxBrakeTorque = 4500.f;
	MaxHandBrakeTorque = 6000.f;
	SpringRate = 250.f;
	SpringPreload = 50.f;
	SuspensionMaxRaise = 8.f;
	SuspensionMaxDrop = 12.f;
}

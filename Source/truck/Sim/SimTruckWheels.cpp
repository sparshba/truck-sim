#include "SimTruckWheels.h"

// Truck tires are ~105 cm diameter and carry several tonnes each,
// so springs and brake torques are much higher than the car template.

USimTruckWheelSteer::USimTruckWheelSteer()
{
	WheelRadius = 52.f;
	WheelWidth = 32.f;
	bAffectedBySteering = true;
	bAffectedByEngine = false;
	bAffectedByHandbrake = false;
	MaxSteerAngle = 40.f;
	CorneringStiffness = 2500.f;
	FrictionForceMultiplier = 3.f;

	SuspensionMaxRaise = 10.f;
	SuspensionMaxDrop = 12.f;
	SpringRate = 600.f;
	SpringPreload = 200.f;
	SuspensionDampingRatio = 0.6f;
	WheelLoadRatio = 0.6f;
	SweepShape = ESweepShape::Shapecast;

	MaxBrakeTorque = 12000.f;
}

USimTruckWheelDrive::USimTruckWheelDrive()
{
	WheelRadius = 52.f;
	WheelWidth = 50.f; // dual tires
	bAffectedBySteering = false;
	bAffectedByEngine = true;
	bAffectedByHandbrake = true;
	CorneringStiffness = 3000.f;
	FrictionForceMultiplier = 3.5f;

	SuspensionMaxRaise = 10.f;
	SuspensionMaxDrop = 12.f;
	SpringRate = 700.f;
	SpringPreload = 250.f;
	SuspensionDampingRatio = 0.6f;
	WheelLoadRatio = 0.6f;
	SweepShape = ESweepShape::Shapecast;

	MaxBrakeTorque = 15000.f;
	MaxHandBrakeTorque = 30000.f;
}

USimTrailerWheel::USimTrailerWheel()
{
	WheelRadius = 50.f;
	WheelWidth = 40.f;
	bAffectedBySteering = false;
	bAffectedByEngine = false;
	bAffectedByHandbrake = true;
	CorneringStiffness = 2500.f;
	FrictionForceMultiplier = 3.f;

	SuspensionMaxRaise = 10.f;
	SuspensionMaxDrop = 12.f;
	SpringRate = 700.f;
	SpringPreload = 250.f;
	SuspensionDampingRatio = 0.6f;
	WheelLoadRatio = 0.6f;
	SweepShape = ESweepShape::Shapecast;

	MaxBrakeTorque = 12000.f;
	MaxHandBrakeTorque = 25000.f; // parking brake when uncoupled
}

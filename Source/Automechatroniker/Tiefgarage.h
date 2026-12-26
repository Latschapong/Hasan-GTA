// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tiefgarage.generated.h"

class AHasanCharacter;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * The garage of house number 14 in Schlieren. In the corner at the back Hasan lives, between a car seat and a shower made of a garden hose.
 * The lamps have sensors: whoever walks below them has light. Whoever sneaks does not, and with the fuse out nobody has.
 */
UCLASS()
class AUTOMECHATRONIKER_API ATiefgarage : public AActor
{
	GENERATED_BODY()

public:
	ATiefgarage();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the middle of a flat, free place of 20 x 17 m. Yaw: out through the gate, towards the road, which should begin 4 m in front of it. */
	static ATiefgarage* Put(UWorld* World, const FVector& Ground, float Yaw);
	static ATiefgarage* Find(const UWorld* World);

	/** From here: the middle of the floor, X out through the gate, Y to the right */
	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	FVector ToLocal(const FVector& Place) const { return GetActorTransform().InverseTransformPosition(Place); }
	bool IsInside(const FVector& Place) const;

	/** The middle of a parking place on the floor. 0 to 6: on the right side seen from the back, 7 to 13: on the left. A car stands there with its nose to the lane. */
	FTransform GetBay(int32 Number) const;

	static constexpr int32 NumLamps = 4;
	bool IsLampOn(int32 Lamp) const { return HasPower() && LampTime[Lamp] > 0.f; }
	/** Is there light where this is? */
	bool IsLit(const FVector& Place) const;
	bool HasPower() const { return bPower; }
	void SetPower(bool bOn);

	/** On the lawn above the gate, where one can see everybody who comes and goes */
	FVector GetRoofPlace() const;

	static constexpr double HalfX = 950.0;
	static constexpr double HalfY = 800.0;
	static constexpr double High = 285.0;
	static constexpr double Roof = 45.0;
	static constexpr double HalfGate = 260.0;

private:
	virtual void BeginPlay() override;
	void AddWall(const FVector& Middle, const FVector& Half);
	bool IsAtFuses(const AHasanCharacter& Hasan) const;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Hall;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Home;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UPointLightComponent>> Lamps;

	/** In Hasan's corner */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> HomeLamp;

	/** Seconds until each lamp goes out again */
	float LampTime[NumLamps] = {};
	bool bPower = true;
};

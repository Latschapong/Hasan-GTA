// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TowCrane.generated.h"

class AHasanCar;
class AHasanCharacter;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A small crane on the back of a car. Its hook takes any other car by the bumper, lifts that axle, and the car rolls behind on the other one.
 * Hasan gets out, stands beside the hook and presses the button for things.
 */
UCLASS()
class AUTOMECHATRONIKER_API UTowCraneComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTowCraneComponent();

	/** The tow car of Garage Buenzli: white, open for Hasan, with the crane. Ground: the middle of the place on the ground */
	static AHasanCar* Make(UWorld* World, const FVector& Ground, float Yaw);
	static UTowCraneComponent* Of(const AHasanCar* Car);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The car on the hook, or null */
	AHasanCar* GetLoad() const { return Load.Get(); }
	/** It hangs, and one can drive off */
	bool IsUp() const { return Load.IsValid() && Lift >= 1.f; }
	/** End: 1 = by its front bumper, -1 = by the rear one */
	void Take(AHasanCar* Car, double End);
	/** Down with it, softly */
	void LetGo();
	/** The nearest car whose bumper the hook reaches. OutEnd: which one */
	AHasanCar* FindCar(double& OutEnd) const;
	/** Where the hook is, below the crane (in the world) */
	FVector GetHookPlace() const;

private:
	void Build();
	bool IsHere(const AHasanCharacter& Hasan) const;
	FString GetHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);
	void Pull(float DeltaSeconds);
	void Swing(float DeltaSeconds);
	AHasanCar* GetCar() const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Crane;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Hook;

	/** The orange lamps on the roof */
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Beacon;

	TWeakObjectPtr<AHasanCar> Load;
	double LoadEnd = 1.0;
	/** 0 = still on the ground, 1 = up */
	float Lift = 0.f;
	/** Where the bumper was when the hook took it, seen from this car */
	FVector TakenAt = FVector::ZeroVector;
	float ClankPause = 0.f;

	/** The free hook swings: how far it hangs back and to the side, and how fast that changes (cm) */
	FVector2D SwingWay = FVector2D(0.0, 0.0);
	FVector2D SwingSpeed = FVector2D(0.0, 0.0);
	FVector LastVelocity = FVector::ZeroVector;
	float BlinkTime = 0.f;
};

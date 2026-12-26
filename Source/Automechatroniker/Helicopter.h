// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Helicopter.generated.h"

class UBoxComponent;
class UHelicopterSoundComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USpotLightComponent;

/**
 * The police helicopter. It circles above the place where Hasan was last seen, and its searchlight follows him.
 * It only sees what the light shines on: roofs, trees and tunnels are in the way. It can be shot down.
 */
UCLASS(NotPlaceable, Transient)
class AUTOMECHATRONIKER_API AHelicopter : public AActor
{
	GENERATED_BODY()

public:
	AHelicopter();

	virtual void Tick(float DeltaSeconds) override;

	/** Comes flying from somewhere behind the houses to this place. */
	static AHelicopter* Send(UWorld* World, const FVector& Place);

	/** Where it should look: on him, or somewhere in a circle where he could be. */
	void Watch(const FVector& Place, const FVector& PlaceSpeed, double NewSearchRadius);
	/** Nothing to do any more: flies home and is gone. */
	void SendHome() { bGoesHome = true; }
	bool IsGoingHome() const { return bGoesHome; }
	bool IsFlying() const { return Health > 0.f; }

	/** Is this place in the light? Walls and roofs are not looked at. */
	bool IsLit(const FVector& Place) const;
	/** The middle of the lamp */
	FVector GetEye() const;
	/** Where the light meets the ground */
	const FVector& GetSpot() const { return Spot; }

	/** Power: of the bullet, as in FGunData */
	void TakeBullet(const FVector& Point, float Power);
	void TakeBlast(const FVector& Place, float Power, double Radius);
	void GetVisibleMeshes(TArray<UProceduralMeshComponent*>& OutMeshes) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UBoxComponent> Hull;

	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UProceduralMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UProceduralMeshComponent> Rotor;

	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UProceduralMeshComponent> TailRotor;

	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UProceduralMeshComponent> Lamp;

	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<USpotLightComponent> Light;

	/** The light in the hazy air: a flat strip that always turns to the camera */
	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UProceduralMeshComponent> Beam;

	/** The glare when the lamp shines into the camera */
	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UProceduralMeshComponent> Glare;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlareMaterial;

	UPROPERTY(VisibleAnywhere, Category = "Helicopter")
	TObjectPtr<UHelicopterSoundComponent> Sound;

	void BuildLight();
	void Fly(float DeltaSeconds);
	void Fall(float DeltaSeconds);
	void HitGround();
	void Lean(const FVector& Push, double WantedYaw, float DeltaSeconds);
	void UpdateLight(float DeltaSeconds);
	void Hurt(float Amount);
	/** Height of whatever is below this place: ground or roof */
	double FindGround(const FVector& Place, double From) const;

	FVector Speed = FVector::ZeroVector;
	/** Around its own axis while it falls (degrees per second) */
	double SpinSpeed = 0.0;

	FVector Focus = FVector::ZeroVector;
	FVector FocusSpeed = FVector::ZeroVector;
	/** 0 = it sees him */
	double SearchRadius = 0.0;
	float SearchTime = 0.f;
	FVector Spot = FVector::ZeroVector;
	double RoundAngle = 0.0;
	double WantedHeight = 0.0;
	float GroundPause = 0.f;

	float Health = 1.f;
	float SmokePause = 0.f;
	float RotorAngle = 0.f;
	float RotorPace = 1.f;
	/** Seconds since it hit the ground, or negative */
	float WreckTime = -1.f;
	bool bGoesHome = false;
};

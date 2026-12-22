// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Explosive.generated.h"

class UProceduralMeshComponent;

enum class EExplosiveKind : uint8
{
	Grenade,
	Flashbang,
	/** Sticks to what it hits until Hasan presses the button */
	Sticky,
	Rocket
};

/**
 * Something that flies out of Hasan's hand or out of the rocket launcher and goes off.
 * It flies by its own small calculation: the same at every frame rate, and it touches what can be seen, like the bullets.
 */
UCLASS()
class AUTOMECHATRONIKER_API AExplosive : public AActor
{
	GENERATED_BODY()

public:
	AExplosive();

	virtual void Tick(float DeltaSeconds) override;

	/** Velocity in cm/s. Thrower: who does not get hit by it on the first metres. */
	static AExplosive* Launch(UWorld* World, EExplosiveKind Kind, const FVector& Location, const FVector& Velocity, AActor* Thrower);

	/** Sets off all sticky bombs that stick somewhere. Returns how many. */
	static int32 SetOffStickies(UWorld* World);
	static int32 CountStickies(UWorld* World);

	/**
	 * An explosion: effects, sound, wrecked cars, loose parts that fly away, and Hasan too if he stands too close.
	 * Power: 1 = a grenade. Source: a car that blows up does not hit itself.
	 */
	static void Explode(UWorld* World, const FVector& Location, float Power, AActor* Source);

	/** The starting speed (cm/s) that takes something thrown from From to To in a flat curve, as far as his arm can throw. */
	static FVector FindThrow(const FVector& From, const FVector& To, double MaxSpeed);

private:
	void Fly(float DeltaSeconds);
	void GoOff();
	void Dazzle();

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<AActor> ThrownBy;

	EExplosiveKind Kind = EExplosiveKind::Grenade;
	FVector Speed = FVector::ZeroVector;
	FVector SpinAxis = FVector(0.0, 1.0, 0.0);
	float Spin = 0.f;
	/** Seconds until it goes off, negative = it waits */
	float Fuse = -1.f;
	float Age = 0.f;
	float NextTrail = 0.f;
	bool bResting = false;
	bool bStuck = false;
	bool bGone = false;
};

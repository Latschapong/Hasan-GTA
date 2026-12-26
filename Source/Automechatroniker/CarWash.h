// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CarWash.generated.h"

class UPointLightComponent;
class UProceduralMeshComponent;

/** Cousin Edi's car wash in Dietikon, with a shisha lounge, a phone repair shop and no customers. */
UCLASS()
class AUTOMECHATRONIKER_API ACarWash : public AActor
{
	GENERATED_BODY()

public:
	ACarWash();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the middle of a flat, free place of 25 x 21 m. Yaw: to the road, which should begin right at its edge. */
	static ACarWash* Put(UWorld* World, const FVector& Ground, float Yaw);
	static ACarWash* Find(const UWorld* World);

	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	/** On the ground in front of the table where he counts his money: here one stops the car */
	FVector GetDropPlace() const { return ToWorld(FVector(330.0, 120.0, 0.0)); }
	/** Beside the table, on the ground */
	FVector GetEdiPlace() const { return ToWorld(FVector(-250.0, 260.0, 0.0)); }
	FVector GetTablePlace() const { return ToWorld(FVector(-130.0, 330.0, 76.0)); }

private:
	virtual void BeginPlay() override;
	void AddWall(const FVector& Middle, const FVector& Half);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Place;

	/** The neon sign, and a lamp above the table */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Neon;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> TableLamp;

	float Buzz = 0.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaterJet.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UWaterSoundComponent;

/**
 * What comes out of the ground where a hydrant has been knocked off: a column of water as high as a house.
 * It lifts cars and throws people into the air. After a while the waterworks turn it off.
 */
UCLASS()
class AUTOMECHATRONIKER_API AWaterJet : public AActor
{
	GENERATED_BODY()

public:
	AWaterJet();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: where the hydrant stood. Seconds: until somebody turns it off. */
	static AWaterJet* Start(UWorld* World, const FVector& Ground, float Seconds = 50.f);

	/** How high it reaches now, without anything above it (cm) */
	double GetHeight() const;

private:
	/** Lifts what is above it. Returns how high the water gets, less if something is in the way. */
	double Lift(float DeltaSeconds);
	void Draw(double Reach);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Sound")
	TObjectPtr<UWaterSoundComponent> Sound;

	/** Puddle, column, drops, mist */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;

	float Age = 0.f;
	float Life = 50.f;
	/** As high as it got last time: it does not jump */
	double Smooth = 0.0;
	/** How wide the water splashes away under something (0..1) */
	double Blocked = 0.0;
};

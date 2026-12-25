// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/StrongObjectPtr.h"
#include "SpeedCamera.generated.h"

class AHasanCar;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * A grey cabinet beside the road that measures everybody who comes towards it. Too fast: it flashes and takes a real picture,
 * and the letter with that picture goes to whoever the car belongs to. Bullets blind it, and a car or a bomb takes it off its foot.
 */
UCLASS()
class AUTOMECHATRONIKER_API ASpeedCamera : public AActor
{
	GENERATED_BODY()

public:
	ASpeedCamera();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the place of its foot, beside the road. Yaw: towards the cars that come. Road: its name for the letter, may be empty. */
	static ASpeedCamera* Put(UWorld* World, const FVector& Ground, float Yaw, float LimitKmh, const FString& Road);

	/** Power: as in the guns' data, about 0.4 for a pistol. Point: in the world */
	void TakeHit(const FVector& Point, float Power);
	/** Off its foot, and away. */
	void KnockOver(const FVector& Push);

	bool IsBroken() const { return bBroken; }
	bool IsKnockedOver() const { return bGone; }
	/** Seconds since the last flash */
	float GetFlashAge() const { return FlashAge; }

	/** It lets people get away with so much (km/h). 34 in a 30 zone is too much. */
	static constexpr float Tolerance = 3.f;

private:
	virtual void BeginPlay() override;
	void Break(const FVector& Point);
	void Shoot(AHasanCar& Car, float Kmh);
	/** One black-and-white picture, right now */
	void TakePhoto(const FVector& Target);
	void UpdateFlash(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Foot;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Cabinet;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> Box;

	/** The white of the flash, in front of the glass */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Shine;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<USceneCaptureComponent2D> Eye;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShineMaterial;

	FString RoadName;
	float Limit = 50.f;
	float Hurt = 0.f;
	float FlashAge = 100.f;
	/** Not the same car again and again */
	float Pause = 0.f;
	bool bBroken = false;
	bool bGone = false;

	// ---- The picture is taken one frame after the flash went on ----
	TWeakObjectPtr<AHasanCar> Flashed;
	float FlashedKmh = 0.f;
	/** The last one it took, for the bill */
	TStrongObjectPtr<UTextureRenderTarget2D> LastPhoto;
};

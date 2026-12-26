// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "LockPicking.generated.h"

class ACameraActor;
class AHasanCharacter;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A door lock, seen from close up, with a pick in it. Turn the pick to somewhere, then try to turn the lock: the nearer the pick is to the right place, the further it turns.
 * Who forces it breaks the pick, and that makes a noise. Goes away by itself when he is through or has had enough.
 */
UCLASS()
class AUTOMECHATRONIKER_API ALockPicking : public AActor
{
	GENERATED_BODY()

public:
	ALockPicking();

	virtual void Tick(float DeltaSeconds) override;

	/** Lock: its middle, X points out to him. Ease: 0 = a safe door, 1 = a garden shed. OnNoise: how loud that was, 0..1 */
	static ALockPicking* Begin(AHasanCharacter& Hasan, const FTransform& Lock, float Ease, const TCHAR* Title, TFunction<void(float Loud)>&& OnNoise, TFunction<void(bool bOpen)>&& OnEnd);

	/** How far the lock can turn while the pick is this far off (degrees), 0..1 */
	static float FindLimit(float Off, float Ease);

private:
	void Finish(bool bOpen);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Core;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Pick;

	/** The torch of his phone */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Torch;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	TWeakObjectPtr<AHasanCharacter> Thief;
	TFunction<void(float)> TellNoise;
	TFunction<void(bool)> TellEnd;
	FListMenu Menu;

	float LockEase = 0.5f;
	/** Degrees, 0 = straight up. Where the pick is, and where it should be */
	float Angle = 0.f;
	float AngleSpeed = 0.f;
	float Right = 0.f;
	/** 0..1: how far the lock is turned */
	float Turned = 0.f;
	/** 0..1: how much the pick has suffered */
	float Strain = 0.f;
	/** Seconds until the next pick is in it */
	float PickPause = 0.f;
	float Time = 0.f;
	float ScratchPause = 0.f;
	bool bWasTurning = false;
	bool bOver = false;
	int32 Broken = 0;
	/** Seconds that the open lock is still to be seen, or below 0 */
	float OpenTime = -1.f;
};

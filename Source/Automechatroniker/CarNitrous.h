// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CarNitrous.generated.h"

class AHasanCar;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class UWaterSoundComponent;

/**
 * A small bottle of laughing gas behind the back seat. While it blows, the car gets a hard push, flames come out of the exhaust
 * and the picture tears at its edges. Four seconds and it is empty; then it takes its time to fill up again.
 */
UCLASS(ClassGroup = (Automechatroniker))
class AUTOMECHATRONIKER_API UCarNitrousComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void Fit(bool bNewFitted);
	bool IsFitted() const { return bFitted; }
	/** Somebody holds the button */
	void Press(bool bNewPressed) { bPressed = bNewPressed; }
	/** 0..1: what is left in the bottle */
	float GetTank() const { return Tank; }
	/** 0..1, softly: how hard it blows right now */
	float GetPush() const { return Push; }
	/** Too little for another burst, it has to fill up first */
	bool IsEmpty() const { return bEmpty; }

	/** Called by the car every frame, before its physics. bEngine: it runs and somebody has the foot on the gas */
	void Update(float DeltaSeconds, bool bEngine);

	/** In francs, with a man who asks no questions */
	static constexpr int32 Price = 950;

private:
	void MakeFlames();
	void DrawFlames(const AHasanCar& Car);

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Flames;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(Transient)
	TObjectPtr<UWaterSoundComponent> Hiss;

	bool bFitted = false;
	bool bPressed = false;
	bool bEmpty = false;
	bool bBlows = false;
	float Tank = 1.f;
	float Push = 0.f;
	/** Until the next flame shoots out of the pipe, and how long the last one was (0..1) */
	float BangPause = 0.f;
	float Bang = 0.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "CarElectrics.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USpotLightComponent;

enum class EHeadlights : uint8
{
	Off,
	Dipped,
	Full
};

/** Horn, alarm, headlights, brake lights and indicators of one car. */
UCLASS()
class AUTOMECHATRONIKER_API UCarElectricsComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** People in front of the car jump aside. */
	void SetHorn(bool bPressed);
	/** Off, dipped, full, and off again. */
	EHeadlights NextHeadlights();
	void SetHeadlights(EHeadlights New) { Headlights = New; }
	void SetBraking(bool bNewBraking) { bBraking = bNewBraking; }
	/** -1 = left, 1 = right, 0 = off. Blinks until it is called again. */
	void SetIndicator(int32 Side) { Indicator = FMath::Clamp(Side, -1, 1); }
	int32 GetIndicator() const { return Indicator; }

	/** Honks and flashes for a while. Some cars are too old to have one. */
	void StartAlarm();
	/** All indicators twice: somebody has opened it with the key */
	void Greet() { GreetTime = 1.1f; }
	void StopAlarm() { AlarmTime = 0.f; }
	bool IsAlarmOn() const { return AlarmTime > 0.f; }
	/** The same car always has one or never */
	bool HasAlarm() const;
	/** Burnt out */
	void Kill();

protected:
	virtual bool HasSound() const override;
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	enum ELampGroup { Front, Tail, SignalsLeft, SignalsRight, NumGroups };

	void MakeLamps();
	void ShowLamps();

	/** A soft shine in front of every lamp */
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Shine;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ShineMaterials;

	/** What the headlights throw on the road */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> Beams;

	FSoundLoop HornLoop;
	FRandomStream Dice;
	/** Every car has its own voice */
	float Pitch = 1.f;
	float HornTime = 0.f;
	float AlarmTime = 0.f;
	float GreetTime = 0.f;
	float NextWarning = 0.f;
	float NextComplaint = 0.f;
	EHeadlights Headlights = EHeadlights::Off;
	int32 Indicator = 0;
	float IndicatorTime = 0.f;
	bool bHorn = false;
	bool bBraking = false;
	bool bDead = false;
	/** What the lamps show right now, so that nothing is changed for no reason */
	float Shown[NumGroups] = { -1.f, -1.f, -1.f, -1.f };
};

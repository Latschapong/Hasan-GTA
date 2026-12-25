// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LiveSound.h"
#include "WeatherPlan.h"
#include "Weather.generated.h"

class ADayTime;
class AIslandMap;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

/** The rush of the rain, made while it plays. */
UCLASS()
class AUTOMECHATRONIKER_API URainSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** Rain: 0 to 1. Under a roof it is duller. */
	void SetRain(float NewRain, float NewRoof) { Rain = NewRain; Roof = NewRoof; }

protected:
	virtual bool HasSound() const override { return Rain > 0.01f || Loud > 0.001f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice = FRandomStream(7);
	float Rain = 0.f;
	float Roof = 0.f;
	float Loud = 0.f;
	float Muffle = 0.f;
	float Soft = 0.f;
	float Deep = 0.f;
	float Drop = 0.f;
};

/**
 * Rain, clouds and fog around the player. What falls where says WeatherPlan.
 * The streets get wet, puddles stay for a while after the rain. Console: auto.Weather rain, storm, clouds, fog, sun, or auto for the plan.
 */
UCLASS()
class AUTOMECHATRONIKER_API AWeather : public AActor
{
	GENERATED_BODY()

public:
	AWeather();

	void Setup(AIslandMap* InMap, ADayTime* InClock);
	virtual void Tick(float DeltaSeconds) override;

	static AWeather* Find(const UWorld* World);

	const FWeatherAt& GetWeather() const { return Now; }
	/** 0 = dry streets, 1 = puddles */
	float GetWetness() const { return Wetness; }
	/** For a saved game, after ADayTime::SetHoursSinceStart: the weather of that hour is there at once. */
	void Restore(float NewWetness);
	/** Stays until it is called again. Unset: back to the plan. */
	void Force(const TOptional<FWeatherAt>& NewWeather) { Forced = NewWeather; }

private:
	void MakeRain();
	void FindFog();
	bool IsUnderRoof(const FVector& Place) const;
	/** Tells the drops above which squares around the camera there is a roof. */
	void LookForRoofs(const FVector& Eye);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Drops;

	UPROPERTY(VisibleAnywhere, Category = "Sound")
	TObjectPtr<URainSoundComponent> Sound;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DropMaterial;

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	UPROPERTY(Transient)
	TObjectPtr<ADayTime> Clock;

	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	/** What the level gave it */
	float FogDensity = 0.02f;
	FLinearColor FogTint = FLinearColor::White;

	FWeatherAt Now;
	TOptional<FWeatherAt> Forced;
	float Wetness = 0.f;
	float Roof = 0.f;
	float NextLook = 0.f;
	bool bUnderRoof = false;
	bool bFirst = true;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayTime.generated.h"

class AIslandMap;
class AStreetThings;
class UDirectionalLightComponent;
class UPostProcessComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USkyLightComponent;

/**
 * The clock of the game. A day takes 48 minutes, as in GTA.
 *
 * It moves the sun of the level over the sky (at night the same light is the moon) and switches on windows and street lamps
 * one after the other. Console: auto.Time 21.5 sets the clock, auto.DayLength 48 the minutes of a whole day (0 stops the clock).
 */
UCLASS()
class AUTOMECHATRONIKER_API ADayTime : public AActor
{
	GENERATED_BODY()

public:
	ADayTime();

	void Setup(AIslandMap* InMap, AStreetThings* InStreets);
	virtual void Tick(float DeltaSeconds) override;

	/** Null in worlds without the island. */
	static ADayTime* Find(const UWorld* World);

	/** 0 to 24 */
	double GetHour() const { return Hour; }
	void SetHour(double NewHour);
	/** Since midnight before the game began */
	double GetHoursSinceStart() const { return Day * 24.0 + Hour; }
	/** For a saved game. The weather comes from this too, see WeatherPlan. */
	void SetHoursSinceStart(double Hours);
	/** 0 = blue sky, 1 = grey. Takes the light from the sun and the stars. */
	void SetClouds(float NewClouds) { Clouds = NewClouds; }
	/** 0 by day, 1 at night */
	float GetDarkness() const { return Darkness; }
	/** "21:34" */
	FString GetClock() const;

	/** Minutes for a whole day. 0: the clock stands still. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time")
	float DayMinutes = 48.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time")
	float StartHour = 10.f;

private:
	void FindSun();
	void MakeStars();
	void Show();
	/** Closes the clouds of the level and swaps sunlight for light from the whole sky. */
	void ShowSky();

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPostProcessComponent> Exposure;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Stars;

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	UPROPERTY(Transient)
	TObjectPtr<AStreetThings> Streets;

	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	/** What the level gave it */
	float SunIntensity = 10.f;
	FLinearColor SunColor = FLinearColor::White;

	TWeakObjectPtr<USkyLightComponent> Sky;
	float SkyIntensity = 1.f;

	/** The clouds of the level */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudLook;
	float ClearCoverage = -0.2f;
	float ShownClouds = -1.f;

	double Hour = 10.0;
	int32 Day = 0;
	float Clouds = 0.f;
	float Darkness = 0.f;
	float NextShow = 0.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanDrunk.generated.h"

class AHasanCharacter;

/**
 * What beer does to Hasan. The first two only make him cheerful. Then the camera begins to sway, he walks in curves,
 * stumbles over kerbs, and the car does not go where he wants it to. Whoever sees him drive like that phones the police.
 * It wears off by itself, about one beer per hour.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanDrunkComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanDrunkComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 1 = one bottle */
	void Drink(float Beers);
	/** Sober at once: slept, or he woke up in the garage */
	void SleepItOff() { Beers = 0.f; }
	float GetBeers() const { return Beers; }

	/** 0 = nobody notices anything, 1 = he does not find his own trouser pockets */
	float GetLevel() const { return Level; }
	/** Where his legs take him when he wants to go there. In: the stick, in the world */
	FVector BendWay(const FVector& Stick) const;
	/** Added to the steering wheel, -1..1 */
	float GetSteerError() const;
	/** How the picture sways (degrees) */
	FRotator GetSway(float Much = 1.f) const;
	/** The colours part ways at the edges of the picture, 0..5 */
	float GetFringe() const { return 4.5f * FMath::Square(Level); }
	/** Seconds that he sways already: everything that shows it uses the same clock */
	float GetTime() const { return Time; }

protected:
	virtual void BeginPlay() override;

private:
	/** Kerbs and steps, which are higher than they look */
	void WatchFeet(float DeltaTime);
	/** Who sees him drive? */
	void WatchRoad(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	/** In his blood */
	float Beers = 0.f;
	/** On the way there */
	float Swallowed = 0.f;
	float Level = 0.f;
	float Time = 0.f;
	double LastHour = -1.0;
	double LastHeight = 0.0;
	double Climbed = 0.0;
	float StumblePause = 0.f;
	float SeenPause = 6.f;
	float TalkPause = 10.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrafficLines.h"
#include "Traffic.generated.h"

class AHasanCar;
class AHasanCharacter;
class AIslandMap;
class UCitizenBodyComponent;

/**
 * The traffic on the island: real cars that drive by themselves around the player.
 *
 * They follow the right lane, give way, queue, drive around parked cars and honk at whoever stands in the way
 * (see FTrafficDrivers). Hasan can crash into them and take them: then they are cars like any other.
 */
UCLASS()
class AUTOMECHATRONIKER_API ATraffic : public AActor
{
	GENERATED_BODY()

public:
	ATraffic();

	void Setup(AIslandMap* InMap, const TSharedPtr<FIslandData>& InData);

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world, or null without the island. */
	static ATraffic* Find(const UWorld* World);

	/** For cars that somebody else steers, such as the police: a place on the ground in a lane, turned the way the lane goes. Near in the world, distances in metres. */
	bool FindPlaceOnLane(const FVector& Near, double Nearest, double Furthest, FTransform& Out);
	/** The quickest way along the lanes, in the world. Paces: how fast one can drive at each point, in cm/s. False if there is none. */
	bool FindRoute(const FVector& From, const FVector& Facing, const FVector& To, TArray<FVector>& OutPoints, TArray<float>& OutPaces) const;

	/** The road under a car: how fast one may drive there (km/h) and its name. False if there is none within a few metres. */
	bool FindLimit(const FVector& Place, const FVector& Facing, float& OutKmh, FString& OutName) const;

	/** How many cars drive around at the same time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	int32 MaxCars = 24;

	/** New cars appear between these distances (metres), and further away if somebody could see it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float NearestStart = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float FurthestStart = 270.f;

	/** Cars further away than this drive somewhere else. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float ForgetDistance = 310.f;

private:
	/** What belongs to the driver with the same number in Drivers. */
	struct FTrafficCar
	{
		TWeakObjectPtr<AHasanCar> Car;
		TWeakObjectPtr<UCitizenBodyComponent> Body;
		int32 Kind = 0;
		int32 Look = 0;
		/** Seconds until the driver has got over a crash */
		float Shock = 0.f;
		float Lost = 0.f;
		float HornTime = 0.f;
		float HornPause = 0.f;
		bool bHurt = false;
	};

	void UpdateCars(const FVector& Viewer, float DeltaSeconds);
	/** Adds a car, or moves one that is far away. */
	void AddCar(const FVector& Viewer);
	bool PutOnRoad(int32 Index, const FVector& Viewer, bool bNew);
	/** The driver is gone, and the car stays where it is. */
	void Leave(int32 Index);
	void Forget(int32 Index);
	/** After a crash: the driver gets out and has something to say. */
	void StepOut(AHasanCar& Car, int32 Kind, int32 Look, AActor* Culprit);
	/** Hasan takes the car: the driver becomes a real person in the seat, and he drags them out. */
	void HandOver(AHasanCar& Car, int32 Kind, int32 Look);
	void ShowBody(FTrafficCar& Entry, bool bShow);
	bool CanSee(const FVector& Place) const;
	FVector WorldPlace(const FVector& MapPlace) const;
	/** Directions and speeds, cm to metres */
	FVector2D MapWay(const FVector& World) const;

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	TSharedPtr<FIslandData> Data;
	FTrafficLanes Lanes;
	FTrafficDrivers Drivers;
	TArray<FTrafficCar> Cars;
	/** Cars without a driver that came from the traffic */
	TArray<TWeakObjectPtr<AHasanCar>> Left;
	FRandomStream Dice;
	float NextStart = 0.f;
	float NextReport = 30.f;
	int32 NumKnocks = 0;
	bool bFirstCars = true;
};

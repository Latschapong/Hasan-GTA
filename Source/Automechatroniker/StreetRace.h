// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Mission.h"
#include "StreetRace.generated.h"

class AHasanCar;
class AMate;

/** Where they meet, and where the race goes. The race itself is a mission: see FStreetRace in the cpp */
UCLASS()
class AUTOMECHATRONIKER_API AStreetRace : public AActor
{
	GENERATED_BODY()

public:
	AStreetRace();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Name: for the saved game and the screen, never changes. Ground, Yaw: where the one with the money stands and looks, beside the road.
	 * Start: on the road, in the middle of the lane, turned along it; 25 m behind it have to be free. Checkpoints: on the road, in this order, and the
	 * last one is the finish line; the way between them comes from APolice::FindWay. Laps: how often all of them
	 */
	static AStreetRace* Put(UWorld* World, const FString& Name, const FVector& Ground, float Yaw, const FTransform& Start, const TArray<FVector>& Checkpoints, int32 Laps);
	static AStreetRace* FindNearest(const UWorld* World);

	const FString& GetRaceName() const { return RaceName; }
	const FTransform& GetStart() const { return StartPlace; }
	const TArray<FVector>& GetCheckpoints() const { return Checkpoints; }
	int32 GetLaps() const { return Laps; }
	/** After the race: stops, and is gone when nobody looks */
	void SendHome(AHasanCar* Car, AMate* Driver);
	AMate* GetHost() const { return Host.Get(); }

private:
	FString RaceName;
	FTransform StartPlace = FTransform::Identity;
	TArray<FVector> Checkpoints;
	int32 Laps = 1;
	/** She holds the money */
	TWeakObjectPtr<AMate> Host;
	TArray<TPair<TWeakObjectPtr<AHasanCar>, TWeakObjectPtr<AMate>>> Leaving;
};

namespace StreetRaces
{
	void AddAll(TArray<TSharedRef<FMission>>& Missions);
}

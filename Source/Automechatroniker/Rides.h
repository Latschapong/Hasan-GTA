// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "CarPilot.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "Rides.generated.h"

class AHasanCar;
class AHasanCharacter;
class AMate;
class AMissions;
class AStreetBin;

enum class ERideKind : uint8
{
	/** Costs money, knows the rules, and one can skip the way */
	Taxi,
	/** Costs nerves */
	Kevin
};

/** Somewhere one can be brought to */
struct FRideGoal
{
	FString Name;
	FVector Place = FVector::ZeroVector;
};

/**
 * Hasan is driven: by a taxi that he has called or waved down, or by Kevin, who drives far too fast and hits every bin.
 * He gets in on the right, chooses a place from a list, and then he can look out of the window, change the radio, or shoot.
 */
UCLASS()
class AUTOMECHATRONIKER_API ARides : public AActor
{
	GENERATED_BODY()

public:
	ARides();

	virtual void Tick(float DeltaSeconds) override;

	static ARides* Get(UWorld* World);
	static ARides* Find(const UWorld* World);

	/** By phone. Returns what they write back */
	const TCHAR* Order(ERideKind Kind);
	/** Somebody is on the way to him, waits or drives him */
	bool IsBusy() const { return Step != EStep::None && Step != EStep::Cruise && Step != EStep::Leaves; }
	/** Drives him right now, and this way: for the maps. Empty: does not */
	const TArray<FVector>& GetRoute() const { return Pilot.Points; }

	/** Large maps add their own places: towns, stations, and the point that the player has set, which should come first. */
	static void SetGoalFinder(const TFunction<void(const UWorld* World, const FVector& Here, TArray<FRideGoal>& OutGoals)>& Finder);

	static int32 GetPrice(double Metres);

protected:
	virtual void BeginPlay() override;

private:
	enum class EStep : uint8
	{
		None,
		/** A free taxi that just drives around */
		Cruise,
		Comes,
		Waits,
		/** He sits, and says where to */
		Asks,
		Drives,
		/** Stops, and then he gets out */
		Stops,
		Leaves
	};

	bool Bring(ERideKind NewKind, double Nearest, double Furthest);
	void Clear();
	/** Nobody drives this car any more */
	void GiveUp();
	/** Hasan drags him out and takes the taxi */
	void LoseCar(AHasanCar& Taken);
	bool PlanTo(const FVector& Goal);
	void DriveRandomly(float DeltaSeconds);
	void Come(AHasanCharacter& Hasan, float DeltaSeconds);
	void ShowGoals(AHasanCharacter& Hasan);
	void DescribeGoal(const AHasanCharacter& Hasan);
	void Ask(AHasanCharacter& Hasan);
	void Begin(AHasanCharacter& Hasan);
	void Ride(AHasanCharacter& Hasan, float DeltaSeconds);
	/** Kevin looks for bins, and finds them. True: has one in front of him */
	bool ChaseBin(float DeltaSeconds);
	void SkipRide(AHasanCharacter& Hasan);
	void Pay(AHasanCharacter& Hasan, int32 Francs);
	void StopHere();
	void Say(const TCHAR* Name, TArrayView<const struct FTalkLine> Lines);
	bool IsFar(double Distance) const;
	bool CanWave(const AHasanCharacter& Hasan) const;
	bool IsTaxi() const { return Kind == ERideKind::Taxi; }

	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AHasanCar> Car;
	TWeakObjectPtr<AMate> Driver;
	ERideKind Kind = ERideKind::Taxi;
	EStep Step = EStep::None;
	/** Seconds in this step */
	float StepTime = 0.f;
	FCarPilot Pilot;
	FVector Goal = FVector::ZeroVector;
	float RoutePause = 0.f;
	FListMenu Menu;
	TArray<FRideGoal> Goals;
	/** Metres of the whole way, and what it costs */
	double Metres = 0.0;
	int32 Price = 0;
	bool bHurry = false;
	bool bHonked = false;
	/** He has pressed the button to get out, or the driver wants him to */
	bool bThrownOut = false;
	float NearPolice = 0.f;
	float LinePause = 0.f;
	int32 Topic = 0;

	TWeakObjectPtr<AStreetBin> Bin;
	float BinPause = 0.f;
	int32 NumBins = 0;
	/** Seconds until the next taxi comes along by itself */
	float CruisePause = 20.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Mission.h"

class AHasanCar;
class AJobBoard;
class AMate;
class UProceduralMeshComponent;

/** What the four papers on the board in front of the garage are about. Each one begins at its paper, and can be done again and again. */
namespace GarageJobs
{
	void AddAll(TArray<TSharedRef<FMission>>& Missions);
}

/** What all of them share: people who wait at the side of a road, and a very small wage. */
class FGarageJob : public FMission
{
public:
	virtual int32 GetNumParts() const override { return 1; }
	virtual bool IsJob() const override { return true; }
	virtual bool FindStart(UWorld& World, FVector& OutPlace) const override;
	virtual void Enter(int32 Part, bool bFresh) override;
	virtual void CleanUp(bool bPassed) override;

protected:
	explicit FGarageJob(int32 InCard) : Card(InCard) {}

	/** The job begins, everything of the last time is gone */
	virtual void Begin() = 0;

	/** Somebody waits beside a road. Not there yet if Hasan is still far away: the ground may not be there either */
	struct FStop
	{
		/** On the road, and which way the lane goes */
		FTransform Road;
		/** Beside it, where people stand */
		FVector Walk = FVector::ZeroVector;
		int32 Who = 0;
		TWeakObjectPtr<AMate> Customer;
	};

	AJobBoard* GetBoard() const;
	/** A place in the yard, on the ground */
	FVector AtYard(double X, double Y) const;
	float GetYardYaw() const;
	/** Metres from Near, as the bird flies. Takes what there is if the map is too small. False: there are no roads */
	bool FindStop(const FVector& Near, double Low, double High, FStop& Out) const;
	/** Puts the customer there as soon as Hasan comes near. False: cannot be helped any more, and the job is over */
	bool UpdateStop(FStop& Stop);
	/** Walks away and is gone after a while */
	void SendAway(FStop& Stop) const;
	static const TCHAR* GetCustomerName(const FStop& Stop);

	/** One of these, for the voices with its number */
	void Say(const TCHAR* Name, TArrayView<const FTalkLine> Lines);
	/** Notes how hard he drives the car he is in: speed lost in a crash since the last question (cm/s) */
	float TakeKnock() const;
	/** Pays Francs, a bit more for every few shifts he has done, and says why it is so little */
	void Finish(int32 Francs, const TCHAR* Extra);

	int32 Card = 0;
	/** Seconds that are left. Below 0: as long as he wants */
	float TimeLeft = -1.f;
	bool TickClock(float DeltaSeconds, const TCHAR* TooLate);

private:
	TArray<TWeakObjectPtr<AMate>> Everybody;
};

/** Pneu + Pizza: three boxes, three doors, one clock. The pizza remembers every crash. */
class FPizzaJob : public FGarageJob
{
public:
	FPizzaJob() : FGarageJob(0) {}
	virtual const TCHAR* GetName() const override { return TEXT("JobPizza"); }
	virtual const TCHAR* GetTitle() const override { return TEXT("Pizza round, 3 doors"); }
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void Begin() override;

private:
	void NextDoor();
	void HandOver(float DeltaSeconds);

	static constexpr int32 NumDoors = 3;
	int32 Door = 0;
	FStop Stop;
	/** 0 = as from the oven, 1 = soup */
	float Shaken = 0.f;
	int32 Tips = 0;
	/** Seconds since he began to hand it over, or below 0 */
	float Handing = -1.f;
	bool bButton = false;
	TWeakObjectPtr<UProceduralMeshComponent> Box;
};

/** Two passengers who wanted a real taxi. */
class FTaxiJob : public FGarageJob
{
public:
	FTaxiJob() : FGarageJob(1) {}
	virtual const TCHAR* GetName() const override { return TEXT("JobTaxi"); }
	virtual const TCHAR* GetTitle() const override { return TEXT("Taxi, 2 trips"); }
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void Begin() override;

private:
	void NextTrip();

	static constexpr int32 NumTrips = 2;
	int32 Trip = 0;
	FStop Stop;
	FStop Goal;
	bool bRides = false;
	/** 1 = happy, 0 = never again */
	float Mood = 1.f;
	int32 Tips = 0;
	float ChatPause = 0.f;
	/** This one closes their eyes when it goes fast */
	bool bAfraid = false;
};

/** A car has broken down. The crane brings it to the garage. */
class FTowJob : public FGarageJob
{
public:
	FTowJob() : FGarageJob(2) {}
	virtual const TCHAR* GetName() const override { return TEXT("JobTow"); }
	virtual const TCHAR* GetTitle() const override { return TEXT("Fetch a broken-down car"); }
	virtual void Tick(float DeltaSeconds) override;
	virtual void CleanUp(bool bPassed) override;

protected:
	virtual void Begin() override;

private:
	FStop Stop;
	TWeakObjectPtr<AHasanCar> Truck;
	TWeakObjectPtr<AHasanCar> Broken;
	bool bGreeted = false;
	bool bHooked = false;
	float DamageBefore = 0.f;
	float SmokePause = 0.f;
};

/** Three things to repair on one car. Hold the button, and let go when it clicks: too tight, and the bolt is off. */
class FRepairJob : public FGarageJob
{
public:
	FRepairJob() : FGarageJob(3) {}
	virtual const TCHAR* GetName() const override { return TEXT("JobRepair"); }
	virtual const TCHAR* GetTitle() const override { return TEXT("Repairs, 1 car"); }
	virtual void Tick(float DeltaSeconds) override;
	virtual void CleanUp(bool bPassed) override;

protected:
	virtual void Begin() override;

private:
	enum class EFault : uint8
	{
		Tyre,
		Engine,
		Exhaust,
		Num
	};

	struct FFault
	{
		EFault Kind = EFault::Tyre;
		int32 Wheel = 0;
		/** Bolts that are still loose */
		int32 Bolts = 2;
	};

	/** Where the fault is, and where one stands to reach it (in the world) */
	FVector GetFaultPlace(const FFault& Fault, bool bStand) const;
	int32 FindFaultHere() const;
	FString GetHint() const;
	void Tighten(float DeltaSeconds);

	TWeakObjectPtr<AHasanCar> Client;
	TArray<FFault> Faults;
	bool bButton = false;
	int32 WorksOn = -1;
	/** 0..1, and it clicks somewhere between */
	float Torque = 0.f;
	float ClickAt = 0.7f;
	bool bClicked = false;
	/** He has to let go before the next bolt */
	bool bWaitsForRelease = false;
	int32 Snapped = 0;
	float SmokePause = 0.f;
	float RatchetPause = 0.f;
};

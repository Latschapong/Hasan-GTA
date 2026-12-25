// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Police.generated.h"

class ACitizen;
class AHasanCar;
class AHasanCharacter;
class AOfficer;
class ASpikes;
class AHelicopter;
class AArmyTank;

enum class ECrime : uint8
{
	/** A fist fight */
	Fight,
	/** Points a gun at people, or takes somebody hostage */
	Gun,
	Shot,
	Theft,
	RunOver,
	Blast,
	Kill,
	OfficerHurt,
	OfficerKilled,
	Num
};

/** Somebody of the police who looks for Hasan, for the minimap */
struct FPoliceEye
{
	FVector Place = FVector::ZeroVector;
	/** Where they look */
	FVector Way = FVector::ForwardVector;
	/** How far they recognise him (cm) */
	double Reach = 0.0;
	bool bCar = false;
	/** The helicopter: Place is where its light meets the ground, Reach how wide it is */
	bool bAir = false;
};

/** A free place on a lane, Nearest to Furthest METRES from Near. Out: on the road, turned along the lane. */
using FPoliceFindPlace = TFunction<bool(const FVector& Near, double Nearest, double Furthest, FTransform& Out)>;
/** The way along the roads: a point every one or two metres, and how fast one may go there (cm/s). */
using FPoliceFindRoute = TFunction<bool(const FVector& From, const FVector& Facing, const FVector& To, TArray<FVector>& OutPoints, TArray<float>& OutPaces)>;

/** Is something above this place that nobody can look through, but that has no collision? The crown of a tree. */
using FPoliceIsCovered = TFunction<bool(const FVector& Place)>;

/** One patrol car with its people */
struct FPatrol
{
	TWeakObjectPtr<AHasanCar> Car;
	TArray<TWeakObjectPtr<AOfficer>> OnFoot;
	int32 Inside = 0;
	/** How many have gone to work: every second car tries to stop him from the front */
	int32 Number = 0;

	TArray<FVector> Points;
	TArray<float> Paces;
	int32 Next = 0;
	FVector Goal = FVector::ZeroVector;
	bool bHasGoal = false;
	float RoutePause = 0.f;

	float Age = 0.f;
	float StuckTime = 0.f;
	float ReverseTime = 0.f;
	float ReverseSteer = 0.f;
	/** Something is in the way of the direct line: seconds until they try it again */
	float WallTime = 0.f;
	float LookPause = 0.f;
	float StillTime = 0.f;
	float OutPause = 0.f;
	bool bInView = false;
	bool bDone = false;
	/** Stands across the road */
	bool bBlock = false;
};

/**
 * The police: who saw what, who phones, how badly they want Hasan, and where they think he is.
 * Nobody saw it = nothing happens. A witness has to finish the call first. The officers only know what one of them sees.
 */
UCLASS()
class AUTOMECHATRONIKER_API APolice : public AActor
{
	GENERATED_BODY()

public:
	APolice();

	virtual void Tick(float DeltaSeconds) override;

	static APolice* Get(UWorld* World);
	static APolice* Find(const UWorld* World);

	/** Whoever knows the roads tells how to find a way. bOnlyIfNone: does not replace somebody else's. */
	void SetRoads(const FPoliceFindPlace& NewFindPlace, const FPoliceFindRoute& NewFindRoute, bool bOnlyIfNone = false);
	/** Others may ask too: see FPoliceFindPlace. False: nobody knows the roads here, or there is no free place */
	bool FindRoad(const FVector& Near, double Nearest, double Furthest, FTransform& Out) const { return FindPlace && FindPlace(Near, Nearest, Furthest, Out); }

	/** The way along the roads, see FPoliceFindRoute */
	bool FindWay(const FVector& From, const FVector& Facing, const FVector& To, TArray<FVector>& OutPoints, TArray<float>& OutPaces) const { return FindRoute && FindRoute(From, Facing, To, OutPoints, OutPaces); }

	/** Whoever has trees tells where they are. Roofs and tunnels are found without it. */
	void SetCover(const FPoliceIsCovered& NewIsCovered) { IsCovered = NewIsCovered; }

	/** Hasan did something. Who has seen it? Victim: does not count as a witness if dead. */
	void NoteCrime(ECrime Kind, const FVector& Place, const ACitizen* Victim);
	/** An alarm system has phoned: somebody breaks in there. One star at least */
	void TakeAlarm(const FVector& Place);
	/** Somebody on the internet has written where he is. They look there from now on. */
	void TakeTip(const FVector& Place);
	/** For a while they shoot, no matter how many stars. */
	void AllowShooting(float Seconds) { ShootTime = FMath::Max(ShootTime, Seconds); }
	/** An officer has him by the arm. Called all the time while it lasts. */
	void HoldHim(float DeltaSeconds);
	/** Everything is forgotten, and everybody goes home. */
	void EndHunt();
	/** Nobody sees or phones anything: for pictures of something else */
	void SetOnHoliday(bool bNewHoliday) { bHoliday = bNewHoliday; EndHunt(); }
	/** For tests: so many stars at once. */
	void SetStars(int32 Num);
	/** Two patrol cars, their officers and a strip of nails across the road. Place: in the middle of the lane, Way: where he comes from and drives to */
	void PutRoadblock(const FVector& Place, const FVector& Way);

	// ---- How things stand ----
	/** 0 to 6 */
	int32 GetStars() const { return Stars; }
	/** One of them sees him right now. Otherwise they search. */
	bool IsSeen() const { return Stars > 0 && SinceSeen < 0.6f; }
	/** 0..1: at 1 they give up */
	float GetEscapePart() const;
	/** 0..1: how far the arrest is */
	float GetArrestPart() const { return FMath::Clamp(HoldTime / HoldLength, 0.f, 1.f); }
	const FVector& GetLastPlace() const { return LastPlace; }
	/** The circle they search. False if there is nothing to show: nobody looks for him, or they see him. */
	bool GetSearch(FVector& OutMiddle, double& OutRadius) const;
	/** Everybody who could see him, for the minimap */
	void GetEyes(TArray<FPoliceEye>& OutEyes) const;
	bool MayShoot() const;
	/** Would they know him from here? Knows about the car they look for, crouching, and walls. */
	bool Recognises(const FVector& Eye, const FVector& Way, double Reach) const;
	/** Where he really is: only ask this while somebody sees him */
	const FVector& GetHisPlace() const { return HisPlace; }
	const FVector& GetHisSpeed() const { return HisSpeed; }
	/** The car he sits in, or null */
	AHasanCar* GetHisCar() const { return HisCar.Get(); }
	AHelicopter* GetHelicopter() const { return Helicopter.Get(); }
	int32 GetNumPatrols() const { return Patrols.Num(); }

private:
	void AddHeat(float Points);
	void SetSeen();
	void FindWitnesses(ECrime Kind, const FVector& Place, const ACitizen* Victim, float Points);
	void UpdateCalls(float DeltaSeconds);
	void UpdateSearch(float DeltaSeconds);
	void UpdatePatrols(float DeltaSeconds);
	void UpdateHelicopter(float DeltaSeconds);
	void UpdateTanks(float DeltaSeconds);
	void SendPatrol();
	/** Two cars and a strip of nails across the road, somewhere in front of him. False: found no place */
	bool BuildRoadblock();
	/** A patrol car on the road, ready to go. Null if that does not work. */
	AHasanCar* MakePatrol(const FVector& Road, double Yaw, bool bCrew);
	/** Returns false if this patrol is history. */
	bool UpdatePatrol(FPatrol& Patrol, float DeltaSeconds);
	void Drive(FPatrol& Patrol, AHasanCar& Car, float DeltaSeconds);
	/** Finds the way to the goal again if it is time. False: there is none */
	bool PlanRoute(FPatrol& Patrol, const AHasanCar& Car, const FVector& Goal, float DeltaSeconds);
	/** Gas, brakes and steering towards a point at this pace (cm/s) */
	void Steer(FPatrol& Patrol, AHasanCar& Car, const FVector& Aim, double Pace, const AHasanCar* Prey, float DeltaSeconds);
	void LetOut(FPatrol& Patrol, AHasanCar& Car);
	bool IsWallBetween(const FVector& From, const FVector& To) const;
	void Remove(FPatrol& Patrol);

	TWeakObjectPtr<AHasanCharacter> Hasan;
	FVector HisPlace = FVector::ZeroVector;
	FVector HisSpeed = FVector::ZeroVector;
	TWeakObjectPtr<AHasanCar> HisCar;
	/** The one from the description. In another one they do not recognise him from far away */
	TWeakObjectPtr<AHasanCar> KnownCar;
	bool bKnownOnFoot = true;

	int32 Stars = 0;
	/** The most since they began to look for him */
	int32 MostStars = 0;
	float Heat = 0.f;
	float SinceSeen = 1000.f;
	/** Seconds without anybody seeing him, while they are looking */
	float Hidden = 0.f;
	float HuntTime = 0.f;
	FVector LastPlace = FVector::ZeroVector;
	FVector LastWay = FVector::ZeroVector;
	float ShootTime = 0.f;
	static constexpr float HoldLength = 1.5f;
	float HoldTime = 0.f;
	float SinceHeld = 100.f;
	bool bWasDown = false;
	bool bHoliday = false;

	// ---- Witnesses ----
	/** What they would tell */
	float Pending = 0.f;
	FVector PendingPlace = FVector::ZeroVector;
	float PendingTime = 0.f;
	float CallPause = 0.f;
	TArray<TWeakObjectPtr<ACitizen>> Witnesses;
	TArray<TWeakObjectPtr<ACitizen>> Callers;
	float CrimeTimes[static_cast<int32>(ECrime::Num)] = {};

	TArray<FPatrol> Patrols;
	int32 NumSent = 0;
	float SendPause = 0.f;
	float BlockPause = 6.f;
	TArray<TWeakObjectPtr<ASpikes>> Strips;

	// ---- The helicopter ----
	TWeakObjectPtr<AHelicopter> Helicopter;
	float HelicopterPause = 0.f;
	bool bHelicopterSees = false;

	// ---- The army ----
	TArray<TWeakObjectPtr<AArmyTank>> Tanks;
	float TankPause = 5.f;

	FPoliceFindPlace FindPlace;
	FPoliceFindRoute FindRoute;
	FPoliceIsCovered IsCovered;
	bool bRoadsAreSpare = false;
};

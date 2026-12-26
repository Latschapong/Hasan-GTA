// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Velo.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;

/** What there is to ride */
enum class EVelo : uint8
{
	/** The black bicycle of the Swiss army: heavy, one gear, cannot be killed */
	Army,
	/** A mountain bike: faster and lighter */
	Trail,
	/** An electric scooter for hire, 20 km/h and not a bit more */
	Rent,
	/** The same thing after Kevin had it in his hands */
	Tuned,
	Num
};

/** Where everything is on it, in its own space: X forwards, the origin on the road (cm) */
struct FVeloShape
{
	bool bScooter = false;
	/** What the handlebar turns around, and how far that leans back (degrees) */
	FVector Head = FVector::ZeroVector;
	float HeadTilt = 0.f;
	/** The right grip, seen from the head */
	FVector Grip = FVector::ZeroVector;
	/** The middle of the wheels, and their size */
	double BackWheel = 0.0;
	double FrontWheel = 0.0;
	double WheelSize = 34.0;
	/** Where his hips are when he sits or stands on it, and how far he leans over the handlebar (degrees) */
	FVector Hips = FVector::ZeroVector;
	float Lean = 0.f;

	// ---- How it rides ----
	/** cm/s: without any effort, and with everything that he has on the first day and after a lot of training */
	float Easy = 430.f;
	float Hard = 860.f;
	float Fittest = 1250.f;
	/** Acceleration (cm/s2) */
	float Pull = 320.f;
	/** Kilos */
	float Weight = 16.f;
};

/**
 * A bicycle or an electric scooter. It stands around until somebody takes it. While Hasan rides it, UHasanVeloComponent moves it.
 * Cars knock it over, and then it lies there.
 */
UCLASS()
class AUTOMECHATRONIKER_API AVelo : public AActor
{
	GENERATED_BODY()

public:
	AVelo();

	/** Ground: the road below it. bOwned: it belongs to somebody, and taking it is theft */
	static AVelo* Put(UWorld* World, EVelo Kind, const FVector& Ground, float Yaw, bool bOwned = false);
	/** The nearest one that he can take from here, or null */
	static AVelo* FindNear(const UWorld* World, const FVector& Place);

	virtual void Tick(float DeltaSeconds) override;

	EVelo GetKind() const { return Kind; }
	const FVeloShape& GetShape() const;
	const TCHAR* GetName() const;
	bool IsRidden() const { return bRidden; }
	bool bIsOwned = false;

	static constexpr double CrankLong = 17.0;
	static constexpr double PedalSide = 12.0;
	/** The middle of the cranks */
	static const FVector& GetCrank();

	/** Its own space, in the world */
	FTransform GetPlace() const;
	void SetPlace(const FTransform& Place);
	/** On: somebody holds it, and it is nobody's obstacle any more */
	void SetRidden(bool bNewRidden);
	/** Stands on its stand from now on */
	void Park();
	/** Nobody holds it, and it goes on like this until it lies still (cm/s and radians per second) */
	void Drop(const FVector& Speed, const FVector& Spin);

	/** Steer: degrees, + = to the right. Crank: radians, 0 = the left pedal is up. Way: how far it has rolled (cm) */
	void Show(float Steer, float Crank, double Way);
	/** The middle of a grip in its own space, with the handlebar turned like this */
	FVector FindGrip(bool bRight, float Steer) const;

	UPROPERTY(VisibleAnywhere, Category = "Velo")
	TObjectPtr<UBoxComponent> Box;

private:
	void LookForCars(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Frame;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Fork;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> FrontWheel;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> BackWheel;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> CrankSet;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Pedals[2];

	EVelo Kind = EVelo::Army;
	bool bRidden = false;
	bool bLoose = false;
	float CalmTime = 0.f;
	float LooseTime = 0.f;
	float ClatterPause = 0.f;
	FVector LastSpeed = FVector::ZeroVector;
};

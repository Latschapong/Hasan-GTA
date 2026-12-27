// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreetPeople.generated.h"

class ACitizen;
class AHasanCar;
class AHasanCharacter;
class AThrowable;

/** A pavement or a path: a line that people walk along. All in the world, points on the ground. */
struct FWalkway
{
	TArray<FVector> Points;
	/** The last point leads to the first one again */
	bool bRing = false;
	/** How far beside the line they may walk (cm) */
	float HalfWidth = 50.f;
	/** Up in the mountains or in the forest: hikers and hunters instead of a crowd */
	bool bWild = false;
};

enum class ECrime : uint8;

enum class EStreetNoise : uint8
{
	Shot,
	Explosion,
	Scream,
	Fight,
	/** A car in a hurry; By is the car */
	Horn
};

/** Asks somebody who knows the map for the walkways around a place. Radius in cm. */
using FWalkwaySource = TFunction<void(const FVector& Near, double Radius, TArray<FWalkway>& OutWays)>;

/**
 * Everybody on the street: makes people just out of sight around Hasan, takes away those who are far behind,
 * and tells the others when something happens.
 */
UCLASS()
class AUTOMECHATRONIKER_API AStreetPeople : public AActor
{
	GENERATED_BODY()

public:
	AStreetPeople();

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world. Made when it is needed for the first time. */
	static AStreetPeople* Get(UWorld* World);
	/** The same, or null if there is none yet. */
	static AStreetPeople* Find(const UWorld* World);

	/** The demo street and the island tell where one can walk. */
	void AddSource(const FWalkwaySource& Source);

	/** Something happened that everybody around can hear. */
	/** Reach: 1 = as loud as usual. A quieter one is no crime as long as nobody hears it */
	static void Report(UWorld* World, EStreetNoise Noise, const FVector& Place, AActor* By, float Reach = 1.f);
	/** A car alarm: whoever is nearest says what they think of it. */
	static void ReportAlarm(UWorld* World, const FVector& Place);
	/** A bullet flew from here to there. */
	static void ReportBullet(UWorld* World, const FVector& From, const FVector& To, AActor* By);
	/** Everybody near an explosion. bByArmy: nobody blames Hasan for this one */
	static void ReportBlast(UWorld* World, const FVector& Location, float Power, double Radius, bool bByArmy = false);

	/** Hasan did something that the police should not know: see APolice::NoteCrime. */
	void ReportCrime(ECrime Kind, const FVector& Place, const ACitizen* Victim);
	/** Somebody who was made elsewhere, like a police officer, belongs to the street from now on. */
	void Adopt(ACitizen* Somebody) { Citizens.Add(Somebody); }
	/** Can the player see this place right now? */
	bool IsInView(const FVector& Place) const;

	// ---- For the citizens ----
	AHasanCharacter* GetHasan() const { return Hasan.Get(); }
	/** Where he is, also in a car */
	const FVector& GetHasanPlace() const { return HasanPlace; }
	bool IsHasanDriving() const { return bHasanDriving; }
	/** Cars that are fast enough to hurt somebody */
	const TArray<TWeakObjectPtr<AHasanCar>>& GetFastCars() const { return FastCars; }
	/** Not more than three hit him at the same time, the others wait around them. */
	bool MayAttack(const ACitizen* Who) const;
	/** Somebody already says something: then the others are quiet. */
	bool MaySpeak() const { return SpeechPause <= 0.f; }
	void NoteSpeech(float Seconds) { SpeechPause = Seconds; }
	/** From the end of one way to a way that starts near it. */
	bool FindNextWay(const FVector& Place, const FWalkway& Old, FWalkway& OutWay, int32& OutPoint, int32& OutStep) const;
	bool FindNearestWay(const FVector& Place, FWalkway& OutWay, int32& OutPoint) const;
	const TArray<TObjectPtr<ACitizen>>& GetPeople() const { return Citizens; }

	/** Somewhere on a pavement, between these distances from Hasan, where he does not look right now. Yaw: along it. False: not this time */
	bool FindSpot(double Near, double Far, FVector& OutGround, float& OutYaw) const;

	/** The nearest one in front of somebody: within this distance and this angle (cosine). */
	ACitizen* FindInFront(const FVector& Place, const FVector& Way, double Distance, double Cosine, bool bUprightOnly) const;

	/** How many at the same time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "People")
	int32 MaxPeople = 16;

	/** Makes one right here, for tests and for pictures. */
	ACitizen* Make(const FVector& Place, float Yaw, int32 Kind, int32 Look, int32 Temper, int32 GunSlot);

private:
	void RefreshWays();
	void SpawnSomebody();
	/** Bottles, bricks and cones along the ways */
	void SpawnThing();
	void ForgetFarOnes();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACitizen>> Citizens;

	TArray<FWalkwaySource> Sources;
	TArray<FWalkway> Ways;
	FVector WaysPlace = FVector::ZeroVector;
	bool bWaysKnown = false;

	TWeakObjectPtr<AHasanCharacter> Hasan;
	FVector HasanPlace = FVector::ZeroVector;
	bool bHasanDriving = false;
	TArray<TWeakObjectPtr<AHasanCar>> FastCars;
	float SpawnPause = 0.f;
	float SpeechPause = 0.f;
	float ScreamPause = 0.f;
	int32 LastKind = -1;
	bool bFirstCrowd = true;

	TArray<TWeakObjectPtr<AThrowable>> Things;
	float ThingPause = 0.f;
};

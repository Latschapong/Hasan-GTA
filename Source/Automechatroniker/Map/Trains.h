// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LiveSound.h"
#include "RailLines.h"
#include "Trains.generated.h"

class AIslandMap;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FTrafficThing;

/** The rumble of the nearest train and the bell of the nearest barrier. */
UCLASS()
class AUTOMECHATRONIKER_API URailSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** Loudness from 0 to 1, Pace: metres per second */
	void Set(float NewTrain, float NewPace, float NewBell);

protected:
	virtual double GetReach() const override { return 1.0e9; }   // knows itself how far away everything is
	virtual bool HasSound() const override { return Train > 0.f || Bell > 0.f || Rumble > 0.001f || Ring > 0.001f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	FRandomStream Dice = FRandomStream(23);
	float Train = 0.f;
	float Pace = 0.f;
	float Bell = 0.f;
	/** What one hears at the moment, follows softly */
	float Rumble = 0.f;
	float Deep = 0.f;
	float Hiss = 0.f;
	/** Metres since the last joint of the rails */
	double Joint = 0.0;
	float Clack = 0.f;
	float Ring = 0.f;
	float NextRing = 0.f;
	double Phase = 0.0;
};

/**
 * The trains of the island and the barriers where a road crosses the tracks. Where a train is says FRailLines, for every moment;
 * here it only gets its body. What stands on the tracks is pushed away, and the barriers close before a train comes.
 */
UCLASS()
class AUTOMECHATRONIKER_API ATrains : public AActor
{
	GENERATED_BODY()

public:
	ATrains();

	void Setup(AIslandMap* InMap);
	virtual void Tick(float DeltaSeconds) override;

	static ATrains* Find(const UWorld* World);

	/** Windows and lamps, see AIslandMap::ShowNight */
	void ShowNight(float Darkness, float Sun);
	/** Closed barriers, for the drivers. */
	void AddGates(TArray<FTrafficThing>& Things) const;

private:
	struct FTrain
	{
		TWeakObjectPtr<UProceduralMeshComponent> Cars[FRailLines::NumCars];
		TWeakObjectPtr<UBoxComponent> Boxes[FRailLines::NumCars];
		bool bShown = false;
		bool bTouches = false;
	};

	struct FBarrier
	{
		int32 Thing = INDEX_NONE;
		/** Numbers in FRailLines::Gates */
		TArray<int32> Gates;
		TWeakObjectPtr<UProceduralMeshComponent> Arm;
		TWeakObjectPtr<UProceduralMeshComponent> Lamps[2];
		/** 0 = open, 1 = closed */
		float Closed = 0.f;
		bool bWanted = false;
	};

	void MakeTrain(FTrain& Train);
	void ShowTrain(FTrain& Train, bool bShow, bool bTouch);
	void MakeBarrier(FBarrier& Barrier);
	void UpdateBarriers(const FVector& Viewer, float DeltaSeconds, float& OutBell);
	/** Hasan drives through closed barriers: the camera at the crossing has seen his number plate. */
	void WatchHasan(float DeltaSeconds);
	/** Whoever stands in the way of this car of a train. */
	void HitPeople(const UBoxComponent& Box, const FVector& Speed);
	UProceduralMeshComponent* MakeMesh(bool bShadow);

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	UPROPERTY(VisibleAnywhere, Category = "Trains")
	TObjectPtr<URailSoundComponent> Sound;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Paint;

	/** Shines by itself */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Glow;

	FRailLines Rails;
	TArray<FTrain> Trains;
	TArray<FBarrier> Barriers;
	double Clock = 0.0;
	float NextLook = 0.f;
	float SinceHasan = 10.f;
	/** Where his car was, in map metres */
	FVector CarPlace = FVector::ZeroVector;
	/** Seconds since the last offence */
	float SinceOffence = 100.f;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Villa.generated.h"

class AHasanCharacter;
class ACitizen;
class ALockPicking;
class ALoot;
class AMate;
class AMissions;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A house in which somebody sleeps, and Hasan may get in at night: he picks the lock, sneaks past the bedroom, and carries the television to his car.
 * Whoever bumps into furniture or steps on a rubber duck wakes them. Some of them have their army rifle in the wardrobe, as is usual here.
 * If he has heard on the street that nobody is at home, he may also come by day.
 * Needs a flat place of 16 x 14 m. Origin = the middle on the ground, X out through the front door, Y to the right.
 */
UCLASS()
class AUTOMECHATRONIKER_API AVilla : public AActor
{
	GENERATED_BODY()

public:
	AVilla();

	virtual void Tick(float DeltaSeconds) override;

	static AVilla* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** Somebody has said on the street that a house is empty: the nearest one. False: there is no such house */
	static bool TakeTip(const AMissions& Missions);
	/** A shot or an explosion somewhere */
	static void HearBang(const UWorld* World, const FVector& Place);

	/** The people who live here are on holiday */
	bool IsEmpty() const { return bEmpty; }
	/** Something to get here now? For the maps */
	bool IsWorthIt() const;

	enum class ENight : uint8
	{
		/** Everybody sleeps, or nobody is there */
		Quiet,
		/** The light goes on */
		Awake,
		/** It is over, and they sleep with the light on for a while */
		Over
	};
	ENight GetNight() const { return Night; }
	/** 0..1 */
	float GetNoise() const { return Noise; }

	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	FVector ToLocal(const FVector& Spot) const { return GetActorTransform().InverseTransformPosition(Spot); }

protected:
	virtual void BeginPlay() override;

private:
	static constexpr int32 NumDoors = 2;
	static constexpr int32 NumDucks = 2;
	static constexpr int32 NumRooms = 5;

	/** Everything is where it was, other people are in the bed, and the doors are locked */
	void Settle();
	void UpdateDoors(float DeltaSeconds);
	void UpdateSleepers(const AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateNoise(const AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateAwake(const AHasanCharacter& Hasan, float DeltaSeconds);
	void WakeUp(const AHasanCharacter& Hasan);
	void MakeNoise(float Loud) { Noise = FMath::Min(1.f, Noise + Loud); }
	/** The next place on the way through the doors, all in the world */
	FVector FindNext(const FVector& FromSpot, const FVector& ToSpot) const;
	void RemovePeople();
	/** People are asleep now, or nobody is there */
	bool IsTimeForIt() const;
	bool IsInside(const FVector& Local) const;
	/** The door that he stands at from outside, or below 0 */
	int32 FindDoor(const AHasanCharacter& Hasan) const;
	FString FindHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);
	void OpenDoor(int32 Index);
	int32 CountTaken() const;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> House;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UProceduralMeshComponent>> Doors;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UProceduralMeshComponent>> Ducks;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Blanket;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UPointLightComponent>> Lamps;

	/** Beside the front door */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> PorchLamp;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> DoorWalls;

	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<ALockPicking> Work;
	TArray<TWeakObjectPtr<ALoot>> Loot;
	int32 NumLoot = 0;

	bool bEmpty = false;
	bool bOpen[NumDoors] = {};
	float DoorSwing[NumDoors] = {};
	/** They have forgotten to lock the door to the terrace */
	bool bForgotten = false;

	ENight Night = ENight::Quiet;
	float Noise = 0.f;
	bool bShowsNoise = false;
	/** What he sounded like a moment ago */
	FVector LastVelocity = FVector::ZeroVector;
	bool bWasFalling = false;
	float BumpPause = 0.f;
	float DuckPause[NumDucks] = {};

	/** Asleep, or on their way to him */
	TWeakObjectPtr<AMate> Sleepers[2];
	/** The same two once they have seen him */
	TWeakObjectPtr<ACitizen> Residents[2];
	int32 Kinds[2] = {};
	int32 GunSlot = 0;
	float SnorePause = 3.f;
	float WayPause = 0.f;
	bool bStirred = false;
	int32 SaidLine = 0;
	/** Seconds until the police know about it, or below 0 */
	float CallTime = -1.f;
	/** Seconds since they are awake, and until they sleep again */
	float AwakeTime = 0.f;
	float RestTime = 0.f;
};

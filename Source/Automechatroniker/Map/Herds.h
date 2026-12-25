// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LiveSound.h"
#include "Herds.generated.h"

class ACow;
class AIslandMap;

/** The bells of one herd: small ones for goats, big ones for cows. */
UCLASS()
class AUTOMECHATRONIKER_API UBellSoundComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** Swings: for each animal, from 0 to 1 */
	void SetHerd(const TArray<float>& NewSwings, bool bNewGoats);

protected:
	virtual double GetReach() const override { return 16000.0; }
	virtual bool HasSound() const override { return Swings.Num() > 0 || Loud > 0.0005f; }
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	static constexpr int32 NumBells = 8;
	static constexpr int32 NumTones = 5;
	struct FBell
	{
		float Phase[NumTones] = {};
		float Level[NumTones] = {};
		float Pitch = 1.f;
		float Next = 0.f;
	};
	FBell Bells[NumBells];
	TArray<float> Swings;
	FRandomStream Dice = FRandomStream(17);
	float Loud = 0.f;
	bool bGoats = false;
	bool bReady = false;
};

/**
 * Cows and goats on the meadows around the player. Where a herd stands is decided once and for all by the place,
 * so the same cows are there when you come back.
 */
UCLASS()
class AUTOMECHATRONIKER_API AHerds : public AActor
{
	GENERATED_BODY()

public:
	AHerds();

	void Setup(AIslandMap* InMap);
	virtual void Tick(float DeltaSeconds) override;

	/** A shot or an explosion: all animals around run away. */
	static void Startle(UWorld* World, const FVector& Place);
	static void ReportBlast(UWorld* World, const FVector& Location, float Power, double Radius);

private:
	struct FHerd
	{
		FIntPoint Square = FIntPoint::ZeroValue;
		FVector Middle = FVector::ZeroVector;    // map metres
		TArray<TWeakObjectPtr<ACow>> Animals;
		int32 Wanted = 0;
		int32 Tries = 0;
		bool bGoats = false;
	};

	/** Is there a herd in this square of the map, and where? */
	bool FindMeadow(const FIntPoint& Square, FHerd& Out) const;
	void AddAnimal(FHerd& Herd);

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	UPROPERTY(Transient)
	TObjectPtr<UBellSoundComponent> Bells;

	TArray<FHerd> Herds;
	/** Squares around here that have no herd */
	TSet<FIntPoint> Empty;
	float Pause = 0.f;
	float BellPause = 0.f;
};

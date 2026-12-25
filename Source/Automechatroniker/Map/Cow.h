// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "CattlePose.h"
#include "GameFramework/Actor.h"
#include "Cow.generated.h"

class AIslandMap;
class UBoxComponent;
class UProceduralMeshComponent;
struct FAutoModel;

/**
 * A cow or a goat on a meadow: grazes, chews, lies down, walks a few steps, looks at whoever comes close and runs away from cars and shots.
 * Hit hard enough by a car or by bullets it falls over. AHerds makes them and takes them away again.
 */
UCLASS()
class AUTOMECHATRONIKER_API ACow : public AActor
{
	GENERATED_BODY()

public:
	ACow();

	virtual void Tick(float DeltaSeconds) override;

	/** Home: the middle of the meadow it stays on, and Range: how far that goes (map metres). */
	void Setup(AIslandMap* InMap, bool bNewGoat, int32 Look, const FVector& NewHome, float NewRange, int32 Seed);

	/** A bullet or something as hard. Damage: 100 = what a person can take */
	void TakeHit(const FVector& Point, const FVector& Way, float Damage);
	void TakeBlast(const FVector& Location, float Power, double Radius);
	/** Something loud: runs away from there. */
	void Startle(const FVector& Place);

	bool IsDead() const { return bDead; }
	bool IsGoat() const { return bGoat; }
	/** 0..1: how much its bell swings */
	float GetBell() const { return bDead ? 0.f : FMath::Max3(Acting.Run, Acting.Walk * 0.6f, Acting.Graze * 0.22f); }
	FVector GetMiddle() const;

	UPROPERTY(VisibleAnywhere, Category = "Cow")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, Category = "Cow")
	TObjectPtr<UProceduralMeshComponent> Body;

private:
	enum class EDoing : uint8 { Graze, Look, Lie, Walk, Flee };

	UFUNCTION()
	void OnBoxHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	void Think();
	/** Walks or runs to a place on the meadow. False if there is no way. */
	bool SetOff(const FVector& MapTarget, EDoing NewDoing);
	/** Can it stand there? */
	bool IsMeadow(double X, double Y) const;
	/** One step further, on the ground */
	void Move(float DeltaSeconds);
	/** Lets the physics have the body, so that a car can throw it. */
	void LetGo();
	void Stand();
	void Die();
	void WatchCars();
	void Animate(float DeltaSeconds);
	void BendSkin(const FCattlePose& Pose);

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	const FAutoModel* Model = nullptr;
	const FVector3f* Joints = nullptr;
	TArray<FVector> RestPositions;
	TArray<FVector> RestNormals;
	TArray<FVector> BentPositions;
	TArray<FVector> BentNormals;

	FCattleActing Acting;
	EDoing Doing = EDoing::Graze;
	FVector Home = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;    // map metres
	float Range = 15.f;
	float DoingTime = 0.f;
	float Heading = 0.f;                     // of the world, degrees
	float Pace = 0.f;                        // cm/s
	float Health = 260.f;
	float LooseTime = 0.f;                   // seconds since the physics has it
	float WantedLook = 0.f;
	float WatchPause = 0.f;
	float SinceSkin = 0.f;
	FVector SpeedBefore = FVector::ZeroVector;
	FRandomStream Dice;
	int32 Frame = 0;
	bool bGoat = false;
	bool bDead = false;
	bool bLoose = false;
	bool bResting = false;                   // dead, and nothing moves any more
	bool bBled = false;
};

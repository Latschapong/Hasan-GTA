// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StuntRamp.generated.h"

class ACameraActor;
class AHasanCar;
class AHasanCharacter;
class UProceduralMeshComponent;

/**
 * A ramp that Kevin has built out of planks, pallets and beer crates. Whoever flies off it far enough and lands on the wheels gets something for it.
 * The flight is shown from the side and in slow motion.
 */
UCLASS()
class AUTOMECHATRONIKER_API AStuntRamp : public AActor
{
	GENERATED_BODY()

public:
	AStuntRamp();

	virtual void Tick(float DeltaSeconds) override;

	/** Name: for the saved game, never changes. Ground: its middle, on the road. One jumps along Yaw. It is 9 m long and 4.2 m wide. Metres: so far one has to fly */
	static AStuntRamp* Put(UWorld* World, const FString& Name, const FVector& Ground, float Yaw, double Metres);
	/** The same for something that is already there. Edge: the middle of the edge where one takes off */
	static AStuntRamp* Mark(UWorld* World, const FString& Name, const FVector& Edge, float Yaw, double Metres);

	bool IsDone() const { return bDone; }
	/** How many of all ramps he has managed */
	static int32 CountDone(const UWorld* World, int32& OutAll);

protected:
	virtual void BeginPlay() override;

private:
	enum class EStep : uint8
	{
		Waits,
		Flies,
		/** All four wheels, or the roof: that shows in the next second */
		Lands
	};

	static AStuntRamp* Make(UWorld* World, const FString& Name, const FVector& Place, float Yaw, double Metres);
	void BuildRamp();
	bool HasTakenOff(const AHasanCar& Car) const;
	void TakeOff(AHasanCharacter& Hasan, AHasanCar& Car);
	void Fly(AHasanCar& Car, float DeltaSeconds);
	void Judge(AHasanCharacter& Hasan, const AHasanCar& Car);
	void ShowFlight(const AHasanCharacter& Hasan, const AHasanCar& Car);
	void EndPicture();
	FString Describe() const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	FString Key;
	/** Where the wheels leave it, seen from the middle of the ramp */
	FVector EdgePlace = FVector::ZeroVector;
	double Needed = 15.0;
	bool bDone = false;
	double Best = 0.0;

	EStep Step = EStep::Waits;
	float StepTime = 0.f;
	TWeakObjectPtr<AHasanCharacter> Flyer;
	TWeakObjectPtr<AHasanCar> Flown;
	FVector Start = FVector::ZeroVector;
	FQuat LastTurn = FQuat::Identity;
	/** Degrees around its long axis, across and upright, all the way since the edge */
	FVector Spin = FVector::ZeroVector;
	double Far = 0.0;
	double Highest = 0.0;
	/** The picture from the side is on */
	bool bPicture = false;
};

// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JobBoard.generated.h"

class AHasanCar;
class UProceduralMeshComponent;

/** The plan for the apprentice, in front of Garage Buenzli: four sheets of paper, one for every kind of job. Also keeps the tow car in its place. */
UCLASS()
class AUTOMECHATRONIKER_API AJobBoard : public AActor
{
	GENERATED_BODY()

public:
	AJobBoard();

	virtual void Tick(float DeltaSeconds) override;

	/** Yard: the place in front of the garage, see AAutoGameMode::GetStartPlace. */
	static AJobBoard* Put(UWorld* World, const FTransform& Yard);
	static AJobBoard* Find(const UWorld* World);

	/** On the ground in front of a sheet of paper, 0 to 3 from the left */
	FVector GetCardPlace(int32 Card) const;
	/** The yard of the garage: X along the road to the gate, Y away from the building, on the ground */
	const FTransform& GetYard() const { return Yard; }
	/** The one with the crane. Brings another one if it is gone. Null only if that does not work */
	AHasanCar* NeedTowCar();

private:
	/** On the ground, as soon as there is one */
	void Settle();

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Board;

	FTransform Yard;
	TWeakObjectPtr<AHasanCar> TowCar;
	bool bSettled = false;
	float LookPause = 0.f;
};
